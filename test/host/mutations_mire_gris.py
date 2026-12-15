"""Mutations de la mire de gris du banc du « flash blanc » de la 7B (components/core/include/ecran/mire_gris.hpp, 15/12/2026), lues par
lancer.py --mutations.

Même format que MUTATIONS_ENTETE_SOLEIL : (fichier du noyau, texte exact à remplacer — il doit apparaître UNE fois —, remplacement, test qui
doit échouer, nom de la fonction de test qui doit être citée, ce que la mutation simule). Une mutation « non détectée » ou « détectée par
autre chose » fait échouer le lanceur.

Chaque mutation casse UNE règle de la mire : l'ordre des niveaux, deux niveaux qui se confondent sur la dalle, un gris qui n'est plus pur
en RGB565, la dernière barre qui ne prend plus le reste, le haut laissé de côté, le jeu entre deux barres, le carré du repère, le vert à six
bits, un canal oublié. Choisies à la main : elles ne disent pas que « tout » est testé, seulement que ces règles-là le sont.
"""

T = "test_mire_gris.cpp"
M = "mire_gris.hpp"

MUTATIONS_MIRE_GRIS = [
    (M, "48, 64, 96, 128", "48, 96, 64, 128", T, "les_niveaux_montent_du_noir_au_blanc",
     "deux barres échangées : la mire ne monte plus du noir au blanc"),
    (M, "{0, 8, 16,", "{0, 4, 16,", T, "deux_niveaux_voisins_restent_distincts_en_rgb565",
     "le noir et la barre voisine tombent sur la même valeur de la dalle"),
    (M, "32, 48,", "32, 47,", T, "chaque_gris_est_un_gris_pur_en_rgb565_sauf_le_blanc",
     "un niveau qui n'est pas un multiple de 8 sort teinté sur la dalle"),
    (M, "return i >= NB_BARRES - 1 ? largeur_ecran : (i + 1) * largeur_barre(largeur_ecran);",
     "return (i + 1) * largeur_barre(largeur_ecran);", T, "les_barres_couvrent_l_ecran_sans_trou_ni_recouvrement",
     "la dernière barre ne prend plus le reste : une bande de l'écran reste sans barre"),
    (M, "inline constexpr int MARGE_HAUT_PCT = 15;", "inline constexpr int MARGE_HAUT_PCT = 5;", T,
     "la_zone_de_mesure_evite_le_carre_du_repere", "la zone de mesure du noir mord sur le carré blanc du repère"),
    (M, "inline constexpr int MARGE_COTE_PCT = 20;", "inline constexpr int MARGE_COTE_PCT = 0;", T,
     "une_zone_de_mesure_reste_dans_sa_barre_a_l_ecart_du_bord", "deux zones voisines se touchent : le film déborde d'une barre sur l'autre"),
    (M, "inline constexpr int COTE_REPERE = 48;", "inline constexpr int COTE_REPERE = 100;", T,
     "le_carre_du_repere_tient_dans_la_barre_noire", "le carré du repère déborde sur la barre voisine"),
    (M, "const int g = (niveau >> 2) << 2;", "const int g = (niveau >> 3) << 3;", T,
     "chaque_gris_est_un_gris_pur_en_rgb565_sauf_le_blanc", "le vert est compté sur cinq bits : l'écart de teinte du blanc disparaît"),
    (M, "return (n << 16) | (n << 8) | n;", "return (n << 16) | (n << 8);", T,
     "la_couleur_d_une_barre_a_trois_canaux_egaux", "le bleu d'une barre est oublié : un gris jaune"),
]
