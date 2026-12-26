// Scène « toucher-heures » : le toucher de la frise des heures de l'accueil B (ADR-0032) ouvre la page « 72 heures » (ADR-0033), celui
// d'une colonne de la frise des jours la fenêtre de ce jour (ADR-0038), d'où « Les 14 jours › » ouvre la page « 14 jours » (ADR-0034) ;
// « ‹ Accueil », la croix de la fenêtre ou un toucher hors de sa carte ramènent l'accueil. La fenêtre, la page « 14 jours » et leurs colles
// (main/ui_jour*.cpp, main/ui_jours14*.cpp) sont compilées de la même façon, branchées comme dans ecran_principal.cpp
// (ui_principal_sur_toucher_jours → ui_jour_ouvrir). Tout est compilé tel quel : l'accueil (main/ui_principal*.cpp), la page (main/ui_ciel72.cpp) et SA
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
//   - les mêmes règles pour la frise des jours et la fenêtre d'un jour, qui reçoit le jour de la colonne touchée ; un toucher d'une
//     frise n'ouvre jamais la page de l'autre ;
//   - « Les 14 jours › » ferme la fenêtre et ouvre la page « 14 jours », dont « ‹ Accueil » ramène l'accueil.
// Variantes : « accueil » (l'accueil, rien touché : la référence), « ouverte » (l'image est la page ouverte par le toucher), « revenue »
// (l'image est l'accueil après deux allers-retours : elle doit être identique au pixel à « accueil »), « jours-ouverte » et
// « jours-revenue » (les mêmes avec la frise des jours et la fenêtre d'un jour, refermée par la croix puis par la marge), « jours-14j »
// (la page « 14 jours » ouverte depuis la fenêtre) et « jours-14j-revenue » (l'accueil revenu de la page : identique à « accueil »).
//
// Directives lues par tools/rendu/rendre.py (une scène = ce seul fichier ; voir docs/outils.md) :
// rendu-sources: main/ui_principal.cpp main/ui_principal_outils.cpp main/ui_principal_donnees.cpp main/ui_principal_disposition.cpp main/ui_principal_barre.cpp main/ui_principal_horloge.cpp main/ui_principal_voiles.cpp main/ui_principal_carte_heure.cpp main/ui_principal_heures.cpp main/ui_principal_bandeau.cpp main/ui_principal_mode_auto.cpp main/ui_principal_jours.cpp main/ui_principal_dessin.cpp main/ui_principal_toucher.cpp main/ui_principal_ciel.cpp main/ui_principal_b.cpp main/ui_frises.cpp main/ui_sous_nuage.cpp main/ui_meteo_icones.cpp main/horloge.cpp main/ui_ciel72.cpp main/ui_ciel72_ouvrir.cpp main/ui_jours14.cpp main/ui_jours14_ouvrir.cpp main/ui_jour.cpp main/ui_jour_ouvrir.cpp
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
#include "ecran/visuel_jour.hpp"
#include "lvgl.h"
#include "reseau.h"
#include "scenes/scene_principal_donnees.hpp"
#include "scenes/scene_principal_previsions.hpp"
#include "ui_ciel72.h"
#include "ui_jour.h"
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
int g_ouvertures_jours = 0;                          // combien de fois le toucher a demandé la fenêtre d'un jour
const ecran::visuel::Previsions *g_recues_jours = nullptr;
int g_jour_recu = -2; // le jour (indice dans Previsions::jours) reçu à la dernière demande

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

void noter_puis_ouvrir_jours(const ecran::visuel::Previsions *previsions, int jour) {
    ++g_ouvertures_jours;
    g_recues_jours = previsions;
    g_jour_recu = jour;
    ui_jour_ouvrir(previsions, jour);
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

// Le `rang`-ième enfant cliquable (et visible) de l'écran affiché, ou nul. Sur une page, le premier est « ‹ Accueil » (le seul) ; sur la
// fenêtre d'un jour, le premier est « Les 14 jours › », le second la croix.
lv_obj_t *cliquable(int rang) {
    lv_obj_t *page = lv_screen_active();
    int n = 0;
    for (uint32_t i = 0; i < lv_obj_get_child_count(page); ++i) {
        lv_obj_t *o = lv_obj_get_child(page, static_cast<int32_t>(i));
        if (lv_obj_has_flag(o, LV_OBJ_FLAG_CLICKABLE) && !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN) && n++ == rang) {
            return o;
        }
    }
    return nullptr;
}

lv_obj_t *bouton_retour() { return cliquable(0); }

void toucher_objet(lv_obj_t *o) {
    lv_area_t zone;
    lv_obj_get_coords(o, &zone);
    toucher((zone.x1 + zone.x2) / 2, (zone.y1 + zone.y2) / 2);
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

// Un appui court au milieu de la frise des jours : la fenêtre du jour de la colonne du milieu doit s'ouvrir, avec les prévisions de
// l'écran, et pas « 72 heures ». La colonne du milieu est la (n / 2)-ième des n colonnes visibles ; les jours commencent demain
// (ADR-0042 : aujourd'hui, pas fini, est dans les heures), son jour est donc le (n / 2 + 1)-ième jour pas encore fini
// (jour::indice_de_colonne, testé dans test_visuel_jour.cpp).
void ouvrir_jours_par_le_toucher(const banc::Contexte &c, const ecran::accueil_b::Disposition &d, int attendues) {
    const lv_point_t p = centre(d.jours);
    toucher(p.x, p.y);
    exiger(g_ouvertures_jours == attendues,
           "un appui court sur la frise des jours n'a pas demandé la fenêtre du jour (ou l'a demandée deux fois)");
    exiger(g_ouvertures == 0, "un appui court sur la frise des jours a demandé la page « 72 heures »");
    exiger(g_recues_jours == &s_previsions, "la fenêtre du jour n'a pas reçu les prévisions que l'écran affiche");
    const int nj = ecran::jour::nombre_de_colonnes(s_previsions, c.instant_utc_s, 14) - 1; // sans aujourd'hui
    const int visibles = nj < d.n_jours ? nj : d.n_jours;
    exiger(g_jour_recu >= 0 &&
               g_jour_recu == ecran::jour::indice_de_colonne(s_previsions, c.instant_utc_s, visibles / 2 + 1),
           "la fenêtre n'a pas reçu le jour de la colonne touchée");
    lv_obj_t *page = lv_screen_active();
    exiger(page != g_accueil, "la fenêtre du jour n'est pas l'écran affiché après le toucher");
    exiger(cliquable(0) != nullptr && cliquable(1) != nullptr,
           "la fenêtre du jour n'a pas son bouton « Les 14 jours › » et sa croix");
    lv_obj_add_event_cb(page, compter_suppression, LV_EVENT_DELETE, nullptr);
    lv_refr_now(nullptr);
}

// « ‹ Accueil », touché du doigt : l'accueil revient, la page est supprimée.
void revenir(int supprimees_attendues) {
    toucher_objet(bouton_retour());
    exiger(lv_screen_active() == g_accueil, "« ‹ Accueil » n'a pas ramené l'accueil");
    exiger(g_pages_supprimees == supprimees_attendues, "l'écran de la page n'a pas été supprimé au retour");
    lv_refr_now(nullptr);
}

// La fenêtre d'un jour refermée du doigt : par sa croix, ou par un toucher dans la marge (hors de la carte, à gauche).
void fermer_fenetre(int supprimees_attendues, bool par_la_croix) {
    if (par_la_croix) {
        toucher_objet(cliquable(1));
    } else {
        toucher(4, lv_display_get_vertical_resolution(nullptr) / 2);
    }
    exiger(lv_screen_active() == g_accueil, par_la_croix ? "la croix de la fenêtre n'a pas ramené l'accueil"
                                                         : "un toucher hors de la carte n'a pas ramené l'accueil");
    exiger(g_pages_supprimees == supprimees_attendues, "l'écran de la fenêtre n'a pas été supprimé à la fermeture");
    lv_refr_now(nullptr);
}

// « Les 14 jours › » : la fenêtre se ferme (supprimée) et la page « 14 jours » s'ouvre, avec son « ‹ Accueil ».
void vers_14_jours(int supprimees_attendues) {
    lv_obj_t *fenetre = lv_screen_active();
    toucher_objet(cliquable(0));
    lv_obj_t *page = lv_screen_active();
    exiger(page != fenetre && page != g_accueil, "« Les 14 jours › » n'a pas ouvert la page « 14 jours »");
    exiger(g_pages_supprimees == supprimees_attendues,
           "la fenêtre n'a pas été supprimée en ouvrant la page « 14 jours »");
    exiger(bouton_retour() != nullptr, "la page « 14 jours » n'a pas de bouton « ‹ Accueil »");
    lv_obj_add_event_cb(page, compter_suppression, LV_EVENT_DELETE, nullptr);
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

// Une alerte officielle pour DEMAIN seulement, donc sans pastille : le ruban de demain ouvre la page des alertes, la colonne du jour non.
int g_pages_alertes = 0;
void noter_alertes() { ++g_pages_alertes; }

void alerte_demain(const banc::Contexte &c) {
    g_variante = "alerte-demain";
    construire_accueil(c, true);
    ecran::EntreesPrincipal e = entrees(c, 0, donnees_b::vue(c.instant_utc_s));
    e.previsions = &s_previsions;
    e.alertes_frises.nombre = 1;
    e.alertes_frises.alertes[0].niveau = ecran::vigie::Niveau::Orange;
    e.alertes_frises.alertes[0].phenomene = ecran::vigie::Phenomene::Vent;
    e.alertes_frises.alertes[0].debut_s = c.instant_utc_s + 24 * 3600;
    e.alertes_frises.alertes[0].fin_s = c.instant_utc_s + 30 * 3600;
    e.alertes_frises.empreinte = 1;
    ecran::ui_principal_mettre_a_jour(e);
    ecran::ui_principal_sur_alertes(noter_alertes);
    lv_refr_now(nullptr);
    const ecran::accueil_b::Disposition d = disposition(c);
    const int32_t largeur = d.jours.w / d.n_jours; // la première colonne est demain
    const int32_t y = d.jours.y + 50 * c.hauteur / 720;
    toucher(d.jours.x + largeur / 2, y);
    exiger(g_pages_alertes == 1 && g_ouvertures_jours == 0,
           "le ruban d'alerte de demain n'a pas ouvert la page des alertes");
    toucher(d.jours.x + largeur + largeur / 2, y);
    exiger(g_pages_alertes == 1 && g_ouvertures_jours == 1,
           "la colonne d'après-demain, sans alerte, n'a pas ouvert le jour");
}

void ouverte(const banc::Contexte &c) {
    g_variante = "ouverte";
    construire_accueil(c, true);
    const ecran::accueil_b::Disposition d = disposition(c);
    exiger(d.frise.w > 0 && d.frise.h > 0, "pas de frise des heures dans la disposition");

    // Ce qui ne doit RIEN ouvrir : un appui sur la barre centrale (ville/légende), un glissé sur la frise.
    const lv_point_t barre = centre(d.legende);
    toucher(barre.x, barre.y);
    exiger(g_ouvertures == 0 && lv_screen_active() == g_accueil,
           "un appui sur la barre centrale a ouvert la page « 72 heures »");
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

    // Ce qui ne doit RIEN ouvrir : un appui sur la barre centrale, un glissé sur la frise des jours.
    const lv_point_t legende = centre(d.legende);
    toucher(legende.x, legende.y);
    exiger(g_ouvertures_jours == 0 && lv_screen_active() == g_accueil,
           "un appui sur la barre centrale a ouvert la fenêtre d'un jour");
    const lv_point_t j = centre(d.jours);
    glisser(j.x - d.jours.w / 4, j.y, d.jours.w / 2);
    exiger(g_ouvertures_jours == 0 && g_ouvertures == 0 && lv_screen_active() == g_accueil,
           "un glissé sur la frise des jours a ouvert une page");

    ouvrir_jours_par_le_toucher(c, d, 1);
    std::fprintf(stderr, "toucher-heures (%s) : %d police(s) partagée(s) après l'ouverture\n", g_variante,
                 ecran::ressources::nombre_polices());
}

void jours_revenue(const banc::Contexte &c) {
    g_variante = "jours-revenue";
    construire_accueil(c, true);
    const ecran::accueil_b::Disposition d = disposition(c);
    ouvrir_jours_par_le_toucher(c, d, 1);
    fermer_fenetre(1, true);
    ouvrir_jours_par_le_toucher(c, d, 2);
    fermer_fenetre(2, false);
}

void jours_14j(const banc::Contexte &c) {
    g_variante = "jours-14j";
    construire_accueil(c, true);
    ouvrir_jours_par_le_toucher(c, disposition(c), 1);
    vers_14_jours(1);
}

void jours_14j_revenue(const banc::Contexte &c) {
    g_variante = "jours-14j-revenue";
    construire_accueil(c, true);
    ouvrir_jours_par_le_toucher(c, disposition(c), 1);
    vers_14_jours(1);
    revenir(2);
}

} // namespace

namespace banc {
const Scene kScenes[] = {
    {"accueil", "Accueil B de l'esquisse, rien touché (la référence de « revenue »)", accueil},
    {"alerte-demain", "Ruban de demain touché : page des alertes demandée", alerte_demain},
    {"ouverte", "La page « 72 heures » ouverte par un appui court sur la frise des heures", ouverte},
    {"revenue", "L'accueil après deux allers-retours vers la page « 72 heures »", revenue},
    {"jours-ouverte", "La fenêtre d'un jour ouverte par un appui court sur une colonne de la frise des jours",
     jours_ouverte},
    {"jours-revenue", "L'accueil après deux allers-retours vers la fenêtre (la croix, puis la marge)", jours_revenue},
    {"jours-14j", "La page « 14 jours » ouverte par « Les 14 jours › » de la fenêtre", jours_14j},
    {"jours-14j-revenue", "L'accueil revenu de la page « 14 jours » ouverte depuis la fenêtre", jours_14j_revenue},
};
const std::size_t kNombreScenes = sizeof kScenes / sizeof kScenes[0];
} // namespace banc
