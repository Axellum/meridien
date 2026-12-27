// Noyau pur : la page « 72 heures » en CIEL DESSINÉ (ADR-0033). Ce fichier COMPOSE : il lit les prévisions riches (visuel_previsions.hpp,
// `Previsions::heures[]`) et en tire ce que la page dessine : la couverture de chaque étage de nuages, la part de soleil qui passe,
// les barres de pluie (échelle et couleurs : visuel_frises.hpp, communes avec l'accueil), les jours (minuit, jour de la semaine, lever et coucher du soleil), les pointes
// de pluie. Le dessin du ciel lui-même est dans visuel_ciel72_trame.hpp ; main/ui_ciel72.cpp pose le reste (courbes, textes) avec LVGL.
// C++17 standard, aucun include ESP-IDF ni LVGL, aucune allocation, évaluable à la compilation (test/host/test_visuel_ciel72.cpp).
//
// Règles tenues :
//   - Une valeur inconnue reste inconnue (jamais 0, comme visuel_previsions.hpp) : un étage de nuages inconnu n'est pas dessiné, une
//     heure sans pluie connue n'a pas de barre. Un 0 reste une mesure (« ciel dégagé », « pas de pluie »).
//   - Une source qui ne donne que la couverture TOTALE (AROME Outre-mer : aucun étage) la voit dessinée comme UNE couche de nuages
//     (`HeureCiel::couche`), sur la rangée du milieu, nommée « nuages » et non « moyens » (ADR-0033, point 12). Seulement quand la
//     fenêtre n'a AUCUN étage connu (`visuel::a_des_etages_de_nuages`) : dès qu'une heure en donne, les étages parlent seuls.
//   - Aucune heure à inventer : sans `Previsions`, sans heure ou avec une première heure sans instant, `composer` rend un ciel VIDE
//     (`nb == 0`) et la page le dit (« Météo indisponible »).
//   - La part de soleil (`soleil_pm`) compare la lumière MESURÉE de l'heure à celle d'un ciel clair À CET ENDROIT (`visuel::part_ciel_clair_pm`,
//     visuel_frises.hpp : modèle de Haurwitz, hauteur réelle du soleil de ecran/soleil.hpp) ; sans lumière, elle se déduit des nuages ; sans rien, 500 ‰ (ni clair ni couvert).
//   - La courbe du soleil est une PETITE PARABOLE de la même hauteur tous les jours entre le lever et le coucher, prolongée la nuit par un
//     creux peu profond sous l'horizon (`creux_nuit_pm` : 0 au coucher, le plus bas au milieu de la nuit, 0 au lever) : une image, pas une
//     mesure (la hauteur réelle du soleil varie bien plus d'une saison à l'autre). Seuls le lever et le coucher sont vrais.
#pragma once

#include <cstddef>
#include <cstdint>

#include "ecran/heure_lieu.hpp"
#include "ecran/soleil.hpp"
#include "ecran/visuel_frises.hpp"
#include "ecran/visuel_previsions.hpp"
#include "ecran/visuel_themes.hpp"

namespace ecran::ciel72 {

inline constexpr int HEURES = visuel::PREV_HEURES_MAX; // 72
inline constexpr int JOURS = 5;                        // jours locaux touchés par 72 h (4 au plus, une réserve)
inline constexpr int POINTES = 8;
inline constexpr int NB_ETAGES = 3;
enum Etage : int { HAUT = 0, MOYEN = 1, BAS = 2 }; // du plus haut au plus bas, comme les trois rangées de l'écran

// ---- couleurs : UNE place (le ciel est une image de nuit et de jour, indépendante du thème de l'accueil) ---------------------------
struct Palette {
    std::uint32_t nuit;                // ciel de nuit
    std::uint32_t jour_gris;           // ciel de jour, soleil absent
    std::uint32_t jour_bleu;           // ciel de jour, grand soleil
    std::uint32_t ombre;               // voile sombre du haut du ciel
    std::uint32_t voile;               // voile clair du bas du ciel
    std::uint32_t etoile;              // étoiles
    std::uint32_t lueur;               // lueur de l'aube et du crépuscule
    std::uint32_t soleil_pale;         // courbe et disque du soleil sous les nuages
    std::uint32_t soleil_or;           // courbe et disque du soleil au grand soleil
    std::uint32_t nappe_haut;          // haut d'une nappe de nuages
    std::uint32_t nappe_bas;           // bas d'une nappe de nuages
    std::uint32_t sol;                 // le sol sous l'horizon
    std::uint32_t halo;                // liseré sombre des textes posés sur le ciel
    std::uint32_t courbe;              // courbe des températures
    std::uint32_t accent;              // noms des jours, retour à l'accueil
    std::uint32_t fond_page;           // fond de la page, derrière l'en-tête et autour de la carte
    std::uint32_t blanc;               // traits des minuits, pointes de pluie éclaircies
    std::uint8_t opa_nappe[NB_ETAGES]; // opacité de chaque nappe (haut, moyen, bas), 0..255
    std::uint32_t nappe_nuit = 0;      // les nappes la nuit, quand la trame le demande (les frises, ADR-0039)
    // La Lune (13/12/2026 : son trajet, comme la carte Vigie de Home Assistant, `MOON` de vigie-card.js) : la part éclairée du
    // disque et les points du clair de lune, la part sombre, l'arc de son lever à son coucher, le halo du disque.
    std::uint32_t lune_claire = 0xEFE9CF;
    std::uint32_t lune_sombre = 0x202A44;
    std::uint32_t lune_trait = 0xA3B6FF;
    std::uint32_t lune_halo = 0xDCE6FF;
    // Les deux jours de référence de la hauteur réelle du soleil, en pointillé derrière l'arc (15/12/2026, la carte : `SKY_SUN_REF`) :
    // le jour le plus haut de l'année (or), le plus bas (bleu).
    std::uint32_t ref_haut = 0xFFD27A;
    std::uint32_t ref_bas = 0x8FB4FF;
};

inline constexpr Palette kPalette = {
    0x131D36, 0x46566E, 0x5FA0E0,
    0x060A18, 0xFFFFFF, 0xEAF0FF,
    0xFF9A4A, 0xD3DBE6, visuel::kThemeCiel.lueur_soleil, // l'or du soleil est celui du thème (arc, ligne de lumière)
    0xFFFFFF, 0xAEBBCB, 0x0E1624,
    0x13203A, 0x6FE3B0, 0x3DDC97,
    0x16223A, 0xFFFFFF, {107, 148, 219},
};

// Les paliers de couleur et la hauteur d'une barre de pluie viennent de visuel_frises.hpp (PALIERS_RADAR_CENT, hauteur_pluie_px,
// couleur_pluie) ; ici seulement le seuil d'écriture d'une pointe.
inline constexpr int SEUIL_POINTE_CENT = 200; // on écrit « n mm/h » au-dessus d'une barre dès 2 mm/h

// ---- ce que la page lit ------------------------------------------------------------------------------------------------------------
struct HeureCiel {
    std::int8_t nuage[NB_ETAGES] = {-1, -1, -1}; // couverture de chaque étage, 0..100 ; -1 : inconnue
    // La couverture TOTALE (0..100), seule connue quand la fenêtre n'a aucun étage ; -1 : inconnue ou fenêtre à étages. Jamais en même
    // temps qu'un étage connu, dans aucune heure de la fenêtre. Tient dans le remplissage : `sizeof(HeureCiel)` reste 20.
    std::int8_t couche = -1;
    std::int16_t soleil_pm = 500; // part de ciel clair qui arrive, 0..1000 ‰
    std::int16_t pluie_cent =
        visuel::INCONNU_DIX; // mm/h × 100 ; inconnue : INCONNU_DIX ; une barre si visuel::pluie_visible
    std::int16_t temp_dix = visuel::INCONNU_DIX;
    std::int16_t vent_dix = visuel::INCONNU_DIX;
    std::int16_t rafales_dix = visuel::INCONNU_DIX;
    std::int16_t direction = visuel::INCONNU; // d'où vient le vent, 0..359
    std::int16_t lumiere_wm2 = visuel::INCONNU;
    std::int8_t heure = 0;  // heure locale du début de l'heure, 0..23
    std::int8_t minute = 0; // minute locale (0 sauf fuseaux à 30 ou 45 minutes)
};

struct JourCiel {
    std::int64_t debut_s =
        0; // début du jour affiché : le début de la fenêtre pour le premier, le minuit local pour les autres
    int jour_semaine = 0; // 0 dimanche … 6 samedi
    int jour_mois = 1;
    soleil::LeverCoucher soleil; // lever et coucher du jour local (instants UTC) ; `situation` dit si le soleil se lève
};

struct Pointe {            // le sommet d'un épisode de pluie assez forte
    std::int8_t heure = 0; // indice de l'heure
    std::int16_t cent_mm_h = 0;
};

// Un ciel de `NH` heures au plus, qui touche `NJ` jours locaux au plus. La page « 72 heures » a le sien (`Ciel`) ; les frises de
// l'accueil B en ont un plus long, de minuit à minuit sur 14 jours (ciel_frises.hpp) : le même dessin (visuel_ciel72_trame.hpp).
template <int NH, int NJ> struct CielDe {
    static constexpr int NB_HEURES = NH;
    static constexpr int NB_JOURS = NJ;
    int nb = 0;               // heures utilisables, 0..NH ; 0 : rien à dessiner
    std::int64_t debut_s = 0; // début de la première heure
    HeureCiel h[NH] = {};
    int nb_jours = 0;
    JourCiel jours[NJ] = {};
    soleil::LeverCoucher
        soleil_avant; // le jour qui précède celui de la première heure et celui qui suit celui de la dernière : le creux
    soleil::LeverCoucher
        soleil_apres; // de la nuit d'une fenêtre qui part ou finit de nuit a besoin du coucher d'hier et du lever de demain
    int nb_pointes = 0;
    Pointe pointes[POINTES] = {};
    int temp_min_dix = visuel::INCONNU_DIX; // extrêmes des températures connues ; INCONNU_DIX sans aucune
    int temp_max_dix = visuel::INCONNU_DIX;
    bool perimee = false;
    bool nuages_connus = false; // au moins une heure a au moins un étage de nuages connu
    bool couche_connue =
        false; // aucun étage dans la fenêtre, mais au moins une heure a une couverture totale (`HeureCiel::couche`)
    // Les passages de la Lune qui touchent la fenêtre (`visuel::Previsions::lune`, 13/12/2026), dans l'ordre du temps ; 0 : pas de Lune.
    int nb_lune = 0;
    visuel::PassageLune lune[visuel::PREV_LUNE_MAX] = {};
};
using Ciel = CielDe<HEURES, JOURS>; // la page « 72 heures »
static_assert(sizeof(HeureCiel) == 20, "HeureCiel : 20 octets, la couche unique tient dans le remplissage");

struct Entrees {
    const visuel::Previsions *previsions = nullptr;
    const heure::Fuseau *fuseau = nullptr;
    std::int32_t latitude_e5 = 0; // le lieu, en degrés × 100 000 (nord et est positifs)
    std::int32_t longitude_e5 = 0;
};

namespace detail {

constexpr int borner(int v, int bas, int haut) noexcept { return v < bas ? bas : (v > haut ? haut : v); }

// Secondes écoulées depuis le dernier minuit LOCAL à `instant_s`.
constexpr int seconde_du_jour(std::int64_t instant_s, const heure::Fuseau &f) noexcept {
    const heure::HeureLocale h = heure::en_heure_locale(instant_s, f);
    return h.heure * 3600 + h.minute * 60 + h.seconde;
}

// Le minuit local qui suit `instant_s` (strictement). Un changement d'heure peut décaler le résultat d'une heure : on le recale sur 0 h.
constexpr std::int64_t minuit_suivant(std::int64_t instant_s, const heure::Fuseau &f) noexcept {
    std::int64_t c = instant_s + (86400 - seconde_du_jour(instant_s, f));
    for (int essai = 0; essai < 2; ++essai) {
        const int s = seconde_du_jour(c, f);
        if (s == 0) {
            break;
        }
        c += s < 43200 ? -s : 86400 - s;
    }
    return c > instant_s ? c : instant_s + 86400;
}

// La parabole du soleil, de 0 à 1000 ‰ : 0 aux deux bouts (x = 0 et x = 1), 1000 au milieu (x = 1/2).
constexpr int parabole_pm(double x) noexcept { return static_cast<int>(4.0 * x * (1.0 - x) * 1000.0); }

} // namespace detail

// Les passages de la Lune des prévisions qui touchent la fenêtre du ciel `c` (ses `nb` heures), copiés dans le ciel : le dessin
// n'a plus besoin des prévisions. Les deux composeurs (la page « 72 heures » et les frises, ciel_frises.hpp) l'appellent en dernier.
template <int NH, int NJ> constexpr void poser_lune(const visuel::Previsions &p, CielDe<NH, NJ> &c) noexcept {
    c.nb_lune = 0;
    if (c.nb <= 0) {
        return;
    }
    const std::int64_t fin = c.debut_s + static_cast<std::int64_t>(c.nb) * 3600;
    for (int i = 0; i < p.nb_lune && i < visuel::PREV_LUNE_MAX; ++i) {
        const visuel::PassageLune &l = p.lune[i];
        if (l.coucher_s > c.debut_s && l.lever_s < fin && l.lever_s < l.culmination_s &&
            l.culmination_s < l.coucher_s) {
            c.lune[c.nb_lune++] = l;
        }
    }
}

// Compose le ciel de la page. Rend un ciel vide (`nb == 0`) si les prévisions ou le fuseau manquent, ou si la première heure n'a pas
// d'instant. `heures[0]` ouvre la fenêtre ; une heure dont l'instant ne suit pas de 3600 s la précédente n'est pas gardée avec les
// suivantes (la série s'arrête là : mieux vaut 40 heures justes que 72 avec un trou).
constexpr void composer(const Entrees &e, Ciel &c) noexcept {
    c = Ciel{};
    if (e.previsions == nullptr || e.fuseau == nullptr) {
        return;
    }
    const visuel::Previsions &p = *e.previsions;
    int nb = p.nb_heures < HEURES ? p.nb_heures : HEURES;
    if (nb <= 0 || p.heures[0].instant_s <= 0) {
        return;
    }
    for (int i = 1; i < nb; ++i) {
        if (p.heures[i].instant_s != p.heures[i - 1].instant_s + 3600) {
            nb = i;
            break;
        }
    }
    c.nb = nb;
    c.debut_s = p.heures[0].instant_s;
    c.perimee = p.perimee;
    const double lat = soleil::detail::degres_depuis_e5(e.latitude_e5);
    const double lon = soleil::detail::degres_depuis_e5(e.longitude_e5);
    const bool a_etages =
        visuel::a_des_etages_de_nuages(p, nb); // sinon, la couverture totale (une couche) quand elle est connue

    for (int i = 0; i < nb; ++i) {
        const visuel::HeureFrise &s = p.heures[i];
        HeureCiel &h = c.h[i];
        const int pct[NB_ETAGES] = {s.nuages_hauts_pct, s.nuages_moyens_pct, s.nuages_bas_pct};
        for (int k = 0; k < NB_ETAGES; ++k) {
            if (pct[k] >= 0 && pct[k] <= 100) {
                h.nuage[k] = static_cast<std::int8_t>(pct[k]);
                c.nuages_connus = true;
            }
        }
        const int total = visuel::couche_de_nuages_pct(s, a_etages);
        if (total != visuel::INCONNU) {
            h.couche = static_cast<std::int8_t>(total);
            c.couche_connue = true;
        }
        h.temp_dix = static_cast<std::int16_t>(s.temp_dix);
        h.vent_dix = static_cast<std::int16_t>(s.vent_dix_kmh);
        h.rafales_dix = static_cast<std::int16_t>(s.rafales_dix_kmh);
        h.direction = static_cast<std::int16_t>(s.direction_deg >= 0 && s.direction_deg < 360 ? s.direction_deg
                                                                                              : visuel::INCONNU);
        h.lumiere_wm2 =
            static_cast<std::int16_t>(s.lumiere_wm2 >= 0 && s.lumiere_wm2 < 2000 ? s.lumiere_wm2 : visuel::INCONNU);
        if (visuel::connu(s.temp_dix)) {
            c.temp_min_dix = visuel::connu(c.temp_min_dix) && c.temp_min_dix < s.temp_dix ? c.temp_min_dix : s.temp_dix;
            c.temp_max_dix = visuel::connu(c.temp_max_dix) && c.temp_max_dix > s.temp_dix ? c.temp_max_dix : s.temp_dix;
        }
        // la pluie : seule une valeur connue et positive a une barre
        if (visuel::connu(s.pluie_cent_mm) && s.pluie_cent_mm >= 0) {
            h.pluie_cent = static_cast<std::int16_t>(detail::borner(s.pluie_cent_mm, 0, 30000));
        }
        // l'heure locale
        const heure::HeureLocale l = heure::en_heure_locale(s.instant_s, *e.fuseau);
        h.heure = static_cast<std::int8_t>(l.heure);
        h.minute = static_cast<std::int8_t>(l.minute);
        // la part de soleil
        // Les nuages moyens et bas cachent le soleil ; les hauts presque pas. Sans étage, la couverture totale (la couche unique) le dit
        // faute de mieux : elle peut venir de nuages hauts seuls, la part de soleil qu'on en tire est donc prudente.
        const int couv = h.nuage[MOYEN] >= 0 || h.nuage[BAS] >= 0
                             ? (h.nuage[MOYEN] > h.nuage[BAS] ? h.nuage[MOYEN] : h.nuage[BAS])
                             : h.couche; // -1 s'il n'y en a pas non plus
        const int mesuree = visuel::part_ciel_clair_pm(
            h.lumiere_wm2,
            visuel::ciel_clair_wm2(soleil::hauteur_deg(s.instant_s + 1800, lat, lon))); // visuel_frises.hpp
        if (mesuree != visuel::INCONNU) {
            h.soleil_pm = static_cast<std::int16_t>(mesuree);
        } else if (couv >= 0) {
            h.soleil_pm =
                static_cast<std::int16_t>(detail::borner(1000 - couv * 85 / 10, 0, 1000)); // 1 - 0,85 × couverture
        }
    }

    // les jours : le premier commence avec la fenêtre, les autres à minuit
    std::int64_t debut = c.debut_s;
    const std::int64_t fin = c.debut_s + static_cast<std::int64_t>(nb) * 3600;
    while (debut < fin && c.nb_jours < JOURS) {
        JourCiel &j = c.jours[c.nb_jours];
        j.debut_s = debut;
        const heure::HeureLocale l = heure::en_heure_locale(debut, *e.fuseau);
        j.jour_semaine = l.jour_semaine;
        j.jour_mois = l.jour;
        j.soleil =
            soleil::lever_coucher_e5(debut - detail::seconde_du_jour(debut, *e.fuseau), e.latitude_e5, e.longitude_e5);
        ++c.nb_jours;
        debut = detail::minuit_suivant(debut, *e.fuseau);
    }
    if (c.nb_jours > 0) {
        const std::int64_t minuit_1 = c.jours[0].debut_s - detail::seconde_du_jour(c.jours[0].debut_s, *e.fuseau);
        const std::int64_t veille =
            minuit_1 - 12 * 3600; // midi du jour d'avant : son minuit local est celui qu'on veut
        c.soleil_avant = soleil::lever_coucher_e5(veille - detail::seconde_du_jour(veille, *e.fuseau), e.latitude_e5,
                                                  e.longitude_e5);
        c.soleil_apres = soleil::lever_coucher_e5(detail::minuit_suivant(c.jours[c.nb_jours - 1].debut_s, *e.fuseau),
                                                  e.latitude_e5, e.longitude_e5);
    }

    // les pointes de pluie : le sommet de chaque épisode (heures de pluie qui se suivent) s'il atteint SEUIL_POINTE_CENT
    int sommet = -1;
    for (int i = 0; i <= nb; ++i) {
        const bool pleut = i < nb && visuel::pluie_visible(c.h[i].pluie_cent);
        if (pleut && (sommet < 0 || c.h[i].pluie_cent > c.h[sommet].pluie_cent)) {
            sommet = i;
        }
        if (!pleut && sommet >= 0) {
            if (c.h[sommet].pluie_cent >= SEUIL_POINTE_CENT && c.nb_pointes < POINTES) {
                c.pointes[c.nb_pointes].heure = static_cast<std::int8_t>(sommet);
                c.pointes[c.nb_pointes].cent_mm_h = c.h[sommet].pluie_cent;
                ++c.nb_pointes;
            }
            sommet = -1;
        }
    }
    poser_lune(p, c);
}

// Hauteur du soleil, de 0 à 1000 ‰ (0 : sur l'horizon, 1000 : à son sommet), ou -1 s'il est couché. PARABOLE 4 x (1 - x) entre le lever et le
// coucher du jour qui les contient ; un jour sans lever ni coucher (polaire) n'a pas de courbe.
template <int NH, int NJ> constexpr int hauteur_soleil_pm(const CielDe<NH, NJ> &c, std::int64_t instant_s) noexcept {
    for (int i = 0; i < c.nb_jours; ++i) {
        const soleil::LeverCoucher &s = c.jours[i].soleil;
        if (s.situation != soleil::Situation::Normal || s.coucher_s <= s.lever_s) {
            continue;
        }
        if (instant_s > s.lever_s && instant_s < s.coucher_s) {
            return detail::parabole_pm(static_cast<double>(instant_s - s.lever_s) /
                                       static_cast<double>(s.coucher_s - s.lever_s));
        }
    }
    return -1;
}

// Profondeur du soleil sous l'horizon à `instant_s`, de 0 à 1000 ‰ (1000 : le plus bas de la nuit), ou -1 s'il est levé. Même parabole que
// le jour, retournée : 0 au coucher, 1000 au milieu de la nuit, 0 au lever suivant (la nuit va du coucher d'un jour au lever du suivant, de la
// veille de la fenêtre au lendemain de sa fin). En nuit polaire (le soleil ne se lève pas de la journée) : 1000, la nuit entière.
template <int NH, int NJ> constexpr int creux_nuit_pm(const CielDe<NH, NJ> &c, std::int64_t instant_s) noexcept {
    for (int k = -1; k < c.nb_jours; ++k) {
        const soleil::LeverCoucher &a = k < 0 ? c.soleil_avant : c.jours[k].soleil;
        const soleil::LeverCoucher &b = k + 1 < c.nb_jours ? c.jours[k + 1].soleil : c.soleil_apres;
        if (a.situation != soleil::Situation::Normal || b.situation != soleil::Situation::Normal ||
            b.lever_s <= a.coucher_s) {
            continue;
        }
        if (instant_s > a.coucher_s && instant_s < b.lever_s) {
            return detail::parabole_pm(static_cast<double>(instant_s - a.coucher_s) /
                                       static_cast<double>(b.lever_s - a.coucher_s));
        }
    }
    for (int j = 0; j < c.nb_jours; ++j) {
        const std::int64_t fin =
            j + 1 < c.nb_jours ? c.jours[j + 1].debut_s : c.debut_s + static_cast<std::int64_t>(c.nb) * 3600;
        if (c.jours[j].soleil.situation == soleil::Situation::NuitPolaire && instant_s >= c.jours[j].debut_s &&
            instant_s < fin) {
            return 1000;
        }
    }
    return -1;
}

// « 2,6 » ou « 2.6 » : mm/h écrits avec la virgule de la langue (le point en anglais). Un nombre entier n'a pas de décimale (« 9 »).
// Rend le nombre d'octets écrits (zéro final non compté), 0 si la place manque.
constexpr std::size_t formater_mm_h(int cent_mm_h, char separateur, char *sortie, std::size_t capacite) noexcept {
    if (cent_mm_h < 0 || capacite < 8) {
        if (capacite > 0) {
            sortie[0] = '\0';
        }
        return 0;
    }
    const int dix = (cent_mm_h + 5) / 10; // arrondi au dixième
    const int entier = dix / 10;
    const int d = dix % 10;
    std::size_t n = 0;
    char chiffres[8] = {};
    int k = 0;
    int v = entier;
    do {
        chiffres[k++] = static_cast<char>('0' + v % 10);
        v /= 10;
    } while (v > 0 && k < 6);
    while (k > 0) {
        sortie[n++] = chiffres[--k];
    }
    if (d != 0) {
        sortie[n++] = separateur;
        sortie[n++] = static_cast<char>('0' + d);
    }
    sortie[n] = '\0';
    return n;
}

// Le centre où poser un libellé de `largeur` pixels pour qu'il tienne entre `min` (compris) et `max` (exclu) : le libellé est centré sur
// `centre` (le milieu de sa colonne), et s'il dépasserait d'un côté (la pluie de la toute première ou de la toute dernière heure, dont la
// colonne est collée au bord de la carte), il est DÉCALÉ vers l'intérieur, jamais rogné. Un libellé plus large que la place est centré dans la
// place (il déborde alors des deux côtés à parts égales : on ne peut pas faire mieux).
constexpr int cadrer_libelle(int centre, int largeur, int min, int max) noexcept {
    if (largeur > max - min) {
        return min + (max - min) / 2;
    }
    const int a_gauche = largeur / 2;        // les pixels du libellé à gauche du centre
    const int a_droite = largeur - a_gauche; // et à droite (un de plus quand la largeur est impaire)
    if (centre - a_gauche < min) {
        return min + a_gauche;
    }
    if (centre + a_droite > max) {
        return max - a_droite;
    }
    return centre;
}

// Le pas des heures écrites au pied de la page : toutes les 3 heures si un libellé (son espace compris) tient dans `trois_heures` pixels,
// sinon toutes les 6, ou toutes les 12. « 15:00 » est plus large que « 15h » : hors du français, les heures se chevauchaient.
constexpr int pas_des_heures(int trois_heures, int libelle) noexcept {
    return libelle <= trois_heures ? 3 : (libelle <= 2 * trois_heures ? 6 : 12);
}

} // namespace ecran::ciel72
