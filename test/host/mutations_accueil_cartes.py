"""Mutations des cartes du mode automatique de l'accueil (components/core/include/ecran/accueil_cartes.hpp), lues par lancer.py --mutations.

Même format que MUTATIONS_ACCUEIL_AUTO : (fichier du noyau, texte exact à remplacer — il doit apparaître UNE fois —, remplacement, test qui
doit échouer, nom de la fonction de test qui doit être citée, ce que la mutation simule). Une mutation « non détectée » ou « détectée par
autre chose » fait échouer le lanceur.

Chaque mutation casse UNE règle écrite dans l'en-tête et l'ADR-0023 : un rectangle d'une composition (position, taille, écart), le choix de
la composition. (Le contenu et le dessin de la carte pluie sont retirés, ADR-0032 : leurs mutations aussi.)
Choisies à la main : elles ne disent pas que « tout » est testé, seulement que ces règles-là le sont.

"""

T = "test_accueil_cartes.cpp"
A = "accueil_cartes.hpp"

MUTATIONS_ACCUEIL_CARTES = [
    # --- les constantes ---
    (A, "ECART_CARTES = 16;", "ECART_CARTES = 12;", T, "les_constantes_des_cartes", "l'écart entre les cartes passe à 12 px"),
    (A, "BANDE_JOURS_H = 92;", "BANDE_JOURS_H = 80;", T, "les_constantes_des_cartes", "la bande des cinq jours perd 12 px"),
    (A, "TUILE_PLUIE_W = 360;", "TUILE_PLUIE_W = 300;", T, "les_constantes_des_cartes", "la tuile de pluie perd 60 px de large"),
    (A, "TUILE_PLUIE_H = 88;", "TUILE_PLUIE_H = 70;", T, "les_constantes_des_cartes", "la tuile de pluie (portrait) perd 18 px de haut"),
    # clang-format met la valeur sur la ligne d'après (`ALERTE_H_MIN =` / `    150; // …`) : on ne mute que la ligne de la valeur.
    (A, "    150; // sous cette hauteur", "    100; // sous cette hauteur", T, "les_constantes_des_cartes", "la carte d'alerte peut descendre à 100 px"),

    # --- la composition ---
    (A, "    if (p.bandeau_agrandi)\n        return Composition::AlerteAgrandie;\n    if (p.carte_pluie)\n        return Composition::CartePluie;",
     "    if (p.carte_pluie)\n        return Composition::CartePluie;\n    if (p.bandeau_agrandi)\n        return Composition::AlerteAgrandie;",
     T, "l_alerte_passe_avant_la_pluie_dans_la_composition", "la pluie prend la place de l'alerte officielle"),
    (A, "    if (p.carte_pluie)\n        return Composition::CartePluie;", "    if (false)\n        return Composition::CartePluie;",
     T, "l_alerte_passe_avant_la_pluie_dans_la_composition", "la carte pluie n'est jamais choisie"),

    # --- la composition normale et la carte pluie ---
    (A, "        a.bandeau = z.bandeau;\n        a.bas = z.jours;\n        return a;",
     "        a.bandeau = z.bandeau;\n        a.bas = z.heures;\n        return a;",
     T, "la_composition_normale_est_l_accueil_d_avant_pixel_pour_pixel", "la composition normale ne rend plus l'accueil d'avant"),
    (A, "z.jours.y + z.jours.h - z.bandeau.y}", "z.jours.h}",
     T, "la_carte_pluie_sans_alerte_monte_prendre_la_place_du_bandeau", "la carte pluie sans alerte laisse un trou à la place du bandeau"),
    (A, "            a.alerte = z.bandeau;", "            a.alerte = Rect{};",
     T, "la_carte_pluie_avec_alerte_garde_le_bandeau_et_prend_la_place_des_jours", "la carte pluie efface l'alerte officielle"),
    (A, "        a.bas_en_carte_pluie = true;", "        a.bas_en_carte_pluie = false;",
     T, "la_carte_pluie_sans_alerte_monte_prendre_la_place_du_bandeau", "la zone du bas ne sait pas qu'elle porte la carte pluie"),

    # --- la composition d'alerte ---
    (A, "    const int bas_ecran = z.jours.y + z.jours.h;", "    const int bas_ecran = z.jours.y + z.jours.h - 10;",
     T, "la_composition_d_alerte_tient_la_bande_des_jours_au_bas_de_l_ecran_tab5", "la bande des jours remonte de 10 px"),
    (A, "a.bas = {z.jours.x, bas_ecran - BANDE_JOURS_H, z.jours.w, BANDE_JOURS_H};",
     "a.bas = {z.jours.x, bas_ecran - BANDE_JOURS_H - 4, z.jours.w, BANDE_JOURS_H};",
     T, "la_composition_d_alerte_tient_la_bande_des_jours_au_bas_de_l_ecran_tab5", "la bande des jours est décalée de 4 px"),
    (A, "    a.bas_en_bande = true;", "    a.bas_en_bande = false;",
     T, "la_composition_d_alerte_tient_la_bande_des_jours_au_bas_de_l_ecran_tab5", "les cinq jours ne savent pas qu'ils sont en bande"),
    (A, "    const int haut = z.bandeau.y;", "    const int haut = z.bandeau.y + 8;",
     T, "les_rectangles_d_alerte_ne_se_chevauchent_pas_et_tiennent_dans_l_ecran", "la carte d'alerte démarre 8 px trop bas"),
    (A, "    const int zone_h = a.bas.y - ECART_CARTES - haut;", "    const int zone_h = a.bas.y - haut;",
     T, "la_composition_d_alerte_tient_la_bande_des_jours_au_bas_de_l_ecran_tab5", "pas d'écart entre la carte d'alerte et la bande des jours"),
    (A, "        const int alerte_w = tuile ? z.bandeau.w - TUILE_PLUIE_W - ECART_CARTES : z.bandeau.w;",
     "        const int alerte_w = tuile ? z.bandeau.w - TUILE_PLUIE_W : z.bandeau.w;",
     T, "la_composition_d_alerte_tient_la_bande_des_jours_au_bas_de_l_ecran_tab5", "pas d'écart entre la carte d'alerte et la tuile de pluie"),
    (A, "        const int alerte_w = tuile ? z.bandeau.w - TUILE_PLUIE_W - ECART_CARTES : z.bandeau.w;",
     "        const int alerte_w = tuile ? z.bandeau.w - TUILE_PLUIE_W - ECART_CARTES : z.bandeau.w - TUILE_PLUIE_W;",
     T, "sans_rien_a_dire_de_la_pluie_la_carte_d_alerte_prend_toute_la_largeur", "sans pluie à dire, la carte d'alerte laisse la place de la tuile"),
    (A, "a.tuile = {z.bandeau.x + alerte_w + ECART_CARTES, haut, TUILE_PLUIE_W, zone_h};",
     "a.tuile = {z.bandeau.x + alerte_w, haut, TUILE_PLUIE_W, zone_h};",
     T, "la_composition_d_alerte_tient_la_bande_des_jours_au_bas_de_l_ecran_tab5", "la tuile de pluie touche la carte d'alerte"),
    (A, "        const int alerte_h = tuile ? zone_h - TUILE_PLUIE_H - ECART_CARTES : zone_h;",
     "        const int alerte_h = tuile ? zone_h - TUILE_PLUIE_H : zone_h;",
     T, "la_composition_d_alerte_en_portrait_met_la_tuile_sous_la_carte", "portrait : pas d'écart entre la carte d'alerte et la tuile"),
    (A, "a.tuile = {z.bandeau.x, haut + alerte_h + ECART_CARTES, z.bandeau.w, TUILE_PLUIE_H};",
     "a.tuile = {z.bandeau.x, haut + alerte_h, z.bandeau.w, TUILE_PLUIE_H};",
     T, "la_composition_d_alerte_en_portrait_met_la_tuile_sous_la_carte", "portrait : la tuile touche la carte d'alerte"),
    (A, "    if (!portrait) {\n        const int alerte_w", "    if (portrait) {\n        const int alerte_w",
     T, "la_composition_d_alerte_tient_la_bande_des_jours_au_bas_de_l_ecran_tab5", "les deux orientations sont échangées"),
]
