// Mire de gris du banc du « flash blanc » de la 7B (docs/mesures/mire-gris.md). Binaire de mesure seulement
// (-DMERIDIEN_MIRE_GRIS=ON), JAMAIS le binaire normal.
#pragma once

namespace ecran {

// Charge, par-dessus l'accueil, un écran qui ne porte que treize barres de gris et un carré blanc au coin haut-gauche (noyau :
// ecran/mire_gris.hpp). Tout le reste du firmware continue de tourner (Wi-Fi, requêtes, serveur web) : c'est ce qui fait flasher la
// carte, et ce que le film doit voir. À appeler avec le verrou de l'affichage pris, une fois l'accueil créé.
void mire_gris_afficher();

} // namespace ecran
