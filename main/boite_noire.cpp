// Boîte noire de la liaison P4 -> dalle de la 7B : voir boite_noire.h et docs/mesures/flash-blanc-7b.md.
//
// Ce qu'elle change au firmware normal, et rien d'autre : une interruption toutes les 250 µs, et l'alarme « manque de données » (underrun)
// du pont DSI est lue ici au lieu de l'être par ESP-IDF, qui écrirait dans le journal depuis son interruption.
#include "boite_noire.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>

#include "driver/gpio.h"
#include "driver/gptimer.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hal/axi_icm_ll.h"
#include "hal/gpio_ll.h"
#include "soc/dw_gdma_struct.h"
#include "soc/ext_mem_defs.h"
#include "soc/mipi_dsi_bridge_struct.h"
#include "soc/mipi_dsi_host_struct.h"
#include "soc/reg_base.h"
#include "src/display/lv_display_private.h" // buf_1, buf_2 : les deux tampons d'image en mode direct

namespace ecran {

namespace {

const char *TAG = "boite_noire";

constexpr uint32_t kPeriodeUs = 250;
constexpr gpio_num_t kBrocheReset = GPIO_NUM_33; // remise à zéro de la dalle, active à l'état bas
constexpr uint32_t kLargeur = 1024;
constexpr uint32_t kHauteur = 600;
constexpr uint32_t kOctetsLigne = kLargeur * 2; // RGB565
constexpr uint32_t kRetardUs =
    900; // au-delà, une interruption en retard est notée ; la dalle en supporte 2 400 (102 lignes sans image)
constexpr uint32_t kLigneUs = 24;             // durée d'une ligne : 16,66 ms pour 702 lignes
constexpr uint32_t kMargeUs = 102 * kLigneUs; // lignes sans image entre deux images
constexpr uint32_t kArretUs = 500;            // DMA de l'image à l'arrêt plus longtemps que ça
constexpr int kPoints = 32;                   // pixels regardés dans le tampon affiché
constexpr int kSautClarte = 12 * kPoints;     // +12 sur 63 en moyenne
constexpr int kMemoireClarte = 128;           // une valeur par milliseconde
constexpr int kDureeEclairMs = 120;           // au-delà, c'est un changement d'image voulu, pas un éclair
constexpr int kLigneTrou = 588;               // « trou » commence ici, environ 0,3 ms avant la fin de l'image
constexpr uint32_t kSilenceUs = 200000;       // au plus un relevé tous les 200 ms

enum Cause : uint32_t {
    kManque = 1U << 0,  // le pont DSI a manqué de données (underrun)
    kErreur0 = 1U << 1, // INT_ST0 de l'hôte DSI
    kErreur1 = 1U << 2, // INT_ST1 de l'hôte DSI
    kVerrou = 1U << 3,  // la PHY a perdu son horloge
    kReset = 1U << 4,   // la broche de remise à zéro de la dalle est basse
    kRetard = 1U << 5,  // les interruptions du cœur de la dalle ont attendu
    kArret = 1U << 6,   // le DMA de l'image n'a pas été relancé à temps
    kEclair = 1U << 7,  // le tampon affiché est devenu clair un instant : c'est le logiciel
};
constexpr int kNbCauses = 8;

struct Releve {
    uint32_t t_ms;
    uint32_t causes;
    uint32_t st0;
    uint32_t st1;
    uint32_t retard_us;
    uint32_t arret_us;
    uint16_t ligne;
    uint16_t reserve; // remplissage de la file du pont, en mots
    uint8_t tampon;
    uint16_t clarte;
};

struct Bilan {
    uint32_t echantillons;
    uint32_t images;
    uint32_t causes[kNbCauses]; // nombre d'échantillons par cause, dans l'ordre de Cause
    uint32_t retard_max_us;
    uint32_t arret_max_us;
    uint32_t vides; // échantillons où la file du pont était vide pendant l'image
    uint32_t reserve_min;
    uint32_t clarte_min;
    uint32_t clarte_max;
};
constexpr Bilan kBilanVide = {0, 0, {}, 0, 0, 0, 0xFFFFFFFFU, 0xFFFFFFFFU, 0};

portMUX_TYPE g_verrou = portMUX_INITIALIZER_UNLOCKED;
QueueHandle_t g_file = nullptr;
Bilan g_bilan = kBilanVide;
uint32_t g_perdus = 0;

int g_canal = -1;                   // canal du DW-GDMA qui alimente la dalle
uint32_t g_tampons[2] = {0, 0};     // adresses des tampons d'image
uint32_t g_decalages[kPoints] = {}; // pixels regardés, en octets
uint32_t g_t_precedent = 0;
uint32_t g_t_releve = 0;
uint32_t g_ligne_precedente = 0;
uint32_t g_t_ligne = 0; // heure de g_ligne_precedente ; 0 : aucune ligne encore lue
Releve g_attente = {};  // ce qui est arrivé depuis le dernier relevé envoyé : rien n'est jeté pendant le silence
uint32_t g_tic = 0;
bool g_arret_signale = false;
int g_clartes[kMemoireClarte] = {};
uint32_t g_nb_clartes = 0;
int g_eclair_ms = -1; // durée de l'éclair en cours, -1 : aucun
int g_eclair_reference = 0;

// Clarté du tampon que la dalle est en train de lire, par l'adresse sans cache : ce que voit le DMA, pas ce que voit le processeur.
int lire_clarte(uint32_t base) {
    int somme = 0;
    for (const uint32_t d : g_decalages) {
        const uint16_t pixel = *reinterpret_cast<const volatile uint16_t *>(base + d + SOC_NON_CACHEABLE_OFFSET);
        somme += (pixel >> 5) & 0x3F;
    }
    return somme;
}

// Vrai à la fin d'un éclair : le tampon est devenu nettement plus clair, puis est revenu en moins de kDureeEclairMs.
bool suivre_eclair(int clarte) {
    const uint32_t n = g_nb_clartes++;
    const int ancienne = n >= 8 ? g_clartes[(n - 8) % kMemoireClarte] : clarte;
    g_clartes[n % kMemoireClarte] = clarte;
    if (g_eclair_ms < 0) {
        if (clarte - ancienne >= kSautClarte) {
            g_eclair_ms = 0;
            g_eclair_reference = ancienne;
        }
        return false;
    }
    g_eclair_ms++;
    if (clarte - g_eclair_reference < kSautClarte / 2) {
        g_eclair_ms = -1;
        return true;
    }
    if (g_eclair_ms > kDureeEclairMs) {
        g_eclair_ms = -1; // l'image a changé pour de bon
    }
    return false;
}

// Ligne de l'image que le DMA est en train de lire, ou -1 ; `tampon` reçoit le numéro du tampon.
int lire_ligne(uint8_t &tampon) {
    const uint32_t source = DW_GDMA.ch[g_canal].sar0.val;
    for (uint8_t i = 0; i < 2; i++) {
        if (g_tampons[i] != 0 && source >= g_tampons[i] && source < g_tampons[i] + kOctetsLigne * kHauteur) {
            tampon = i;
            return static_cast<int>((source - g_tampons[i]) / kOctetsLigne);
        }
    }
    tampon = 0xFF;
    return -1;
}

// Depuis combien de temps le DMA est (ou a été) à l'arrêt. La fin de l'image est estimée avec la dernière ligne lue : la minuterie est
// retenue en même temps que l'interruption de la dalle, compter les échantillons ne suffirait pas.
uint32_t estimer_arret(uint32_t t, bool actif, bool nouvelle_image, uint32_t ligne) {
    if (g_t_ligne == 0) {
        return 0;
    }
    const uint32_t reste =
        g_ligne_precedente < kHauteur ? (kHauteur - g_ligne_precedente) * kLigneUs : 0; // jusqu'à la fin de l'image
    const uint32_t depuis = t - g_t_ligne;
    if (!actif) {
        return depuis > reste ? depuis - reste : 0;
    }
    if (nouvelle_image) { // relancé entre deux échantillons : au-delà de la marge normale, à 120 µs près (lecture à la ligne)
        const uint32_t normal = reste + kMargeUs + ligne * kLigneUs;
        return depuis > normal + 120 ? depuis - normal + kMargeUs : 0;
    }
    return 0;
}

bool echantillonner(gptimer_handle_t, const gptimer_alarm_event_data_t *, void *) {
    const uint32_t t = static_cast<uint32_t>(esp_timer_get_time());
    const uint32_t ecoule = g_t_precedent == 0 ? kPeriodeUs : t - g_t_precedent;
    g_t_precedent = t;

    Releve r = {};
    r.st0 = MIPI_DSI_HOST.int_st0.val; // lus et remis à zéro par la lecture ; ESP-IDF ne les lit pas
    r.st1 = MIPI_DSI_HOST.int_st1.val;
    r.reserve = static_cast<uint16_t>(MIPI_DSI_BRIDGE.fifo_flow_status.raw_buf_depth);
    if (MIPI_DSI_BRIDGE.int_raw.underrun_int_raw) {
        MIPI_DSI_BRIDGE.int_clr.val = 1;
        r.causes |= kManque;
    }
    r.causes |= r.st0 != 0 ? kErreur0 : 0;
    r.causes |= r.st1 != 0 ? kErreur1 : 0;
    r.causes |= MIPI_DSI_HOST.phy_status.phy_lock ? 0 : kVerrou;
    r.causes |= gpio_ll_get_level(&GPIO, kBrocheReset) ? 0 : kReset;
    r.causes |= ecoule > kRetardUs ? kRetard : 0;
    r.retard_us = ecoule;

    const int ligne = lire_ligne(r.tampon);
    r.ligne = static_cast<uint16_t>(ligne < 0 ? 0 : ligne);
    const bool nouvelle_image = ligne >= 0 && r.ligne + kHauteur / 2 < g_ligne_precedente;
    const bool actif = (DW_GDMA.chen0.val & (1U << g_canal)) != 0;
    r.arret_us = estimer_arret(t, actif, nouvelle_image, r.ligne);
    if (r.arret_us > kArretUs && !g_arret_signale) {
        r.causes |= kArret;
    }
    g_arret_signale = !actif && r.arret_us > kArretUs; // un seul signalement par arrêt
    if (r.tampon != 0xFF) {
        g_ligne_precedente = r.ligne;
        if (actif) {
            g_t_ligne = t;
        }
        if (g_tic++ % 4 == 0) { // une fois par milliseconde
            const int clarte = lire_clarte(g_tampons[r.tampon]);
            r.clarte = static_cast<uint16_t>(clarte);
            r.causes |= suivre_eclair(clarte) ? kEclair : 0;
        } else {
            r.clarte = static_cast<uint16_t>(g_nb_clartes > 0 ? g_clartes[(g_nb_clartes - 1) % kMemoireClarte] : 0);
        }
    }

    portENTER_CRITICAL_ISR(&g_verrou);
    g_bilan.echantillons++;
    g_bilan.images += nouvelle_image ? 1 : 0;
    for (int i = 0; i < kNbCauses; i++) {
        g_bilan.causes[i] += (r.causes >> i) & 1U;
    }
    g_bilan.vides += (r.reserve == 0 && r.tampon != 0xFF && actif) ? 1 : 0;
    g_bilan.retard_max_us = ecoule > g_bilan.retard_max_us ? ecoule : g_bilan.retard_max_us;
    g_bilan.arret_max_us = r.arret_us > g_bilan.arret_max_us ? r.arret_us : g_bilan.arret_max_us;
    g_bilan.reserve_min = r.reserve < g_bilan.reserve_min ? r.reserve : g_bilan.reserve_min;
    if (r.tampon != 0xFF) {
        g_bilan.clarte_min = r.clarte < g_bilan.clarte_min ? r.clarte : g_bilan.clarte_min;
        g_bilan.clarte_max = r.clarte > g_bilan.clarte_max ? r.clarte : g_bilan.clarte_max;
    }
    portEXIT_CRITICAL_ISR(&g_verrou);

    if (r.causes != 0) {
        if (g_attente.causes == 0) {
            r.t_ms = static_cast<uint32_t>(esp_timer_get_time() / 1000); // heure de la première anomalie du relevé
            g_attente = r;
        } else {
            g_attente.causes |= r.causes;
            g_attente.st0 |= r.st0;
            g_attente.st1 |= r.st1;
            g_attente.retard_us = r.retard_us > g_attente.retard_us ? r.retard_us : g_attente.retard_us;
            g_attente.arret_us = r.arret_us > g_attente.arret_us ? r.arret_us : g_attente.arret_us;
        }
    }
    BaseType_t reveil = pdFALSE;
    if (g_attente.causes != 0 && (g_t_releve == 0 || t - g_t_releve > kSilenceUs)) {
        g_t_releve = t;
        r = g_attente;
        g_attente = {};
        if (xQueueSendFromISR(g_file, &r, &reveil) != pdTRUE) {
            g_perdus = g_perdus + 1;
        }
    }
    return reveil == pdTRUE;
}

void journaliser(const Releve &r) {
    ESP_LOGW(TAG,
             "ANOMALIE t=%lu ms :%s%s%s%s%s%s%s%s | int_st0=0x%08lx int_st1=0x%08lx attente=%lu us arret_dma=%lu us "
             "ligne=%u reserve=%u tampon=%u clarte=%u/%d",
             static_cast<unsigned long>(r.t_ms), (r.causes & kManque) ? " MANQUE_DE_DONNEES" : "",
             (r.causes & kErreur0) ? " ERREUR_DSI_0" : "", (r.causes & kErreur1) ? " ERREUR_DSI_1" : "",
             (r.causes & kVerrou) ? " HORLOGE_PERDUE" : "", (r.causes & kReset) ? " RESET_DALLE" : "",
             (r.causes & kRetard) ? " INTERRUPTIONS_RETARDEES" : "", (r.causes & kArret) ? " DMA_ARRETE" : "",
             (r.causes & kEclair) ? " ECLAIR_DANS_LE_TAMPON" : "", static_cast<unsigned long>(r.st0),
             static_cast<unsigned long>(r.st1), static_cast<unsigned long>(r.retard_us),
             static_cast<unsigned long>(r.arret_us), static_cast<unsigned>(r.ligne), static_cast<unsigned>(r.reserve),
             static_cast<unsigned>(r.tampon), static_cast<unsigned>(r.clarte), 63 * kPoints);
}

void tache(void *) {
    int64_t prochain_bilan_us = esp_timer_get_time() + 10 * 1000 * 1000;
    for (;;) {
        Releve r;
        if (xQueueReceive(g_file, &r, pdMS_TO_TICKS(500)) == pdTRUE) {
            journaliser(r);
        }
        if (esp_timer_get_time() < prochain_bilan_us) {
            continue;
        }
        prochain_bilan_us += 10 * 1000 * 1000;
        portENTER_CRITICAL(&g_verrou);
        const Bilan b = g_bilan;
        g_bilan = kBilanVide;
        portEXIT_CRITICAL(&g_verrou);
        if (b.echantillons == 0) {
            ESP_LOGE(TAG, "aucun echantillon en 10 s : la boite noire ne tourne pas");
            continue;
        }
        ESP_LOGI(TAG,
                 "bilan 10 s : %lu echantillons, %lu images ; manque %lu, erreur DSI %lu+%lu, horloge %lu, reset %lu, "
                 "retard %lu, arret %lu, eclair %lu ; attente max %lu us, arret DMA max %lu us, "
                 "file du pont : min %lu, vide %lu fois ; clarte du tampon %lu a %lu ; releves perdus %lu",
                 static_cast<unsigned long>(b.echantillons), static_cast<unsigned long>(b.images),
                 static_cast<unsigned long>(b.causes[0]), static_cast<unsigned long>(b.causes[1]),
                 static_cast<unsigned long>(b.causes[2]), static_cast<unsigned long>(b.causes[3]),
                 static_cast<unsigned long>(b.causes[4]), static_cast<unsigned long>(b.causes[5]),
                 static_cast<unsigned long>(b.causes[6]), static_cast<unsigned long>(b.causes[7]),
                 static_cast<unsigned long>(b.retard_max_us), static_cast<unsigned long>(b.arret_max_us),
                 static_cast<unsigned long>(b.reserve_min), static_cast<unsigned long>(b.vides),
                 static_cast<unsigned long>(b.clarte_min), static_cast<unsigned long>(b.clarte_max),
                 static_cast<unsigned long>(g_perdus));
    }
}

void trou(void *duree_us) {
    const uint32_t us = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(duree_us));
    vTaskDelay(pdMS_TO_TICKS(50)); // laisse partir la ligne du journal
    // Couper juste avant la fin de l'image : ailleurs, l'interruption de la dalle n'a rien à faire et le trou ne prouverait rien.
    const int64_t limite = esp_timer_get_time() + 100000;
    int ligne = -1;
    bool fait = false;
    while (!fait && esp_timer_get_time() < limite) {
        uint8_t tampon = 0xFF;
        portDISABLE_INTERRUPTS();
        ligne = lire_ligne(tampon);
        if (ligne >= kLigneTrou) {
            esp_rom_delay_us(us);
            fait = true;
        }
        portENABLE_INTERRUPTS();
        if (!fait) {
            esp_rom_delay_us(20);
        }
    }
    if (fait) {
        ESP_LOGW(TAG, "trou de %lu us fait a la ligne %d (coeur %d) : la dalle a-t-elle flashe ?",
                 static_cast<unsigned long>(us), ligne, static_cast<int>(xPortGetCoreID()));
    } else {
        ESP_LOGE(TAG, "trou NON fait : fin d'image introuvable en 100 ms");
    }
    vTaskDelete(nullptr);
}

int g_coeur = 0;

// Parcourt le tas de la PSRAM comme le faisait la mesure de mémoire des requêtes jusqu'au 22/12/2026 (heap_caps_get_largest_free_block) :
// ESP-IDF garde le verrou du tas, interruptions coupées, pendant tout le parcours.
void parcourir_tas(void *fois) {
    const uint32_t n = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(fois));
    uint32_t total_us = 0;
    uint32_t max_us = 0;
    multi_heap_info_t info = {};
    for (uint32_t i = 0; i < n; i++) {
        const int64_t debut = esp_timer_get_time();
        heap_caps_get_info(&info, MALLOC_CAP_SPIRAM);
        const uint32_t us = static_cast<uint32_t>(esp_timer_get_time() - debut);
        total_us += us;
        max_us = us > max_us ? us : max_us;
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    ESP_LOGW(TAG, "tas : %lu parcours sur le coeur %d (dalle : %d), %u blocs, moyenne %lu us, max %lu us",
             static_cast<unsigned long>(n), static_cast<int>(xPortGetCoreID()), g_coeur,
             static_cast<unsigned>(info.total_blocks), static_cast<unsigned long>(total_us / n),
             static_cast<unsigned long>(max_us));
    vTaskDelete(nullptr);
}

} // namespace

void boite_noire_demarrer(lv_display_t *affichage) {
    if (affichage == nullptr || g_file != nullptr) {
        return;
    }
    for (int i = 0; i < 4; i++) {
        if (DW_GDMA.ch[i].dar0.val == MIPI_DSI_BRG_MEM_BASE) {
            g_canal = i;
        }
    }
    if (g_canal < 0) {
        ESP_LOGE(TAG, "canal DMA de la dalle introuvable : boite noire inactive");
        return;
    }
    if (affichage->buf_1 != nullptr && affichage->buf_2 != nullptr &&
        affichage->buf_1->data_size >= kOctetsLigne * kHauteur) {
        g_tampons[0] = reinterpret_cast<uint32_t>(affichage->buf_1->data);
        g_tampons[1] = reinterpret_cast<uint32_t>(affichage->buf_2->data);
    } else {
        ESP_LOGW(TAG, "pas deux tampons d'image pleins : la clarte et la ligne ne seront pas suivies");
    }
    for (uint32_t i = 0; i < kPoints; i++) {
        g_decalages[i] = ((i * 187 + 9) % kHauteur) * kOctetsLigne + ((i * 331 + 40) % kLargeur) * 2;
    }
    g_file = xQueueCreate(32, sizeof(Releve));
    if (g_file == nullptr) {
        ESP_LOGE(TAG, "file non creee : boite noire inactive");
        return;
    }
    gpio_input_enable(kBrocheReset); // relire le niveau réel ; la sortie du pilote ne change pas
    g_coeur = xPortGetCoreID();

    MIPI_DSI_BRIDGE.int_ena.underrun_int_ena =
        0; // l'alarme est lue ici : pas de message d'ESP-IDF écrit dans l'interruption
    MIPI_DSI_BRIDGE.int_clr.val = 1;
    (void)MIPI_DSI_HOST.int_st0.val; // les bits levés pendant l'initialisation de la dalle
    (void)MIPI_DSI_HOST.int_st1.val;

    gptimer_handle_t minuterie = nullptr;
    gptimer_config_t config = {};
    config.clk_src = GPTIMER_CLK_SRC_DEFAULT;
    config.direction = GPTIMER_COUNT_UP;
    config.resolution_hz = 1000000;
    gptimer_alarm_config_t alarme = {};
    alarme.alarm_count = kPeriodeUs;
    alarme.flags.auto_reload_on_alarm = true;
    gptimer_event_callbacks_t rappels = {};
    rappels.on_alarm = echantillonner;
    if (xTaskCreate(tache, "boite_noire", 4096, nullptr, 1, nullptr) != pdPASS ||
        gptimer_new_timer(&config, &minuterie) != ESP_OK || gptimer_set_alarm_action(minuterie, &alarme) != ESP_OK ||
        gptimer_register_event_callbacks(minuterie, &rappels, nullptr) != ESP_OK ||
        gptimer_enable(minuterie) != ESP_OK || gptimer_start(minuterie) != ESP_OK) {
        ESP_LOGE(TAG, "minuterie ou tache non demarree : boite noire inactive");
        return;
    }
    ESP_LOGW(TAG, "active : un echantillon toutes les %lu us, coeur %d, canal DMA %d, tampons 0x%08lx 0x%08lx",
             static_cast<unsigned long>(kPeriodeUs), g_coeur, g_canal, static_cast<unsigned long>(g_tampons[0]),
             static_cast<unsigned long>(g_tampons[1]));
}

bool boite_noire_lancer(const char *ligne) {
    if (std::strncmp(ligne, "priorite ", 9) == 0) {
        char *fin = nullptr;
        const long p = std::strtol(ligne + 9, &fin, 10);
        if (fin == ligne + 9 || p < 0 || p > 15) { // « priorite abc » ne remet pas la priorité à 0
            ESP_LOGW(TAG, "priorite : de 0 (normale) a 15");
            return true;
        }
        axi_icm_ll_set_dw_gdma_qos_arbiter_prio(0, 0, static_cast<uint32_t>(p));
        axi_icm_ll_set_dw_gdma_qos_arbiter_prio(1, 0, static_cast<uint32_t>(p));
        ESP_LOGW(TAG, "priorite de lecture du DMA de l'image : %ld", p);
        return true;
    }
    const bool tas_dalle = std::strncmp(ligne, "tas_dalle ", 10) == 0;
    if (tas_dalle || std::strncmp(ligne, "tas_autre ", 10) == 0) {
        const int n = std::atoi(ligne + 10);
        if (n < 1 || n > 1000) {
            ESP_LOGW(TAG, "tas : de 1 a 1000 parcours");
            return true;
        }
        ESP_LOGW(TAG, "tas : %d parcours demandes sur le coeur %d", n, tas_dalle ? g_coeur : 1 - g_coeur);
        if (xTaskCreatePinnedToCore(parcourir_tas, "tas", 4096, reinterpret_cast<void *>(static_cast<uintptr_t>(n)), 2,
                                    nullptr, tas_dalle ? g_coeur : 1 - g_coeur) != pdPASS) {
            ESP_LOGE(TAG, "tas : tache non creee");
        }
        return true;
    }
    if (std::strncmp(ligne, "trou ", 5) != 0) {
        return false;
    }
    const int us = std::atoi(ligne + 5);
    if (us < 100 || us > 20000) {
        ESP_LOGW(TAG, "trou : duree de 100 a 20000 us");
        return true;
    }
    ESP_LOGW(TAG, "trou de %d us demande", us);
    if (xTaskCreatePinnedToCore(trou, "trou", 3072, reinterpret_cast<void *>(static_cast<uintptr_t>(us)), 20, nullptr,
                                g_coeur) != pdPASS) {
        ESP_LOGE(TAG, "trou : tache non creee");
    }
    return true;
}

} // namespace ecran
