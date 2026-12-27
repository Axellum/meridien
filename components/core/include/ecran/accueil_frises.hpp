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
#include "ecran/meteo_riche.hpp"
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
// minimales, la lune, les traits des nuages, le verre des cartes, les cadres et les valeurs des tuiles. Deux palettes : sur
// fond sombre (« ciel », « tableau sombre ») celle de l'appli ; sur fond clair, des teintes plus soutenues pour rester lisibles.

struct Teinte {
    std::uint32_t rgb;
    std::uint8_t opa; // 0 à 255
};

struct PaletteFrises {
    std::uint32_t accent;       // la colonne « maintenant » et le cadre d'aujourd'hui
    std::uint32_t courbe_max;   // courbe des heures et des maximales
    std::uint32_t courbe_min;   // courbe des minimales
    std::uint32_t lune;         // la part éclairée de la lune
    std::uint32_t trait_nuage;  // les traits des nuages (leur opacité dit la couverture)
    std::uint32_t fond_point;   // le creux des points des courbes des jours (cerclés de la couleur du texte)
    std::uint32_t pilule_texte; // texte et icône posés sur une pastille pleine (alerte)
    Teinte verre;               // le verre des cartes
    Teinte verre_frise;         // le verre, plus léger, sous la frise des heures
    Teinte filet_verre;         // le filet des cartes
    Teinte fond_maintenant;     // le fond de la colonne « maintenant »
    Teinte cadre_vent, cadre_pression, cadre_humidite, cadre_nuages;
    std::uint32_t valeur_pression, valeur_humidite;
    std::uint32_t jauge[5]; // la jauge de la pression, de la basse (rouge) à la haute (bleu)
    Teinte nuit;            // la nuit derrière la courbe unique des jours, du coucher au lever (ADR-0036)
};

inline constexpr PaletteFrises PALETTE_SOMBRE = {
    0x3DDC97,        0x6FE3B0,        0x5CD6FF,
    0xEFE9CF,        0xF4F7FA,        0x1A2740,
    0x10151C,        {0xFFFFFF, 11},  {0xFFFFFF, 8},
    {0xFFFFFF, 23},  {0x3DDC97, 18},  {0x6FE3B0, 140},
    {0xFFA24D, 128}, {0x58B4FF, 128}, {0xCBD5DF, 102},
    0xFFA24D,        0x7FC4FF,        {0xFF6B5E, 0xFFA24D, 0xFFD25C, 0x7BE495, 0x58B4FF},
    {0x0A1120, 77}, // 30 % : la planche validée
};

inline constexpr PaletteFrises PALETTE_CLAIRE = {
    0x0E8F5F,        0x1B8A5A,        0x0A88B8,
    0x93792A,        0x12171C,        0xFFFFFF,
    0x10151C,        {0x12171C, 8},   {0x12171C, 5},
    {0x12171C, 30},  {0x0E8F5F, 20},  {0x1B8A5A, 150},
    {0xC25A00, 140}, {0x1E6FD0, 140}, {0x4F5C6A, 110},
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

// Le thème de ce qui s'écrit dans les cases des frises : leur ciel est sombre dans tous les thèmes (ADR-0039), donc jamais les encres
// noires du thème clair.
constexpr const visuel::ThemePrincipal &theme_des_cases(const visuel::ThemePrincipal &t) noexcept {
    return &palette_de(t) == &PALETTE_CLAIRE ? visuel::kThemeCiel : t;
}

// La palette des cases sous le thème clair : la sombre, sur un verre plein. Un voile blanc à 3 % laisserait voir la page claire tant que
// le ciel n'est pas arrivé.
constexpr PaletteFrises cases_sur_page_claire() noexcept {
    PaletteFrises p = PALETTE_SOMBRE;
    p.verre_frise = {PALETTE_SOMBRE.fond_point, 255};
    return p;
}
inline constexpr PaletteFrises PALETTE_CASES_THEME_CLAIR = cases_sur_page_claire();

// La palette d'une météo périmée : toutes les teintes de données grisées comme le thème (accueil::griser, mêlées au fond de la carte
// `fond` ; les rôles du thème le sont par accueil::theme_grise) ; le verre, son filet, le creux des points, la nuit et le texte des pastilles
// pleines ne changent pas.
constexpr PaletteFrises palette_grisee(const PaletteFrises &p, std::uint32_t fond) noexcept {
    PaletteFrises g = p;
    for (std::uint32_t *c :
         {&g.accent, &g.courbe_max, &g.courbe_min, &g.lune, &g.trait_nuage, &g.valeur_pression, &g.valeur_humidite}) {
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

// ---- pluie ----------------------------------------------------------------------------------------------------------------
//
// La hauteur et la couleur d'un bâtonnet sont celles de visuel_frises.hpp (hauteur_pluie_px, couleur_pluie) ; seuil : pluie_visible.

// La force d'une pluie : faible sous 2 mm/h, modérée sous 8 mm/h, forte au-delà (ADR-0046 : les bornes de l'API Vigie, ADR 0101 de
// vigie-api, le choix d'Axel du 20/12/2026 « C : 2 et 8 mm/h »), alignée sur la carte de Home Assistant depuis le 21/12/2026
// (vigie-api `ea68025`, site `ee8bdec`).
enum class Force : std::uint8_t { Faible, Moderee, Forte };

inline constexpr int PLUIE_MODEREE_DES_CENT = 200; // 2 mm/h
inline constexpr int PLUIE_FORTE_DES_CENT = 800;   // 8 mm/h

constexpr Force force_pluie(int cent_mm_h) noexcept {
    return cent_mm_h >= PLUIE_FORTE_DES_CENT ? Force::Forte
                                             : (cent_mm_h >= PLUIE_MODEREE_DES_CENT ? Force::Moderee : Force::Faible);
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
    bool neige =
        false; // ce qui tombe est de la neige : « Il neige », « Neige dans 20 min » (posé par l'écran : sous_nuage::neige_a)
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

// « Il pleut » mesuré (ADR-0046 ; la carte Vigie de Home Assistant : `measuredNow`, `nowcastBars`, ADR 0100 de vigie-api) : ce que
// le radar a mesuré au lieu, tant que son image a 20 minutes au plus. Le pas en cours est alors le sien : mouillé, il pleut à son
// débit (au moins 0,1 mm/h, au moins celui du pas) ; sec, le pas en cours ne pleut pas, quoi que la prévision en dise, et la pluie à
// venir commence après lui. Sans mesure (etat -1), les pas seuls. Mouillé sans débit lu, la barre a ses 0,1 mm/h mais la force
// n'est pas dite : « Il pleut », jamais « faible » sans mesure (comme le site depuis vigie-web #425, `w.rainSomeNoRate`).
inline constexpr int MESURE_VALABLE_S = 1200;
// Une image datée APRÈS l'horloge de l'appareil n'est prise que jusqu'à 5 minutes d'avance : un pas du radar, pour une horloge un
// peu en retard (réglée par SNTP, elle dérive de bien moins). Au-delà, l'horloge ou la date de l'image est fausse : pas de mesure.
inline constexpr int MESURE_AVANCE_MAX_S = 300;

struct Mesure {
    int etat = -1;               // -1 pas de mesure, 0 sec, 1 il pleut
    int cent_mm_h = INCONNU_DIX; // le débit mesuré, mm/h × 100 (INCONNU_DIX : pas lu)
};

constexpr Mesure mesure_de(const visuel::Previsions &p, std::int64_t maintenant_s) noexcept {
    Mesure m;
    if ((p.pluie_mesuree == 0 || p.pluie_mesuree == 1) && p.radar_s > 0 &&
        maintenant_s - p.radar_s <= MESURE_VALABLE_S && p.radar_s - maintenant_s <= MESURE_AVANCE_MAX_S) {
        m.etat = p.pluie_mesuree;
        m.cent_mm_h = p.radar_cent_mm_h;
    }
    return m;
}

// Le brouillard mesuré par une station du sol proche (ADR-0053, la règle du site de Vigie) : ce qui se dit encore à `maintenant_s`.
// La mesure se tait passé l'âge que donne Vigie (`max_age_minutes`, 30 minutes), ou datée de plus de 5 minutes après l'horloge. La
// distance, en kilomètres ronds, part du LIEU choisi : la météo est demandée à un nœud de la grille, jusqu'à 3,5 km de lui (ADR-0047).
// 0 km : à moins de 1 km (arrondi). Sans lieu, ou à plus de 50 km (Vigie n'en propose pas à plus de 20 du nœud) : rien.
inline constexpr int BROUILLARD_KM_MAX = 50;

struct BrouillardMesure {
    bool present = false;
    int km = 0; // arrondi ; 0 : à moins de 1 km
    std::int64_t mesure_s = 0;
};

constexpr BrouillardMesure brouillard_de(const visuel::Previsions &p, const Lieu &lieu,
                                         std::int64_t maintenant_s) noexcept {
    BrouillardMesure r;
    if (p.brouillard_s <= 0 || !lieu.connu || maintenant_s - p.brouillard_s > p.brouillard_valable_s ||
        p.brouillard_s - maintenant_s > MESURE_AVANCE_MAX_S)
        return r;
    // À cette distance, la Terre est plate : 111,195 km par degré, la longitude réduite par le cosinus de la latitude.
    constexpr double KM_PAR_DEGRE = 111.195;
    const double lat = p.brouillard_lat_e5 / 1e5;
    double dlon = p.brouillard_lon_e5 / 1e5 - lieu.longitude_deg;
    dlon = dlon > 180 ? dlon - 360 : (dlon < -180 ? dlon + 360 : dlon);
    const double dy = (lat - lieu.latitude_deg) * KM_PAR_DEGRE;
    const double dx =
        dlon * KM_PAR_DEGRE * soleil::detail::cosinus((lat + lieu.latitude_deg) / 2 * soleil::detail::RAD);
    const double d2 = dx * dx + dy * dy;
    int km = 0;
    while (km <= BROUILLARD_KM_MAX && d2 >= (km + 0.5) * (km + 0.5))
        ++km;
    if (km > BROUILLARD_KM_MAX)
        return r;
    r.present = true;
    r.km = km;
    r.mesure_s = p.brouillard_s;
    return r;
}

// La force d'une pluie mesurée se dit seulement si le radar a donné son débit (ADR-0046, la revue de Fable de #91).
constexpr bool debit_lu(Mesure m) noexcept { return m.etat == 1 && visuel::connu(m.cent_mm_h); }

// Le pas en cours selon la mesure : `v` (la prévision du pas, INCONNU_DIX inconnue) remplacée par ce que le radar a mesuré.
constexpr int pas_mesure(int v, Mesure m) noexcept {
    if (m.etat == 0) {
        return 0;
    }
    if (m.etat != 1) {
        return v;
    }
    int r = visuel::connu(m.cent_mm_h) && m.cent_mm_h > visuel::PLUIE_VISIBLE_CENT ? m.cent_mm_h
                                                                                   : visuel::PLUIE_VISIBLE_CENT;
    return visuel::connu(v) && v > r ? v : r;
}

constexpr PluieHeure pluie_de_l_heure(const std::int16_t *cent_mm_h, int nb, std::int64_t debut_s, int pas_s,
                                      std::int64_t maintenant_s, Mesure mesure = {}) noexcept {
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
        const int v0 = k < nb_utile ? cent_mm_h[k] : INCONNU_DIX;
        const int v = i == 0 ? pas_mesure(v0, mesure) : v0;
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
    r.force_connue = mesure.etat != 1 || debit_lu(mesure);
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

// Une pluie au quart d'heure lue il y a plus de 30 minutes n'est plus un « dans N minutes » sûr (meteo_riche.hpp, la règle de
// pluie_proche) : l'écran se tait. `donnees_s` 0 : âge inconnu, donc pas sûr.
constexpr bool pluie_proche_sure(std::int64_t donnees_s, std::int64_t maintenant_s) noexcept {
    return donnees_s > 0 && maintenant_s - donnees_s <= meteo::DELAI_QUARTS_PERIMES_S;
}

// Faute de pas (ni pluie proche ni quarts d'heure) : ce que dit déjà l'appareil (VueMeteo::pluie_dans_min, contrat de pluie_proche() :
// 0 il pleut, -1 rien dans 2 h, -2 inconnu, sinon les minutes avant la pluie) et l'intensité de l'heure en cours (mm/h × 100,
// INCONNU_DIX si inconnue) pour la force, dite seulement si l'heure est pluvieuse. Sans bâtonnets (n = 0). Une pluie dans plus
// d'une heure : rien dans l'heure.
// Une mesure du radar (ADR-0046) passe devant : mouillée, il pleut (à son débit, sans force s'il n'est pas lu) ; sèche, on ne dit
// pas qu'il pleut (rien n'est dit).
constexpr PluieHeure pluie_sans_pas(int dans_min, int cent_mm_h_heure, Mesure mesure = {}) noexcept {
    PluieHeure r;
    if (mesure.etat == 1) {
        r.genre = Genre::EnCours;
        r.force = force_pluie(pas_mesure(cent_mm_h_heure, mesure));
        r.force_connue = debit_lu(mesure);
        return r;
    }
    if (mesure.etat == 0 && dans_min == 0) {
        return r;
    }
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

// Ce que l'accueil dit de la pluie de l'heure : la pluie proche des prévisions (radar par 5 min ou modèle par 15 min), sinon les
// quarts d'heure de la météo (un cumul de 15 min fois 4 : la même intensité), sinon la phrase de l'appareil. Trop vieille
// (pluie_proche_sure) ou périmée, elle ne dit plus que ce que le radar vient de mesurer. Rien de connu : genre Inconnu.
constexpr PluieHeure pluie_prochaine(const visuel::Previsions *p, const visuel::VueMeteo &m,
                                     std::int64_t maintenant_s) noexcept {
    // Ce que le radar a mesuré au lieu (`wet_now`, ADR-0046) passe devant la prévision du pas en cours.
    const Mesure mesure = p != nullptr ? mesure_de(*p, maintenant_s) : Mesure{};
    const auto mesure_seule = [&] { return mesure.etat == 1 ? pluie_sans_pas(-2, INCONNU_DIX, mesure) : PluieHeure{}; };
    if (p != nullptr && p->nb_proche > 0 && p->proche_pas_s > 0) {
        return !p->perimee && pluie_proche_sure(p->recu_s, maintenant_s)
                   ? pluie_de_l_heure(p->proche_cent_mm_h, p->nb_proche, p->proche_debut_s, p->proche_pas_s,
                                      maintenant_s, mesure)
                   : mesure_seule();
    }
    if (!m.connue || m.perimee) {
        return mesure_seule();
    }
    if (m.nb_quarts > 0 && pluie_proche_sure(m.instant_s, maintenant_s)) {
        std::int16_t v[visuel::VUE_QUARTS_MAX] = {};
        const int n = m.nb_quarts < visuel::VUE_QUARTS_MAX ? m.nb_quarts : visuel::VUE_QUARTS_MAX;
        for (int i = 0; i < n; ++i) {
            v[i] = static_cast<std::int16_t>(quart_en_cent_mm_h(m.quarts_dix_mm[i]));
        }
        const PluieHeure r = pluie_de_l_heure(v, n, m.quarts_debut_s, 900, maintenant_s, mesure);
        if (r.genre != Genre::Inconnu) {
            return r;
        }
    }
    // Ni radar ni quarts d'heure : la phrase de l'appareil (« il pleut », « dans 25 min », « rien dans 2 h », inconnue elle aussi
    // après 30 minutes : meteo_riche.hpp) et la force de l'heure en cours, sans bâtonnets.
    int heure = INCONNU_DIX;
    for (int i = 0; i < m.nb_heures && i < visuel::VUE_HEURES_MAX; ++i) {
        const visuel::HeurePrevue &h = m.heures[i];
        if (h.instant_s <= maintenant_s && maintenant_s < h.instant_s + HEURE_S) {
            heure = visuel::connu(h.pluie_dix_mm) && h.pluie_dix_mm >= 0 ? h.pluie_dix_mm * 10 : INCONNU_DIX;
            break;
        }
    }
    return pluie_sans_pas(m.pluie_dans_min, heure, mesure);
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

// ---- prochaine pluie sur 24 h (annotation discrète de la case « Maintenant », ADR-0049) ----------------------------------------

struct ProchainePluie {
    bool trouvee = false;
    bool neige = false;
    std::int64_t instant_s = 0;
    int cent_mm_h = 0;
};

// Cherche la première heure pluvieuse (ou neigeuse) strictement après `maintenant_s` et avant `maintenant_s + 24 h`.
// N'est appelée que lorsqu'il ne pleut ni maintenant ni dans l'heure : rien n'est retourné par temps sec.
constexpr ProchainePluie prochaine_pluie_24h(const ColonneHeure *heures, int n, std::int64_t maintenant_s) noexcept {
    ProchainePluie r;
    if (heures == nullptr || n <= 0 || maintenant_s <= 0) {
        return r;
    }
    const std::int64_t limite = maintenant_s + 24 * HEURE_S;
    for (int i = 0; i < n; ++i) {
        const ColonneHeure &h = heures[i];
        if (h.instant_s <= maintenant_s) {
            continue;
        }
        if (h.instant_s >= limite) {
            break;
        }
        if (pluvieux(h.pluie_cent_mm_h)) {
            r.trouvee = true;
            r.neige = code_de_neige(h.code);
            r.instant_s = h.instant_s;
            r.cent_mm_h = h.pluie_cent_mm_h;
            return r;
        }
    }
    return r;
}

// ---- les styles « Nuages » et « Classique » des frises (ADR-0054) ----------------------------------------------------------------

// La pluie d'une heure à écrire, en dixièmes de millimètre : l'intensité arrondie, au moins 0,1 dès qu'elle se voit ; 0 : rien à écrire.
constexpr int pluie_a_ecrire_dix(int cent_mm_h) noexcept { return pluvieux(cent_mm_h) ? (cent_mm_h + 5) / 10 : 0; }

// Sous cette lumière (W/m²), le maximum d'un jour ne s'écrit pas : la fin d'un jour gris, le dernier reste avant la nuit.
inline constexpr int LUMIERE_A_ECRIRE_MIN = 50;

// L'heure `i` écrit-elle sa lumière sous la ligne ? Une seule par jour : la plus forte des heures montrées de son jour, la première à
// égalité. Sur TOUTES les colonnes, pas sur une fenêtre : la même en glissant et d'une tranche de la bande du calque à l'autre.
constexpr bool ecrit_sa_lumiere(const ColonneHeure *c, const bool *nouveau_jour, int n, int i) noexcept {
    if (c == nullptr || nouveau_jour == nullptr || i < 0 || i >= n || c[i].lumiere_wm2 < LUMIERE_A_ECRIRE_MIN) {
        return false;
    }
    for (int k = i; k > 0 && !nouveau_jour[k]; --k) {
        if (c[k - 1].lumiere_wm2 >= c[i].lumiere_wm2) {
            return false;
        }
    }
    for (int k = i + 1; k < n && !nouveau_jour[k]; ++k) {
        if (c[k].lumiere_wm2 > c[i].lumiere_wm2) {
            return false;
        }
    }
    return true;
}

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

// Une météo périmée ne dit plus le temps qu'il fait : l'accueil met à sa place la prévision de l'heure en cours (celle des
// prévisions riches, sinon celle de la météo). Ce que la prévision ne donne pas, et tout quand aucune heure ne couvre le moment,
// devient inconnu, donc masqué (ADR-0045) : jamais la température d'hier à côté de l'heure d'aujourd'hui (ADR-0052). À jour : rien ne
// change ; sans heure sûre non plus (`maintenant_s` 0, au démarrage) : aucune heure n'est affichée à côté, la météo du cache reste.
constexpr void actualiser_moment(visuel::VueMeteo &m, const visuel::Previsions *p, std::int64_t maintenant_s) noexcept {
    if (!m.connue || !m.perimee || maintenant_s <= 0) {
        return;
    }
    m.code = INCONNU;
    m.temp_dix = INCONNU_DIX;
    m.ressenti_dix = INCONNU_DIX;
    m.vent_dix_kmh = INCONNU_DIX;
    m.rafales_dix_kmh = INCONNU_DIX;
    m.direction_deg = INCONNU;
    m.humidite_pct = INCONNU;
    m.pression_dix_hpa = INCONNU_DIX;
    m.tendance_dix_hpa_3h = INCONNU_DIX;
    const auto couvre = [&](std::int64_t debut_s) {
        return debut_s <= maintenant_s && maintenant_s < debut_s + HEURE_S;
    };
    for (int i = 0; p != nullptr && i < p->nb_heures && i < visuel::PREV_HEURES_MAX; ++i) {
        const visuel::HeureFrise &h = p->heures[i];
        if (couvre(h.instant_s)) {
            m.code = h.code;
            m.jour = h.jour == INCONNU ? m.jour : h.jour == 1;
            m.temp_dix = h.temp_dix;
            m.vent_dix_kmh = h.vent_dix_kmh;
            m.rafales_dix_kmh = h.rafales_dix_kmh;
            m.direction_deg = h.direction_deg;
            return;
        }
    }
    for (int i = 0; i < m.nb_heures && i < visuel::VUE_HEURES_MAX; ++i) {
        const visuel::HeurePrevue &h = m.heures[i];
        if (couvre(h.instant_s)) {
            m.code = h.code;
            m.jour = h.jour;
            m.temp_dix = h.temp_dix;
            return;
        }
    }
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

// Le cumul de pluie d'un jour à dire : « 0,5 mm » à partir de 0,5 mm (une décimale sous 1 mm, puis arrondi au mm : « 4 mm » ;
// `ecrire_cumul`), « sec » en dessous ; inconnu : rien.
enum class Cumul : std::uint8_t { Inconnu, Sec, Millimetres };

constexpr Cumul cumul_du_jour(int pluie_dix_mm) noexcept {
    if (!visuel::connu(pluie_dix_mm) || pluie_dix_mm < 0) {
        return Cumul::Inconnu;
    }
    return pluie_dix_mm >= 5 ? Cumul::Millimetres : Cumul::Sec;
}

constexpr int millimetres_arrondis(int pluie_dix_mm) noexcept { return (pluie_dix_mm + 5) / 10; }

// Le cumul d'un jour écrit dans `s` (`taille` octets, 12 au moins) : « 0,5 mm » sous 1 mm, avec une décimale, « 4 mm » au-delà,
// arrondi au mm (ADR-0046 ; la carte Vigie de Home Assistant écrit ainsi la pluie d'un jour). `sep` : le séparateur décimal de la
// langue. Une chaîne vide si le cumul n'est pas à dire en millimètres (`cumul_du_jour`).
constexpr void ecrire_cumul(char *s, int taille, int pluie_dix_mm, char sep) noexcept {
    if (s == nullptr || taille < 12) {
        return;
    }
    s[0] = '\0';
    if (cumul_du_jour(pluie_dix_mm) != Cumul::Millimetres) {
        return;
    }
    char chiffres[12] = {};
    int n = 0;
    int v = pluie_dix_mm < 10 ? pluie_dix_mm : millimetres_arrondis(pluie_dix_mm);
    do {
        chiffres[n++] = static_cast<char>('0' + v % 10);
        v /= 10;
    } while (v > 0 && n < 8);
    int k = 0;
    if (pluie_dix_mm < 10) {
        s[k++] = '0';
        s[k++] = sep;
    }
    while (n > 0) {
        s[k++] = chiffres[--n];
    }
    s[k++] = ' ';
    s[k++] = 'm';
    s[k++] = 'm';
    s[k] = '\0';
}

} // namespace ecran::frises
