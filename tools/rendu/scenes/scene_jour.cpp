// Scène « jour » : la fenêtre d'un jour (ADR-0038, main/ui_jour.cpp) ouverte par SA COLLE DE L'APPAREIL (main/ui_jour_ouvrir.cpp : écran à
// part, chargé d'un coup, minuteur, lieu et fuseau lus comme sur la carte), nourrie par de VRAIES réponses de Vigie (GET /v1/point,
// test/host/donnees/, voir LISEZMOI_vigie_point.md) lues par le lecteur du firmware (ecran/vigie_point.hpp), les mêmes que les tests du
// noyau (test/host/test_visuel_jour.cpp). L'INSTANT de chaque variante est celui de la capture : `-Instant` n'y change rien.
//
// Variantes (le jour est choisi par son indice dans la réponse ; la scène vérifie sa date avant de l'ouvrir) :
//   - « lorient-aujourdhui » : jeudi 10 décembre, reçu à 12:29 UTC (13 h 29 à Lorient) : le passé du jour estompé, connu heure par heure ;
//   - « lorient-samedi-12 » : samedi 12 décembre, la série au grain horaire jusqu'au bout (3 h de pluie, un front l'après-midi) ;
//   - « lorient-vendredi-18 » : vendredi 18 décembre, la série par pas de 6 h (pluie en blocs de 6 h, « prévision par 6 h ») ; des gouttes
//     sous chaque pas mouillé (le code du jour, 53, n'est pas celui d'une heure : il n'est pas lu) ;
//   - « strasbourg-aujourdhui » : mercredi 9 décembre, reçu à 16:41 UTC : la pluie et la bruine d'AROME-PI au quart d'heure, de 17 h 30
//     à 23 h (ADR-0037) ;
//   - « strasbourg-samedi-12 » : le jour où la série passe de 1 h à 3 h (« heure par heure jusqu'à 17h, puis par 3 h ») ;
//   - « strasbourg-samedi-19 » : par pas de 6 h, un jour « averses de neige » (code du jour 85, non lu) : la pluie de chaque pas ;
//   - « fort-de-france-samedi-12 » : AROME Outre-mer, un jour sans aucune heure (« pas de détail heure par heure ») ;
//   - « lorient-14j » : « Les 14 jours › » touché du doigt dans la fenêtre d'aujourd'hui : la page « 14 jours » (ADR-0034) s'ouvre ;
//   - « lorient-fermee » : la croix touchée du doigt : l'écran d'avant revient (le fond du banc) et la fenêtre est supprimée.
// La scène sort en ECHEC (code non nul, le rendu s'arrête) si la réponse ne se lit pas, si le jour n'a pas la date attendue, si la fenêtre
// n'est pas l'écran affiché, ou si un toucher ne fait pas ce qui est attendu.
//
// Directives lues par tools/rendu/rendre.py (une scène = ce seul fichier ; voir docs/outils.md) :
// rendu-sources: main/ui_jour.cpp main/ui_jour_ouvrir.cpp main/ui_jours14.cpp main/ui_jours14_ouvrir.cpp main/ui_frises.cpp main/ui_sous_nuage.cpp main/ui_meteo_icones.cpp main/horloge.cpp
// rendu-langues: fr en de nl es it tr
// rendu-langues-defaut: fr
// rendu-tailles: 1024x600 1280x720
// rendu-sequence: jour
//
// Seulement en paysage, comme les pages des prévisions. Ce rendu n'est pas une photo de la carte ; le vrai doigt sur la vraie dalle reste
// à essayer.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>

#include "banc.h"
#include "ecran/fuseaux.hpp"
#include "ecran/heure_lieu.hpp"
#include "ecran/vigie_point.hpp"
#include "lvgl.h"
#include "reseau.h"
#include "ui_jour.h"
#include "ui_jours14.h"

// L'état du réseau que lit la colle (main/reseau.h) : l'heure a été donnée par le réseau.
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

namespace vp = ecran::vigie_point;
namespace vis = ecran::visuel;
using sv = std::string_view;

// ---- les réponses capturées (fichiers générés par test/host/controle_python_vigie_point.py, les mêmes que les tests du noyau) ----

constexpr sv P_LORIENT[] = {
#include "../../../test/host/donnees/vigie_point_lorient.inc"
};
constexpr sv P_STRASBOURG[] = {
#include "../../../test/host/donnees/vigie_point_strasbourg.inc"
};
constexpr sv P_OSLO[] = {
#include "../../../test/host/donnees/vigie_point_oslo.inc"
};
constexpr sv P_ADELAIDE[] = {
#include "../../../test/host/donnees/vigie_point_adelaide.inc"
};
constexpr sv P_FORT_DE_FRANCE[] = {
#include "../../../test/host/donnees/vigie_point_fort_de_france.inc"
};
constexpr sv P_BIARRITZ[] = {
#include "../../../test/host/donnees/vigie_point_biarritz.inc"
};

struct Lieu {
    const char *nom;
    long long recu;
    int lat;
    int lon;
    const char *fuseau;
    const char *credit;
};
constexpr Lieu LIEUX[] = {
#include "../../../test/host/donnees/lieux_vigie_point.inc"
};

struct Capture {
    const sv *morceaux;
    std::size_t nb;
    const char *ville; // le nom affiché (la zone du banc)
};
constexpr Capture CAPTURES[] = {
    {P_LORIENT, sizeof P_LORIENT / sizeof P_LORIENT[0], "Lorient"},
    {P_STRASBOURG, sizeof P_STRASBOURG / sizeof P_STRASBOURG[0], "Strasbourg"},
    {P_OSLO, sizeof P_OSLO / sizeof P_OSLO[0], "Oslo"},
    {P_ADELAIDE, sizeof P_ADELAIDE / sizeof P_ADELAIDE[0], "Adélaïde"},
    {P_FORT_DE_FRANCE, sizeof P_FORT_DE_FRANCE / sizeof P_FORT_DE_FRANCE[0], "Fort-de-France"},
    {P_BIARRITZ, sizeof P_BIARRITZ / sizeof P_BIARRITZ[0], "Biarritz"},
};
static_assert(sizeof LIEUX / sizeof LIEUX[0] == sizeof CAPTURES / sizeof CAPTURES[0], "un lieu par capture");
constexpr std::size_t LORIENT = 0;
constexpr std::size_t STRASBOURG = 1;
constexpr std::size_t FORT_DE_FRANCE = 4;

const char *g_variante = "";

// Ce que l'appareil garde en PSRAM (statique ici : pas sur la pile du banc).
vp::Travail s_travail;
ecran::meteo::Meteo s_meteo;
vis::Previsions s_previsions;

[[noreturn]] void echec(const char *quoi) {
    std::fprintf(stderr, "ECHEC de la scène « jour » (%s) : %s\n", g_variante, quoi);
    std::exit(1);
}

void exiger(bool condition, const char *quoi) {
    if (!condition) {
        echec(quoi);
    }
}

void tourner(int fois = 3) {
    for (int i = 0; i < fois; ++i) {
        for (lv_timer_t *t = lv_timer_get_next(nullptr); t != nullptr; t = lv_timer_get_next(t)) {
            lv_timer_ready(t);
        }
        lv_timer_handler();
    }
}

// ---- un vrai doigt : un pointeur LVGL ----
lv_indev_t *g_doigt = nullptr;
lv_point_t g_position{0, 0};
bool g_appuye = false;

void lire_doigt(lv_indev_t *, lv_indev_data_t *d) {
    d->point = g_position;
    d->state = g_appuye ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

void toucher(int32_t x, int32_t y) {
    if (g_doigt == nullptr) {
        g_doigt = lv_indev_create();
        lv_indev_set_type(g_doigt, LV_INDEV_TYPE_POINTER);
        lv_indev_set_read_cb(g_doigt, lire_doigt);
    }
    g_position = {x, y};
    g_appuye = true;
    lv_indev_read(g_doigt);
    g_appuye = false;
    lv_indev_read(g_doigt);
    tourner();
}

int g_supprimees = 0;
void compter_suppression(lv_event_t *) { ++g_supprimees; }

// Lit la capture `i` comme l'appareil (meteo_client.cpp, lire_corps_vigie) et la publie (version 1, fraîche : l'instant est celui de la
// réponse).
void lire_et_publier(std::size_t i) {
    const Lieu &l = LIEUX[i];
    const Capture &cap = CAPTURES[i];
    std::string texte;
    for (std::size_t k = 0; k < cap.nb; ++k) {
        texte.append(cap.morceaux[k]);
    }
    banc::definir_instant(l.recu);
    banc::definir_zone(cap.ville, static_cast<float>(l.lat) / 1e5F, static_cast<float>(l.lon) / 1e5F, l.fuseau);
    const vp::Lecture lu =
        vp::analyser_point(texte, l.recu, vp::Lieu{l.lat, l.lon, l.fuseau}, s_travail, s_meteo, s_previsions);
    exiger(lu.ok(), "la réponse capturée ne se lit pas");
    exiger(lu.diag_frise_jours.ok() && lu.diag_pluie_14j.ok(), "les 14 jours ou la série des prévisions sont vides");
    s_previsions.version = 1;
    s_previsions.perimee = false;
}

// Ouvre la fenêtre du jour `jour` de la capture `i` par la colle de l'appareil, après avoir vérifié que c'est bien le jour du mois
// `jour_du_mois` (heure locale du lieu).
void ouvrir(std::size_t i, int jour, int jour_du_mois) {
    lire_et_publier(i);
    exiger(jour >= 0 && jour < s_previsions.nb_jours, "le jour demandé n'est pas dans la réponse");
    const ecran::heure::Fuseau fuseau = ecran::heure::analyser_tz(ecran::fuseaux::posix_pour(LIEUX[i].fuseau)).fuseau;
    const ecran::heure::HeureLocale hl = ecran::heure::en_heure_locale(s_previsions.jours[jour].date_s, fuseau);
    exiger(hl.jour == jour_du_mois && hl.heure == 0 && hl.minute == 0, "le jour demandé n'a pas la date attendue");
    lv_obj_t *avant = lv_screen_active();
    ui_jour_ouvrir(&s_previsions, jour);
    lv_obj_t *fenetre = lv_screen_active();
    exiger(fenetre != avant, "la fenêtre du jour n'est pas l'écran affiché");
    lv_obj_add_event_cb(fenetre, compter_suppression, LV_EVENT_DELETE, nullptr);
    tourner(); // le minuteur de la colle passe : la fenêtre reste ouverte (le jour est dans la réponse)
    exiger(lv_screen_active() == fenetre, "la mise à jour de la colle a fermé la fenêtre");
    lv_refr_now(nullptr);
}

// Le centre d'un point de l'esquisse F1 (1024 x 600) à la taille de l'écran.
lv_point_t point_esquisse(const banc::Contexte &c, int x, int y) {
    return {static_cast<int32_t>(x * c.largeur / 1024), static_cast<int32_t>(y * c.hauteur / 600)};
}

void lorient_14j(const banc::Contexte &c) {
    ouvrir(LORIENT, 0, 10);
    lv_obj_t *fenetre = lv_screen_active();
    const lv_point_t p = point_esquisse(c, 829, 53); // le milieu de « Les 14 jours › »
    toucher(p.x, p.y);
    exiger(lv_screen_active() != fenetre, "« Les 14 jours › » n'a pas ouvert la page « 14 jours »");
    exiger(g_supprimees == 1, "la fenêtre n'a pas été supprimée en ouvrant la page « 14 jours »");
    lv_refr_now(nullptr);
}

void lorient_fermee(const banc::Contexte &c) {
    lv_obj_t *fond = lv_screen_active();
    ouvrir(LORIENT, 0, 10);
    const lv_point_t milieu = point_esquisse(c, 512, 300);
    toucher(milieu.x, milieu.y); // sur la carte : rien
    exiger(lv_screen_active() != fond && g_supprimees == 0, "un toucher sur la carte a fermé la fenêtre");
    const lv_point_t croix = point_esquisse(c, 954, 53);
    toucher(croix.x, croix.y);
    exiger(lv_screen_active() == fond, "la croix n'a pas ramené l'écran d'avant");
    exiger(g_supprimees == 1, "la fenêtre n'a pas été supprimée à la fermeture");
    // une seconde ouverture marche comme la première ; un toucher dans la marge la ferme
    ouvrir(LORIENT, 2, 12);
    const lv_point_t marge = point_esquisse(c, 10, 300);
    toucher(marge.x, marge.y);
    exiger(lv_screen_active() == fond && g_supprimees == 2, "un toucher hors de la carte n'a pas fermé la fenêtre");
    lv_refr_now(nullptr);
}

template <std::size_t I, int J, int M> void jour_de(const banc::Contexte &) {
    g_variante = "jour";
    ouvrir(I, J, M);
}

// Prévisions de la veille (ADR-0052) : la fenêtre du jour, puis la page « 14 jours », disent de quel jour elles datent.
void perimee(const banc::Contexte &) {
    g_variante = "périmée";
    ouvrir(LORIENT, 0, 10);
    s_previsions.perimee = true;
    s_previsions.recu_s -= 86400;
    tourner();
    lv_refr_now(nullptr);
}
void quatorze_perimee(const banc::Contexte &c) {
    g_variante = "14j-périmée";
    lorient_14j(c);
    s_previsions.perimee = true;
    s_previsions.recu_s -= 86400;
    tourner();
    lv_refr_now(nullptr);
}

void quatorze(const banc::Contexte &c) {
    g_variante = "14j";
    lorient_14j(c);
}

void fermee(const banc::Contexte &c) {
    g_variante = "fermée";
    lorient_fermee(c);
}

} // namespace

namespace banc {
const Scene kScenes[] = {
    {"lorient-aujourdhui", "Lorient, 10/12/2026 12:29 UTC : aujourd'hui, jeudi 10 décembre (le passé estompé)",
     jour_de<LORIENT, 0, 10>},
    {"perimee", "Lorient : prévisions de la veille, périmées", perimee},
    {"14j-perimee", "Lorient, page « 14 jours » : prévisions de la veille, périmées", quatorze_perimee},
    {"lorient-samedi-12", "Lorient : samedi 12 décembre, connu heure par heure", jour_de<LORIENT, 2, 12>},
    {"lorient-vendredi-18", "Lorient : vendredi 18 décembre, connu par pas de 6 h", jour_de<LORIENT, 8, 18>},
    {"strasbourg-aujourdhui",
     "Strasbourg, 09/12/2026 16:41 UTC : aujourd'hui, la pluie et la bruine d'AROME-PI au quart d'heure",
     jour_de<STRASBOURG, 0, 9>},
    {"strasbourg-samedi-12", "Strasbourg : samedi 12 décembre, heure par heure puis par 3 h",
     jour_de<STRASBOURG, 3, 12>},
    {"strasbourg-samedi-19",
     "Strasbourg : samedi 19 décembre, par 6 h, la pluie de chaque pas (le code du jour n'est pas lu)",
     jour_de<STRASBOURG, 10, 19>},
    {"fort-de-france-samedi-12", "Fort-de-France : samedi 12 décembre, sans aucune heure",
     jour_de<FORT_DE_FRANCE, 3, 12>},
    {"lorient-14j", "Lorient : « Les 14 jours › » touché : la page « 14 jours »", quatorze},
    {"lorient-fermee", "Lorient : la croix, puis la marge, referment la fenêtre (l'écran d'avant)", fermee},
};
const std::size_t kNombreScenes = sizeof kScenes / sizeof kScenes[0];
} // namespace banc
