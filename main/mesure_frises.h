// Commande série « frises » : ce que coûte un mouvement des frises de l'accueil B sur la carte, avant de choisir comment les faire
// glisser au doigt (redessiner la frise à chaque mouvement, ou déplacer un calque déjà dessiné). Le banc du PC ne le dit pas.
#pragma once

namespace ecran {

// Lance la mesure dans la tâche LVGL (elle dure quelques secondes ; l'écran montre les frises qui glissent, des formes en double
// et un motif d'essai pendant ce temps, puis il est repeint). Les résultats sortent dans le journal, lignes « FRISES … ». Les
// frises reviennent à leur décalage de départ (ligne « glisse decalage avant=… apres=… »).
void mesure_frises_lancer();

} // namespace ecran
