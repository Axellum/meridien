// Noyau pur : comment le ciel dessiné de l'accueil B montre la pluie et le vent (13/12/2026 : les réglages `sky_rain` et `sky_wind`
// de la carte Vigie de Home Assistant, vigie-api#275). La valeur 0 est celle par défaut : le voile bleu au pied du ciel, la bande
// teintée par la force du vent. C++17 standard, aucun include ESP-IDF ni LVGL.
#pragma once

#include <cstdint>

namespace ecran::ciel_choix {

// La pluie : un voile bleu lissé au pied du ciel, sous la courbe du soleil (ciel_frises::rideau_a) ; un ruban sous le ciel ; des
// colonnes bleues.
enum class Pluie : std::uint8_t { Voile = 0, Ruban, Colonnes };

// Le vent sous le ciel : une bande teintée par sa force, ou des pastilles de verre. La courbe et ses rafales de la carte (`line`)
// n'est pas reprise : sur la 7B, la frise n'a pas les 12 pixels qu'elle demande au-dessus des chiffres sans serrer la courbe des
// températures.
enum class Vent : std::uint8_t { Bande = 0, Pastilles };

// Le style des frises de l'accueil B, les heures comme les jours (27/12/2026 : le choix de l'appli Vigie, ADR-0054) : le ciel dessiné ;
// « Nuages », les icônes, les nuages par étage, la courbe, la lumière et la pluie ; « Classique », une tuile par heure et par jour,
// sans courbe.
enum class Style : std::uint8_t { Ciel = 0, Nuages, Classique };

} // namespace ecran::ciel_choix
