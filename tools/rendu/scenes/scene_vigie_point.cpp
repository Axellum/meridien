// Scène « vigie-point » : l'accueil B (ADR-0032) et la page « 72 heures » (ADR-0033) nourris par une VRAIE réponse de Vigie
// (GET /v1/point?compact=false, capturée le 09/12/2026 entre 16:40:40 et 16:41:13 UTC, Lorient le 10/12/2026 à 12:29:25 UTC avec
// temp_hourly : test/host/donnees/, voir
// LISEZMOI_vigie_point.md), lue par le lecteur du firmware (ecran/vigie_point.hpp, ADR-0031) et publiée comme le fait l'appareil :
//   - la météo du moment : meteo::remplir_detail puis vue_depuis_detail (main/meteo_etat.cpp, main/ecran_principal.cpp) ;
//   - les prévisions riches : celles que l'analyse remplit, version posée à la publication, `perimee` recalculée à la lecture
//     (meteo_previsions_lire) ; c'est ce pointeur que reçoit `entrees.previsions`.
// La page s'ouvre par un vrai appui court sur la frise des heures (ui_principal_sur_toucher_heures → ui_ciel72_ouvrir, branchement de
// main/ecran_principal.cpp) : la scène vérifie que la page reçoit bien les prévisions que l'accueil affiche.
//
// Les six lieux des tests du noyau : Lorient et Strasbourg (Météo-France), Oslo et Adélaïde (Open-Meteo), Fort-de-France (AROME
// Outre-mer : 39 heures, la dernière sans pluie, sans rafales et sans code), Biarritz (Météo-France, capturée le 13/12/2026 avec les
// passages de la Lune et le vent des jours). L'INSTANT de chaque variante est celui de la capture
// (`server_utc`), fixé ici : `-Instant` n'y change rien. La ville et son fuseau sont posés par banc::definir_zone.
// La scène sort en ECHEC (code non nul, le rendu s'arrête) si la réponse ne se lit pas, si une section attendue est vide, si la première
// heure des prévisions n'est pas l'heure en cours, ou si le toucher n'ouvre pas la page avec ces prévisions.
// Variantes : « <lieu>-accueil » (l'accueil B), « <lieu>-72h » (la page ouverte par le toucher de la frise des heures), « <lieu>-jour »
// (la fenêtre d'un jour, ADR-0038, ouverte par le toucher du milieu de la frise des jours : ui_principal_sur_toucher_jours →
// ui_jour_ouvrir) et « <lieu>-14j » (la page « 14 jours », ADR-0034, ouverte par « Les 14 jours › » de cette fenêtre).
// Le glissé des frises (ADR-0035), à Lorient et à Fort-de-France, par un vrai doigt qui glisse : « <lieu>-heures-3 » et
// « <lieu>-jours-2 » (lâchées, alignées), « -en-cours » (le doigt encore posé, entre deux colonnes), « -bout » (la butée),
// « <lieu>-retour » (revenues seules après 30 s : au pixel de « <lieu>-accueil »), « strasbourg-heures-3 » (minuit dans la frise des heures), « lorient-heure-suivante » (une heure plus tard,
// les mêmes heures), « lorient-gestes » (ce qui n'ouvre rien, puis l'appui court qui ouvre la page). La scène vérifie le décalage de
// chaque frise (ui_principal_decalage_frise) et sort en ECHEC s'il n'est pas celui attendu.
//
// Directives lues par tools/rendu/rendre.py (une scène = ce seul fichier ; voir docs/outils.md) :
// rendu-sources: main/ui_principal.cpp main/ui_principal_outils.cpp main/ui_principal_donnees.cpp main/ui_principal_disposition.cpp main/ui_principal_barre.cpp main/ui_principal_horloge.cpp main/ui_principal_voiles.cpp main/ui_principal_carte_heure.cpp main/ui_principal_heures.cpp main/ui_principal_bandeau.cpp main/ui_principal_mode_auto.cpp main/ui_principal_jours.cpp main/ui_principal_dessin.cpp main/ui_principal_toucher.cpp main/ui_principal_ciel.cpp main/ui_principal_b.cpp main/ui_frises.cpp main/ui_sous_nuage.cpp main/ui_meteo_icones.cpp main/horloge.cpp main/ui_ciel72.cpp main/ui_ciel72_ouvrir.cpp main/ui_jours14.cpp main/ui_jours14_ouvrir.cpp main/ui_jour.cpp main/ui_jour_ouvrir.cpp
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
#include "ecran/frises_glisse.hpp"
#include "ecran/meteo_detail.hpp"
#include "ecran/roue_commande.hpp"
#include "ecran/vigie_point.hpp"
#include "lvgl.h"
#include "meteo_etat.h"
#include "reseau.h"
#include "scenes/scene_principal_donnees.hpp"
#include "ui_ciel72.h"
#include "ui_jour.h"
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

const char *g_variante = "";
// La pluie et le vent du ciel des frises (13/12/2026) : le voile et la bande par défaut ; les variantes « -ruban », « -colonnes » et
// « -pastilles » montrent les autres choix.
ecran::ciel_choix::Pluie g_pluie = ecran::ciel_choix::Pluie::Voile;
ecran::ciel_choix::Vent g_vent = ecran::ciel_choix::Vent::Bande;
ecran::ciel_choix::Style g_style =
    ecran::ciel_choix::Style::Ciel; // les variantes « -nuages » et « -classique » (ADR-0054)
lv_obj_t *g_accueil = nullptr;

// Ce que l'appareil garde en PSRAM (statique ici : pas sur la pile du banc).
vp::Travail s_travail;
ecran::meteo::Meteo s_meteo;
vis::Previsions s_previsions;
MeteoDetail s_detail;

int g_ouvertures = 0;                      // combien de fois le toucher a demandé la page
const vis::Previsions *g_recues = nullptr; // le pointeur reçu à la dernière demande
int g_ouvertures_jours = 0;                // la même chose pour la fenêtre d'un jour
const vis::Previsions *g_recues_jours = nullptr;
int g_jour_recu = -2; // le jour reçu (indice dans Previsions::jours)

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

void noter_puis_ouvrir_jours(const vis::Previsions *previsions, int jour) {
    ++g_ouvertures_jours;
    g_recues_jours = previsions;
    g_jour_recu = jour;
    ui_jour_ouvrir(previsions, jour);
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

// Les entrées du dernier passage de l'accueil (statiques : 1,8 Ko) ; le glissé les repasse (le retour à « maintenant », l'heure
// suivante).
ecran::EntreesPrincipal s_entrees;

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
    ecran::EntreesPrincipal &e = s_entrees;
    e = donnees::entrees(c, recu - c.instant_utc_s, vis::vue_depuis_detail(s_detail, CAPTURES[i].ville));
    e.previsions = &s_previsions;
    e.pluie_ciel = g_pluie;
    e.vent_ciel = g_vent;
    e.style_frises = g_style;
    ecran::ui_principal_mettre_a_jour(e);
    lv_screen_load(g_accueil);
    ecran::ui_principal_sur_toucher_heures(noter_puis_ouvrir);
    ecran::ui_principal_sur_toucher_jours(noter_puis_ouvrir_jours);
    // Les bandes du calque du glissé (ADR-0035), comme l'appareil les prépare quand personne ne touche : toutes leurs tranches avant le
    // premier doigt. BANC_SANS_CALQUE=1 : le glissé redessine la frise (le chemin d'avant le calque), pour comparer les deux rendus.
    // BANC_GLISSE_A=1 : l'échelle des températures dans la bande (mode A, « glisse_a » sur l'appareil) ; sinon B, comme au démarrage.
    ecran::ui_principal_mode_glisse(std::getenv("BANC_GLISSE_A") != nullptr ? 'A' : 'B');
    // BANC_PAS_TRANCHE=<px> : les bandes dessinées par tranches de cette largeur ; le rendu doit rester le même au pixel (pas de couture).
    const char *pas = std::getenv("BANC_PAS_TRANCHE");
    ecran::ui_principal_pas_tranches(pas != nullptr ? std::atoi(pas) : 0);
    if (std::getenv("BANC_SANS_CALQUE") != nullptr) {
        ecran::ui_principal_calque_permis(false);
    } else {
        for (int f = 0; f < 2; ++f) {
            int tranches = 0;
            while (ecran::ui_principal_bande_tranche(f) > 0) {
                exiger(++tranches < 100, "la bande d'une frise ne finit pas d'être préparée");
            }
        }
    }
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

// La fenêtre d'un jour : un vrai appui court au milieu de la frise des jours ; puis, si `vers_14`, « Les 14 jours › » touché du doigt
// (le premier enfant cliquable de la fenêtre) ouvre la page « 14 jours », dont le titre dit le nombre de jours que la réponse donne.
void page_jours(const banc::Contexte &c, std::size_t i, bool vers_14) {
    construire_accueil(c, i);
    const ecran::accueil_b::Disposition d = ecran::accueil_b::disposer(c.largeur, c.hauteur, 1);
    exiger(d.jours.w > 0 && d.jours.h > 0, "pas de frise des jours dans la disposition");
    const int32_t x = d.jours.x + d.jours.w / 2;
    const int32_t y = d.jours.y + d.jours.h / 2;
    poser(x, y, true);
    poser(x, y, false);
    tourner();
    exiger(g_ouvertures_jours == 1 && g_ouvertures == 0,
           "un appui court sur la frise des jours n'a pas ouvert la fenêtre du jour (ou a ouvert « 72 heures »)");
    exiger(g_recues_jours == &s_previsions, "la fenêtre du jour n'a pas reçu les prévisions que l'accueil affiche");
    exiger(g_jour_recu >= 0 && g_jour_recu < s_previsions.nb_jours, "la fenêtre n'a pas reçu un jour des prévisions");
    lv_obj_t *fenetre = lv_screen_active();
    exiger(fenetre != g_accueil, "la fenêtre du jour n'est pas l'écran affiché après le toucher");
    std::fprintf(stderr, "vigie-point %s : jour touché %d (sur %d)\n", LIEUX[i].nom, g_jour_recu,
                 static_cast<int>(s_previsions.nb_jours));
    if (vers_14) {
        lv_obj_t *bouton = nullptr;
        for (uint32_t k = 0; k < lv_obj_get_child_count(fenetre) && bouton == nullptr; ++k) {
            lv_obj_t *o = lv_obj_get_child(fenetre, static_cast<int32_t>(k));
            if (lv_obj_has_flag(o, LV_OBJ_FLAG_CLICKABLE)) {
                bouton = o;
            }
        }
        exiger(bouton != nullptr, "la fenêtre du jour n'a pas de bouton « Les 14 jours › »");
        lv_area_t zone;
        lv_obj_get_coords(bouton, &zone);
        poser((zone.x1 + zone.x2) / 2, (zone.y1 + zone.y2) / 2, true);
        poser((zone.x1 + zone.x2) / 2, (zone.y1 + zone.y2) / 2, false);
        tourner();
        exiger(lv_screen_active() != fenetre && lv_screen_active() != g_accueil,
               "« Les 14 jours › » n'a pas ouvert la page « 14 jours »");
    }
    lv_refr_now(nullptr);
}

// ---- le glissé des frises (ADR-0035) : un vrai doigt qui glisse, puis ce que l'écran montre ----

// Le doigt se pose en (x, y), glisse de (dx, dy) par pas de 6 pixels au plus (comme un doigt lu toutes les 33 ms), et se lève si
// `lever` (sinon il reste posé : l'image est la frise EN MOUVEMENT).
void glisser(int32_t x, int32_t y, int32_t dx, int32_t dy, bool lever) {
    poser(x, y, true);
    const int32_t ax = dx < 0 ? -dx : dx;
    const int32_t ay = dy < 0 ? -dy : dy;
    const int32_t pas = (ax > ay ? ax : ay) / 6 + 1;
    for (int32_t k = 1; k <= pas; ++k) {
        poser(x + dx * k / pas, y + dy * k / pas, true);
    }
    if (lever) {
        poser(x + dx, y + dy, false);
    }
    tourner();
}

lv_point_t centre_de(const ecran::accueil_b::Rect &r) { return {r.x + r.w / 2, r.y + r.h / 2}; }

// La bande d'une frise vue par la scène : ses bords ne dépendent que de la largeur et du nombre de colonnes de la fenêtre.
ecran::glisse::Bande bande_de(const ecran::accueil_b::Disposition &d, int frise) {
    return frise == 0 ? ecran::glisse::Bande{d.frise.w, d.n_heures, 1000}
                      : ecran::glisse::Bande{d.jours.w, d.n_jours, 1000};
}

// Au repos, une frise est toujours sur le bord d'une colonne : rend laquelle, ou -1.
int colonne_au_repos(const ecran::accueil_b::Disposition &d, int frise) {
    const int dec = ecran::ui_principal_decalage_frise(frise);
    const ecran::glisse::Bande b = bande_de(d, frise);
    for (int k = 0; k < 100; ++k) {
        if (ecran::glisse::bord(b, k) == dec) {
            return k;
        }
    }
    return -1;
}

ecran::accueil_b::Disposition disposition_de(const banc::Contexte &c) {
    return ecran::accueil_b::disposer(c.largeur, c.hauteur, 1);
}

// Fait glisser la frise `frise` (0 : heures, 1 : jours) de `colonnes` colonnes vers la gauche (et un peu plus : l'alignement la
// ramène), le doigt posé au milieu de la frise ; le seuil de glissement est compté en plus.
void glisser_frise(const banc::Contexte &c, int frise, float colonnes, bool lever) {
    const ecran::accueil_b::Disposition d = disposition_de(c);
    const ecran::accueil_b::Rect &r = frise == 0 ? d.frise : d.jours;
    const float largeur = static_cast<float>(r.w) / static_cast<float>(frise == 0 ? d.n_heures : d.n_jours);
    const int32_t seuil = ecran::roue::glissement(ecran::roue::ecran_de(c.largeur, c.hauteur));
    const lv_point_t p = centre_de(r);
    glisser(p.x, p.y, -static_cast<int32_t>(colonnes * largeur) - seuil - 6, 0, lever);
}

// La frise des heures déplacée de trois colonnes : alignée au lâcher, elle commence trois heures plus loin ; la colonne « maintenant »
// ne bouge pas, rien ne s'ouvre.
void heures_3(const banc::Contexte &c, std::size_t i) {
    construire_accueil(c, i);
    const ecran::accueil_b::Disposition d = disposition_de(c);
    glisser_frise(c, 0, 3.15F, true);
    exiger(colonne_au_repos(d, 0) == 3, "lâchée, la frise des heures n'est pas alignée trois colonnes plus loin");
    exiger(ecran::ui_principal_decalage_frise(1) == 0, "la frise des jours a bougé avec celle des heures");
    exiger(g_ouvertures == 0 && g_ouvertures_jours == 0 && lv_screen_active() == g_accueil,
           "un glissé a ouvert une page");
    lv_refr_now(nullptr);
}

// En mouvement : le doigt est encore posé, la frise entre deux colonnes, dessinée en direct.
void heures_en_cours(const banc::Contexte &c, std::size_t i) {
    construire_accueil(c, i);
    const ecran::accueil_b::Disposition d = disposition_de(c);
    glisser_frise(c, 0, 2.5F, false);
    exiger(ecran::ui_principal_decalage_frise(0) > 0 && colonne_au_repos(d, 0) == -1,
           "le doigt posé, la frise des heures n'est pas entre deux colonnes");
    lv_refr_now(nullptr);
}

// Glisse la frise jusqu'à sa butée de droite : un glissé ne dépasse pas le bord de l'écran (LVGL y borne le doigt), on recommence
// tant qu'elle avance, comme un doigt. Rend le décalage de la butée.
int jusqu_au_bout(const banc::Contexte &c, int frise) {
    int avant = -1;
    for (int k = 0; k < 40 && ecran::ui_principal_decalage_frise(frise) != avant; ++k) {
        avant = ecran::ui_principal_decalage_frise(frise);
        glisser_frise(c, frise, 6.0F, true);
    }
    return ecran::ui_principal_decalage_frise(frise);
}

// La butée de droite : la frise s'arrête à sa dernière fenêtre, un glissé de plus ne la pousse pas plus loin.
void heures_bout(const banc::Contexte &c, std::size_t i) {
    construire_accueil(c, i);
    const int bout = jusqu_au_bout(c, 0);
    glisser_frise(c, 0, 5.0F, true);
    exiger(bout > 0 && ecran::ui_principal_decalage_frise(0) == bout, "la frise des heures passe sa butée de droite");
    lv_refr_now(nullptr);
}

void jours_2(const banc::Contexte &c, std::size_t i) {
    construire_accueil(c, i);
    const ecran::accueil_b::Disposition d = disposition_de(c);
    glisser_frise(c, 1, 2.2F, true);
    exiger(colonne_au_repos(d, 1) == 2, "lâchée, la frise des jours n'est pas alignée deux colonnes plus loin");
    exiger(ecran::ui_principal_decalage_frise(0) == 0, "la frise des heures a bougé avec celle des jours");
    exiger(g_ouvertures == 0 && g_ouvertures_jours == 0 && lv_screen_active() == g_accueil,
           "un glissé a ouvert une page");
    lv_refr_now(nullptr);
}

void jours_en_cours(const banc::Contexte &c, std::size_t i) {
    construire_accueil(c, i);
    const ecran::accueil_b::Disposition d = disposition_de(c);
    glisser_frise(c, 1, 1.4F, false);
    exiger(ecran::ui_principal_decalage_frise(1) > 0 && colonne_au_repos(d, 1) == -1,
           "le doigt posé, la frise des jours n'est pas entre deux colonnes");
    lv_refr_now(nullptr);
}

void jours_bout(const banc::Contexte &c, std::size_t i) {
    construire_accueil(c, i);
    const int bout = jusqu_au_bout(c, 1);
    glisser_frise(c, 1, 3.0F, true);
    exiger(bout > 0 && ecran::ui_principal_decalage_frise(1) == bout, "la frise des jours passe sa butée de droite");
    lv_refr_now(nullptr);
}

// Les deux frises déplacées puis laissées : rien ne bouge avant 30 s sans toucher, puis elles reviennent seules à « maintenant ».
// L'image doit être celle de « <lieu>-accueil », au pixel (comparée hors de la scène).
void retour(const banc::Contexte &c, std::size_t i) {
    construire_accueil(c, i);
    glisser_frise(c, 0, 3.15F, true);
    glisser_frise(c, 1, 2.2F, true);
    exiger(ecran::ui_principal_decalage_frise(0) > 0 && ecran::ui_principal_decalage_frise(1) > 0,
           "les frises n'ont pas glissé");
    banc::avancer_ms(29999);
    ecran::ui_principal_mettre_a_jour(s_entrees);
    exiger(ecran::ui_principal_decalage_frise(0) > 0 && ecran::ui_principal_decalage_frise(1) > 0,
           "une frise est revenue avant 30 s");
    banc::avancer_ms(1);
    ecran::ui_principal_mettre_a_jour(s_entrees);
    exiger(ecran::ui_principal_decalage_frise(0) == 0 && ecran::ui_principal_decalage_frise(1) == 0,
           "après 30 s sans toucher, les frises ne sont pas revenues à « maintenant »");
    lv_refr_now(nullptr);
}

// Le style changé à chaud, comme sur la page des réglages (ADR-0054) : du ciel dessiné aux deux autres et retour, avec un glissé dans
// chacun, puis le style de la variante. L'image doit être celle de « <lieu>-accueil » ou de « <lieu>-<style> », au pixel.
void change_de_style(const banc::Contexte &c, std::size_t i) {
    using S = ecran::ciel_choix::Style;
    const S voulu = g_style;
    g_style = S::Ciel;
    construire_accueil(c, i);
    for (const S s : {S::Nuages, S::Classique, S::Ciel, voulu}) {
        s_entrees.style_frises = s;
        ecran::ui_principal_mettre_a_jour(s_entrees);
        glisser_frise(c, 0, 1.4F, true);
        glisser_frise(c, 1, 1.4F, true);
        banc::avancer_ms(30000);
        ecran::ui_principal_mettre_a_jour(s_entrees);
        exiger(ecran::ui_principal_decalage_frise(0) == 0 && ecran::ui_principal_decalage_frise(1) == 0,
               "les frises ne sont pas revenues à « maintenant »");
    }
    lv_refr_now(nullptr);
}

// Une heure plus tard (les mêmes prévisions), la frise déplacée de trois colonnes montre toujours les mêmes heures : la première
// colonne a disparu, elle n'est plus qu'à deux colonnes de « maintenant ».
void heure_suivante(const banc::Contexte &c, std::size_t i) {
    construire_accueil(c, i);
    const ecran::accueil_b::Disposition d = disposition_de(c);
    glisser_frise(c, 0, 3.15F, true);
    exiger(colonne_au_repos(d, 0) == 3, "la frise des heures n'a pas glissé de trois colonnes");
    const int64_t plus_tard = LIEUX[i].recu + 3600;
    banc::definir_instant(plus_tard);
    s_entrees = donnees::entrees(c, plus_tard - c.instant_utc_s, vis::vue_depuis_detail(s_detail, CAPTURES[i].ville));
    s_entrees.previsions = &s_previsions;
    s_entrees.pluie_ciel = g_pluie;
    s_entrees.vent_ciel = g_vent;
    s_entrees.style_frises = g_style;
    ecran::ui_principal_mettre_a_jour(s_entrees);
    exiger(colonne_au_repos(d, 0) == 2, "une heure plus tard, la frise ne montre plus les mêmes heures");
    lv_refr_now(nullptr);
}

// Ce qui ne glisse pas et ce qui n'ouvre rien : un glissé vertical sur une frise, un glissé sur une tuile, un glissé revenu à son
// point de départ. Puis un appui court, qui ouvre toujours la page « 72 heures » : l'image est la page.
void gestes(const banc::Contexte &c, std::size_t i) {
    construire_accueil(c, i);
    const ecran::accueil_b::Disposition d = disposition_de(c);
    const lv_point_t h = centre_de(d.frise);
    glisser(h.x, h.y, 0, 60, true);
    exiger(ecran::ui_principal_decalage_frise(0) == 0 && g_ouvertures == 0,
           "un glissé vertical a fait défiler la frise ou ouvert la page");
    const lv_point_t t = centre_de(d.legende);
    glisser(t.x, t.y, -120, 0, true);
    exiger(ecran::ui_principal_decalage_frise(0) == 0 && ecran::ui_principal_decalage_frise(1) == 0 &&
               g_ouvertures == 0,
           "un glissé sur la barre centrale a fait défiler une frise ou ouvert une page");
    poser(h.x, h.y, true);
    for (int k = 1; k <= 10; ++k) {
        poser(h.x - 6 * k, h.y, true);
    }
    for (int k = 9; k >= 0; --k) {
        poser(h.x - 6 * k, h.y, true);
    }
    poser(h.x, h.y, false);
    tourner();
    exiger(g_ouvertures == 0 && lv_screen_active() == g_accueil, "un glissé revenu à son départ a ouvert la page");
    exiger(ecran::ui_principal_decalage_frise(0) == 0, "un glissé revenu à son départ a laissé la frise déplacée");
    poser(h.x, h.y, true);
    poser(h.x, h.y, false);
    tourner();
    exiger(g_ouvertures == 1 && lv_screen_active() != g_accueil,
           "après des glissés, un appui court n'ouvre plus la page");
    lv_refr_now(nullptr);
}

// Une fonction par variante (la table du banc ne passe que le contexte).
void choix_par_defaut() {
    g_pluie = ecran::ciel_choix::Pluie::Voile;
    g_vent = ecran::ciel_choix::Vent::Bande;
    g_style = ecran::ciel_choix::Style::Ciel;
}
template <std::size_t I> void accueil_de(const banc::Contexte &c) {
    g_variante = "accueil";
    choix_par_defaut();
    accueil(c, I);
}
template <std::size_t I, ecran::ciel_choix::Pluie P, ecran::ciel_choix::Vent V>
void accueil_choix(const banc::Contexte &c) {
    g_variante = "accueil (choix du ciel)";
    g_pluie = P;
    g_vent = V;
    accueil(c, I);
}
template <std::size_t I> void page_de(const banc::Contexte &c) {
    g_variante = "72h";
    choix_par_defaut();
    page(c, I);
}
template <std::size_t I> void jour_de(const banc::Contexte &c) {
    g_variante = "jour";
    choix_par_defaut();
    page_jours(c, I, false);
}
template <std::size_t I> void jours_de(const banc::Contexte &c) {
    g_variante = "14j";
    choix_par_defaut();
    page_jours(c, I, true);
}
// Le glissé : une variante par geste.
template <void (*F)(const banc::Contexte &, std::size_t), std::size_t I> void glisse_de(const banc::Contexte &c) {
    g_variante = "glissé";
    choix_par_defaut();
    F(c, I);
}
template <void (*F)(const banc::Contexte &, std::size_t), std::size_t I, ecran::ciel_choix::Style S>
void style_de(const banc::Contexte &c) {
    g_variante = "style des frises";
    choix_par_defaut();
    g_style = S;
    F(c, I);
}
constexpr auto NUAGES = ecran::ciel_choix::Style::Nuages;
constexpr auto CLASSIQUE = ecran::ciel_choix::Style::Classique;

} // namespace

namespace banc {
const Scene kScenes[] = {
    {"lorient-accueil", "Lorient, Météo-France, 10/12/2026 12:29:25 UTC : l'accueil B", accueil_de<0>},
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
    {"lorient-jour", "Lorient : la fenêtre du jour touché au milieu de la frise des jours", jour_de<0>},
    {"strasbourg-jour", "Strasbourg : la fenêtre du jour touché", jour_de<1>},
    {"oslo-jour", "Oslo : la fenêtre du jour touché (Open-Meteo)", jour_de<2>},
    {"adelaide-jour", "Adélaïde : la fenêtre du jour touché (nuit locale)", jour_de<3>},
    {"fort-de-france-jour", "Fort-de-France : la fenêtre du jour touché (sans heures)", jour_de<4>},
    {"lorient-14j", "Lorient : la page « 14 jours » ouverte par « Les 14 jours › » de la fenêtre", jours_de<0>},
    {"strasbourg-14j", "Strasbourg : la page « 14 jours »", jours_de<1>},
    {"oslo-14j", "Oslo : la page « 14 jours »", jours_de<2>},
    {"adelaide-14j", "Adélaïde : la page « 14 jours » (nuit locale)", jours_de<3>},
    {"fort-de-france-14j", "Fort-de-France : la page « 14 jours »", jours_de<4>},
    // Le glissé des frises (ADR-0035).
    {"lorient-heures-3", "Lorient : la frise des heures glissée de trois colonnes, lâchée", glisse_de<heures_3, 0>},
    {"lorient-heures-en-cours", "Lorient : la frise des heures sous le doigt, entre deux colonnes",
     glisse_de<heures_en_cours, 0>},
    {"lorient-heures-bout", "Lorient : la frise des heures à sa butée de droite", glisse_de<heures_bout, 0>},
    {"lorient-jours-2", "Lorient : la frise des jours glissée de deux colonnes, lâchée", glisse_de<jours_2, 0>},
    {"lorient-jours-en-cours", "Lorient : la frise des jours sous le doigt, entre deux colonnes",
     glisse_de<jours_en_cours, 0>},
    {"lorient-jours-bout", "Lorient : la frise des jours à sa butée de droite", glisse_de<jours_bout, 0>},
    {"lorient-retour", "Lorient : les deux frises revenues seules après 30 s (= lorient-accueil)",
     glisse_de<retour, 0>},
    {"lorient-heure-suivante", "Lorient : une heure plus tard, la frise glissée montre les mêmes heures",
     glisse_de<heure_suivante, 0>},
    {"lorient-gestes", "Lorient : après des glissés qui n'ouvrent rien, un appui court ouvre la page",
     glisse_de<gestes, 0>},
    {"strasbourg-heures-3",
     "Strasbourg : la frise des heures glissée de trois colonnes, minuit et le nom du jour visibles",
     glisse_de<heures_3, 1>},
    {"fort-de-france-heures-3", "Fort-de-France : la frise des heures glissée de trois colonnes",
     glisse_de<heures_3, 4>},
    {"fort-de-france-heures-bout", "Fort-de-France : la frise des heures à sa butée (39 heures)",
     glisse_de<heures_bout, 4>},
    {"fort-de-france-jours-bout", "Fort-de-France : la frise des jours à sa butée", glisse_de<jours_bout, 4>},
    // La Lune, le voile de pluie, le vent en bande et les gouttes graduées (13/12/2026, la carte Vigie de Home Assistant).
    {"biarritz-accueil", "Biarritz, Météo-France, 13/12/2026 : l'accueil B (la Lune, la pluie et le vent du ciel)",
     accueil_de<5>},
    {"biarritz-72h", "Biarritz : la page « 72 heures »", page_de<5>},
    {"biarritz-jour", "Biarritz : la fenêtre du jour touché", jour_de<5>},
    {"strasbourg-accueil-ruban", "Strasbourg : l'accueil B, la pluie du ciel en ruban",
     accueil_choix<1, ecran::ciel_choix::Pluie::Ruban, ecran::ciel_choix::Vent::Bande>},
    {"strasbourg-accueil-colonnes", "Strasbourg : l'accueil B, la pluie du ciel en colonnes",
     accueil_choix<1, ecran::ciel_choix::Pluie::Colonnes, ecran::ciel_choix::Vent::Bande>},
    {"strasbourg-accueil-pastilles", "Strasbourg : l'accueil B, le vent en pastilles (le dessin d'avant)",
     accueil_choix<1, ecran::ciel_choix::Pluie::Voile, ecran::ciel_choix::Vent::Pastilles>},
    {"fort-de-france-retour", "Fort-de-France : les deux frises revenues seules après 30 s (= fort-de-france-accueil)",
     glisse_de<retour, 4>},
// Les styles « Nuages » et « Classique » (ADR-0054), au repos et sous le doigt.
#define STYLE(nom, titre, S)                                                                                           \
    {"strasbourg-" nom, "Strasbourg, style " titre, style_de<accueil, 1, S>},                                          \
        {"fort-de-france-" nom, "Fort-de-France, style " titre, style_de<accueil, 4, S>},                              \
        {"adelaide-" nom, "Adélaïde (nuit), style " titre, style_de<accueil, 3, S>},                                   \
        {"strasbourg-heures-3-" nom, "Strasbourg, style " titre ", les heures glissées", style_de<heures_3, 1, S>},    \
        {"lorient-heures-en-cours-" nom, "Lorient, style " titre ", les heures sous le doigt",                         \
         style_de<heures_en_cours, 0, S>},                                                                             \
        {"lorient-jours-en-cours-" nom, "Lorient, style " titre ", les jours sous le doigt",                           \
         style_de<jours_en_cours, 0, S>},                                                                              \
        {"lorient-" nom, "Lorient, style " titre, style_de<accueil, 0, S>}, {                                          \
        "lorient-retour-" nom, "Lorient, style " titre ", revenu seul (= lorient-" nom ")", style_de<retour, 0, S>     \
    }
    {"lorient-style-change-ciel", "Lorient, style changé à chaud, revenu au ciel (= lorient-accueil)",
     style_de<change_de_style, 0, ecran::ciel_choix::Style::Ciel>},
    {"lorient-style-change-nuages", "Lorient, style changé à chaud (= lorient-nuages)",
     style_de<change_de_style, 0, NUAGES>},
    {"lorient-style-change-classique", "Lorient, style changé à chaud (= lorient-classique)",
     style_de<change_de_style, 0, CLASSIQUE>},
    STYLE("nuages", "« Nuages »", NUAGES),
    STYLE("classique", "« Classique »", CLASSIQUE),
#undef STYLE
};
const std::size_t kNombreScenes = sizeof kScenes / sizeof kScenes[0];
} // namespace banc
