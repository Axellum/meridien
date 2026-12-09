// Scène « vigie-point » : l'accueil B (ADR-0032) et la page « 72 heures » (ADR-0033) nourris par une VRAIE réponse de Vigie
// (GET /v1/point?compact=false, capturée le 09/12/2026 entre 16:40:40 et 16:41:13 UTC : test/host/donnees/, voir
// LISEZMOI_vigie_point.md), lue par le lecteur du firmware (ecran/vigie_point.hpp, ADR-0031) et publiée comme le fait l'appareil :
//   - la météo du moment : meteo::remplir_detail puis vue_depuis_detail (main/meteo_etat.cpp, main/ecran_principal.cpp) ;
//   - les prévisions riches : celles que l'analyse remplit, version posée à la publication, `perimee` recalculée à la lecture
//     (meteo_previsions_lire) ; c'est ce pointeur que reçoit `entrees.previsions`.
// La page s'ouvre par un vrai appui court sur la frise des heures (ui_principal_sur_toucher_heures → ui_ciel72_ouvrir, branchement de
// main/ecran_principal.cpp) : la scène vérifie que la page reçoit bien les prévisions que l'accueil affiche.
//
// Les cinq lieux des tests du noyau : Lorient et Strasbourg (Météo-France), Oslo et Adélaïde (Open-Meteo), Fort-de-France (AROME
// Outre-mer : 39 heures, la dernière sans pluie, sans rafales et sans code). L'INSTANT de chaque variante est celui de la capture
// (`server_utc`), fixé ici : `-Instant` n'y change rien. La ville et son fuseau sont posés par banc::definir_zone.
// La scène sort en ECHEC (code non nul, le rendu s'arrête) si la réponse ne se lit pas, si une section attendue est vide, si la première
// heure des prévisions n'est pas l'heure en cours, ou si le toucher n'ouvre pas la page avec ces prévisions.
// Variantes : « <lieu>-accueil » (l'accueil B), « <lieu>-72h » (la page ouverte par le toucher de la frise des heures) et « <lieu>-14j »
// (la page « 14 jours », ADR-0034, ouverte par le toucher de la frise des jours : ui_principal_sur_toucher_jours → ui_jours14_ouvrir).
//
// Directives lues par tools/rendu/rendre.py (une scène = ce seul fichier ; voir docs/outils.md) :
// rendu-sources: main/ui_principal.cpp main/ui_principal_outils.cpp main/ui_principal_donnees.cpp main/ui_principal_disposition.cpp main/ui_principal_barre.cpp main/ui_principal_horloge.cpp main/ui_principal_voiles.cpp main/ui_principal_carte_heure.cpp main/ui_principal_heures.cpp main/ui_principal_bandeau.cpp main/ui_principal_mode_auto.cpp main/ui_principal_jours.cpp main/ui_principal_dessin.cpp main/ui_principal_toucher.cpp main/ui_principal_ciel.cpp main/ui_principal_b.cpp main/ui_frises.cpp main/ui_meteo_icones.cpp main/horloge.cpp main/ui_ciel72.cpp main/ui_ciel72_ouvrir.cpp main/ui_jours14.cpp main/ui_jours14_ouvrir.cpp
// rendu-langues: fr en de nl es it tr
// rendu-langues-defaut: fr
// rendu-tailles: 1280x720 1024x600
// rendu-sequence: vigie-point
//
// Seulement en paysage, comme la page « 72 heures ». Ce rendu n'est pas une photo de la carte.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>

#include "banc.h"
#include "ecran/accueil_b.hpp"
#include "ecran/meteo_detail.hpp"
#include "ecran/vigie_point.hpp"
#include "lvgl.h"
#include "meteo_etat.h"
#include "reseau.h"
#include "scenes/scene_principal_donnees.hpp"
#include "ui_ciel72.h"
#include "ui_jours14.h"
#include "ui_principal.h"
#include "vue_depuis_detail.h"

// La police du firmware (symboles posés par le banc, comme EMBED_FILES dans main/CMakeLists.txt).
extern const uint8_t roboto_700_start[] asm("_binary_roboto_700_ttf_start");
extern const uint8_t roboto_700_end[] asm("_binary_roboto_700_ttf_end");

// L'état du réseau que lit la colle de la page (main/reseau.h) : l'heure a été donnée par le réseau.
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
};
static_assert(sizeof LIEUX / sizeof LIEUX[0] == sizeof CAPTURES / sizeof CAPTURES[0], "un lieu par capture");

const char *g_variante = "";
lv_obj_t *g_accueil = nullptr;

// Ce que l'appareil garde en PSRAM (statique ici : pas sur la pile du banc).
vp::Travail s_travail;
ecran::meteo::Meteo s_meteo;
vis::Previsions s_previsions;
MeteoDetail s_detail;

int g_ouvertures = 0;                      // combien de fois le toucher a demandé la page
const vis::Previsions *g_recues = nullptr; // le pointeur reçu à la dernière demande
int g_ouvertures_jours = 0;                // la même chose pour la page « 14 jours »
const vis::Previsions *g_recues_jours = nullptr;

[[noreturn]] void echec(const char *quoi) {
    std::fprintf(stderr, "ECHEC de la scène « vigie-point » (%s) : %s\n", g_variante, quoi);
    std::exit(1);
}

void exiger(bool condition, const char *quoi) {
    if (!condition) {
        echec(quoi);
    }
}

void noter_puis_ouvrir(const vis::Previsions *previsions) {
    ++g_ouvertures;
    g_recues = previsions;
    ui_ciel72_ouvrir(previsions);
}

void noter_puis_ouvrir_jours(const vis::Previsions *previsions) {
    ++g_ouvertures_jours;
    g_recues_jours = previsions;
    ui_jours14_ouvrir(previsions);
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

// Lit la capture `i` comme l'appareil (meteo_client.cpp, lire_corps_vigie) puis la publie (meteo_etat.cpp) ; rend l'instant.
int64_t lire_et_publier(std::size_t i) {
    const Lieu &l = LIEUX[i];
    const Capture &cap = CAPTURES[i];
    std::string texte;
    for (std::size_t k = 0; k < cap.nb; ++k) {
        texte.append(cap.morceaux[k]);
    }
    const int64_t recu = l.recu;
    banc::definir_instant(recu);
    banc::definir_zone(cap.ville, static_cast<float>(l.lat) / 1e5F, static_cast<float>(l.lon) / 1e5F, l.fuseau);

    const vp::Lecture lu =
        vp::analyser_point(texte, recu, vp::Lieu{l.lat, l.lon, l.fuseau}, s_travail, s_meteo, s_previsions);
    exiger(lu.ok(), "la réponse capturée ne se lit pas");
    exiger(lu.diag_heures.ok() && lu.diag_jours.ok(), "les 24 heures ou les 7 jours de la météo sont vides");
    exiger(lu.diag_frise_heures.ok() && lu.diag_frise_jours.ok(),
           "les 72 heures ou les 14 jours des prévisions sont vides");
    exiger(lu.diag_pluie_14j.ok(), "la série de pluie est vide");

    // La publication : version 1 (la première réponse), puis la lecture de l'écran (meteo_detail_lire, meteo_previsions_lire).
    s_previsions.version = 1;
    s_previsions.perimee = ecran::meteo::est_perime(s_meteo.releve, recu, 0);
    const ecran::meteo::HistoPression histo = {};
    ecran::meteo::remplir_detail(s_meteo, 1U, recu, 0, histo, s_detail);
    exiger(s_detail.valide && !s_detail.perime, "la météo publiée n'est pas valide ou déjà périmée");

    // La première colonne des prévisions est l'heure EN COURS (celle qui contient l'instant), jamais la suivante ni la précédente.
    exiger(s_previsions.nb_heures > 0, "aucune heure dans les prévisions");
    const int64_t t0 = s_previsions.heures[0].instant_s;
    exiger(t0 <= recu && recu < t0 + 3600, "la première heure des prévisions n'est pas l'heure en cours");
    std::fprintf(stderr,
                 "vigie-point %s : reçu %lld, %d heure(s) de prévisions dès %lld, %d jour(s), série de pluie %d pas, "
                 "pluie de la 1re heure %d c-mm, crédit « %s »\n",
                 l.nom, recu, static_cast<int>(s_previsions.nb_heures), static_cast<long long>(t0),
                 static_cast<int>(s_previsions.nb_jours), static_cast<int>(s_previsions.nb_serie),
                 static_cast<int>(s_previsions.heures[0].pluie_cent_mm), s_previsions.source_texte);
    return recu;
}

void construire_accueil(const banc::Contexte &c, std::size_t i) {
    const int64_t recu = lire_et_publier(i);
    g_accueil = lv_obj_create(nullptr);
    const ecran::RessourcesPrincipal ressources = {roboto_700_start,
                                                   static_cast<std::size_t>(roboto_700_end - roboto_700_start)};
    if (!ecran::ui_principal_creer(g_accueil, ressources, c.largeur, c.hauteur)) {
        echec("accueil non créé");
    }
    ecran::EntreesPrincipal e =
        donnees::entrees(c, recu - c.instant_utc_s, vis::vue_depuis_detail(s_detail, CAPTURES[i].ville));
    e.previsions = &s_previsions;
    ecran::ui_principal_mettre_a_jour(e);
    lv_screen_load(g_accueil);
    ecran::ui_principal_sur_toucher_heures(noter_puis_ouvrir);
    ecran::ui_principal_sur_toucher_jours(noter_puis_ouvrir_jours);
    lv_refr_now(nullptr);
}

void accueil(const banc::Contexte &c, std::size_t i) { construire_accueil(c, i); }

void page(const banc::Contexte &c, std::size_t i) {
    construire_accueil(c, i);
    const ecran::accueil_b::Disposition d = ecran::accueil_b::disposer(c.largeur, c.hauteur, 1);
    exiger(d.frise.w > 0 && d.frise.h > 0, "pas de frise des heures dans la disposition");
    const int32_t x = d.frise.x + d.frise.w / 2;
    const int32_t y = d.frise.y + d.frise.h / 2;
    poser(x, y, true);
    poser(x, y, false);
    tourner();
    exiger(g_ouvertures == 1, "un appui court sur la frise des heures n'a pas ouvert la page « 72 heures »");
    exiger(g_recues == &s_previsions, "la page n'a pas reçu les prévisions que l'accueil affiche");
    exiger(lv_screen_active() != g_accueil, "la page « 72 heures » n'est pas l'écran affiché après le toucher");
    lv_refr_now(nullptr);
}

// La page « 14 jours » : un vrai appui court au milieu de la frise des jours. Le titre dit le nombre de jours que la réponse donne.
void page_jours(const banc::Contexte &c, std::size_t i) {
    construire_accueil(c, i);
    const ecran::accueil_b::Disposition d = ecran::accueil_b::disposer(c.largeur, c.hauteur, 1);
    exiger(d.jours.w > 0 && d.jours.h > 0, "pas de frise des jours dans la disposition");
    const int32_t x = d.jours.x + d.jours.w / 2;
    const int32_t y = d.jours.y + d.jours.h / 2;
    poser(x, y, true);
    poser(x, y, false);
    tourner();
    exiger(g_ouvertures_jours == 1 && g_ouvertures == 0,
           "un appui court sur la frise des jours n'a pas ouvert la page « 14 jours » (ou a ouvert « 72 heures »)");
    exiger(g_recues_jours == &s_previsions, "la page « 14 jours » n'a pas reçu les prévisions que l'accueil affiche");
    exiger(lv_screen_active() != g_accueil, "la page « 14 jours » n'est pas l'écran affiché après le toucher");
    lv_refr_now(nullptr);
}

// Une fonction par variante (la table du banc ne passe que le contexte).
template <std::size_t I> void accueil_de(const banc::Contexte &c) {
    g_variante = "accueil";
    accueil(c, I);
}
template <std::size_t I> void page_de(const banc::Contexte &c) {
    g_variante = "72h";
    page(c, I);
}
template <std::size_t I> void jours_de(const banc::Contexte &c) {
    g_variante = "14j";
    page_jours(c, I);
}

} // namespace

namespace banc {
const Scene kScenes[] = {
    {"lorient-accueil", "Lorient, Météo-France, 09/12/2026 16:40:40 UTC : l'accueil B", accueil_de<0>},
    {"lorient-72h", "Lorient : la page « 72 heures » ouverte par la frise des heures", page_de<0>},
    {"strasbourg-accueil", "Strasbourg, Météo-France, 16:40:48 UTC : l'accueil B", accueil_de<1>},
    {"strasbourg-72h", "Strasbourg : la page « 72 heures »", page_de<1>},
    {"oslo-accueil", "Oslo, Open-Meteo, 16:40:57 UTC : l'accueil B", accueil_de<2>},
    {"oslo-72h", "Oslo : la page « 72 heures »", page_de<2>},
    {"adelaide-accueil", "Adélaïde, Open-Meteo, 16:41:05 UTC (nuit locale) : l'accueil B", accueil_de<3>},
    {"adelaide-72h", "Adélaïde : la page « 72 heures »", page_de<3>},
    {"fort-de-france-accueil", "Fort-de-France, AROME Outre-mer, 16:41:13 UTC : l'accueil B", accueil_de<4>},
    {"fort-de-france-72h", "Fort-de-France : la page « 72 heures » (39 heures, la dernière sans pluie ni code)",
     page_de<4>},
    {"lorient-14j", "Lorient : la page « 14 jours » ouverte par la frise des jours", jours_de<0>},
    {"strasbourg-14j", "Strasbourg : la page « 14 jours »", jours_de<1>},
    {"oslo-14j", "Oslo : la page « 14 jours »", jours_de<2>},
    {"adelaide-14j", "Adélaïde : la page « 14 jours » (nuit locale)", jours_de<3>},
    {"fort-de-france-14j", "Fort-de-France : la page « 14 jours »", jours_de<4>},
};
const std::size_t kNombreScenes = sizeof kScenes / sizeof kScenes[0];
} // namespace banc
