// Page « 14 jours » (ADR-0034) : quatorze colonnes de jours pleine page, la frise des jours de l'accueil B (ADR-0032) sur toute la largeur.
// Chaque colonne : le nom du jour, l'icône, les nuages par tranches de 3 h, la maximale et la minimale reliées d'un jour à l'autre (la
// bande entre les deux courbes), la ligne de la lumière et les heures de soleil, les bâtonnets de pluie (un par deux heures), le cumul et le
// vent ; le fond d'un jour de soleil est doré. C'est le choix d'Axel (esquisse D2 du 09/12/2026 : « 14 jours = on garde l'actuel »).
// En-tête : « ‹ Accueil », « 14 jours », « <lieu> · <heure> », comme la page « 72 heures ». Rien ne se règle ici ; aucune animation.
//
// RIEN N'EST COPIÉ de l'accueil : les colonnes viennent du noyau (ecran/accueil_frises.hpp, colonnes_jours), leur dessin des briques des
// frises (ui_frises.h : formes_jours, dessiner_jours, voile_entre, nommer_jours, l'en-tête des pages), avec les rangées de l'esquisse D2
// (RANGS_JOURS_PAGE). Les prévisions sont celles que l'accueil affiche (ecran::visuel::Previsions) : 14 jours de Vigie, 7 du repli
// d'Open-Meteo (le titre dit alors « 7 jours »), aucun : « Météo indisponible », jamais un jour inventé.
//
// LVGL PUR, comme ui_ciel72.h : ui_jours14.cpp n'inclut aucun en-tête ESP-IDF, FreeRTOS ni journal ; le rendu PC (tools/rendu) le compile
// tel quel. La colle de l'appareil (lieu, heure, fuseau, minuteur, écran à charger et à rendre) est dans ui_jours14_ouvrir.cpp.
//
// Deux objets LVGL sous l'écran : le fond (qui dessine tout dans LV_EVENT_DRAW_MAIN) et la zone tactile de « ‹ Accueil ». L'état de la page
// (colonnes, formes, voile) vit en PSRAM le temps de l'ouverture (lv_malloc va en PSRAM : lvgl_memoire.cpp) ; rien de gros sur une pile.
// Faite pour un écran en paysage (1280 x 720 du Tab5, 1024 x 600 de la 7B).
#pragma once

#include <cstddef>
#include <cstdint>

#include "ecran/heure_lieu.hpp"
#include "ecran/visuel_previsions.hpp"
#include "lvgl.h"

namespace ecran {

struct ContexteJours14 {
    lv_obj_t *racine = nullptr;        // l'écran LVGL (vide) qui reçoit la page, de la taille de l'écran
    const std::uint8_t *ttf = nullptr; // Roboto Bold embarquée (main/assets/roboto_700.ttf)
    std::size_t ttf_taille = 0;
    int32_t largeur = 0; // taille LOGIQUE de l'écran (rotation comprise)
    int32_t hauteur = 0;
    void (*fermer)() = nullptr; // « ‹ Accueil » : rend la main à l'écran d'avant ; peut être nul (rendu PC)
};

// Ce que la page montre. Tout est lu à chaque mise à jour ; rien n'est gardé par pointeur au-delà de l'appel (la page copie le fuseau, le
// nom du lieu et les colonnes composées).
struct DonneesJours14 {
    const visuel::Previsions *previsions = nullptr; // nul ou sans jours : « Météo indisponible »
    const heure::Fuseau *fuseau = nullptr;          // nul : heure UTC
    std::int32_t latitude_e5 =
        0; // le lieu, degrés × 100 000 : durée du jour (fond doré) et sommet de la ligne de lumière
    std::int32_t longitude_e5 = 0;
    const char *lieu = "";         // nom affiché en haut à droite
    std::int64_t maintenant_s = 0; // instant UTC ; 0 : l'heure n'est pas sûre (ni heure affichée, ni « Auj. »)
};

// Construit la page sur `ctx.racine`. Rend faux si une police n'a pas pu être créée, si la mémoire manque ou si le contexte est incomplet.
// L'état de la page est libéré tout seul quand `ctx.racine` est supprimé (LV_EVENT_DELETE).
bool ui_jours14_creer(const ContexteJours14 &ctx, const DonneesJours14 &donnees);

// Met à jour la page montrée (la dernière créée) : les colonnes ne sont recomposées que si les prévisions (leur version), le lieu, le
// fuseau ou le jour ont changé ; la minute ne redessine que l'en-tête. Sans effet si aucune page n'est ouverte. Tâche LVGL, verrou pris.
void ui_jours14_mettre_a_jour(const DonneesJours14 &donnees);

} // namespace ecran

// Ouvre la page « 14 jours » par-dessus l'écran actif : la construit, la charge d'un coup et lance un minuteur de mise à jour (500 ms).
// `previsions` doit rester valide (et ne bouger que dans la tâche LVGL) tant que la page est ouverte : c'est la série publiée par le client
// météo, en PSRAM. Sans effet si la page est déjà ouverte. L'accueil l'appelle au toucher de la frise des jours. Tâche LVGL, verrou pris.
// Hors de `ecran`, comme ui_ciel72_ouvrir() : défini dans ui_jours14_ouvrir.cpp (colle du firmware).
void ui_jours14_ouvrir(const ecran::visuel::Previsions *previsions);

// Referme la page : l'écran qui était actif à l'ouverture revient d'un coup, le minuteur s'arrête, la page est supprimée. Sans effet si
// elle n'est pas ouverte. C'est aussi ce que fait « ‹ Accueil ».
void ui_jours14_fermer();
