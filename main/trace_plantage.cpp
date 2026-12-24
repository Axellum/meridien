#include "trace_plantage.h"

#include <cinttypes>
#include <cstdint>
#include <cstring>

#include "ecran/trace_plantage.hpp"
#include "esp_app_desc.h"
#include "esp_attr.h"
#include "esp_cpu.h"
#include "esp_log.h"
#include "esp_memory_utils.h"
#include "esp_private/panic_internal.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "riscv/rvruntime-frames.h"
#include "soc/soc.h"

// Limites du code du firmware, posées par l'éditeur de liens : code en flash (ou recopié en PSRAM, aux mêmes adresses) et en RAM.
extern "C" {
extern int _text_start;
extern int _text_end;
extern int _iram_text_start;
extern int _iram_text_end;
// ESP-IDF, components/esp_system/panic.c : posés par abort() et par un assert avant le plantage.
extern bool g_panic_abort;
extern char *g_panic_abort_details;
void __real_esp_panic_handler(panic_info_t *info);
void __wrap_esp_panic_handler(panic_info_t *info);
}

namespace ecran {

namespace {

const char *TAG = "plantage";
constexpr const char *kEspace = "diagnostic";
constexpr const char *kCle = "plantage";

// Mémoire basse consommation : ni l'amorçage ni le redémarrage qui suit un plantage ne l'effacent ; une coupure de courant, si.
RTC_NOINIT_ATTR plantage::Trace s_conservee;
plantage::Trace s_brouillon;     // rempli pendant le plantage, puis recopié entier dans s_conservee
uint32_t s_demarrage = 0;        // numéro du démarrage en cours, 0 tant qu'il n'est pas connu
plantage::Trace s_derniere = {}; // écrite une fois au démarrage, lue ensuite

uint32_t adresse(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }

plantage::Genre genre(const panic_info_t &info) {
    if (g_panic_abort) {
        return plantage::Genre::Abandon; // y compris le chien de garde des tâches, qui passe par abort()
    }
    switch (info.exception) {
    case PANIC_EXCEPTION_IWDT:
        return plantage::Genre::ChienInterruptions;
    case PANIC_EXCEPTION_ABORT:
        return plantage::Genre::Abandon;
    case PANIC_EXCEPTION_FAULT:
        return plantage::Genre::Exception;
    default:
        return plantage::Genre::Autre;
    }
}

// Pendant le plantage : interruptions coupées, l'autre cœur arrêté, le cache de nouveau actif (panicHandler l'a rétabli). Rien ici
// n'alloue, ne prend de verrou ni n'écrit en flash. Chaque lecture est bornée : une seconde faute dans le gestionnaire rappellerait
// cette fonction, d'où l'indicateur `s_en_cours`, qui la laisse alors passer sans rien faire.
bool s_en_cours = false;

void capturer(const panic_info_t &info) {
    if (s_en_cours) {
        return;
    }
    s_en_cours = true;
    plantage::Trace &t = s_brouillon;
    std::memset(&t, 0, sizeof t);
    // Une erreur de cache n'a pas toujours de cœur connu (info.core = -1) : c'est alors celui qui traite le plantage.
    const int coeur = (info.core == 0 || info.core == 1) ? info.core : esp_cpu_get_core_id();
    t.genre = static_cast<uint32_t>(genre(info));
    t.coeur = static_cast<uint32_t>(coeur);
    t.demarrage = s_demarrage;
    const uint8_t *sha = esp_app_get_description()->app_elf_sha256;
    t.elf = (static_cast<uint32_t>(sha[0]) << 24) | (static_cast<uint32_t>(sha[1]) << 16) |
            (static_cast<uint32_t>(sha[2]) << 8) | sha[3];
    const auto *cadre = static_cast<const RvExcFrame *>(info.frame);
    const plantage::Plage code[] = {
        {adresse(&_text_start), adresse(&_text_end)},
        {adresse(&_iram_text_start), adresse(&_iram_text_end)},
        {SOC_IROM_MASK_LOW, SOC_IROM_MASK_HIGH}}; // la ROM : memcpy et consorts, appelés avec un mauvais pointeur
    if (cadre != nullptr) {
        t.cause = static_cast<uint32_t>(cadre->mcause);
        t.pc = plantage::code_ou_zero(static_cast<uint32_t>(cadre->mepc), code);
        t.ra = plantage::code_ou_zero(static_cast<uint32_t>(cadre->ra), code);
        t.sp = static_cast<uint32_t>(cadre->sp);
        t.acces = static_cast<uint32_t>(cadre->mtval);
    }
    plantage::sceller(t);
    s_conservee = t; // une première trace valable, au cas où la suite planterait à son tour

    const TaskHandle_t tache = xTaskGetCurrentTaskHandleForCore(coeur);
    if (tache != nullptr && esp_ptr_byte_accessible(tache)) {
        plantage::copier(t.tache, pcTaskGetName(tache));
    }
    if (g_panic_abort && g_panic_abort_details != nullptr &&
        (esp_ptr_byte_accessible(g_panic_abort_details) || esp_ptr_in_drom(g_panic_abort_details))) {
        plantage::copier(t.detail, g_panic_abort_details);
    }
    const uint32_t debut = t.sp & ~3u;
    for (std::size_t i = 0; i < plantage::MAX_MOTS_LUS; ++i) {
        const auto *mot = reinterpret_cast<const uint32_t *>(static_cast<uintptr_t>(debut + 4 * i));
        if (!esp_ptr_byte_accessible(mot)) {
            break; // pointeur de pile abîmé, ou bout de la mémoire
        }
        plantage::voir_mot(t, *mot, code);
    }
    plantage::sceller(t);
    s_conservee = t;
    // L'heure en dernier, et seulement si une tâche tournait : planté avant l'ordonnanceur, l'horloge peut ne pas être prête et sa
    // lecture attendre sans fin. La trace déjà gardée dit alors 0 s.
    if (tache != nullptr) {
        t.uptime_s = static_cast<uint32_t>(esp_timer_get_time() / 1000000);
        plantage::sceller(t);
        s_conservee = t;
    }
}

bool lire_rangee(plantage::Trace &t) {
    nvs_handle_t h = 0;
    if (nvs_open(kEspace, NVS_READONLY, &h) != ESP_OK) {
        return false; // jamais planté
    }
    std::size_t taille = sizeof t;
    const esp_err_t err = nvs_get_blob(h, kCle, &t, &taille);
    nvs_close(h);
    return err == ESP_OK && taille == sizeof t && plantage::valide(t);
}

esp_err_t ranger(const plantage::Trace &t) {
    nvs_handle_t h = 0;
    esp_err_t err = nvs_open(kEspace, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        return err;
    }
    err = nvs_set_blob(h, kCle, &t, sizeof t);
    if (err == ESP_OK) {
        err = nvs_commit(h);
    }
    nvs_close(h);
    return err;
}

} // namespace

void trace_plantage_demarrer(const BootInfo &boot) {
    static plantage::Trace rangee; // 268 octets : pas sur la pile de la tâche main
    const bool connue = lire_rangee(rangee);
    s_demarrage = boot.boot_count;
    if (plantage::valide(s_conservee)) {
        s_derniere = s_conservee;
        s_derniere.total = (connue ? rangee.total : 0) + 1;
        plantage::sceller(s_derniere);
        const esp_err_t err = ranger(s_derniere);
        if (err == ESP_OK) {
            s_conservee.marque = 0; // rangée : ne pas la compter une seconde fois au prochain redémarrage
        } else {
            ESP_LOGE(TAG, "trace du plantage non rangée (%s) : nouvel essai au prochain démarrage",
                     esp_err_to_name(err));
        }
    } else if (connue) {
        s_derniere = rangee;
    } else {
        ESP_LOGI(TAG, "aucun plantage connu");
        return;
    }
    static char ligne[plantage::LIGNE_MAX];
    plantage::ecrire_ligne(s_derniere, ligne, sizeof ligne);
    ESP_LOGW(TAG, "PLANTAGE %s", ligne);
}

bool trace_plantage_texte(char *sortie, std::size_t capacite) {
    if (capacite == 0) {
        return false;
    }
    sortie[0] = '\0';
    if (!plantage::valide(s_derniere)) {
        return false;
    }
    plantage::ecrire_ligne(s_derniere, sortie, capacite);
    return true;
}

} // namespace ecran

// L'éditeur de liens (« --wrap », main/CMakeLists.txt) fait passer ici l'appel d'ESP-IDF à son gestionnaire de plantage, qui reprend
// ensuite la main : le texte du port série et le redémarrage ne changent pas.
extern "C" void __wrap_esp_panic_handler(panic_info_t *info) {
    ecran::capturer(*info);
    __real_esp_panic_handler(info);
}
