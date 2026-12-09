// Noyau pur : ce que la zone du bas de l'accueil devient quand le mode automatique ajoute quelque chose (ADR-0015 règles 1 et 2, ADR-0023) :
//   - la CARTE PLUIE (pluie dans moins de 60 min, hors épinglage) : elle recouvrait la carte des cinq jours. Plus choisie par l'écran
//     depuis l'ADR-0027, son contenu et son dessin sont retirés (ADR-0032) ; la composition `CartePluie` reste, ramenée à la normale
//     par l'écran ;
//   - le BANDEAU D'ALERTE AGRANDI (alerte orange ou rouge en vigueur) : une grande carte d'alerte (l'accueil B, ADR-0032, la pose à la
//     place des quatre tuiles et ne dessine plus la tuile de pluie ni la bande réduite des jours).
// Ce fichier calcule les rectangles de l'ancien accueil (en pixels de RÉFÉRENCE, comme `accueil::disposer`) ; le dessin est dans
// main/ui_principal*.cpp. C++17 standard, aucun include ESP-IDF ni LVGL, évaluable à la compilation (test_accueil_cartes.cpp,
// mutations_accueil_cartes.py).
//
// SI LES DEUX SONT VRAIS ENSEMBLE (alerte orange ou rouge ET pluie proche), la composition est celle de l'ALERTE : une alerte officielle ne
// cède jamais sa place, et la pluie reste dite par la petite tuile (« Pluie dans 12 min · 6,5 mm »). La pastille, elle, dit déjà l'alerte
// d'abord (ADR-0015). C'est un choix d'interface, signalé à Axel (ADR-0023, « À valider par Axel »), pas une règle de `decider()`.
//
// Les nombres de ce fichier (92 px de bande, 360 px de tuile, 16 px d'écart, neuf colonnes) sont CHOISIS par l'auteur d'après la
// description des esquisses `auto-pluie` et `auto-alerte` : ces images n'ont pas été retrouvées (ni dans le dépôt ni dans les notes de la
// session), donc rien n'a été mesuré dessus. Une proposition, jugée sur l'écran réel.
#pragma once

#include <cstddef>
#include <cstdint>

#include "ecran/accueil.hpp"
#include "ecran/accueil_pilote.hpp"
#include "ecran/visuel_vue.hpp"

namespace ecran::accueil {

// ---- la composition ----------------------------------------------------------------------------------------------------------------

enum class Composition : std::uint8_t {
    Normale,       // l'accueil d'avant : bandeau (pluie à gauche, alerte à droite) et cinq jours
    CartePluie,    // la carte pluie remplace les cinq jours
    AlerteAgrandie // la grande carte d'alerte, la tuile de pluie, les cinq jours en bande
};

// L'alerte passe avant la pluie : ensemble, c'est la composition de l'alerte (voir l'en-tête).
constexpr Composition composition_de(const Presentation &p) noexcept {
    if (p.bandeau_agrandi)
        return Composition::AlerteAgrandie;
    if (p.carte_pluie)
        return Composition::CartePluie;
    return Composition::Normale;
}

// ---- les rectangles -----------------------------------------------------------------------------------------------------------------

inline constexpr int ECART_CARTES = 16;   // entre la carte d'alerte, la tuile et la bande des jours
inline constexpr int BANDE_JOURS_H = 92;  // les cinq jours réduits à une bande : nom, icône, maximum
inline constexpr int TUILE_PLUIE_W = 360; // la tuile de pluie à droite de la carte d'alerte (paysage)
inline constexpr int TUILE_PLUIE_H = 88;  // la tuile de pluie sous la carte d'alerte (portrait)
inline constexpr int ALERTE_H_MIN =
    150; // sous cette hauteur la grande carte d'alerte n'a plus la place de ses trois lignes

struct ZonesAuto {
    Rect bandeau;              // la zone du bandeau (Z_BANDEAU) : vide (largeur 0) quand rien n'y est dit
    Rect bas;                  // la zone du bas (Z_SEMAINE) : les cinq jours, la carte pluie, ou la bande des jours
    Rect alerte;               // où l'alerte officielle est posée (l'objet `pastille`) : vide s'il n'y a pas d'alerte
    Rect tuile;                // la tuile de pluie de la composition d'alerte : vide s'il n'y a rien à dire de la pluie
    bool bas_en_bande = false; // `bas` est la bande réduite des cinq jours
    bool bas_en_carte_pluie = false;
};

namespace detail {

constexpr bool vide(const Rect &r) noexcept { return r.w <= 0 || r.h <= 0; }

} // namespace detail

// Les zones d'une composition. `w` x `h` : l'écran en pixels de référence (comme `disposer`). `alerte` : une alerte officielle (ou
// déduite de la météo) occupe le bandeau. `tuile` : la composition d'alerte a quelque chose à dire de la pluie (ou des données
// périmées) ; sinon la carte d'alerte prend toute la largeur. La composition NORMALE n'est pas calculée ici : c'est `disposer`, que
// l'écran garde tel quel (pixel pour pixel).
constexpr ZonesAuto disposer_auto(int w, int h, bool portrait, Composition composition, bool alerte,
                                  bool tuile) noexcept {
    ZonesAuto a;
    const Zones z = disposer(w, h, portrait);
    switch (composition) {
    case Composition::Normale:
        a.bandeau = z.bandeau;
        a.bas = z.jours;
        return a;
    case Composition::CartePluie:
        if (alerte) {
            // L'alerte garde sa bande, en pleine largeur : la pluie est dite par la carte, pas par la moitié gauche.
            a.bandeau = z.bandeau;
            a.alerte = z.bandeau;
            a.bas = z.jours;
        } else {
            // Rien dans le bandeau : la carte monte prendre sa place (une carte plus haute, jamais un trou).
            a.bas = {z.bandeau.x, z.bandeau.y, z.bandeau.w, z.jours.y + z.jours.h - z.bandeau.y};
        }
        a.bas_en_carte_pluie = true;
        return a;
    case Composition::AlerteAgrandie:
        break;
    }
    // La bande des cinq jours garde le bas de l'écran ; la carte d'alerte et la tuile se partagent ce qui est entre le haut de la zone
    // du bandeau et cette bande.
    const int bas_ecran = z.jours.y + z.jours.h;
    a.bas = {z.jours.x, bas_ecran - BANDE_JOURS_H, z.jours.w, BANDE_JOURS_H};
    a.bas_en_bande = true;
    const int haut = z.bandeau.y;
    const int zone_h = a.bas.y - ECART_CARTES - haut;
    a.bandeau = {z.bandeau.x, haut, z.bandeau.w, zone_h};
    if (!portrait) {
        const int alerte_w = tuile ? z.bandeau.w - TUILE_PLUIE_W - ECART_CARTES : z.bandeau.w;
        a.alerte = {z.bandeau.x, haut, alerte_w, zone_h};
        if (tuile)
            a.tuile = {z.bandeau.x + alerte_w + ECART_CARTES, haut, TUILE_PLUIE_W, zone_h};
    } else {
        const int alerte_h = tuile ? zone_h - TUILE_PLUIE_H - ECART_CARTES : zone_h;
        a.alerte = {z.bandeau.x, haut, z.bandeau.w, alerte_h};
        if (tuile)
            a.tuile = {z.bandeau.x, haut + alerte_h + ECART_CARTES, z.bandeau.w, TUILE_PLUIE_H};
    }
    return a;
}

} // namespace ecran::accueil
