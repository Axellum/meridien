// Noyau pur : la position qui quitte l'écran (ADR-0047). C++17 standard, aucun include ESP-IDF, pas de flottant : les coordonnées
// arrivent en centaines de millièmes de degré (« e5 » : 45,92370 ° = 4592370).
//
// L'écran connaît la position de la ville choisie au mètre et la garde pour lui : le lever et le coucher du soleil se calculent ici, à
// cette position. Ce qui part sur le réseau :
//   - vers Vigie (la météo `/v1/point`, les alertes `/v1/vigilances`, les normales `/v1/climate/normals`) : le NŒUD le plus proche de
//     la grille de 0,05 ° (environ 5 km), celui de la prévision de Vigie, comme le fait le site de Vigie ; et `cell=0.05` sur
//     `/v1/point`, la seule de ces routes qui le connaisse (ADR 0092 de vigie-api : avec `cell`, l'API refuse toute position qui n'est
//     pas un nœud, au lieu de la lire). Sans `forecast_grid`, la prévision de Vigie est déjà celle de cette maille ; seuls le radar de
//     l'heure, le court terme, l'air et les dangers proches étaient lus au lieu exact.
//   - vers les tiers (Open-Meteo, MET Norway, le NWS) : deux décimales (environ 1 km). MET Norway en accepte quatre au plus ; le NWS
//     répond sans redirection à deux (`/points/39.70,-105.00`, HTTP 200, relevé le 21/12/2026).
// Deux lieux de la même maille donnent donc exactement les mêmes adresses (test_position_envoyee.cpp). Les journaux série n'écrivent
// plus aucune coordonnée.
//
// Arrondi : au multiple le plus proche, la moitié loin de zéro. Seul un lieu à mi-chemin exact de deux nœuds en dépend.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ecran::position_envoyee {

inline constexpr std::int32_t NOEUD_VIGIE_E5 = 5000; // 0,05 °, la grille de prévision de Vigie
inline constexpr std::int32_t PAS_TIERS_E5 = 1000;   // 0,01 °, deux décimales
// La valeur de `cell` (ADR 0092 de vigie-api) : la largeur de NOEUD_VIGIE_E5 en degrés, l'une des deux que l'API accepte.
inline constexpr std::string_view CELLULE_VIGIE = "0.05";

// Plus longs textes écrits par `ecrire_centiemes` : « -90.00 » et « -180.00 ».
inline constexpr std::size_t LATITUDE_TEXTE_MAX = 6;
inline constexpr std::size_t LONGITUDE_TEXTE_MAX = 7;

// Le multiple de `pas` (e5, > 0) le plus proche de `v` (e5), la moitié loin de zéro.
constexpr std::int32_t arrondir_e5(std::int32_t v, std::int32_t pas) noexcept {
    const std::int64_t a = v < 0 ? -static_cast<std::int64_t>(v) : v;
    const std::int64_t r = (a + pas / 2) / pas * pas;
    return static_cast<std::int32_t>(v < 0 ? -r : r);
}

// La coordonnée du nœud de Vigie le plus proche (e5).
constexpr std::int32_t noeud_vigie_e5(std::int32_t v) noexcept { return arrondir_e5(v, NOEUD_VIGIE_E5); }

// La coordonnée envoyée à un tiers (e5, un multiple de PAS_TIERS_E5).
constexpr std::int32_t pour_tiers_e5(std::int32_t v) noexcept { return arrondir_e5(v, PAS_TIERS_E5); }

// Écrit `v` (e5) arrondi au centième de degré : « 45.75 », « -33.87 », « 0.00 » (jamais « -0.00 »). Un nœud de Vigie, multiple de
// 0,05 °, s'écrit donc exactement. `s` a une méthode `car(char)` : les `Sortie` des requêtes.
template <class Sortie> constexpr void ecrire_centiemes(Sortie &s, std::int32_t v) noexcept {
    std::int64_t c = pour_tiers_e5(v) / PAS_TIERS_E5; // en centièmes de degré
    if (c < 0) {
        s.car('-');
        c = -c;
    }
    char chiffres[4] = {};
    int nb = 0;
    std::int64_t entier = c / 100;
    do {
        chiffres[nb++] = static_cast<char>('0' + entier % 10);
        entier /= 10;
    } while (entier > 0);
    while (nb > 0)
        s.car(chiffres[--nb]);
    s.car('.');
    s.car(static_cast<char>('0' + (c % 100) / 10));
    s.car(static_cast<char>('0' + c % 10));
}

} // namespace ecran::position_envoyee
