// Scène « toucher-heures » : le toucher de la frise des heures de l'accueil B (ADR-0032) ouvre la page « 72 heures » (ADR-0033), celui de
// la frise des jours la page « 14 jours » (ADR-0034), et « ‹ Accueil » ramène l'accueil. La page « 14 jours » et sa colle
// (main/ui_jours14.cpp, main/ui_jours14_ouvrir.cpp) sont compilées de la même façon, branchées comme dans ecran_principal.cpp
// (ui_principal_sur_toucher_jours → ui_jours14_ouvrir). Tout est compilé tel quel : l'accueil (main/ui_principal*.cpp), la page (main/ui_ciel72.cpp) et SA
// COLLE DE L'APPAREIL (main/ui_ciel72_ouvrir.cpp : écran à part, chargé d'un coup, minuteur, fermeture). Le branchement est le même que
// dans main/ecran_principal.cpp (ui_principal_sur_toucher_heures → ui_ciel72_ouvrir), à un détail près : le rappel passe par
// noter_puis_ouvrir, qui retient le pointeur reçu avant d'appeler ui_ciel72_ouvrir, pour vérifier que ce sont bien les prévisions que
// l'écran affiche. Le doigt est un vrai pointeur LVGL : la recherche d'objet et les événements du toucher sont ceux de l'appareil.
//
// Données : l'esquisse de l'accueil B (scene_principal_previsions.hpp : Lorient, mercredi 9 décembre ; -Instant 2026-12-09T09:40:00Z).
// La scène sort en ECHEC (code non nul, le rendu s'arrête) si un toucher ne fait pas ce qui est attendu :
//   - un appui sur une tuile, ou un glissé sur la frise, n'ouvre rien ;
//   - un appui court sur la frise ouvre la page, une seule fois, avec le pointeur des prévisions de l'écran ;
//   - « ‹ Accueil » recharge l'accueil et supprime la page ; une seconde ouverture marche comme la première ;
//   - les mêmes règles pour la frise des jours et la page « 14 jours » ; un toucher d'une frise n'ouvre jamais la page de l'autre.
// Variantes : « accueil » (l'accueil, rien touché : la référence), « ouverte » (l'image est la page ouverte par le toucher), « revenue »
// (l'image est l'accueil après deux allers-retours : elle doit être identique au pixel à « accueil »), « jours-ouverte » et
// « jours-revenue » (les mêmes avec la frise des jours et la page « 14 jours »).
//
// Directives lues par tools/rendu/rendre.py (une scène = ce seul fichier ; voir docs/outils.md) :
// rendu-sources: main/ui_principal.cpp main/ui_principal_outils.cpp main/ui_principal_donnees.cpp main/ui_principal_disposition.cpp main/ui_principal_barre.cpp main/ui_principal_horloge.cpp main/ui_principal_voiles.cpp main/ui_principal_carte_heure.cpp main/ui_principal_heures.cpp main/ui_principal_bandeau.cpp main/ui_principal_mode_auto.cpp main/ui_principal_jours.cpp main/ui_principal_dessin.cpp main/ui_principal_toucher.cpp main/ui_principal_ciel.cpp main/ui_principal_b.cpp main/ui_frises.cpp main/ui_meteo_icones.cpp main/horloge.cpp main/ui_ciel72.cpp main/ui_ciel72_ouvrir.cpp main/ui_jours14.cpp main/ui_jours14_ouvrir.cpp
// rendu-langues: fr en de nl es it tr
// rendu-langues-defaut: fr
// rendu-tailles: 1280x720 1024x600
// rendu-sequence: toucher-heures
//
// Seulement en paysage : la page « 72 heures » est faite pour le Tab5 (1280 x 720) et la 7B (1024 x 600). Ce rendu n'est pas une photo de
// la carte ; le vrai doigt sur la vraie dalle reste à essayer.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include "banc.h"
#include "ecran/accueil_b.hpp"
#include "lvgl.h"
#include "reseau.h"
#include "scenes/scene_principal_donnees.hpp"
#include "scenes/scene_principal_previsions.hpp"
#include "ui_ciel72.h"
#include "ui_jours14.h"
#include "ui_principal.h"
#include "ui_ressources.h"

// La police du firmware (symboles posés par le banc, comme EMBED_FILES dans main/CMakeLists.txt).
extern const uint8_t roboto_700_start[] asm("_binary_roboto_700_ttf_start");
extern const uint8_t roboto_700_end[] asm("_binary_roboto_700_ttf_end");

// L'état du réseau que lit la colle de la page (main/reseau.h) : l'heure a été donnée par le réseau. L'instant est celui que le banc
// fixe (std::time(nullptr) le rend : tools/rendu/banc.cpp).
namespace ecran {
EtatReseau reseau_etat() {
    EtatReseau e = {};
    e.identifiants_presents = true;
    e.coprocesseur_pret = true;
    e.wifi_connecte = true;
    e.ip_obtenue = true;
    e.heure_synchronisee = true;
    e.lien_ms = -1;
    e.wifi_ms = -1;
    return e;
}
} // namespace ecran

namespace {

using namespace donnees;

const char *g_variante = "";
lv_obj_t *g_accueil = nullptr;
ecran::visuel::Previsions s_previsions;

int g_ouvertures = 0;                                // combien de fois le toucher a demandé la page
const ecran::visuel::Previsions *g_recues = nullptr; // le pointeur reçu à la dernière demande
int g_pages_supprimees = 0;                          // LV_EVENT_DELETE des écrans de la page
int g_ouvertures_jours = 0;                          // combien de fois le toucher a demandé la page « 14 jours »
const ecran::visuel::Previsions *g_recues_jours = nullptr;

[[noreturn]] void echec(const char *quoi) {
    std::fprintf(stderr, "ECHEC de la scène « toucher-heures » (%s) : %s\n", g_variante, quoi);
    std::exit(1);
}

void exiger(bool condition, const char *quoi) {
    if (!condition) {
        echec(quoi);
    }
}

// Le rappel branché sur la frise : retient ce qu'il reçoit, puis fait exactement ce que fait l'appareil.
void noter_puis_ouvrir(const ecran::visuel::Previsions *previsions) {
    ++g_ouvertures;
    g_recues = previsions;
    ui_ciel72_ouvrir(previsions);
}

void noter_puis_ouvrir_jours(const ecran::visuel::Previsions *previsions) {
    ++g_ouvertures_jours;
    g_recues_jours = previsions;
    ui_jours14_ouvrir(previsions);
}

// Fait tourner les minuteurs (dont la lecture du doigt) et les suppressions différées, tout de suite.
void tourner(int fois = 3) {
    for (int i = 0; i < fois; ++i) {
        for (lv_timer_t *t = lv_timer_get_next(nullptr); t != nullptr; t = lv_timer_get_next(t)) {
            lv_timer_ready(t);
        }
        lv_timer_handler();
    }
}

// ---- un vrai doigt : un pointeur LVGL (lv_indev.c fait la recherche d'objet et envoie les événements du toucher) ----
lv_indev_t *g_doigt = nullptr;
lv_point_t g_position{0, 0};
bool g_appuye = false;

void lire_doigt(lv_indev_t *, lv_indev_data_t *d) {
    d->point = g_position;
    d->state = g_appuye ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

void poser(int32_t x, int32_t y, bool appuye) {
    if (g_doigt == nullptr) {
        g_doigt = lv_indev_create();
        lv_indev_set_type(g_doigt, LV_INDEV_TYPE_POINTER);
        lv_indev_set_read_cb(g_doigt, lire_doigt);
    }
    g_position = {x, y};
    g_appuye = appuye;
    lv_indev_read(g_doigt);
}

void toucher(int32_t x, int32_t y) {
    poser(x, y, true);
    poser(x, y, false);
    tourner();
}

// Pose le doigt, le fait glisser de `dx` en quatre pas, le relève.
void glisser(int32_t x, int32_t y, int32_t dx) {
    poser(x, y, true);
    for (int pas = 1; pas <= 4; ++pas) {
        poser(x + dx * pas / 4, y, true);
    }
    poser(x + dx, y, false);
    tourner();
}

lv_point_t centre(const ecran::accueil_b::Rect &r) { return {r.x + r.w / 2, r.y + r.h / 2}; }

void compter_suppression(lv_event_t *) { ++g_pages_supprimees; }

// L'accueil B de l'esquisse, avec ses prévisions riches et l'alerte « Vent » jaune, et le toucher des heures branché.
void construire_accueil(const banc::Contexte &c, bool brancher) {
    g_accueil = lv_obj_create(nullptr);
    const ecran::RessourcesPrincipal ressources = {roboto_700_start,
                                                   static_cast<std::size_t>(roboto_700_end - roboto_700_start)};
    if (!ecran::ui_principal_creer(g_accueil, ressources, c.largeur, c.hauteur)) {
        echec("accueil non créé");
    }
    donnees_b::previsions(c.instant_utc_s, s_previsions);
    ecran::EntreesPrincipal e = entrees(c, 0, donnees_b::vue(c.instant_utc_s));
    e.previsions = &s_previsions;
    e.bandeau = donnees_b::alerte(c.instant_utc_s);
    ecran::ui_principal_mettre_a_jour(e);
    lv_screen_load(g_accueil);
    if (brancher) {
        ecran::ui_principal_sur_toucher_heures(noter_puis_ouvrir);
        ecran::ui_principal_sur_toucher_jours(noter_puis_ouvrir_jours);
    }
    lv_refr_now(nullptr);
}

// Le bouton « ‹ Accueil » de la page : le seul enfant cliquable de son écran.
lv_obj_t *bouton_retour() {
    lv_obj_t *page = lv_screen_active();
    for (uint32_t i = 0; i < lv_obj_get_child_count(page); ++i) {
        lv_obj_t *o = lv_obj_get_child(page, static_cast<int32_t>(i));
        if (lv_obj_has_flag(o, LV_OBJ_FLAG_CLICKABLE) && !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) {
            return o;
        }
    }
    return nullptr;
}

// Un appui court sur la frise : la page doit s'ouvrir, avec les prévisions de l'écran.
void ouvrir_par_le_toucher(const ecran::accueil_b::Disposition &d, int attendues) {
    const lv_point_t p = centre(d.frise);
    toucher(p.x, p.y);
    exiger(g_ouvertures == attendues,
           "un appui court sur la frise des heures n'a pas demandé la page (ou l'a demandée deux fois)");
    exiger(g_ouvertures_jours == 0, "un appui court sur la frise des heures a demandé la page « 14 jours »");
    exiger(g_recues == &s_previsions, "la page n'a pas reçu les prévisions que l'écran affiche");
    lv_obj_t *page = lv_screen_active();
    exiger(page != g_accueil, "la page « 72 heures » n'est pas l'écran affiché après le toucher");
    exiger(bouton_retour() != nullptr, "la page ouverte n'a pas de bouton « ‹ Accueil »");
    lv_obj_add_event_cb(page, compter_suppression, LV_EVENT_DELETE, nullptr);
    lv_refr_now(nullptr);
}

// Un appui court sur la frise des jours : la page « 14 jours » doit s'ouvrir, avec les prévisions de l'écran, et pas « 72 heures ».
void ouvrir_jours_par_le_toucher(const ecran::accueil_b::Disposition &d, int attendues) {
    const lv_point_t p = centre(d.jours);
    toucher(p.x, p.y);
    exiger(g_ouvertures_jours == attendues,
           "un appui court sur la frise des jours n'a pas demandé la page « 14 jours » (ou l'a demandée deux fois)");
    exiger(g_ouvertures == 0, "un appui court sur la frise des jours a demandé la page « 72 heures »");
    exiger(g_recues_jours == &s_previsions, "la page « 14 jours » n'a pas reçu les prévisions que l'écran affiche");
    lv_obj_t *page = lv_screen_active();
    exiger(page != g_accueil, "la page « 14 jours » n'est pas l'écran affiché après le toucher");
    exiger(bouton_retour() != nullptr, "la page « 14 jours » n'a pas de bouton « ‹ Accueil »");
    lv_obj_add_event_cb(page, compter_suppression, LV_EVENT_DELETE, nullptr);
    lv_refr_now(nullptr);
}

// « ‹ Accueil », touché du doigt : l'accueil revient, la page est supprimée.
void revenir(int supprimees_attendues) {
    lv_obj_t *b = bouton_retour();
    lv_area_t zone;
    lv_obj_get_coords(b, &zone);
    toucher((zone.x1 + zone.x2) / 2, (zone.y1 + zone.y2) / 2);
    exiger(lv_screen_active() == g_accueil, "« ‹ Accueil » n'a pas ramené l'accueil");
    exiger(g_pages_supprimees == supprimees_attendues, "l'écran de la page n'a pas été supprimé au retour");
    lv_refr_now(nullptr);
}

ecran::accueil_b::Disposition disposition(const banc::Contexte &c) {
    // En paysage, la carte des heures ne dépend pas du nombre de rangées de pastilles.
    return ecran::accueil_b::disposer(c.largeur, c.hauteur, 1);
}

// ---- les variantes ----

void accueil(const banc::Contexte &c) {
    g_variante = "accueil";
    construire_accueil(c, true);
}

void ouverte(const banc::Contexte &c) {
    g_variante = "ouverte";
    construire_accueil(c, true);
    const ecran::accueil_b::Disposition d = disposition(c);
    exiger(d.frise.w > 0 && d.frise.h > 0, "pas de frise des heures dans la disposition");

    // Ce qui ne doit RIEN ouvrir : un appui sur la tuile du vent, un glissé sur la frise.
    const lv_point_t tuile = centre(d.tuiles[ecran::accueil_b::T_VENT]);
    toucher(tuile.x, tuile.y);
    exiger(g_ouvertures == 0 && lv_screen_active() == g_accueil,
           "un appui sur une tuile a ouvert la page « 72 heures »");
    const lv_point_t f = centre(d.frise);
    glisser(f.x - d.frise.w / 4, f.y, d.frise.w / 2);
    exiger(g_ouvertures == 0 && lv_screen_active() == g_accueil,
           "un glissé sur la frise a ouvert la page « 72 heures »");

    ouvrir_par_le_toucher(d, 1);
}

void revenue(const banc::Contexte &c) {
    g_variante = "revenue";
    construire_accueil(c, true);
    const ecran::accueil_b::Disposition d = disposition(c);
    ouvrir_par_le_toucher(d, 1);
    revenir(1);
    ouvrir_par_le_toucher(d, 2);
    revenir(2);
}

void jours_ouverte(const banc::Contexte &c) {
    g_variante = "jours-ouverte";
    construire_accueil(c, true);
    const ecran::accueil_b::Disposition d = disposition(c);
    exiger(d.jours.w > 0 && d.jours.h > 0, "pas de frise des jours dans la disposition");

    // Ce qui ne doit RIEN ouvrir : un appui sur la tuile du vent, un glissé sur la frise des jours.
    const lv_point_t tuile = centre(d.tuiles[ecran::accueil_b::T_VENT]);
    toucher(tuile.x, tuile.y);
    exiger(g_ouvertures_jours == 0 && lv_screen_active() == g_accueil,
           "un appui sur une tuile a ouvert la page « 14 jours »");
    const lv_point_t j = centre(d.jours);
    glisser(j.x - d.jours.w / 4, j.y, d.jours.w / 2);
    exiger(g_ouvertures_jours == 0 && g_ouvertures == 0 && lv_screen_active() == g_accueil,
           "un glissé sur la frise des jours a ouvert une page");

    ouvrir_jours_par_le_toucher(d, 1);
    std::fprintf(stderr, "toucher-heures (%s) : %d police(s) partagée(s) après l'ouverture\n", g_variante,
                 ecran::ressources::nombre_polices());
}

void jours_revenue(const banc::Contexte &c) {
    g_variante = "jours-revenue";
    construire_accueil(c, true);
    const ecran::accueil_b::Disposition d = disposition(c);
    ouvrir_jours_par_le_toucher(d, 1);
    revenir(1);
    ouvrir_jours_par_le_toucher(d, 2);
    revenir(2);
}

} // namespace

namespace banc {
const Scene kScenes[] = {
    {"accueil", "Accueil B de l'esquisse, rien touché (la référence de « revenue »)", accueil},
    {"ouverte", "La page « 72 heures » ouverte par un appui court sur la frise des heures", ouverte},
    {"revenue", "L'accueil après deux allers-retours vers la page « 72 heures »", revenue},
    {"jours-ouverte", "La page « 14 jours » ouverte par un appui court sur la frise des jours", jours_ouverte},
    {"jours-revenue", "L'accueil après deux allers-retours vers la page « 14 jours »", jours_revenue},
};
const std::size_t kNombreScenes = sizeof kScenes / sizeof kScenes[0];
} // namespace banc
