// La FENÊTRE D'UN JOUR (ADR-0038) : un toucher court sur une colonne de la frise des jours de l'accueil B ouvre le jour touché, dessiné de
// 0 à 24 h. C'est l'esquisse F1 retenue par Axel le 10/12/2026 (brouillons/meridien-refonte/ciel-frises, `fenetreJour(…, 'F1')`) :
//   - en tête : le jour et sa date (« Aujourd'hui · Jeudi 10 décembre »), le lieu, le bouton « Les 14 jours › » (la page de l'ADR-0034)
//     et la croix qui ferme ; un toucher hors de la carte ferme aussi ;
//   - le CIEL du jour, tramé comme celui de la page « 72 heures » (étoiles la nuit, teinte du jour, colonnes de lumière, soleil, nappes de
//     nuages nommées), le lever et le coucher écrits, la pluie sur l'horizon par pas de la source, le grain de la source écrit en haut ;
//   - sous l'horizon : la courbe des températures (une valeur toutes les 3 h), la lumière en aire dorée et ce qu'un ciel clair donnerait en
//     pointillé, les heures de soleil, le vent toutes les 3 h, l'axe des heures ; le passé d'aujourd'hui est estompé ;
//   - quatre tuiles : pluie, vent, soleil, min · max.
//
// RIEN N'EST RECOPIÉ : la composition du jour est dans le noyau (ecran/visuel_jour.hpp, testé sur les vraies réponses de Vigie), le ciel
// est celui de visuel_ciel72_trame.hpp, les échelles de la pluie et de la lumière celles de visuel_frises.hpp, la flèche de vent et le petit
// soleil ceux des frises (ui_frises.h), les primitives celles de ui_meteo_dessin.h. Couleurs : les rôles du thème du ciel (kThemeCiel) et de
// la palette du ciel (ciel72::kPalette) ; textes : la table de traduction.
//
// La fenêtre est un ÉCRAN À PART, comme les pages : la carte (28..996 x 20..580 sur 1024 x 600) sur une marge sombre. Pas de voile
// translucide sur l'accueil : celui de la roue a été retiré le 09/11/2026 parce qu'il mettait trop de temps à s'afficher (ADR-0038).
//
// LVGL PUR, comme ui_ciel72.h : ui_jour.cpp n'inclut aucun en-tête ESP-IDF ; le rendu PC (tools/rendu/scenes/scene_jour.cpp) le compile
// tel quel. La colle de l'appareil (écran à charger, minuteur, lieu, fuseau, heure) est dans ui_jour_ouvrir.cpp. L'état (le jour composé,
// la `Previsions` de travail du composeur, le tampon du ciel) vit en PSRAM le temps de l'ouverture ; rien de gros sur une pile.
#pragma once

#include <cstddef>
#include <cstdint>

#include "ecran/heure_lieu.hpp"
#include "ecran/visuel_previsions.hpp"
#include "lvgl.h"

namespace ecran {

struct ContexteJour {
    lv_obj_t *racine = nullptr;        // l'écran LVGL (vide) qui reçoit la fenêtre, de la taille de l'écran
    const std::uint8_t *ttf = nullptr; // Roboto Bold embarquée (main/assets/roboto_700.ttf)
    std::size_t ttf_taille = 0;
    int32_t largeur = 0; // taille LOGIQUE de l'écran (rotation comprise)
    int32_t hauteur = 0;
    void (*fermer)() = nullptr;        // la croix et un toucher hors de la carte ; peut être nul (rendu PC)
    void (*vers_14_jours)() = nullptr; // « Les 14 jours › » ; peut être nul (rendu PC)
};

// Ce que la fenêtre montre. Tout est lu à chaque mise à jour ; rien n'est gardé par pointeur au-delà de l'appel.
struct DonneesJour {
    const visuel::Previsions *previsions = nullptr;
    const heure::Fuseau *fuseau = nullptr; // nul : heure UTC
    std::int32_t latitude_e5 = 0;          // le lieu, degrés × 100 000 : lever, coucher, ciel clair
    std::int32_t longitude_e5 = 0;
    const char *lieu = "";
    std::int64_t maintenant_s = 0; // instant UTC ; 0 : l'heure n'est pas sûre (aucun jour n'est « aujourd'hui »)
    // LE JOUR MONTRÉ : son minuit local (Previsions::jours[].date_s), retrouvé à chaque réponse
    std::int64_t date_s = 0;
};

// Construit la fenêtre sur `ctx.racine`. Rend faux si une police n'a pas pu être créée, si la mémoire manque ou si le contexte est
// incomplet. L'état est libéré tout seul quand `ctx.racine` est supprimé (LV_EVENT_DELETE).
bool ui_jour_creer(const ContexteJour &ctx, const DonneesJour &donnees);

// Met à jour la fenêtre montrée (la dernière créée) : le jour n'est recomposé que si les prévisions (leur version), le lieu ou le fuseau
// ont changé ; la minute ne redessine que l'estompe du passé d'aujourd'hui. Rend faux si le jour n'est plus dans les prévisions (la colle
// ferme alors la fenêtre : jamais un autre jour à sa place). Sans fenêtre ouverte : vrai, sans effet. Tâche LVGL, verrou pris.
bool ui_jour_mettre_a_jour(const DonneesJour &donnees);

} // namespace ecran

// Ouvre la fenêtre du jour `jour` (indice dans `previsions->jours`) par-dessus l'écran actif : la construit, la charge d'un coup et lance
// un minuteur de mise à jour (500 ms). Sans prévisions ou sans ce jour, ouvre la page « 14 jours » à la place (elle sait dire « Météo
// indisponible »). `previsions` doit rester valide tant que la fenêtre est ouverte : c'est la série publiée par le client météo, en PSRAM.
// Sans effet si une fenêtre est déjà ouverte. L'accueil l'appelle au toucher court d'une colonne de la frise des jours. Tâche LVGL, verrou
// pris. Hors de `ecran`, comme ui_jours14_ouvrir() : défini dans ui_jour_ouvrir.cpp (colle du firmware).
void ui_jour_ouvrir(const ecran::visuel::Previsions *previsions, int jour);

// Referme la fenêtre : l'écran qui était actif à l'ouverture revient d'un coup, le minuteur s'arrête, la fenêtre est supprimée. Sans effet si
// elle n'est pas ouverte. C'est ce que font la croix et un toucher hors de la carte.
void ui_jour_fermer();
