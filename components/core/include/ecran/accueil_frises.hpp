// Noyau pur : les FRISES de l'accueil B (ADR-0032) — la frise des heures, celle des jours et la colonne « maintenant » (la pluie
// de l'heure). Ce qui se décide sans LVGL est ici : les couleurs propres à l'accueil, la part de soleil d'une colonne, le sommet de
// la ligne de lumière, la pluie de l'heure (« Il pleut », « fin vers 11:20 ») et le passage des prévisions (visuel_previsions.hpp)
// ou, à défaut, de la météo de l'accueil (visuel_vue.hpp) à des colonnes NEUTRES que les briques de main/ui_frises.cpp dessinent.
// Les ÉCHELLES communes (hauteur et couleur d'un bâtonnet, lueur d'une colonne, opacité d'un trait de nuages, couleur de la ligne de
// lumière) ne sont pas ici : elles sont dans visuel_frises.hpp, avec les rôles du thème qui vont avec. C++17 standard, aucun include ESP-IDF ni LVGL, évaluable à
// la compilation (test/host/test_accueil_frises.cpp).
//
// Les règles viennent de l'Accueil de l'appli Vigie (HomeStrips.kt, BoardPalette.kt), reprises par les esquisses validées par
// Axel le 09/12/2026 (brouillons/meridien-refonte/frises.js, dessin.js). Une colonne ne dessine que ce qu'on sait : une valeur
// inconnue ne donne ni trait, ni point, ni bâtonnet, jamais un 0 inventé.
//
// Les mêmes colonnes serviront aux pages « 72 heures » et « 14 jours » (pas encore faites) : rien ici ne suppose l'accueil.
#pragma once

#include <cstdint>

#include "ecran/accueil.hpp"
#include "ecran/soleil.hpp"
#include "ecran/visuel_echelles.hpp"
#include "ecran/visuel_frises.hpp"
#include "ecran/visuel_previsions.hpp"
#include "ecran/visuel_themes.hpp"
#include "ecran/visuel_vue.hpp"

namespace ecran::frises {

using visuel::INCONNU;
using visuel::INCONNU_DIX;

// ---- couleurs des données --------------------------------------------------------------------------------------------------
//
// Le texte, les filets, la rampe des températures, la pluie (`pluie`, `radar`, `pluie_claire`), les lueurs (`lueur_*`), `texte_4` et
// `creux` sont des rôles du thème (visuel_themes.hpp). Ce qui suit est propre à l'accueil B : les courbes des maximales et des
// minimales, le vent, la lune, les traits des nuages, le verre des cartes, les cadres et les valeurs des tuiles. Deux palettes : sur
// fond sombre (« ciel », « tableau sombre ») celle de l'appli ; sur fond clair, des teintes plus soutenues pour rester lisibles.

struct Teinte {
    std::uint32_t rgb;
    std::uint8_t opa; // 0 à 255
};

struct PaletteFrises {
    std::uint32_t accent;       // la colonne « maintenant » et le cadre d'aujourd'hui
    std::uint32_t courbe_max;   // courbe des heures et des maximales
    std::uint32_t courbe_min;   // courbe des minimales
    std::uint32_t vent;         // flèches du vent
    std::uint32_t rafales;      // vent et flèche quand les rafales atteignent SEUIL_RAFALES_FORTES
    std::uint32_t lune;         // la part éclairée de la lune
    std::uint32_t trait_nuage;  // les traits des nuages (leur opacité dit la couverture)
    std::uint32_t fond_point;   // le creux des points des courbes des jours (cerclés de la couleur du texte)
    std::uint32_t pilule_texte; // texte et icône posés sur une pastille pleine (alerte)
    Teinte verre;               // le verre des cartes
    Teinte verre_frise;         // le verre, plus léger, sous la frise des heures
    Teinte filet_verre;         // le filet des cartes
    Teinte fond_maintenant;     // le fond de la colonne « maintenant »
    Teinte cadre_vent, cadre_pression, cadre_humidite, cadre_nuages;
    std::uint32_t valeur_vent, valeur_pression, valeur_humidite;
    std::uint32_t jauge[5]; // la jauge de la pression, de la basse (rouge) à la haute (bleu)
    Teinte nuit;            // la nuit derrière la courbe unique des jours, du coucher au lever (ADR-0036)
};

inline constexpr PaletteFrises PALETTE_SOMBRE = {
    0x3DDC97,        0x6FE3B0,        0x5CD6FF,
    0x7FD1FF,        0xFFD25C,        0xEFE9CF,
    0xF4F7FA,        0x1A2740,        0x10151C,
    {0xFFFFFF, 11},  {0xFFFFFF, 8},   {0xFFFFFF, 23},
    {0x3DDC97, 18},  {0x6FE3B0, 140}, {0xFFA24D, 128},
    {0x58B4FF, 128}, {0xCBD5DF, 102}, 0x6FE3B0,
    0xFFA24D,        0x7FC4FF,        {0xFF6B5E, 0xFFA24D, 0xFFD25C, 0x7BE495, 0x58B4FF},
    {0x0A1120, 77}, // 30 % : la planche validée
};

inline constexpr PaletteFrises PALETTE_CLAIRE = {
    0x0E8F5F,        0x1B8A5A,        0x0A88B8,
    0x0F78B0,        0xB06A00,        0x93792A,
    0x12171C,        0xFFFFFF,        0x10151C,
    {0x12171C, 8},   {0x12171C, 5},   {0x12171C, 30},
    {0x0E8F5F, 20},  {0x1B8A5A, 150}, {0xC25A00, 140},
    {0x1E6FD0, 140}, {0x4F5C6A, 110}, 0x1B8A5A,
    0xC25A00,        0x1E6FD0,        {0xC22F2F, 0xC25A00, 0xB07800, 0x2E9E55, 0x1E6FD0},
    {0x12171C, 18}, // 7 % : la même ombre, à peine, sur un fond clair (pas d'esquisse claire)
};

constexpr int luminance(std::uint32_t rgb) noexcept {
    return static_cast<int>(((rgb >> 16) & 0xFF) * 299 + ((rgb >> 8) & 0xFF) * 587 + (rgb & 0xFF) * 114) / 1000;
}

// La palette d'un thème : claire si son fond l'est (le ciel est toujours sombre).
constexpr const PaletteFrises &palette_de(const visuel::ThemePrincipal &t) noexcept {
    return (!t.ciel_dynamique && luminance(t.fond) > 128) ? PALETTE_CLAIRE : PALETTE_SOMBRE;
}

// La palette d'une météo périmée : toutes les teintes de données grisées comme le thème (accueil::griser, mêlées au fond de la carte
// `fond` ; les rôles du thème le sont par accueil::theme_grise) ; le verre, son filet, le creux des points, la nuit et le texte des pastilles
// pleines ne changent pas.
constexpr PaletteFrises palette_grisee(const PaletteFrises &p, std::uint32_t fond) noexcept {
    PaletteFrises g = p;
    for (std::uint32_t *c : {&g.accent, &g.courbe_max, &g.courbe_min, &g.vent, &g.rafales, &g.lune, &g.trait_nuage,
                             &g.valeur_vent, &g.valeur_pression, &g.valeur_humidite}) {
        *c = accueil::griser(*c, fond);
    }
    for (Teinte *t : {&g.cadre_vent, &g.cadre_pression, &g.cadre_humidite, &g.cadre_nuages}) {
        t->rgb = accueil::griser(t->rgb, fond);
    }
    for (std::uint32_t &c : g.jauge) {
        c = accueil::griser(c, fond);
    }
    return g;
}

// Rafales qui changent la couleur du vent (km/h × 10) : 60 km/h, comme l'appli.
inline constexpr int SEUIL_RAFALES_FORTES_DIX = 600;

// ---- pluie ----------------------------------------------------------------------------------------------------------------
//
// La hauteur et la couleur d'un bâtonnet sont celles de visuel_frises.hpp (hauteur_pluie_px, couleur_pluie) ; seuil : pluie_visible.

// La force d'une pluie : faible sous 1 mm/h, modérée sous 3 mm/h, forte au-delà (l'appli).
enum class Force : std::uint8_t { Faible, Moderee, Forte };

constexpr Force force_pluie(int cent_mm_h) noexcept {
    return cent_mm_h >= 300 ? Force::Forte : (cent_mm_h >= 100 ? Force::Moderee : Force::Faible);
}

// Clé de traduction du mot de la force (i18n/*.yaml, « pluie|… »).
constexpr const char *mot_force(Force f) noexcept {
    return f == Force::Forte ? "pluie|forte" : (f == Force::Moderee ? "pluie|modérée" : "pluie|faible");
}

// ---- part de soleil d'une colonne (pour sa lueur : visuel::lueur) ------------------------------------------------------------

inline constexpr int SOLEIL_INCONNU_PM = 300;

// La part de soleil d'un temps, faute de mieux (l'appli : sunOfCode). Code inconnu : 0,3.
constexpr int soleil_du_code(int code) noexcept {
    if (code == INCONNU || code < 0) {
        return SOLEIL_INCONNU_PM;
    }
    if (code == 0) {
        return 900;
    }
    if (code == 1) {
        return 750;
    }
    if (code == 2) {
        return 500;
    }
    if (code == 3) {
        return 120;
    }
    return code <= 48 ? 100 : 60;
}

// Le lieu de l'écran, pour le ciel clair d'une heure (visuel::ciel_clair_wm2). Inconnu : pas de ciel clair à comparer.
struct Lieu {
    bool connu = false;
    double latitude_deg = 0;
    double longitude_deg = 0;
};

// La part de soleil d'une heure : sa lumière sur celle d'un ciel clair au milieu de l'heure (visuel::part_ciel_clair_pm). INCONNU
// la nuit, sans lumière ou sans lieu : la lueur prend alors 300 ‰, comme l'esquisse (visuel::lueur).
constexpr int soleil_de_l_heure(int lumiere_wm2, std::int64_t debut_s, const Lieu &lieu) noexcept {
    if (!lieu.connu) {
        return INCONNU;
    }
    const double hauteur = soleil::hauteur_deg(debut_s + 1800, lieu.latitude_deg, lieu.longitude_deg);
    return visuel::part_ciel_clair_pm(lumiere_wm2, visuel::ciel_clair_wm2(hauteur));
}

// La part de soleil d'un jour : l'ensoleillement sur la durée du jour ; l'un des deux inconnu, celle du temps.
constexpr int soleil_du_jour(int ensoleillement_min, int duree_jour_min, int code) noexcept {
    if (ensoleillement_min < 0 || duree_jour_min <= 0) {
        return soleil_du_code(code);
    }
    return visuel::borner(ensoleillement_min * 1000 / duree_jour_min, 0, 1000);
}

// ---- sommet de la ligne de la lumière ----------------------------------------------------------------------------------------
//
// La ligne pointillée de la lumière (couleur et hauteur : visuel::couleur_lumiere, visuel::part_lumiere_pm) est rapportée au plein
// soleil du jour : le ciel clair (visuel::ciel_clair_wm2) du soleil de midi au lieu, au moins 60 W/m².

inline constexpr int SOMMET_LUMIERE_MIN = 60;

// Le sommet de la ligne : le ciel clair (W/m²) du soleil à l'instant `midi_s` (le midi solaire du jour) au lieu donné. Au moins
// SOMMET_LUMIERE_MIN (soleil trop bas, nuit polaire).
constexpr int sommet_lumiere(std::int64_t midi_s, double latitude_deg, double longitude_deg) noexcept {
    const int v = visuel::ciel_clair_wm2(soleil::hauteur_deg(midi_s, latitude_deg, longitude_deg));
    return v < SOMMET_LUMIERE_MIN ? SOMMET_LUMIERE_MIN : v;
}

// ---- la pluie de l'heure (colonne « maintenant ») -------------------------------------------------------------------------
//
// À partir des intensités de la pluie proche (pas de 5 min du radar, ou de 15 min des modèles) : la fenêtre de l'heure qui commence
// au pas en cours, ce qu'il faut dire (« Il pleut », « Pluie dans 20 min », ou pas de pluie dans l'heure : la colonne n'écrit alors
// rien, amendement du 10/12/2026 de l'ADR-0032), la force du pas en cours et l'heure où la pluie s'arrête. Un pas inconnu n'est ni sec ni pluvieux : il coupe la recherche de la fin (on ne dit pas qu'une
// pluie finit sur un trou de données).

inline constexpr int HEURE_S = 3600;
inline constexpr int PAS_PROCHE_MAX = visuel::PREV_PROCHE_MAX;

enum class Genre : std::uint8_t { Inconnu, Rien, Bientot, EnCours };

struct PluieHeure {
    Genre genre = Genre::Inconnu;
    Force force = Force::Faible;        // du pas en cours (EnCours) ou du premier pas pluvieux (Bientot)
    bool force_connue = false;          // faux : la force n'est pas sue (pas d'intensité), elle n'est pas dite
    int dans_min = 0;                   // Bientot : minutes avant le premier pas pluvieux (arrondi au-dessus)
    std::int64_t fin_s = 0;             // EnCours : début du premier pas sec qui suit la pluie ; 0 : pas de fin connue
    int n = 0;                          // pas dans la fenêtre (une heure)
    int pas_s = 0;                      // durée d'un pas
    std::int64_t debut_s = 0;           // début de la fenêtre (début du pas en cours)
    int cent_mm_h[PAS_PROCHE_MAX] = {}; // intensités de la fenêtre (INCONNU_DIX : inconnue)
};

constexpr bool pluvieux(int cent_mm_h) noexcept { return visuel::connu(cent_mm_h) && visuel::pluie_visible(cent_mm_h); }

constexpr PluieHeure pluie_de_l_heure(const std::int16_t *cent_mm_h, int nb, std::int64_t debut_s, int pas_s,
                                      std::int64_t maintenant_s) noexcept {
    PluieHeure r;
    if (cent_mm_h == nullptr || nb <= 0 || pas_s <= 0 || maintenant_s < debut_s) {
        return r;
    }
    const std::int64_t courant_64 = (maintenant_s - debut_s) / pas_s;
    if (courant_64 >= nb) {
        return r; // tous les pas sont passés
    }
    const int courant = static_cast<int>(courant_64);
    const int nb_utile = nb < PAS_PROCHE_MAX ? nb : PAS_PROCHE_MAX;
    int fenetre = HEURE_S / pas_s;
    if (fenetre > PAS_PROCHE_MAX) {
        fenetre = PAS_PROCHE_MAX;
    }
    if (fenetre < 1) {
        fenetre = 1;
    }
    r.pas_s = pas_s;
    r.debut_s = debut_s + static_cast<std::int64_t>(courant) * pas_s;
    r.n = fenetre;
    bool connu_un = false;
    int premier_pluvieux = -1;
    for (int i = 0; i < fenetre; ++i) {
        const int k = courant + i;
        const int v = k < nb_utile ? cent_mm_h[k] : INCONNU_DIX;
        r.cent_mm_h[i] = v;
        if (visuel::connu(v)) {
            connu_un = true;
            if (premier_pluvieux < 0 && pluvieux(v)) {
                premier_pluvieux = i;
            }
        }
    }
    if (!connu_un) {
        return r;
    }
    if (premier_pluvieux < 0) {
        r.genre = Genre::Rien;
        return r;
    }
    if (premier_pluvieux > 0) {
        r.genre = Genre::Bientot;
        r.force = force_pluie(r.cent_mm_h[premier_pluvieux]);
        r.force_connue = true;
        const std::int64_t attente = r.debut_s + static_cast<std::int64_t>(premier_pluvieux) * pas_s - maintenant_s;
        r.dans_min = static_cast<int>((attente + 59) / 60);
        return r;
    }
    r.genre = Genre::EnCours;
    r.force = force_pluie(r.cent_mm_h[0]);
    r.force_connue = true;
    for (int k = courant + 1; k < nb_utile; ++k) {
        if (!visuel::connu(cent_mm_h[k])) {
            break; // un trou : on ne sait pas si elle s'arrête
        }
        if (!pluvieux(cent_mm_h[k])) {
            r.fin_s = debut_s + static_cast<std::int64_t>(k) * pas_s;
            break;
        }
    }
    return r;
}

// Faute de pas (ni pluie proche ni quarts d'heure) : ce que dit déjà l'appareil (VueMeteo::pluie_dans_min, contrat de pluie_proche() :
// 0 il pleut, -1 rien dans 2 h, -2 inconnu, sinon les minutes avant la pluie) et l'intensité de l'heure en cours (mm/h × 100,
// INCONNU_DIX si inconnue) pour la force, dite seulement si l'heure est pluvieuse. Sans bâtonnets (n = 0). Une pluie dans plus
// d'une heure : rien dans l'heure.
constexpr PluieHeure pluie_sans_pas(int dans_min, int cent_mm_h_heure) noexcept {
    PluieHeure r;
    if (dans_min == -1 || dans_min > HEURE_S / 60) {
        r.genre = Genre::Rien;
        return r;
    }
    if (dans_min < 0) {
        return r; // inconnu
    }
    r.genre = dans_min == 0 ? Genre::EnCours : Genre::Bientot;
    r.dans_min = dans_min;
    if (pluvieux(cent_mm_h_heure)) {
        r.force = force_pluie(cent_mm_h_heure);
        r.force_connue = true;
    }
    return r;
}

// Les quarts d'heure de l'accueil (VueMeteo, dixièmes de mm sur 15 min) en intensités (mm/h × 100) : × 40. Faute de pluie proche.
constexpr int quart_en_cent_mm_h(int dix_mm) noexcept {
    return visuel::connu(dix_mm) && dix_mm >= 0 ? dix_mm * 40 : INCONNU_DIX;
}

// Les codes de neige (WMO 71 à 77, 85, 86) : la colonne dit « Il neige ».
constexpr bool code_de_neige(int code) noexcept { return (code >= 71 && code <= 77) || code == 85 || code == 86; }

// ---- colonnes neutres ------------------------------------------------------------------------------------------------------

inline constexpr int COLONNES_HEURES_MAX = visuel::PREV_HEURES_MAX;
inline constexpr int COLONNES_JOURS_MAX = visuel::PREV_JOURS_MAX;
inline constexpr int SEGMENTS_NUAGES_JOUR = 8; // un trait par tranche de 3 h
inline constexpr int HEURE_LUMIERE_DEBUT = 5;  // la ligne de lumière d'un jour va de 5 h à 21 h (heure locale)
inline constexpr int HEURES_LUMIERE = 17;

// Une colonne d'une heure. Les étages de nuages sont rangés du haut (nuages hauts) vers le bas, comme les traits.
struct ColonneHeure {
    std::int64_t instant_s = 0;
    int temp_dix = INCONNU_DIX;
    int code = INCONNU;
    bool jour = true;
    // La couverture TOTALE (0..100), seule connue quand AUCUNE heure des prévisions ne donne d'étage (AROME Outre-mer) ; -1 sinon. La
    // frise la dessine comme UN trait, sur la rangée du milieu (visuel::couche_de_nuages_pct, ADR-0033 point 12). Un octet, posé dans le
    // remplissage derrière `jour` : `sizeof(ColonneHeure)` reste 56 (72 colonnes dans l'état de l'accueil), à ne pas déplacer.
    std::int8_t couverture_pct = -1;
    int soleil_pm = INCONNU;
    int nuages_pct[3] = {INCONNU, INCONNU, INCONNU};
    int lumiere_wm2 = INCONNU;
    int pluie_cent_mm_h = INCONNU_DIX;
    int vent_dix_kmh = INCONNU_DIX;
    int rafales_dix_kmh = INCONNU_DIX;
    int direction_deg = INCONNU;
};
static_assert(sizeof(ColonneHeure) == 56, "ColonneHeure : 56 octets, la couverture totale tient dans le remplissage");

struct ColonneJour {
    std::int64_t date_s = 0;
    int code = INCONNU;
    int min_dix = INCONNU_DIX;
    int max_dix = INCONNU_DIX;
    int pluie_dix_mm = INCONNU_DIX;
    int ensoleillement_min = INCONNU;
    int soleil_pm = INCONNU;
    int vent_dix_kmh = INCONNU_DIX;
    int direction_deg = INCONNU;
    int rafales_dix_kmh = INCONNU_DIX; // la plus forte rafale du jour (`daily[].gust_max`, 13/12/2026)
    bool nuages_connus = false;
    int nuages_pct[SEGMENTS_NUAGES_JOUR][3] = {};
    bool lumiere_connue = false;
    int lumiere_wm2[HEURES_LUMIERE] = {};
    bool pluie_horaire = false; // les 24 bâtonnets d'une heure sont connus (sinon : le cumul seul)
    int pluie_cent_mm_h[24] = {};
};

namespace detail_colonnes {

// Une heure des prévisions riches -> sa colonne. `a_etages` : les prévisions donnent des étages de nuages (sinon la couverture totale).
constexpr ColonneHeure colonne_de(const visuel::HeureFrise &h, bool a_etages, const Lieu &lieu) noexcept {
    ColonneHeure c;
    c.instant_s = h.instant_s;
    c.temp_dix = h.temp_dix;
    c.code = h.code;
    c.jour = h.jour != 0; // inconnu : de jour (la lueur grise d'un ciel sans soleil connu)
    c.nuages_pct[0] = h.nuages_hauts_pct;
    c.nuages_pct[1] = h.nuages_moyens_pct;
    c.nuages_pct[2] = h.nuages_bas_pct;
    c.couverture_pct = static_cast<std::int8_t>(visuel::couche_de_nuages_pct(h, a_etages)); // INCONNU (-1) ou 0..100
    c.soleil_pm = soleil_de_l_heure(h.lumiere_wm2, h.instant_s, lieu);
    c.lumiere_wm2 = h.lumiere_wm2;
    c.pluie_cent_mm_h = h.pluie_cent_mm; // un cumul d'une heure EST une intensité moyenne en mm/h
    c.vent_dix_kmh = h.vent_dix_kmh;
    c.rafales_dix_kmh = h.rafales_dix_kmh;
    c.direction_deg = h.direction_deg;
    return c;
}

// Une heure de la météo de l'accueil -> sa colonne (sans nuages, lumière ni vent).
constexpr ColonneHeure colonne_de(const visuel::HeurePrevue &h) noexcept {
    ColonneHeure c;
    c.instant_s = h.instant_s;
    c.temp_dix = h.temp_dix;
    c.code = h.code;
    c.jour = h.jour;
    c.soleil_pm = soleil_du_code(h.code);
    c.pluie_cent_mm_h = visuel::connu(h.pluie_dix_mm) && h.pluie_dix_mm >= 0 ? h.pluie_dix_mm * 10 : INCONNU_DIX;
    return c;
}

} // namespace detail_colonnes

// Les heures de la frise : celles qui commencent APRÈS `maintenant_s` (l'heure en cours est dite par la colonne « maintenant »), au
// plus `n_max`. Les prévisions riches d'abord ; nulles ou vides, les 24 heures de l'accueil (sans nuages, lumière ni vent). Rend le
// nombre de colonnes remplies.
constexpr int colonnes_heures(const visuel::Previsions *p, const visuel::VueMeteo &m, std::int64_t maintenant_s,
                              const Lieu &lieu, ColonneHeure *sortie, int n_max) noexcept {
    int n = 0;
    if (p != nullptr && p->nb_heures > 0) {
        const int nb = p->nb_heures < visuel::PREV_HEURES_MAX ? p->nb_heures : visuel::PREV_HEURES_MAX;
        const bool a_etages = visuel::a_des_etages_de_nuages(*p, nb); // la même règle que la page « 72 heures »
        for (int i = 0; i < nb && n < n_max; ++i) {
            if (p->heures[i].instant_s <= maintenant_s) {
                continue;
            }
            sortie[n++] = detail_colonnes::colonne_de(p->heures[i], a_etages, lieu);
        }
        return n;
    }
    const int nb = m.nb_heures < visuel::VUE_HEURES_MAX ? m.nb_heures : visuel::VUE_HEURES_MAX;
    for (int i = 0; i < nb && n < n_max; ++i) {
        if (m.heures[i].instant_s <= maintenant_s) {
            continue;
        }
        sortie[n++] = detail_colonnes::colonne_de(m.heures[i]);
    }
    return n;
}

// La colonne « maintenant » de l'accueil : la première heure, de `maintenant_s` à + 1 h, devant la frise (choix d'Axel du
// 10/12/2026, esquisse P2 ; elle ne montrait que la pluie de l'heure). L'heure des prévisions qui contient `maintenant_s` donne les
// nuages, la lumière et la lueur (et le reste à défaut) ; la météo du moment, quand elle les sait, donne l'icône, la température et
// le vent : les mêmes que la carte de gauche. Une seule tranche de nuages : aucune source ne les donne plus finement que l'heure
// (vérifié le 10/12/2026 : ce qu'Open-Meteo sert au quart d'heure pour AROME est interpolé de l'heure). `instant_s` vaut
// `maintenant_s`. Rien de connu : une colonne inconnue (ni icône, ni point, ni trait).
constexpr ColonneHeure colonne_maintenant(const visuel::Previsions *p, const visuel::VueMeteo &m,
                                          std::int64_t maintenant_s, const Lieu &lieu) noexcept {
    ColonneHeure c;
    bool trouvee = false;
    if (p != nullptr && p->nb_heures > 0) {
        const int nb = p->nb_heures < visuel::PREV_HEURES_MAX ? p->nb_heures : visuel::PREV_HEURES_MAX;
        const bool a_etages = visuel::a_des_etages_de_nuages(*p, nb);
        for (int i = 0; i < nb && !trouvee; ++i) {
            const visuel::HeureFrise &h = p->heures[i];
            if (h.instant_s <= maintenant_s && maintenant_s < h.instant_s + HEURE_S) {
                c = detail_colonnes::colonne_de(h, a_etages, lieu);
                trouvee = true;
            }
        }
    }
    if (!trouvee && m.connue) {
        const int nb = m.nb_heures < visuel::VUE_HEURES_MAX ? m.nb_heures : visuel::VUE_HEURES_MAX;
        for (int i = 0; i < nb && !trouvee; ++i) {
            const visuel::HeurePrevue &h = m.heures[i];
            if (h.instant_s <= maintenant_s && maintenant_s < h.instant_s + HEURE_S) {
                c = detail_colonnes::colonne_de(h);
                trouvee = true;
            }
        }
    }
    if (m.connue) {
        if (m.code >= 0) {
            c.code = m.code;
            c.jour = m.jour;
        }
        if (visuel::connu(m.temp_dix)) {
            c.temp_dix = m.temp_dix;
        }
        if (visuel::connu(m.vent_dix_kmh) && m.vent_dix_kmh >= 0) {
            c.vent_dix_kmh = m.vent_dix_kmh;
            c.rafales_dix_kmh = m.rafales_dix_kmh;
            c.direction_deg = m.direction_deg;
        }
    }
    c.instant_s = maintenant_s;
    return c;
}

// Indice de la série de 14 jours pour l'instant `instant_s` (début d'heure), -1 hors de la série.
constexpr int indice_serie(const visuel::Previsions &p, std::int64_t instant_s) noexcept {
    if (p.nb_serie <= 0 || instant_s < p.serie_debut_s) {
        return -1;
    }
    const std::int64_t i = (instant_s - p.serie_debut_s) / HEURE_S;
    return i < p.nb_serie && i < visuel::PREV_SERIE_MAX ? static_cast<int>(i) : -1;
}

constexpr int pct_serie(std::uint8_t v) noexcept { return v <= 100 ? v : INCONNU; }

// Les jours de la frise, à partir d'aujourd'hui (le jour local qui contient `maintenant_s`, rangé par `date_s`), au plus `n_max`.
// `duree_jour_min` : la durée du jour au lieu (lever -> coucher), pour la part de soleil ; <= 0 : inconnue. Prévisions riches d'abord ;
// sinon les 7 jours de l'accueil (ni ensoleillement, ni nuages, ni lumière, ni bâtonnets : le cumul seul).
constexpr int colonnes_jours(const visuel::Previsions *p, const visuel::VueMeteo &m, std::int64_t maintenant_s,
                             int duree_jour_min, ColonneJour *sortie, int n_max) noexcept {
    int n = 0;
    if (p != nullptr && p->nb_jours > 0) {
        const int nb = p->nb_jours < visuel::PREV_JOURS_MAX ? p->nb_jours : visuel::PREV_JOURS_MAX;
        for (int i = 0; i < nb && n < n_max; ++i) {
            const visuel::JourFrise &j = p->jours[i];
            const bool fini =
                i + 1 < nb ? p->jours[i + 1].date_s <= maintenant_s : j.date_s + 24 * HEURE_S <= maintenant_s;
            if (fini) {
                continue; // un jour déjà fini (la réponse date d'hier)
            }
            ColonneJour c;
            c.date_s = j.date_s;
            c.code = j.code;
            c.min_dix = j.min_dix;
            c.max_dix = j.max_dix;
            c.pluie_dix_mm = j.pluie_dix_mm;
            c.ensoleillement_min = j.ensoleillement_min;
            c.soleil_pm = soleil_du_jour(j.ensoleillement_min, duree_jour_min, j.code);
            c.vent_dix_kmh = j.vent_max_dix_kmh;
            c.direction_deg = j.direction_deg;
            c.rafales_dix_kmh = j.rafales_max_dix_kmh;
            // Les séries d'une heure : nuages par tranches de 3 h (moyenne des heures connues), lumière de 5 h à 21 h, pluie.
            for (int s = 0; s < SEGMENTS_NUAGES_JOUR; ++s) {
                for (int e = 0; e < 3; ++e) {
                    int somme = 0;
                    int compte = 0;
                    for (int h = 0; h < 3; ++h) {
                        const int k = indice_serie(*p, j.date_s + static_cast<std::int64_t>(s * 3 + h) * HEURE_S);
                        if (k < 0) {
                            continue;
                        }
                        const std::uint8_t *etage = e == 0   ? p->serie_nuages_hauts_pct
                                                    : e == 1 ? p->serie_nuages_moyens_pct
                                                             : p->serie_nuages_bas_pct;
                        const int v = pct_serie(etage[k]);
                        if (v >= 0) {
                            somme += v;
                            ++compte;
                        }
                    }
                    c.nuages_pct[s][e] = compte > 0 ? (somme + compte / 2) / compte : INCONNU;
                    c.nuages_connus = c.nuages_connus || compte > 0;
                }
            }
            for (int h = 0; h < HEURES_LUMIERE; ++h) {
                const int k = indice_serie(*p, j.date_s + static_cast<std::int64_t>(HEURE_LUMIERE_DEBUT + h) * HEURE_S);
                const int v = k >= 0 ? p->serie_lumiere_wm2[k] : INCONNU;
                c.lumiere_wm2[h] = v >= 0 ? v : INCONNU;
                c.lumiere_connue = c.lumiere_connue || v >= 0;
            }
            for (int h = 0; h < 24; ++h) {
                const int k = indice_serie(*p, j.date_s + static_cast<std::int64_t>(h) * HEURE_S);
                const int v = k >= 0 ? p->serie_pluie_cent_mm[k] : INCONNU_DIX;
                c.pluie_cent_mm_h[h] = visuel::connu(v) && v >= 0 ? v : INCONNU_DIX;
                c.pluie_horaire = c.pluie_horaire || (visuel::connu(v) && v >= 0);
            }
            sortie[n++] = c;
        }
        return n;
    }
    const int nb = m.nb_jours < visuel::VUE_JOURS_MAX ? m.nb_jours : visuel::VUE_JOURS_MAX;
    for (int i = 0; i < nb && n < n_max; ++i) {
        const visuel::JourPrevu &j = m.jours[i];
        const bool fini = i + 1 < nb ? m.jours[i + 1].date_s <= maintenant_s : j.date_s + 24 * HEURE_S <= maintenant_s;
        if (fini) {
            continue;
        }
        ColonneJour c;
        c.date_s = j.date_s;
        c.code = j.code;
        c.min_dix = j.min_dix;
        c.max_dix = j.max_dix;
        c.pluie_dix_mm = j.pluie_dix_mm;
        c.soleil_pm = soleil_du_code(j.code);
        c.vent_dix_kmh = j.vent_dix_kmh;
        c.direction_deg = j.direction_deg;
        sortie[n++] = c;
    }
    return n;
}

// Le cumul de pluie d'un jour à dire : « 4 mm » à partir de 0,5 mm (arrondi au mm), « sec » en dessous ; inconnu : rien.
enum class Cumul : std::uint8_t { Inconnu, Sec, Millimetres };

constexpr Cumul cumul_du_jour(int pluie_dix_mm) noexcept {
    if (!visuel::connu(pluie_dix_mm) || pluie_dix_mm < 0) {
        return Cumul::Inconnu;
    }
    return pluie_dix_mm >= 5 ? Cumul::Millimetres : Cumul::Sec;
}

constexpr int millimetres_arrondis(int pluie_dix_mm) noexcept { return (pluie_dix_mm + 5) / 10; }

} // namespace ecran::frises
