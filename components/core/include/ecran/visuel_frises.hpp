// Noyau pur : les échelles COMMUNES des frises du nouvel accueil (esquisse B) et des pages 72 heures / 14 jours, reprises de
// l'appli Vigie Android (HomeStrips.kt, BoardPalette.kt) et des esquisses validées par Axel le 09/12/2026 (dessin.js : `rainH`,
// `radarCol`, `nuages`, `lumiere`, `glow`). Une SEULE place pour ces calculs : l'accueil et les pages les appellent, personne
// n'en garde une copie. Les couleurs restent des rôles des thèmes (visuel_themes.hpp : `radar`, `pluie_claire`, `lueur_*`,
// `texte_4`, `creux`) ; ici, seulement des hauteurs, des indices, des opacités et des mélanges. La température garde sa rampe
// (`couleur_temperature`, visuel_echelles.hpp, mêmes repères -10, 0, 12, 24, 36 °C que l'appli).
//
// C++17 standard, aucun include ESP-IDF ni LVGL, entiers seulement (sauf `ciel_clair_wm2`, qui prend une hauteur de soleil en degrés
// comme ecran/soleil.hpp) : évaluable à la compilation (test/host/test_visuel_frises.cpp).
// Les intensités de pluie sont en mm/h × 100 (centièmes), comme `Previsions` (visuel_previsions.hpp) ; un cumul horaire en
// centièmes de mm EST une intensité moyenne en centièmes de mm/h. Inconnu (négatif, INCONNU_DIX) : rien n'est dessiné.
#pragma once

#include <cstdint>

#include "ecran/soleil.hpp"
#include "ecran/visuel_echelles.hpp"
#include "ecran/visuel_previsions.hpp"
#include "ecran/visuel_themes.hpp"

namespace ecran::visuel {

// ---- pluie ----------------------------------------------------------------------------------------------------------

inline constexpr int PLUIE_VISIBLE_CENT = 10;  // 0,1 mm/h : en dessous, aucun bâtonnet
inline constexpr int PLUIE_BAS_CENT = 5;       // 0,05 mm/h : bas de l'échelle logarithmique
inline constexpr int PLUIE_HAUT_CENT = 3200;   // 32 mm/h : bâtonnet plein (au-delà aussi)
inline constexpr int HAUTEUR_PLUIE_MIN_PX = 3; // un bâtonnet visible n'est jamais plus court
inline constexpr int NB_PALIERS_RADAR = 8;     // = taille de ThemePrincipal::radar
// Paliers de couleur, `RAIN_SCALE` de l'appli : 0,1 0,5 1 2 4 8 16 32 mm/h.
inline constexpr int PALIERS_RADAR_CENT[NB_PALIERS_RADAR] = {10, 50, 100, 200, 400, 800, 1600, 3200};

namespace detail {

// 1000 × log2(x) pour x ≥ 1 (0 pour x ≤ 1) : exposant exact, mantisse interpolée sur 8 segments (écart < 0,003 en log2).
constexpr int log2_milli(std::uint32_t x) noexcept {
    if (x <= 1U)
        return 0;
    int e = 0;
    for (std::uint32_t t = x; t > 1U; t >>= 1U)
        ++e;
    constexpr int MANTISSE[9] = {0, 170, 322, 459, 585, 700, 807, 907, 1000}; // 1000 × log2(1 + k / 8)
    const std::uint64_t base = std::uint64_t{1} << e;
    const std::uint64_t pos = (x - base) * 8U;
    const int k = static_cast<int>(pos / base);
    const std::uint64_t reste = pos % base;
    const std::uint64_t pente = static_cast<std::uint64_t>(MANTISSE[k + 1] - MANTISSE[k]);
    return e * 1000 + MANTISSE[k] + static_cast<int>((pente * reste + base / 2U) / base);
}

} // namespace detail

constexpr bool pluie_visible(int cent_mm_h) noexcept { return cent_mm_h >= PLUIE_VISIBLE_CENT; }

// Hauteur d'un bâtonnet (px) dans une zone de `plein` px : échelle logarithmique de 0,05 à 32 mm/h, au moins 3 px s'il est
// visible (`rainH` de l'esquisse). 0 sous 0,1 mm/h ou inconnu.
constexpr int hauteur_pluie_px(int cent_mm_h, int plein) noexcept {
    if (!pluie_visible(cent_mm_h) || plein <= 0)
        return 0;
    const int bas = detail::log2_milli(PLUIE_BAS_CENT);
    const int haut = detail::log2_milli(PLUIE_HAUT_CENT);
    const int pm =
        borner((detail::log2_milli(static_cast<std::uint32_t>(cent_mm_h)) - bas) * 1000 / (haut - bas), 0, 1000);
    const int h = (plein * pm + 500) / 1000;
    const int mini = plein < HAUTEUR_PLUIE_MIN_PX ? plein : HAUTEUR_PLUIE_MIN_PX;
    return h < mini ? mini : h;
}

// Palier de couleur 0..7 d'une pluie visible (`radarCol`) ; 0 sous le premier palier (ne dessiner que si `pluie_visible`).
constexpr int indice_radar(int cent_mm_h) noexcept {
    int n = 0;
    for (const int palier : PALIERS_RADAR_CENT) {
        if (cent_mm_h >= palier)
            ++n;
    }
    return borner(n - 1, 0, NB_PALIERS_RADAR - 1);
}

constexpr std::uint32_t couleur_pluie(const ThemePrincipal &t, int cent_mm_h) noexcept {
    return t.radar[indice_radar(cent_mm_h)];
}

// ---- nuages : trois rangées de traits (hauts, moyens, bas), couleur `texte` -----------------------------------------------

inline constexpr int OPACITE_NUAGE_VIDE = 18; // 0,07 × 255 : une rangée sans nuage reste un rail à peine visible

// Opacité (0..255) d'un trait pour une couverture de `pct` % : 0,07 + 0,78 × pct / 100 de l'esquisse. 0 (rien) si inconnu
// (hors 0..100, PCT_INCONNU compris).
constexpr int opacite_nuage(int pct) noexcept {
    if (pct < 0 || pct > 100)
        return 0;
    return (17850 + pct * 1989 + 500) / 1000;
}

// La couverture TOTALE comme UNE couche de nuages (ADR-0033, point 12). Certaines sources (AROME Outre-mer) ne donnent que la couverture
// de tout le ciel, sans étages : plutôt que de dessiner un ciel clair, les écrans la posent comme une seule couche, sur la rangée du
// MILIEU (ni « haut » ni « bas » : on ne sait pas à quelle hauteur sont les nuages), nommée « nuages » tout court. Cette règle est ICI,
// une seule place pour la page 72 heures et pour la frise des heures de l'accueil.

// Vrai si au moins une des `nb` premières heures de `p` donne un étage de nuages (bas, moyens ou hauts) connu, c'est-à-dire entre 0 et 100.
// La fenêtre est alors « à étages » : seuls les étages sont dessinés, la couverture totale ne l'est jamais (aucun mélange de deux
// façons de dire la même chose, et aucune étiquette « moyens » posée sur ce qui est un total).
constexpr bool a_des_etages_de_nuages(const Previsions &p, int nb) noexcept {
    const int n = nb < p.nb_heures ? nb : p.nb_heures;
    for (int i = 0; i < n && i < PREV_HEURES_MAX; ++i) {
        const HeureFrise &h = p.heures[i];
        if ((h.nuages_bas_pct >= 0 && h.nuages_bas_pct <= 100) ||
            (h.nuages_moyens_pct >= 0 && h.nuages_moyens_pct <= 100) ||
            (h.nuages_hauts_pct >= 0 && h.nuages_hauts_pct <= 100))
            return true;
    }
    return false;
}

// La couverture (0..100) à poser comme couche unique pour l'heure `h`, ou INCONNU : la fenêtre a des étages (`a_etages`), ou la source ne
// donne pas la couverture totale de cette heure. Un 0 est une mesure (« ciel dégagé »), pas un manque.
constexpr int couche_de_nuages_pct(const HeureFrise &h, bool a_etages) noexcept {
    return !a_etages && h.nuages_total_pct >= 0 && h.nuages_total_pct <= 100 ? h.nuages_total_pct : INCONNU;
}

// ---- lumière : ligne pointillée gris -> or ---------------------------------------------------------------------------

// Hauteur de la ligne : part (‰) du rayonnement `wm2` sur le haut de l'échelle choisi par la frise (`haut_wm2` : le plus fort
// de la fenêtre ou une valeur fixe), bornée à 1080 ‰ comme l'esquisse (un pic dépasse un peu). INCONNU si l'un manque.
constexpr int part_lumiere_pm(int wm2, int haut_wm2) noexcept {
    if (wm2 < 0 || haut_wm2 <= 0)
        return INCONNU;
    return borner(static_cast<int>(static_cast<std::int64_t>(wm2) * 1000 / haut_wm2), 0, 1080);
}

// Poids de l'or (‰) dans la couleur d'un point : part^0,7 (le gris vire vite à l'or), table de 11 points interpolée.
constexpr int poids_or_lumiere_pm(int part_pm) noexcept {
    constexpr int PUISSANCE_07[11] = {0, 200, 324, 431, 527, 616, 699, 779, 855, 929, 1000}; // 1000 × (k / 10)^0,7
    const int p = borner(part_pm, 0, 1000);
    const int k = p / 100;
    if (k >= 10)
        return 1000;
    return PUISSANCE_07[k] + (PUISSANCE_07[k + 1] - PUISSANCE_07[k]) * (p - k * 100) / 100;
}

constexpr std::uint32_t couleur_lumiere(const ThemePrincipal &t, int part_pm) noexcept {
    return en_hex(melanger(depuis_hex(t.texte_4), depuis_hex(t.lueur_soleil), poids_or_lumiere_pm(part_pm)));
}

// ---- lueur d'une colonne (heure ou jour) -----------------------------------------------------------------------------

// Dégradé vertical posé derrière une colonne : `teinte` avec l'opacité `opa_haut` en haut, `opa_milieu` à 38 % de la hauteur
// et `opa_bas` en bas (`glow` de l'esquisse). De jour, gris -> or avec la part de soleil ; de nuit, bleu nuit.
struct Lueur {
    std::uint32_t teinte;
    std::uint8_t opa_haut;
    std::uint8_t opa_milieu;
    std::uint8_t opa_bas;
};

inline constexpr int LUEUR_MILIEU_PM = 380; // position de l'arrêt du milieu, ‰ de la hauteur

// `soleil_pm` : part de soleil 0..1000 (heure : lumière / ciel clair ; jour : ensoleillement / 8,5 h dans l'esquisse) ;
// inconnue (négative) : 300 ‰ comme l'esquisse. `renfort_pm` : 1000 normal, 1250 pour les colonnes des jours.
constexpr Lueur lueur(const ThemePrincipal &t, bool jour, int soleil_pm, int renfort_pm = 1000) noexcept {
    const int s = soleil_pm < 0 ? 300 : borner(soleil_pm, 0, 1000);
    const std::uint32_t teinte =
        jour ? en_hex(melanger(depuis_hex(t.lueur_nuage), depuis_hex(t.lueur_soleil), s)) : t.lueur_nuit;
    // a = (0,11 + 0,21 s) de jour, 0,16 de nuit, × renfort ; en millièmes d'opacité
    const int a = (jour ? 110 + 210 * s / 1000 : 160) * borner(renfort_pm, 0, 4000) / 1000;
    const int haut = a * 23 / 10 < 620 ? a * 23 / 10 : 620;
    const auto opa = [](int milliemes) {
        return static_cast<std::uint8_t>(borner((milliemes * 255 + 500) / 1000, 0, 255));
    };
    return {teinte, opa(haut), opa(a * 9 / 10), opa(30)};
}

// ---- ciel clair : la lumière qu'un ciel sans nuage laisserait passer ---------------------------------------------------

// Puissance (W/m²) d'un ciel clair pour un soleil à `hauteur_deg` au-dessus de l'horizon : modèle de Haurwitz,
// G = 1098 × μ × exp(-0,059 / μ), μ = sin(hauteur). exp(-0,059 / μ) ≈ 1 - x + x²/2 - x³/6 avec x = 0,059 / μ (écart sous 2 % dès
// 5°). Sous 5° la lumière est trop faible pour qu'une comparaison ait un sens : 0 (pas de ciel clair à comparer). Le soleil de
// `soleil::hauteur_deg` (ecran/soleil.hpp) donne la hauteur à l'endroit et à l'instant voulus.
constexpr int ciel_clair_wm2(double hauteur_deg) noexcept {
    if (hauteur_deg < 5.0) {
        return 0;
    }
    const double mu = soleil::detail::sinus(hauteur_deg * soleil::detail::RAD);
    const double x = 0.059 / mu;
    const double e = 1.0 - x + x * x / 2.0 - x * x * x / 6.0;
    return static_cast<int>(1098.0 * mu * e);
}

// Part (‰, 0..1000) du ciel clair que la lumière MESURÉE `lumiere_wm2` laisse passer : 1000 = grand soleil, 0 = nuit ou très
// couvert. INCONNU si la lumière est inconnue (négative) ou s'il n'y a pas de ciel clair à comparer (`ciel_clair_wm2` ≤ 0 : soleil
// bas ou couché) : jamais un 0 inventé. Un pic de lumière au-dessus du ciel clair (nuages qui réfléchissent) est borné à 1000.
constexpr int part_ciel_clair_pm(int lumiere_wm2, int ciel_clair) noexcept {
    if (lumiere_wm2 < 0 || ciel_clair <= 0) {
        return INCONNU;
    }
    return borner(static_cast<int>(static_cast<std::int64_t>(lumiere_wm2) * 1000 / ciel_clair), 0, 1000);
}

} // namespace ecran::visuel
