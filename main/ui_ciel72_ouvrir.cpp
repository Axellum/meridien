// La colle entre la page « 72 heures » (ui_ciel72.cpp : LVGL pur, rendue aussi sur le PC) et l'appareil : l'écran de la carte, la police
// embarquée, la lecture de l'heure, du lieu et du fuseau, le minuteur.
//
// La page s'ouvre sur un ÉCRAN À PART (lv_obj_create(nullptr)), comme Détails, les réglages et la page des alertes : l'accueil, ses minuteries
// et son contenu restent dessous, intacts. « ‹ Accueil » recharge l'écran qui était affiché à l'ouverture et supprime celui-ci. Transitions
// instantanées, sans fondu (AGENTS.md, préférences du produit).
//
// Les prévisions ne sont pas lues ici : l'accueil donne à `ui_ciel72_ouvrir` le pointeur sur la série que le client météo publie
// (ecran::visuel::Previsions, en PSRAM, remplie dans la tâche LVGL). La page relit cette série deux fois par seconde : si une nouvelle réponse
// arrive pendant qu'elle est ouverte (`version` change), le ciel est recalculé.
//
// Appelé dans la tâche LVGL, verrou d'affichage déjà pris : par l'accueil, sur un appui court sur la frise des heures (branché dans
// ecran_principal.cpp ; vérifié au banc avec un vrai doigt par tools/rendu/scenes/scene_toucher_heures.cpp, qui compile ce fichier).
#include "ui_ciel72.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <ctime>

#include "board.h"
#include "esp_log.h"
#include "lvgl.h"
#include "src/draw/lv_draw_buf_private.h" // la structure des gestionnaires de tampons (LVGL ne l'ouvre qu'avec LV_USE_PRIVATE_API)

#include "ecran/heure_lieu.hpp"
#include "ecran/horloge_materielle.hpp"
#include "horloge.h"
#include "meteo_zone.h"
#include "reseau.h"

// Police Roboto Bold embarquée (main/assets/roboto_700.ttf, EMBED_FILES de main/CMakeLists.txt).
extern const uint8_t roboto_700_start[] asm("_binary_roboto_700_ttf_start");
extern const uint8_t roboto_700_end[] asm("_binary_roboto_700_ttf_end");

namespace ecran {

namespace {

const char *TAG = "ciel72";

constexpr uint32_t kPeriodeMs = 500; // comme l'accueil : la page suit l'heure et les prévisions au demi-seconde près

lv_obj_t *g_ecran = nullptr;                      // l'écran à part de la page ; nul quand rien n'est ouvert
lv_obj_t *g_precedent = nullptr;                  // l'écran qui était affiché à l'ouverture
lv_timer_t *g_minuteur = nullptr;                 // la mise à jour de 500 ms, le temps de l'ouverture
const visuel::Previsions *g_previsions = nullptr; // la série publiée par le client météo (en PSRAM) ; lue seulement

// Les bitmaps de glyphes de TinyTTF vont en PSRAM (mesure du 07/11/2026 : ui_reglages_ouvrir.cpp). Même gestionnaire que celui de
// ui_details_ouvrir.cpp et de ui_reglages_ouvrir.cpp (global : toutes les polices TinyTTF de l'appareil) ; copié, à factoriser.
void *glyphe_en_psram(size_t octets, lv_color_format_t) {
    const size_t avec_marge = octets + LV_DRAW_BUF_ALIGN - 1;
    // lv_malloc va en PSRAM d'abord, la mémoire interne si elle est pleine (main/lvgl_memoire.cpp).
    return lv_malloc(avec_marge);
}

void glyphes_en_psram() {
    static bool fait = false;
    if (!fait) {
        fait = true;
        lv_draw_buf_get_font_handlers()->buf_malloc_cb = glyphe_en_psram;
    }
}

int32_t en_e5(float degres) { return static_cast<int32_t>(std::lround(static_cast<double>(degres) * 100000.0)); }

// Ce que la page montre maintenant : les prévisions publiées, le lieu et son fuseau, l'heure (vraie seulement si le réseau l'a donnée ou que
// celle du système est plausible). Le fuseau inconnu de la table donne l'heure UTC, jamais une heure inventée.
void rafraichir(lv_timer_t *) {
    const EtatReseau etat = reseau_etat();
    const int64_t instant = static_cast<int64_t>(std::time(nullptr));
    const bool heure_vraie = rtc::heure_affichable(etat.heure_synchronisee, instant);

    ZoneMeteo zone = {};
    zone_lire(&zone);
    zone.nom[sizeof zone.nom - 1] = '\0';

    heure::Fuseau fuseau = {};
    if (!horloge_fuseau(fuseau)) {
        fuseau = heure::fuseau_fixe(0);
    }
    DonneesCiel72 d;
    d.previsions = g_previsions;
    d.fuseau = &fuseau;
    d.latitude_e5 = en_e5(zone.latitude);
    d.longitude_e5 = en_e5(zone.longitude);
    d.lieu = zone.nom;
    d.maintenant_s = heure_vraie ? instant : 0;
    ui_ciel72_mettre_a_jour(d);
}

} // namespace

} // namespace ecran

void ui_ciel72_ouvrir(const ecran::visuel::Previsions *previsions) {
    using namespace ecran;
    const board_info_t *carte = board_get_info();
    if (g_ecran != nullptr || carte == nullptr) {
        return; // déjà ouverte : un second appel ne fait rien
    }
    glyphes_en_psram();
    g_previsions = previsions;

    const EtatReseau etat = reseau_etat();
    const int64_t instant = static_cast<int64_t>(std::time(nullptr));
    const bool heure_vraie = rtc::heure_affichable(etat.heure_synchronisee, instant);
    ZoneMeteo zone = {};
    zone_lire(&zone);
    zone.nom[sizeof zone.nom - 1] = '\0';
    heure::Fuseau fuseau = {};
    if (!horloge_fuseau(fuseau)) {
        fuseau = heure::fuseau_fixe(0);
    }
    DonneesCiel72 donnees;
    donnees.previsions = g_previsions;
    donnees.fuseau = &fuseau;
    donnees.latitude_e5 = en_e5(zone.latitude);
    donnees.longitude_e5 = en_e5(zone.longitude);
    donnees.lieu = zone.nom;
    donnees.maintenant_s = heure_vraie ? instant : 0;

    lv_obj_t *racine = lv_obj_create(nullptr);
    lv_obj_remove_flag(racine, LV_OBJ_FLAG_SCROLLABLE);
    ContexteCiel72 ctx;
    ctx.racine = racine;
    ctx.ttf = roboto_700_start;
    ctx.ttf_taille = static_cast<size_t>(roboto_700_end - roboto_700_start);
    ctx.largeur = carte->width; // taille LOGIQUE (rotation comprise) : 1280 x 720 sur le Tab5, 1024 x 600 sur la 7B
    ctx.hauteur = carte->height;
    ctx.fermer = ui_ciel72_fermer;
    if (!ui_ciel72_creer(ctx, donnees)) {
        ESP_LOGE(TAG, "page 72 heures non créée (police TrueType ou mémoire) : l'écran d'avant reste affiché");
        lv_obj_delete(racine);
        g_previsions = nullptr;
        return;
    }
    g_ecran = racine;
    g_precedent = lv_screen_active();
    lv_screen_load(g_ecran);
    g_minuteur = lv_timer_create(rafraichir, kPeriodeMs, nullptr);
    ESP_LOGI(TAG, "page 72 heures ouverte (%dx%d)", static_cast<int>(ctx.largeur), static_cast<int>(ctx.hauteur));
}

// « ‹ Accueil » : l'écran d'avant revient d'un coup. L'écran de la page est supprimé plus tard (lv_obj_delete_async), parce qu'on est encore
// dans le rappel d'un bouton qu'il contient.
void ui_ciel72_fermer() {
    using namespace ecran;
    if (g_ecran == nullptr) {
        return;
    }
    if (g_minuteur != nullptr) {
        lv_timer_delete(g_minuteur);
        g_minuteur = nullptr;
    }
    if (g_precedent != nullptr) {
        lv_screen_load(g_precedent);
    }
    lv_obj_delete_async(g_ecran);
    g_ecran = nullptr;
    g_precedent = nullptr;
    g_previsions = nullptr;
    ESP_LOGI(TAG, "page 72 heures fermée");
}
