// « Boîte noire » de la liaison entre le P4 et la dalle de la 7B, pour le « flash blanc » (docs/mesures/flash-blanc-7b.md). Binaire de
// mesure seulement (-DMERIDIEN_BOITE_NOIRE=ON), JAMAIS le binaire normal.
#pragma once

#include "lvgl.h"

namespace ecran {

// Quatre mille fois par seconde, sans rien ralentir de visible : où en est le balayage, quel tampon d'image il lit et de quelle clarté, les
// alarmes du pont et de l'hôte DSI, la broche de remise à zéro de la dalle. Une anomalie donne une ligne « ANOMALIE » datée ; une ligne
// « bilan » toutes les dix secondes prouve que la boîte vit. À appeler depuis app_main (même cœur que l'interruption de la dalle), une
// fois l'accueil créé, avec le verrou de l'affichage pris.
void boite_noire_demarrer(lv_display_t *affichage);

// Commande série « trou <µs> » (100 à 20000) : coupe les interruptions du cœur de la dalle pendant ce temps. C'est l'essai témoin : si la
// dalle fait alors le même flash blanc, une image manquée en est la cause possible. « priorite <0 à 15> » : priorité mémoire du DMA de
// l'image (0 au démarrage), le remède qu'ESPHome a pris le 01/11/2026. « tas_dalle <n> » et
// « tas_autre <n> » (1 à 1000) : parcourt n fois le tas de la PSRAM, sur le cœur de la dalle ou sur l'autre, et dit combien de temps cela
// prend. Rend vrai si la ligne était une de ces commandes.
bool boite_noire_lancer(const char *ligne);

} // namespace ecran
