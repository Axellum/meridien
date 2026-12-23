"""Mutations de la pause des longs calculs de l'affichage (souffle.hpp), lues par lancer.py --mutations (même format que MUTATIONS)."""

T = "test_souffle.cpp"
H = "souffle.hpp"

MUTATIONS_SOUFFLE = [
    (H, "PERIODE_MS = 200;", "PERIODE_MS = 5000;", T, "un_dessin_de_dix_secondes_ne_garde_jamais_le_coeur_plus_de_202_ms",
     "la pause n'arrive qu'au bout de 5 s, quand le chien de garde a déjà parlé"),
    (H, "dernier_ms = maintenant_ms;", "", T, "pas_de_pause_avant_200_ms", "l'instant de la pause n'est pas noté : une pause à chaque colonne"),
    (H, "maintenant_ms - dernier_ms < PERIODE_MS", "maintenant_ms < dernier_ms + PERIODE_MS", T,
     "le_compteur_repasse_par_zero_sans_trou", "la comparaison se trompe quand le compteur repasse par zéro"),
]
