// Ce qu'on dessine SOUS LE NUAGE d'un créneau sur les frises sans icônes (ADR-0037) : gouttes, points de bruine, flocons, grains de
// grêle, éclair, traits de brouillard. LVGL pur (aucun en-tête ESP-IDF), compilé tel quel par le banc de rendu du PC. Les règles
// (quoi dessiner, où poser les symboles) sont dans le noyau pur ecran/visuel_sous_nuage.hpp, testé sur l'hôte ; ici, seulement les
// formes et les couleurs du thème (aucune couleur en dur). Appelée par la fenêtre d'un jour (ui_jour.cpp, ADR-0038) et par les
// deux frises de l'accueil B (ui_frises.cpp, ADR-0039).
#pragma once

#include <cstdint>

#include "ecran/visuel_sous_nuage.hpp"
#include "ui_meteo_dessin.h"

namespace ecran::sous_nuage_ui {

// Dessine `signe` dans la zone (x, y, w, h) en pixels de l'écran : la zone sous le nuage, d'où rien ne dépasse. `k_pm` : la taille des
// symboles en millièmes de celle des esquisses (1000 : une goutte de 8 px de haut). `graine` : la même graine donne le même semis
// (une colonne se repeint à l'identique). Un signe vide ne dessine rien.
void dessiner(const dessin::Pinceau &pc, const sous_nuage::Signe &signe, int x, int y, int w, int h, int k_pm,
              std::uint32_t graine);

// Les symboles seuls, centrés en (cx, cy) : pour la légende des pages et la planche du banc de rendu.
void goutte(const dessin::Pinceau &pc, int cx, int cy, int k_pm);
void point(const dessin::Pinceau &pc, int cx, int cy, int k_pm);
void flocon(const dessin::Pinceau &pc, int cx, int cy, int k_pm);
void grain(const dessin::Pinceau &pc, int cx, int cy, int k_pm);
// `niveau` : celui de l'orage (1 possible, 2 probable, 3 fort), sa couleur (sous_nuage::teintes_eclair).
void eclair(const dessin::Pinceau &pc, int cx, int cy, int k_pm, int niveau = 2);

} // namespace ecran::sous_nuage_ui
