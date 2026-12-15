// Noyau pur : la HAUTEUR RÉELLE du soleil et de la Lune dans les frises de l'accueil B (ADR-0044, 15/12/2026, la carte Vigie de Home
// Assistant : `skyModel`, `sunReferences`, `moonHeight` de vigie-card.js ; vigie-api#297 et #299). Jusque-là l'arc du soleil était une
// petite parabole de la même hauteur tous les jours (« une image, pas une mesure ») et celui de la Lune deux demi-paraboles ; ils sont
// maintenant dessinés à la hauteur vraie, sur UNE échelle : `ref`, la hauteur du jour le plus haut de l'année ici
// (min(90, 90 - |latitude| + 23,44) degrés). La hauteur d'un instant est son élévation sur `ref`, bornée de 0 à 1.
//
// Ce fichier CALCULE, une fois par composition des frises (pas par colonne : les doubles sont logiciels sur le P4) :
//   - l'élévation du soleil au quart d'heure, du lever au coucher de chaque jour (dixièmes de degré, 0 ailleurs) ;
//   - pour chaque jour, sa hauteur maximale (le chiffre écrit au sommet de l'arc) et l'instant de son midi solaire ;
//   - les deux jours de référence, dessinés en pointillé derrière chaque arc : le 21 juin et le 21 décembre, sur la même horloge,
//     minuit à minuit, au quart d'heure (le plus haut de l'année est or, le plus bas est bleu) ;
//   - la hauteur de chaque passage de la Lune (33 points, de son lever à son coucher) à partir de sa hauteur à la culmination.
// Le dessin (visuel_ciel72_trame.hpp) ne fait ensuite que de l'arithmétique entière sur ces tableaux.
//
// La Lune : Vigie donne sa hauteur au transit (`moon.passes[].altitude_deg`). Entre le lever et le transit le sinus de sa hauteur suit
// (cos H - cos H0) / (1 - cos H0) fois le sinus de la hauteur au transit, H l'angle horaire (14,49 degrés par heure, depuis le transit),
// H0 sa valeur au lever et au coucher (la demi-durée du demi-passage) : la hauteur d'un astre de déclinaison fixe. Sans hauteur au
// transit (une Vigie plus ancienne), l'ancien dessin reste : aucun chiffre inventé.
//
// C++17 standard, aucun include ESP-IDF ni LVGL, évaluable à la compilation (test/host/test_ciel_hauteurs.cpp).
#pragma once

#include <cstdint>

#include "ecran/heure_lieu.hpp"
#include "ecran/soleil.hpp"
#include "ecran/visuel_previsions.hpp"

namespace ecran::ciel_hauteurs {

inline constexpr int PAS_S = 900; // le pas des tableaux : un quart d'heure
inline constexpr int QUARTS_MAX =
    4 * (visuel::PREV_SERIE_MAX + 48) + 1; // les frises : quatorze jours et leurs deux bouts
inline constexpr int JOURS_MAX = 18;       // ciel_frises::JOURS (vérifié par un static_assert là-bas)
inline constexpr int POINTS_REF = 97;      // un jour de référence : minuit à minuit, 96 quarts d'heure
inline constexpr int POINTS_LUNE = 33;     // un passage : 16 pas du lever au transit, 16 du transit au coucher
inline constexpr int REF_MIN_DIX = 10;     // sous 1° l'échelle n'a plus de sens (un pôle)
inline constexpr int LUNE_MAX_PM =
    1200; // la Lune monte jusqu'à 28,6° de l'équateur, le soleil à 23,44° : un dixième au-dessus de la bande

namespace detail {
inline constexpr double RAD = soleil::detail::RAD;
inline constexpr double PI = soleil::detail::PI;
// La Lune tourne de 14,49 degrés par heure autour du lieu : radians par seconde.
inline constexpr double TOUR_LUNE_RAD_S = 14.49 * RAD / 3600.0;

constexpr int borner(int v, int bas, int haut) noexcept { return v < bas ? bas : (v > haut ? haut : v); }
constexpr double borner_d(double v, double bas, double haut) noexcept { return v < bas ? bas : (v > haut ? haut : v); }
constexpr int arrondi(double v) noexcept { return static_cast<int>(v >= 0.0 ? v + 0.5 : v - 0.5); }
} // namespace detail

// La hauteur de l'échelle : le jour le plus haut de l'année à cette latitude, en dixièmes de degré (la carte : `M.ref`).
constexpr int ref_dix(double latitude_deg) noexcept {
    const double a = latitude_deg < 0.0 ? -latitude_deg : latitude_deg;
    const double ref = 90.0 - a + 23.44;
    return detail::arrondi((ref > 90.0 ? 90.0 : ref) * 10.0);
}

// Une élévation (dixièmes de degré) sur l'échelle : 0..1000 ‰, 0 sous l'horizon.
constexpr int part_de_ref_pm(int dix, int ref_dix) noexcept {
    return ref_dix > 0 ? detail::borner(dix * 1000 / ref_dix, 0, 1000) : 0;
}

struct Hauteurs {
    bool posee = false;       // les tableaux ci-dessous sont ceux de la composition en cours ; faux : l'ancien dessin
    std::int16_t ref_dix = 0; // l'échelle, dixièmes de degré
    std::int64_t debut_s = 0; // l'instant du premier quart d'heure (celui du ciel)
    int nb_quarts = 0;        // quarts d'heure utiles : 4 x heures + 1
    std::int16_t soleil_dix[QUARTS_MAX] =
        {}; // l'élévation du soleil au quart d'heure, dixièmes de degré ; 0 couché ou sous l'horizon
    // Par jour du ciel (même indice que `CielDe::jours`).
    int nb_jours = 0;
    std::int64_t minuit_s[JOURS_MAX] =
        {}; // le minuit local du jour (celui du premier jour : avant le début du ciel s'il y a lieu)
    std::int64_t midi_solaire_s[JOURS_MAX] = {}; // le milieu du lever et du coucher ; 0 sans lever ni coucher
    std::int16_t sommet_dix[JOURS_MAX] =
        {}; // la hauteur maximale du jour, dixièmes de degré ; -1 sans lever ni coucher
    // Les deux jours de référence (le plus haut et le plus bas de l'année), 0..1000 ‰ de l'échelle, au quart d'heure depuis le minuit
    // du jour : le 21 juin et le 21 décembre dans l'hémisphère nord, l'inverse au sud.
    std::int16_t ref_haut_pm[POINTS_REF] = {};
    std::int16_t ref_bas_pm[POINTS_REF] = {};
    // La Lune : un tableau par passage du ciel (même indice que `CielDe::lune`), 0..1200 ‰ de l'échelle ; faux : pas de hauteur au
    // transit, l'ancien dessin.
    int nb_lune = 0;
    bool lune_connue[visuel::PREV_LUNE_MAX] = {};
    std::int16_t lune_pm[visuel::PREV_LUNE_MAX][POINTS_LUNE] = {};
};

// ---- lecture (entiers seulement) ------------------------------------------------------------------------------------------------

// La hauteur du soleil à `t`, 0..1000 ‰ de l'échelle (0 : sous l'horizon ou rien de posé), interpolée entre deux quarts d'heure.
constexpr int soleil_pm(const Hauteurs &h, std::int64_t t) noexcept {
    if (!h.posee || h.nb_quarts < 2) {
        return 0;
    }
    const std::int64_t rel = t - h.debut_s;
    if (rel <= 0) {
        return part_de_ref_pm(h.soleil_dix[0], h.ref_dix);
    }
    const std::int64_t q = rel / PAS_S;
    if (q >= h.nb_quarts - 1) {
        return part_de_ref_pm(h.soleil_dix[h.nb_quarts - 1], h.ref_dix);
    }
    const int f = static_cast<int>(rel - q * PAS_S);
    const int a = h.soleil_dix[q];
    const int b = h.soleil_dix[q + 1];
    return part_de_ref_pm(a + (b - a) * f / PAS_S, h.ref_dix);
}

// Le jour de `h` qui contient `t` (de son minuit au suivant), -1 hors des jours.
constexpr int jour_de(const Hauteurs &h, std::int64_t t) noexcept {
    for (int j = h.nb_jours - 1; j >= 0; --j) {
        if (t >= h.minuit_s[j]) {
            return j;
        }
    }
    return -1;
}

// Un jour de référence à `t` pour le jour `j` : 0..1000 ‰ de l'échelle, au quart d'heure depuis le minuit de `j` (la même horloge que le
// jour qu'on dessine) ; `haut` : le plus haut de l'année, sinon le plus bas.
constexpr int reference_pm(const Hauteurs &h, int j, std::int64_t t, bool haut) noexcept {
    if (!h.posee || j < 0 || j >= h.nb_jours) {
        return 0;
    }
    const std::int16_t *v = haut ? h.ref_haut_pm : h.ref_bas_pm;
    const std::int64_t rel = t - h.minuit_s[j];
    if (rel <= 0) {
        return v[0];
    }
    const std::int64_t q = rel / PAS_S;
    if (q >= POINTS_REF - 1) {
        return v[POINTS_REF - 1];
    }
    const int f = static_cast<int>(rel - q * PAS_S);
    return v[q] + (v[q + 1] - v[q]) * f / PAS_S;
}

// La hauteur de la Lune du passage `i` à `t`, 0..1200 ‰ de l'échelle (au plus 1,2 : une pleine Lune d'hiver dépasse la bande d'un
// dixième, son disque reste sur son arc, vigie-api#300) ; 0 hors du passage. Les points sont répartis séparément de part
// et d'autre de la culmination (le transit n'est pas au milieu du passage).
constexpr int lune_pm(const Hauteurs &h, int i, const visuel::PassageLune &l, std::int64_t t) noexcept {
    if (!h.posee || i < 0 || i >= h.nb_lune || !h.lune_connue[i] || t <= l.lever_s || t >= l.coucher_s) {
        return 0;
    }
    const bool avant = t < l.culmination_s;
    const std::int64_t duree = avant ? l.culmination_s - l.lever_s : l.coucher_s - l.culmination_s;
    if (duree <= 0) {
        return 0;
    }
    const std::int64_t ecoule = avant ? t - l.lever_s : t - l.culmination_s;
    const std::int64_t q8 = ecoule * 16 * 256 / duree; // de 0 à 16 pas, en 256es
    const int base = (avant ? 0 : 16) + static_cast<int>(q8 >> 8);
    const int f = static_cast<int>(q8 & 255);
    const int a = h.lune_pm[i][base];
    const int b = h.lune_pm[i][base + 1 < POINTS_LUNE ? base + 1 : POINTS_LUNE - 1];
    return a + (b - a) * f / 256;
}

// ---- calcul (doubles, une fois par composition) -----------------------------------------------------------------------------------

// La hauteur de la Lune du passage `l` en `k` : la part de la demi-durée qui sépare `t` du transit (1 au lever et au coucher, 0 au
// transit), `demi_s` cette demi-durée. 0..1,2 de l'échelle (`ref_deg`) ; `alt_deg` la hauteur au transit.
constexpr double hauteur_lune(double alt_deg, double ref_deg, double demi_s, double k) noexcept {
    const double h0 = detail::borner_d(detail::TOUR_LUNE_RAD_S * demi_s, 0.0, detail::PI * 0.999);
    const double den = 1.0 - soleil::detail::cosinus(h0);
    const double pente = alt_deg > 0.0 ? alt_deg / ref_deg : 0.0;
    if (den < 1e-3) { // un passage trop court pour tourner : la forme d'une parabole à la hauteur du transit
        return (1.0 - k * k) * detail::borner_d(pente, 0.0, 1.2);
    }
    const double u = (soleil::detail::cosinus(h0 * k) - soleil::detail::cosinus(h0)) / den;
    const double s = detail::borner_d(soleil::detail::sinus(alt_deg * detail::RAD) * u, 0.0, 1.0);
    return detail::borner_d(soleil::detail::arc_sinus(s) / detail::RAD / ref_deg, 0.0, 1.2);
}

// Pose les hauteurs d'un ciel (`C` : `CielDe<NH, NJ>`, des instants UTC, `nb` heures, `jours[]` avec leur lever et coucher, `lune[]`).
// Sans lieu valable ou sans heure : rien de posé (`posee` faux) et l'ancien dessin.
template <class C>
constexpr void composer(const C &c, std::int32_t latitude_e5, std::int32_t longitude_e5, const heure::Fuseau &fuseau,
                        Hauteurs &h) noexcept {
    h.posee = false;
    h.nb_quarts = 0;
    h.nb_jours = 0;
    h.nb_lune = 0;
    const double lat = soleil::detail::degres_depuis_e5(latitude_e5);
    const double lon = soleil::detail::degres_depuis_e5(longitude_e5);
    if (c.nb <= 0 || !(lat >= -90.0 && lat <= 90.0) || !(lon >= -180.0 && lon <= 180.0)) {
        return;
    }
    const int ref = ref_dix(lat);
    if (ref < REF_MIN_DIX) {
        return;
    }
    const double ref_deg = static_cast<double>(ref) / 10.0;
    h.ref_dix = static_cast<std::int16_t>(ref);
    h.debut_s = c.debut_s;
    h.nb_quarts = c.nb * 4 + 1 < QUARTS_MAX ? c.nb * 4 + 1 : QUARTS_MAX;
    for (int k = 0; k < h.nb_quarts; ++k) {
        h.soleil_dix[k] = 0;
    }
    const double sin_lat = soleil::detail::sinus(lat * detail::RAD);
    const double cos_lat = soleil::detail::cosinus(lat * detail::RAD);

    // Le soleil, jour par jour : l'élévation sur le modèle d'un jour (déclinaison fixe à son midi solaire, angle horaire de 15° par
    // heure) ; le lever et le coucher du jour (ceux de la NOAA, ecran/soleil.hpp) donnent le midi solaire, donc l'équation du temps.
    h.nb_jours = c.nb_jours < JOURS_MAX ? c.nb_jours : JOURS_MAX;
    for (int j = 0; j < h.nb_jours; ++j) {
        const soleil::LeverCoucher &s = c.jours[j].soleil;
        const std::int64_t d = c.jours[j].debut_s;
        const heure::HeureLocale l = heure::en_heure_locale(d, fuseau);
        h.minuit_s[j] = d - static_cast<std::int64_t>(l.heure * 3600 + l.minute * 60 + l.seconde);
        h.midi_solaire_s[j] = 0;
        h.sommet_dix[j] = -1;
        if (s.situation != soleil::Situation::Normal || s.coucher_s <= s.lever_s) {
            continue;
        }
        const std::int64_t midi = (s.lever_s + s.coucher_s) / 2;
        h.midi_solaire_s[j] = midi;
        const soleil::detail::Astre a =
            soleil::detail::position_du_soleil(static_cast<double>(midi) / 86400.0 + 2440587.5);
        const double A = sin_lat * soleil::detail::sinus(a.declinaison);
        const double B = cos_lat * soleil::detail::cosinus(a.declinaison);
        const double haut = soleil::detail::arc_sinus(detail::borner_d(A + B, -1.0, 1.0)) / detail::RAD;
        h.sommet_dix[j] = static_cast<std::int16_t>(detail::borner(detail::arrondi(haut * 10.0), 0, 900));
        // les quarts d'heure strictement entre le lever et le coucher
        std::int64_t k0 = (s.lever_s - c.debut_s) / PAS_S + ((s.lever_s - c.debut_s) % PAS_S > 0 ? 1 : 0);
        if (s.lever_s - c.debut_s <= 0) {
            k0 = 0;
        }
        for (std::int64_t k = k0; k < h.nb_quarts; ++k) {
            const std::int64_t t = c.debut_s + k * PAS_S;
            if (t >= s.coucher_s) {
                break;
            }
            if (t <= s.lever_s) {
                continue;
            }
            const double H = static_cast<double>(t - midi) * (2.0 * detail::PI / 86400.0);
            const double el =
                soleil::detail::arc_sinus(detail::borner_d(A + B * soleil::detail::cosinus(H), -1.0, 1.0)) /
                detail::RAD;
            h.soleil_dix[k] =
                static_cast<std::int16_t>(el > 0.0 ? detail::borner(detail::arrondi(el * 10.0), 0, 900) : 0);
        }
    }

    // Les deux jours de référence, sur l'horloge du ciel : le 21 juin et le 21 décembre de l'année du ciel, minuit à minuit, avec le
    // décalage du fuseau au début du ciel (la carte : `c.offset`, un seul pour tout).
    {
        const heure::HeureLocale l = heure::en_heure_locale(c.debut_s, fuseau);
        const std::int64_t decalage = heure::detail::jours_depuis_epoch(l.an, l.mois, l.jour) * 86400 + l.heure * 3600 +
                                      l.minute * 60 + l.seconde - c.debut_s;
        const bool nord = lat >= 0.0;
        for (int saison = 0; saison < 2; ++saison) {
            const int mois = saison == 0 ? 6 : 12;
            const std::int64_t t0 = heure::detail::jours_depuis_epoch(l.an, mois, 21) * 86400 - decalage;
            std::int16_t *v = (saison == 0) == nord ? h.ref_haut_pm : h.ref_bas_pm;
            for (int k = 0; k < POINTS_REF; ++k) {
                const double el = soleil::hauteur_deg(t0 + static_cast<std::int64_t>(k) * PAS_S, lat, lon);
                v[k] = static_cast<std::int16_t>(
                    el > 0.0 ? detail::borner(detail::arrondi(el * 10.0 * 1000.0 / ref), 0, 1000) : 0);
            }
        }
    }

    // La Lune : un tableau par passage dont Vigie donne la hauteur au transit.
    h.nb_lune = c.nb_lune < visuel::PREV_LUNE_MAX ? c.nb_lune : visuel::PREV_LUNE_MAX;
    for (int i = 0; i < visuel::PREV_LUNE_MAX; ++i) {
        h.lune_connue[i] = false;
    }
    for (int i = 0; i < h.nb_lune; ++i) {
        const visuel::PassageLune &l = c.lune[i];
        if (l.hauteur_dix_deg == static_cast<std::int16_t>(visuel::INCONNU_DIX) || l.culmination_s <= l.lever_s ||
            l.coucher_s <= l.culmination_s) {
            continue;
        }
        const double alt = static_cast<double>(l.hauteur_dix_deg) / 10.0;
        h.lune_connue[i] = true;
        for (int j = 0; j < POINTS_LUNE; ++j) {
            const bool avant = j <= 16;
            const double demi =
                static_cast<double>(avant ? l.culmination_s - l.lever_s : l.coucher_s - l.culmination_s);
            const double k = avant ? 1.0 - static_cast<double>(j) / 16.0 : static_cast<double>(j - 16) / 16.0;
            const double v = hauteur_lune(alt, ref_deg, demi, k);
            h.lune_pm[i][j] = static_cast<std::int16_t>(detail::borner(detail::arrondi(v * 1000.0), 0, LUNE_MAX_PM));
        }
    }
    h.posee = true;
}

} // namespace ecran::ciel_hauteurs
