// La colle entre la page « 14 jours » (ui_jours14.cpp : LVGL pur, rendue aussi sur le PC) et l'appareil : l'écran de la carte, la police
// embarquée, la lecture de l'heure, du lieu et du fuseau, le minuteur. Même forme que ui_ciel72_ouvrir.cpp.
//
// La page s'ouvre sur un ÉCRAN À PART (lv_obj_create(nullptr)), comme « 72 heures », Détails et les réglages : l'accueil, ses minuteries et
// son contenu restent dessous, intacts. « ‹ Accueil » recharge l'écran qui était affiché à l'ouverture et supprime celui-ci. Transitions
// instantanées, sans fondu (AGENTS.md, préférences du produit).
//
// Les prévisions ne sont pas lues ici : l'accueil donne à `ui_jours14_ouvrir` le pointeur sur la série que le client météo publie
// (ecran::visuel::Previsions, en PSRAM, remplie dans la tâche LVGL). La page la relit deux fois par seconde : une nouvelle réponse (sa
// `version` change) recompose les colonnes.
//
// Appelé dans la tâche LVGL, verrou d'affichage déjà pris : par l'accueil, sur un appui court sur la frise des jours (branché dans
// ecran_principal.cpp ; vérifié au banc avec un vrai doigt par tools/rendu/scenes/scene_toucher_heures.cpp, qui compile ce fichier).
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <ctime>

#include "board.h"
#include "ecran/heure_lieu.hpp"
#include "ecran/horloge_materielle.hpp"
#include "esp_log.h"
#include "horloge.h"
#include "lvgl.h"
#include "meteo_zone.h"
#include "reseau.h"
#include "ui_jours14.h"
#include "ui_ressources.h"

// Police Roboto Bold embarquée (main/assets/roboto_700.ttf, EMBED_FILES de main/CMakeLists.txt).
extern const uint8_t roboto_700_start[] asm("_binary_roboto_700_ttf_start");
extern const uint8_t roboto_700_end[] asm("_binary_roboto_700_ttf_end");

namespace ecran {

namespace {

const char *TAG = "jours14";

constexpr uint32_t kPeriodeMs =
    500; // comme la page « 72 heures » : l'heure de l'en-tête et les prévisions au demi-seconde près

lv_obj_t *g_ecran = nullptr;                      // l'écran à part de la page ; nul quand rien n'est ouvert
lv_obj_t *g_precedent = nullptr;                  // l'écran qui était affiché à l'ouverture
lv_timer_t *g_minuteur = nullptr;                 // la mise à jour de 500 ms, le temps de l'ouverture
const visuel::Previsions *g_previsions = nullptr; // la série publiée par le client météo (en PSRAM) ; lue seulement

int32_t en_e5(float degres) { return static_cast<int32_t>(std::lround(static_cast<double>(degres) * 100000.0)); }

// Ce que la page montre maintenant : les prévisions publiées, le lieu et son fuseau, l'heure (vraie seulement si le réseau l'a donnée ou
// que celle du système est plausible). Le fuseau inconnu de la table donne l'heure UTC, jamais une heure inventée. `zone` et `fuseau` sont
// à l'appelant (la trame de lire() reste petite : tools/pile_statique.py mesure ce chemin).
DonneesJours14 lire(ZoneMeteo &zone, heure::Fuseau &fuseau) {
    const EtatReseau etat = reseau_etat();
    const int64_t instant = static_cast<int64_t>(std::time(nullptr));
    const bool heure_vraie = rtc::heure_affichable(etat.heure_synchronisee, instant);
    zone = {};
    zone_lire(&zone);
    zone.nom[sizeof zone.nom - 1] = '\0';
    if (!horloge_fuseau(fuseau)) {
        fuseau = heure::fuseau_fixe(0);
    }
    DonneesJours14 d;
    d.previsions = g_previsions;
    d.fuseau = &fuseau;
    d.latitude_e5 = en_e5(zone.latitude);
    d.longitude_e5 = en_e5(zone.longitude);
    d.lieu = zone.nom;
    d.maintenant_s = heure_vraie ? instant : 0;
    return d;
}

void rafraichir_page(lv_timer_t *) {
    ZoneMeteo zone;
    heure::Fuseau fuseau;
    ui_jours14_mettre_a_jour(lire(zone, fuseau));
}

} // namespace

} // namespace ecran

void ui_jours14_ouvrir(const ecran::visuel::Previsions *previsions) {
    using namespace ecran;
    const board_info_t *carte = board_get_info();
    if (g_ecran != nullptr || carte == nullptr) {
        return; // déjà ouverte : un second appel ne fait rien
    }
    ressources::glyphes_en_psram();
    g_previsions = previsions;
    ZoneMeteo zone;
    heure::Fuseau fuseau;
    const DonneesJours14 donnees = lire(zone, fuseau);

    lv_obj_t *racine = lv_obj_create(nullptr);
    lv_obj_remove_flag(racine, LV_OBJ_FLAG_SCROLLABLE);
    ContexteJours14 ctx;
    ctx.racine = racine;
    ctx.ttf = roboto_700_start;
    ctx.ttf_taille = static_cast<size_t>(roboto_700_end - roboto_700_start);
    ctx.largeur = carte->width; // taille LOGIQUE (rotation comprise) : 1280 x 720 sur le Tab5, 1024 x 600 sur la 7B
    ctx.hauteur = carte->height;
    ctx.fermer = ui_jours14_fermer;
    if (!ui_jours14_creer(ctx, donnees)) {
        ESP_LOGE(TAG, "page 14 jours non créée (police TrueType ou mémoire) : l'écran d'avant reste affiché");
        lv_obj_delete(racine);
        g_previsions = nullptr;
        return;
    }
    g_ecran = racine;
    g_precedent = lv_screen_active();
    lv_screen_load(g_ecran);
    g_minuteur = lv_timer_create(rafraichir_page, kPeriodeMs, nullptr);
    ESP_LOGI(TAG, "page 14 jours ouverte (%dx%d, %d jour(s) de prévisions)", static_cast<int>(ctx.largeur),
             static_cast<int>(ctx.hauteur), previsions != nullptr ? previsions->nb_jours : 0);
}

// « ‹ Accueil » : l'écran d'avant revient d'un coup. L'écran de la page est supprimé plus tard (lv_obj_delete_async), parce qu'on est encore
// dans le rappel d'un bouton qu'il contient.
void ui_jours14_fermer() {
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
    ESP_LOGI(TAG, "page 14 jours fermée");
}
