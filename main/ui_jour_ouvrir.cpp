// La colle entre la fenêtre d'un jour (ui_jour.cpp : LVGL pur, rendue aussi sur le PC) et l'appareil : l'écran de la carte, la police
// embarquée, la lecture de l'heure, du lieu et du fuseau, le minuteur. Même forme que ui_jours14_ouvrir.cpp (ADR-0038).
//
// La fenêtre s'ouvre sur un ÉCRAN À PART (lv_obj_create(nullptr)) : l'accueil, ses minuteries et son contenu restent dessous, intacts. La
// croix ou un toucher hors de la carte recharge l'écran qui était affiché à l'ouverture et supprime celui-ci ; « Les 14 jours › » le
// referme et ouvre la page « 14 jours » (ADR-0034), dont « ‹ Accueil » ramène alors à l'accueil. Transitions instantanées, sans fondu.
//
// Le jour montré est retenu par sa DATE (son minuit local, Previsions::jours[].date_s) : une nouvelle réponse le retrouve même si les
// jours ont glissé ; s'il n'y est plus (il est fini, ou la source a changé), la fenêtre se ferme, jamais un autre jour à sa place.
//
// Appelé dans la tâche LVGL, verrou d'affichage déjà pris : par l'accueil, sur un appui court sur une colonne de la frise des jours
// (branché dans ecran_principal.cpp ; vérifié au banc avec un vrai doigt par tools/rendu/scenes/scene_toucher_heures.cpp).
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
#include "ui_jour.h"
#include "ui_jours14.h"
#include "ui_ressources.h"

// Police Roboto Bold embarquée (main/assets/roboto_700.ttf, EMBED_FILES de main/CMakeLists.txt).
extern const uint8_t roboto_700_start[] asm("_binary_roboto_700_ttf_start");
extern const uint8_t roboto_700_end[] asm("_binary_roboto_700_ttf_end");

namespace ecran {

namespace {

const char *TAG = "jour";

constexpr uint32_t kPeriodeMs =
    500; // comme les pages : le présent d'aujourd'hui et les prévisions au demi-seconde près

lv_obj_t *g_ecran = nullptr;                      // l'écran à part de la fenêtre ; nul quand rien n'est ouvert
lv_obj_t *g_precedent = nullptr;                  // l'écran qui était affiché à l'ouverture
lv_timer_t *g_minuteur = nullptr;                 // la mise à jour de 500 ms, le temps de l'ouverture
const visuel::Previsions *g_previsions = nullptr; // la série publiée par le client météo (en PSRAM) ; lue seulement
std::int64_t g_date_s = 0;                        // le jour montré : son minuit local

int32_t en_e5(float degres) { return static_cast<int32_t>(std::lround(static_cast<double>(degres) * 100000.0)); }

// Ce que la fenêtre montre maintenant : les prévisions publiées, le lieu et son fuseau, l'heure (vraie seulement si le réseau l'a donnée
// ou que celle du système est plausible). `zone` et `fuseau` sont à l'appelant (la trame de lire() reste petite : tools/pile_statique.py).
DonneesJour lire(ZoneMeteo &zone, heure::Fuseau &fuseau) {
    const EtatReseau etat = reseau_etat();
    const int64_t instant = static_cast<int64_t>(std::time(nullptr));
    const bool heure_vraie = rtc::heure_affichable(etat.heure_synchronisee, instant);
    zone = {};
    zone_lire(&zone);
    zone.nom[sizeof zone.nom - 1] = '\0';
    if (!horloge_fuseau(fuseau)) {
        fuseau = heure::fuseau_fixe(0);
    }
    DonneesJour d;
    d.previsions = g_previsions;
    d.fuseau = &fuseau;
    d.latitude_e5 = en_e5(zone.latitude);
    d.longitude_e5 = en_e5(zone.longitude);
    d.lieu = zone.nom;
    d.maintenant_s = heure_vraie ? instant : 0;
    d.date_s = g_date_s;
    return d;
}

void rafraichir_fenetre(lv_timer_t *) {
    ZoneMeteo zone;
    heure::Fuseau fuseau;
    if (!ui_jour_mettre_a_jour(lire(zone, fuseau))) {
        ESP_LOGI(TAG, "le jour montré n'est plus dans les prévisions : fenêtre fermée");
        ui_jour_fermer();
    }
}

// « Les 14 jours › » : la fenêtre se ferme (l'accueil revient), puis la page « 14 jours » s'ouvre par-dessus l'accueil.
void vers_14_jours() {
    const visuel::Previsions *previsions = g_previsions;
    ui_jour_fermer();
    ui_jours14_ouvrir(previsions);
}

} // namespace

} // namespace ecran

void ui_jour_ouvrir(const ecran::visuel::Previsions *previsions, int jour) {
    using namespace ecran;
    const board_info_t *carte = board_get_info();
    if (g_ecran != nullptr || carte == nullptr) {
        return; // déjà ouverte : un second appel ne fait rien
    }
    if (previsions == nullptr || jour < 0 || jour >= previsions->nb_jours || jour >= visuel::PREV_JOURS_MAX ||
        previsions->jours[jour].date_s <= 0) {
        ui_jours14_ouvrir(previsions); // pas de jour à montrer : la page des 14 jours (elle dit « Météo indisponible »)
        return;
    }
    ressources::glyphes_en_psram();
    g_previsions = previsions;
    g_date_s = previsions->jours[jour].date_s;
    ZoneMeteo zone;
    heure::Fuseau fuseau;
    const DonneesJour donnees = lire(zone, fuseau);

    lv_obj_t *racine = lv_obj_create(nullptr);
    lv_obj_remove_flag(racine, LV_OBJ_FLAG_SCROLLABLE);
    ContexteJour ctx;
    ctx.racine = racine;
    ctx.ttf = roboto_700_start;
    ctx.ttf_taille = static_cast<size_t>(roboto_700_end - roboto_700_start);
    ctx.largeur = carte->width; // taille LOGIQUE (rotation comprise) : 1280 x 720 sur le Tab5, 1024 x 600 sur la 7B
    ctx.hauteur = carte->height;
    ctx.fermer = ui_jour_fermer;
    ctx.vers_14_jours = vers_14_jours;
    if (!ui_jour_creer(ctx, donnees)) {
        ESP_LOGE(TAG, "fenêtre du jour non créée (police TrueType ou mémoire) : l'écran d'avant reste affiché");
        lv_obj_delete(racine);
        g_previsions = nullptr;
        g_date_s = 0;
        return;
    }
    g_ecran = racine;
    g_precedent = lv_screen_active();
    lv_screen_load(g_ecran);
    g_minuteur = lv_timer_create(rafraichir_fenetre, kPeriodeMs, nullptr);
    ESP_LOGI(TAG, "fenêtre du jour %d ouverte (%dx%d)", jour, static_cast<int>(ctx.largeur),
             static_cast<int>(ctx.hauteur));
}

// La croix, un toucher hors de la carte : l'écran d'avant revient d'un coup. L'écran de la fenêtre est supprimé plus tard
// (lv_obj_delete_async), parce qu'on est encore dans le rappel d'un objet qu'il contient.
void ui_jour_fermer() {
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
    g_date_s = 0;
    ESP_LOGI(TAG, "fenêtre du jour fermée");
}
