// Page « 72 heures » : trois jours de météo heure par heure, dessinés comme un CIEL (ADR-0033). Un seul ciel continu, de gauche à droite :
// son fond passe de la nuit au jour selon la lumière, la courbe dorée du soleil (une petite parabole) monte et descend chaque jour entre son
// lever et son coucher puis creuse un peu sous l'horizon la nuit (pointillé bleu), trois nappes de nuages (hauts, moyens, bas) s'épaississent
// avec la couverture ; sous l'horizon, la température, la lumière, la pluie (des barres posées sur une ligne de base en bas, longueur et couleur
// disent l'intensité), le vent et l'heure, toutes les trois heures, sur la teinte du jour ou de la nuit qui descend jusqu'en bas de la page.
// C'est le choix d'Axel (esquisse D1a du 09/12/2026, corrigée le même jour : ciel tassé, soleil bas, pluie en bas) ; les calculs sont dans le noyau pur (ecran/visuel_ciel72.hpp : la composition ; ecran/visuel_ciel72_trame.hpp :
// le tampon du ciel), testés sur le PC. Rien ne se règle ici : un seul geste, « ‹ Accueil » en haut à gauche. Aucune animation.
//
// LVGL PUR, comme ui_details.h : ui_ciel72.cpp n'inclut aucun en-tête ESP-IDF, FreeRTOS ni journal ; le rendu PC (tools/rendu) le compile
// tel quel. Il reçoit les prévisions (ecran::visuel::Previsions, le contrat du nouvel accueil), le lieu, le fuseau et l'heure. Le
// branchement sur l'appareil (lecture du lieu, de l'heure, minuteur, écran à charger et à rendre) est dans ui_ciel72_ouvrir.cpp.
//
// Deux objets LVGL en tout, sous l'écran : le fond (qui dessine TOUT dans LV_EVENT_DRAW_MAIN : le ciel est une image calculée une fois par
// série de prévisions, le reste des formes et des textes) et le bouton de retour. L'état de la page vit en PSRAM le temps de l'ouverture
// (LVGL alloue en PSRAM, lvgl_memoire.cpp), l'image du ciel aussi (≈ 1,6 Mo à 1280 x 720, 1,1 Mo à 1024 x 600 : elle va jusqu'en bas de la carte) ; seuls les pointeurs des polices restent en RAM
// interne entre deux ouvertures. Faite pour un écran en paysage (1280 x 720 du Tab5, 1024 x 600 de la 7B).
#pragma once

#include <cstddef>
#include <cstdint>

#include "ecran/heure_lieu.hpp"
#include "ecran/visuel_previsions.hpp"
#include "lvgl.h"

namespace ecran {

struct ContexteCiel72 {
    lv_obj_t *racine = nullptr;        // l'écran LVGL (vide) qui reçoit la page, de la taille de l'écran
    const std::uint8_t *ttf = nullptr; // Roboto Bold embarquée (main/assets/roboto_700.ttf)
    std::size_t ttf_taille = 0;
    int32_t largeur = 0; // taille LOGIQUE de l'écran (rotation comprise)
    int32_t hauteur = 0;
    void (*fermer)() = nullptr; // « ‹ Accueil » : rend la main à l'écran d'avant ; peut être nul (rendu PC)
};

// Ce que la page montre. Tout est lu à chaque mise à jour : rien n'est gardé par pointeur au-delà de l'appel (la page copie le fuseau, le nom
// du lieu et la série composée), sauf `previsions` qui n'est lu que pendant l'appel.
struct DonneesCiel72 {
    const visuel::Previsions *previsions =
        nullptr;                           // nul ou sans heures : « Météo indisponible », jamais un ciel inventé
    const heure::Fuseau *fuseau = nullptr; // nul : heure UTC
    std::int32_t latitude_e5 = 0; // le lieu, degrés × 100 000 (nord et est positifs) : lever et coucher du soleil
    std::int32_t longitude_e5 = 0;
    const char *lieu = "";         // nom affiché en haut à droite
    std::int64_t maintenant_s = 0; // instant UTC ; 0 : l'heure n'est pas sûre, elle n'est pas affichée
};

// Construit la page sur `ctx.racine`. Rend faux si une police n'a pas pu être créée, si la mémoire manque ou si le contexte est incomplet.
// L'état de la page est libéré tout seul quand `ctx.racine` est supprimé (LV_EVENT_DELETE).
bool ui_ciel72_creer(const ContexteCiel72 &ctx, const DonneesCiel72 &donnees);

// Met à jour la page montrée (la dernière créée) : le ciel n'est recalculé que si la série de prévisions (sa version), le lieu ou le fuseau
// ont changé ; la minute et la langue ne redessinent que les textes. Sans effet si aucune page n'est ouverte. À appeler dans la tâche LVGL,
// verrou pris.
void ui_ciel72_mettre_a_jour(const DonneesCiel72 &donnees);

} // namespace ecran

// Ouvre la page « 72 heures » par-dessus l'écran actif : construit la page, la charge d'un coup et lance un minuteur de mise à jour (500 ms).
// `previsions` doit rester valide (et ne bouger que dans la tâche LVGL) tant que la page est ouverte : c'est la série publiée par le client
// météo, en PSRAM. Sans effet si la page est déjà ouverte. L'accueil l'appelle au toucher de la frise des heures. À appeler dans la tâche LVGL,
// verrou pris. Hors de `ecran`, comme ui_details_ouvrir() : défini dans ui_ciel72_ouvrir.cpp (colle du firmware), jamais compilé par le rendu PC.
void ui_ciel72_ouvrir(const ecran::visuel::Previsions *previsions);

// Referme la page : l'écran qui était actif à l'ouverture revient d'un coup, le minuteur s'arrête, la page est supprimée. Sans effet si elle
// n'est pas ouverte. C'est aussi ce que fait « ‹ Accueil ».
void ui_ciel72_fermer();
