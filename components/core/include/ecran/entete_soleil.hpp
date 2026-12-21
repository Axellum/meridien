// Noyau pur : la TEINTE DES EN-TÊTES des cases des frises de l'accueil B, selon le soleil (13/12/2026, le style « ciel dessiné » de la
// carte Vigie de Home Assistant, vigie-api main 3ff1afa : `headGlass`, `hourSun`). C++17 standard, aucun include ESP-IDF ni LVGL,
// évaluable à la compilation (test/host/test_entete_soleil.cpp).
//
// Chaque heure et chaque jour a son en-tête : un verre sombre qui tire vers l'or avec la part du soleil possible (0 à 1000 ; 0 ou
// inconnue : le verre seul).
//   - Un jour : ses heures de soleil sur la durée du jour (la carte : sunshine_h / daylight). Inconnue sans l'une des deux.
//   - Une heure : par pas de 10 minutes où le soleil est levé (une heure de lever est à moitié éclairée au plus), la lumière prévue
//     sur celle d'un ciel clair, lue comme du soleil : rien sous 30 % (un ciel couvert laisse passer un tiers de la lumière), plein dès
//     80 %. La lumière de l'heure vaut pour ses six pas (la carte l'interpole entre les milieux des heures). Nulle quand le soleil
//     n'est levé à aucun pas ; inconnue quand il l'est et que la lumière ne l'est pas.
#pragma once

#include <cstdint>

#include "ecran/visuel_echelles.hpp"

namespace ecran::entete_soleil {

inline constexpr int INCONNUE = -1;
inline constexpr int PAS_S = 600;        // dix minutes
inline constexpr int PAS_PAR_HEURE = 6;  // six pas dans une heure
inline constexpr int RIEN_SOUS_PM = 300; // la lumière d'un ciel couvert : pas de soleil
inline constexpr int PLEIN_DES_PM = 800; // au-delà, un plein soleil

// Les deux verres des en-têtes (la carte : SKY.glass et SKY.sunGlass). L'en-tête est opaque : posé sur le ciel, il reste lisible. L'or
// de la version C des en-têtes (la carte Vigie de Home Assistant, vigie-api#404) : plus foncé qu'avant (0xA27A12), pour que le texte
// blanc s'y lise à 4,5:1 (test_visuel_themes.cpp).
struct Palette {
    std::uint32_t verre;        // sans soleil
    std::uint32_t verre_soleil; // au plein soleil
};
inline constexpr Palette kPalette = {0x22304A, 0x8A680F};

// Le soleil que dit une lumière rapportée à celle d'un ciel clair (millièmes) : 0 sous 30 %, 1000 dès 80 %, droit entre les deux.
// INCONNUE pour une lumière inconnue (négative).
constexpr int soleil_de_la_lumiere(int part_ciel_clair_pm) noexcept {
    if (part_ciel_clair_pm < 0) {
        return INCONNUE;
    }
    return visuel::borner((part_ciel_clair_pm - RIEN_SOUS_PM) * 1000 / (PLEIN_DES_PM - RIEN_SOUS_PM), 0, 1000);
}

// Les pas de dix minutes de l'heure qui commence à `debut_s` où le soleil est levé : `est_leve(t)` au milieu de chaque pas.
template <class EstLeve> constexpr int pas_leves(std::int64_t debut_s, EstLeve est_leve) noexcept {
    int n = 0;
    for (int j = 0; j < PAS_PAR_HEURE; ++j) {
        if (est_leve(debut_s + PAS_S / 2 + static_cast<std::int64_t>(j) * PAS_S)) {
            ++n;
        }
    }
    return n;
}

// La part de soleil d'une heure : `part_ciel_clair_pm` sa lumière sur celle d'un ciel clair (frises::ColonneHeure::soleil_pm),
// `leves` ses pas où le soleil est levé (pas_leves).
constexpr int part_heure_pm(int part_ciel_clair_pm, int leves) noexcept {
    if (leves <= 0) {
        return 0; // la nuit : le verre seul
    }
    const int s = soleil_de_la_lumiere(part_ciel_clair_pm);
    if (s == INCONNUE) {
        return INCONNUE;
    }
    return s * (leves < PAS_PAR_HEURE ? leves : PAS_PAR_HEURE) / PAS_PAR_HEURE;
}

// La part de soleil d'un jour : ses minutes de soleil sur la durée du jour (lever -> coucher).
constexpr int part_jour_pm(int ensoleillement_min, int duree_jour_min) noexcept {
    if (ensoleillement_min < 0 || duree_jour_min <= 0) {
        return INCONNUE;
    }
    return visuel::borner(static_cast<int>(static_cast<std::int64_t>(ensoleillement_min) * 1000 / duree_jour_min), 0,
                          1000);
}

// La teinte d'un en-tête pour une part de soleil (0 ou inconnue : le verre seul).
constexpr std::uint32_t teinte(const Palette &p, int part_pm) noexcept {
    if (part_pm <= 0) {
        return p.verre;
    }
    return visuel::en_hex(visuel::melanger(visuel::depuis_hex(p.verre), visuel::depuis_hex(p.verre_soleil), part_pm));
}

} // namespace ecran::entete_soleil
