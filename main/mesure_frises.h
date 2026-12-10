// Commande série « frises » : ce que coûte un mouvement des frises de l'accueil B sur la carte, avant de choisir comment les faire
// glisser au doigt (redessiner la frise à chaque mouvement, ou déplacer un calque déjà dessiné). Le banc du PC ne le dit pas.
#pragma once

namespace ecran {

// Lance la mesure dans la tâche LVGL (elle dure quelques secondes ; l'écran montre les frises qui glissent, des formes en double
// et un motif d'essai pendant ce temps, puis il est repeint). Les résultats sortent dans le journal, lignes « FRISES … ». Les
// frises reviennent à leur décalage de départ (ligne « glisse decalage avant=… apres=… »).
void mesure_frises_lancer();

// Commandes série « glisse_a » et « glisse_b » : l'échelle des températures du calque du glissé (ADR-0035), basculée à chaud dans la
// tâche LVGL ('A' : tout dans la bande, une échelle pour toute la bande ; 'B' : l'échelle dessinée en direct par-dessus la bande).
// Ligne « GLISSE mode=… » dans le journal. Pas gardé : au démarrage, B.
void glisse_mode_lancer(char mode);

} // namespace ecran
