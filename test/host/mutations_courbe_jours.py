"""Mutations de la courbe unique des températures sur les jours (courbe_jours.hpp ; choix d'Axel du 10/12/2026, solution 1,
dessin A), lues par lancer.py --mutations.

Même format que les autres fichiers de mutations : (fichier du noyau, texte exact à remplacer — il doit apparaître UNE fois —,
remplacement, test qui doit échouer, nom de la fonction de test qui doit être citée, ce que la mutation simule). Choisies à la
main sur les règles de la courbe : les heures connues de l'heure en cours à la fin du dernier jour, pas plus de 3 heures
inconnues de suite, le zigzag de la planche (seuil de 1,5 °C, jamais le premier point, à égalité le premier atteint), le maximum
en haut sur 6 °C au moins, l'heure placée dans sa colonne même un jour de 23 heures, les nuits du coucher au lever, les
étiquettes dans la frise sans chevauchement, la série d'une frise (fin au minuit suivant, jours entiers traversés,
nuits de chaque jour au lieu, extrêmes par colonne), la ligne du gel à 0 °C sur son échelle ; et la recherche de
l'intervalle de la courbe monotone devenue générique.
"""

T = "test_courbe_jours.cpp"
C = "courbe_jours.hpp"
A = "accueil.hpp"

MUTATIONS_COURBE_JOURS = [
    # --- les heures ---
    (C, "if (t + HEURE_S <= des_s) {", "if (t < des_s) {",
     T, "les_heures_viennent_de_la_serie", "l'heure en cours est oubliée : la courbe commence une heure trop tard"),
    (C, "if (t >= fin_s) {", "if (t > fin_s) {",
     T, "les_heures_viennent_de_la_serie", "l'heure qui commence à la fin de la fenêtre y entre"),
    (C, "if (visuel::connu(p.serie_temp_dix[k])) {", "if (true) {",
     T, "les_heures_viennent_de_la_serie", "une heure inconnue devient un point de la courbe"),
    (C, "h[0].instant_s - des_s > TROU_MAX_H * HEURE_S", "h[0].instant_s - des_s > (TROU_MAX_H + 1) * HEURE_S",
     T, "la_courbe_unique_tolere_trois_heures_inconnues", "quatre heures inconnues au début passent"),
    (C, "while (k < n && h[k].instant_s - h[k - 1].instant_s <= pas_max) {", "while (k < n) {",
     T, "la_courbe_unique_tolere_trois_heures_inconnues", "la courbe enjambe un trou de quatre heures"),
    (C, "h[n - 1].instant_s >= debut[j + 1] - (TROU_MAX_H + 1) * HEURE_S", "h[n - 1].instant_s >= debut[j + 1] - (TROU_MAX_H + 2) * HEURE_S",
     T, "la_courbe_unique_tolere_trois_heures_inconnues", "un jour dont les 4 dernières heures manquent est traversé"),
    # --- les sommets et les creux ---
    (C, "if (haut != 0 && k < n_max) {", "if (k < n_max) {",
     T, "un_extreme_n_est_dit_que_si_la_courbe_s_en_eloigne", "le premier point (la température du moment) est étiqueté"),
    (C, "if (h[i].temp_dix > h[haut].temp_dix) {", "if (h[i].temp_dix >= h[haut].temp_dix) {",
     T, "un_extreme_n_est_dit_que_si_la_courbe_s_en_eloigne", "à égalité, le dernier sommet atteint l'emporte"),
    (C, "if (sens >= 0 && h[haut].temp_dix - h[i].temp_dix >= seuil_dix) {",
     "if (sens >= 0 && h[haut].temp_dix - h[i].temp_dix > seuil_dix) {",
     T, "un_extreme_n_est_dit_que_si_la_courbe_s_en_eloigne", "une descente d'exactement 1,5 °C ne confirme plus le sommet"),
    # --- l'échelle et les abscisses ---
    (C, "const int amp = e.hi_dix - e.lo_dix > AMPLITUDE_MIN_DIX ? e.hi_dix - e.lo_dix : AMPLITUDE_MIN_DIX;",
     "const int amp = e.hi_dix - e.lo_dix > 0 ? e.hi_dix - e.lo_dix : 1;",
     T, "le_maximum_est_en_haut_et_l_amplitude_au_moins_six_degres", "une semaine presque plate est étirée sur toute la hauteur"),
    (C, "bords[j + 1] - bords[j]), duree));", "bords[j + 1] - bords[j]), 24 * HEURE_S));",
     T, "l_heure_est_placee_dans_sa_colonne_meme_un_jour_de_23_heures", "un jour de 23 heures est dessiné comme s'il en avait 24"),
    # --- les nuits ---
    (C, "|| lc.situation == soleil::Situation::JourPolaire) {", ") {",
     T, "la_nuit_va_du_coucher_au_lever", "un jour polaire devient une nuit entière"),
    (C, "if (lc.lever_s > debut_s) {", "if (true) {",
     T, "la_nuit_va_du_coucher_au_lever", "un lever d'avant minuit donne une nuit à l'envers"),
    # --- les étiquettes ---
    (C, "if (b[i].x + b[i].l > x_max) {", "if (false) {",
     T, "une_etiquette_reste_dans_la_frise_et_ne_chevauche_aucune_autre", "la dernière étiquette sort de la frise"),
    (C, "gardee[i] = !(gardee[j] && se_chevauchent(b[i], b[j]));", "gardee[i] = !se_chevauchent(b[i], b[j]);",
     T, "une_etiquette_reste_dans_la_frise_et_ne_chevauche_aucune_autre", "une étiquette retirée en retire encore d'autres"),
    # --- la série d'une frise ---
    (C, "std::int64_t fin = dernier + 24 * HEURE_S;", "std::int64_t fin = dernier + 23 * HEURE_S;",
     T, "la_serie_d_une_frise_part_de_maintenant_et_finit_au_jour_suivant",
     "sans jour suivant, la dernière colonne finit une heure trop tôt"),
    (C, "if (p->jours[i].date_s > dernier) {", "if (p->jours[i].date_s > dernier + 24 * HEURE_S) {",
     T, "la_serie_d_une_frise_part_de_maintenant_et_finit_au_jour_suivant",
     "un jour de 23 heures après la dernière colonne est ignoré : elle déborde d'une heure"),
    (C, "const std::int64_t des = maintenant_s > s.debut[0] ? maintenant_s : s.debut[0];",
     "const std::int64_t des = s.debut[0];",
     T, "la_serie_d_une_frise_part_de_maintenant_et_finit_au_jour_suivant",
     "la courbe part de minuit au lieu de l'heure en cours : jamais de courbe unique l'après-midi"),
    (C, "while (k < reliees && s.heures[k].instant_s < s.debut[traversees]) {", "while (k < reliees) {",
     T, "une_serie_trouee_s_arrete_au_dernier_jour_entier", "la courbe déborde sur le jour qu'elle ne traverse pas"),
    (C, "    s.n_courbe = traversees;\n", "",
     T, "une_serie_trouee_s_arrete_au_dernier_jour_entier", "aucune colonne n'est dite traversée : la courbe n'a pas de jours"),
    (C, "s.n_tournants = tournants(s.heures, s.n_heures, SEUIL_TOURNANT_DIX, s.tournant, TOURNANTS_MAX);", "s.n_tournants = 0;",
     T, "la_serie_d_une_frise_part_de_maintenant_et_finit_au_jour_suivant", "aucune étiquette de sommet ni de creux"),
    (C, "    for (int &k : s.n_nuits) {\n        k = 0;\n    }\n", "",
     T, "une_serie_trouee_s_arrete_au_dernier_jour_entier", "les nuits d'une réponse d'avant restent sur une frise sans courbe unique"),
    (C, "for (int j = 0; j < s.n_courbe; ++j) {\n        const soleil::LeverCoucher",
     "for (int j = 0; j < s.n_colonnes; ++j) {\n        const soleil::LeverCoucher",
     T, "une_serie_trouee_s_arrete_au_dernier_jour_entier", "des nuits sur les jours que la courbe ne traverse pas"),
    (C, "return j >= 0 && j < s.n_courbe && s.extremes[j].hi_dix != INCONNU_DIX;", "return j >= 0 && j < s.n_courbe;",
     T, "les_extremes_d_une_colonne_sont_ceux_de_ses_heures", "un jour traversé sans heure perd sa maximale et sa minimale"),
    (C, "    if (!lieu_connu) {\n        return;\n    }\n", "",
     T, "la_serie_d_une_frise_part_de_maintenant_et_finit_au_jour_suivant",
     "sans lieu, des nuits sont posées pour 0° N, 0° E"),
    (C, "soleil::lever_coucher_e5(s.debut[j], latitude_e5", "soleil::lever_coucher_e5(s.debut[0], latitude_e5",
     T, "les_nuits_de_chaque_colonne_sont_celles_du_lieu", "chaque jour prend le lever et le coucher du premier"),
    (C, "bool vu = false;\n    for (int i = 0; i < s.n_heures; ++i) {\n        const Heure &h = s.heures[i];\n"
        "        if (h.instant_s < s.debut[j] || h.instant_s >= s.debut[j + 1]) {",
     "bool vu = false;\n    for (int i = 0; i < s.n_heures; ++i) {\n        const Heure &h = s.heures[i];\n"
        "        if (h.instant_s < s.debut[j] || h.instant_s > s.debut[j + 1]) {",
     T, "les_extremes_d_une_colonne_sont_ceux_de_ses_heures", "le minuit suivant compte dans les extrêmes de la colonne"),
    (C, "e.lo_dix = !vu || h.temp_dix < e.lo_dix ? h.temp_dix : e.lo_dix;",
     "e.lo_dix = !vu || h.temp_dix > e.lo_dix ? h.temp_dix : e.lo_dix;",
     T, "les_extremes_d_une_colonne_sont_ceux_de_ses_heures", "le plus bas d'une colonne est son plus haut"),
    # --- la courbe monotone générique (accueil.hpp) ---
    (A, "int j = n - 2;", "int j = n - 3;",
     "test_accueil.cpp", "la_courbe_entiere_suit_la_reference_en_flottants_a_un_pixel_pres",
     "la recherche de l'intervalle ne voit plus le dernier : la courbe s'envole à la fin"),
    # --- la ligne du gel (la revue de Fable de #91) ---
    (C, "    y = ordonnee(cadre.echelle, 0, cadre.haut, cadre.bas);\n    return true;",
     "    y = ordonnee(cadre.echelle, 1, cadre.haut, cadre.bas);\n    return true;", T,
     "la_ligne_du_gel_est_a_zero_degre_sur_l_echelle_de_la_courbe", "la ligne du gel est posée à 0,1 °C"),
    (C, "        dessous = dessous || t < 0;\n        dessus = dessus || t > 0;",
     "        dessous = dessous || t <= 0;\n        dessus = dessus || t > 0;", T,
     "la_ligne_du_gel_est_a_zero_degre_sur_l_echelle_de_la_courbe", "une courbe qui touche 0 °C sans passer dessous a sa ligne du gel"),
    (C, "points[i].x < x_min || points[i].x > x_max) {", "points[i].x < x_min) {", T,
     "la_ligne_du_gel_est_a_zero_degre_sur_l_echelle_de_la_courbe", "une heure après la frise décide de sa ligne du gel"),
    (C, "        dessous = dessous || t < 0;\n        dessus = dessus || t > 0;",
     "        dessous = dessous || t < 0;\n        dessus = dessus || t >= 0;", T,
     "la_ligne_du_gel_est_a_zero_degre_sur_l_echelle_de_la_courbe", "une courbe qui remonte à 0 °C sans passer dessus a sa ligne du gel"),
    (C, "    bool dessus = false;\n    const int k = n < POINTS_MAX ? n : POINTS_MAX;",
     "    bool dessus = false;\n    const int k = n;", T,
     "la_ligne_du_gel_est_a_zero_degre_sur_l_echelle_de_la_courbe", "la ligne du gel lit au-delà des POINTS_MAX heures"),
    (C, "    y = ordonnee(cadre.echelle, 0, cadre.haut, cadre.bas);\n    return true;",
     "    y = ordonnee(cadre.echelle, 0, cadre.bas, cadre.haut);\n    return true;", T,
     "la_ligne_du_gel_coupe_la_courbe_a_zero_degre", "la ligne du gel inverse le haut et le bas du cadre (la revue de Fable de #95)"),
    (C, "ordonnee(cadre.echelle, h[i].temp_dix, cadre.haut, cadre.bas)",
     "ordonnee(cadre.echelle, h[i].temp_dix, cadre.bas, cadre.haut)", T,
     "la_ligne_du_gel_coupe_la_courbe_a_zero_degre", "la courbe inverse le haut et le bas du cadre : la ligne du gel ne la coupe plus à 0 °C"),
    # --- le plus haut et le plus bas de chaque jour (ADR-0041) ---
    (C, "haut = haut < 0 || h.temp_dix > s.heures[haut].temp_dix ? i : haut;",
     "haut = haut < 0 || h.temp_dix >= s.heures[haut].temp_dix ? i : haut;", T, "le_plus_haut_et_le_plus_bas_de_chaque_jour",
     "le plus haut d'un jour est posé à la dernière heure qui l'atteint, pas à la première"),
    (C, "if (bas != haut && k < n_max) {", "if (k < n_max) {", T, "le_plus_haut_et_le_plus_bas_de_chaque_jour",
     "un jour plat a deux étiquettes au même point"),
    (C, "s.n_par_jour = extremes_par_jour(s, s.par_jour, 2 * frises::COLONNES_JOURS_MAX);", "", T,
     "le_plus_haut_et_le_plus_bas_de_chaque_jour", "la série d'une frise n'a pas d'étiquettes par jour"),
    # --- une basse par nuit et une haute par jour (27/12/2026) ---
    (C, "if (h.instant_s <= maintenant_s || h.instant_s < de", "if (h.instant_s < de", T,
     "une_basse_par_nuit_et_une_haute_par_jour", "la température du moment est écrite une seconde fois sur la courbe"),
    (C, "while (colonne + 1 < s.n_colonnes &&", "while (false &&", T,
     "une_basse_par_nuit_et_une_haute_par_jour", "toutes les étiquettes sont ramenées dans la première colonne"),
    (C, "if (i < 0 && !en_cours && s.debut[j] > maintenant_s) {", "if (false) {", T,
     "une_basse_par_nuit_et_une_haute_par_jour", "un jour à venir sans l'heure de Vigie n'a plus de température"),
    (C, "if (i < 0 && !en_cours && s.debut[j] > maintenant_s) {", "if (i < 0) {", T,
     "une_basse_par_nuit_et_une_haute_par_jour", "ce qui reste d'aujourd'hui passe pour la haute du jour"),
    (C, "if (i < 0 && !en_cours &&", "if (i < 0 &&", T,
     "une_basse_par_nuit_et_une_haute_par_jour", "tard le soir, une fausse basse est écrite demain matin"),
    (C, " || (rang > 0 && sortie[rang - 1].indice == i)) {", ") {", T,
     "une_basse_par_nuit_et_une_haute_par_jour", "une heure à la fois basse et haute est écrite deux fois"),
    # --- la ligne du gel et les basses (27/12/2026) ---
    (C, "temp_dix >= 0 && b.y + blanc", "b.y + blanc", T,
     "une_basse_en_travers_de_la_ligne_du_gel_passe_dessous", "une basse sous 0 °C quitte son point"),
    (C, "b.y + blanc <= y_gel + 1", "b.y <= y_gel + 1", T,
     "une_basse_en_travers_de_la_ligne_du_gel_passe_dessous", "une basse déjà sous la ligne descend encore"),
    (C, "y_gel - 1 <= b.y + b.h ? y_gel + 2", "true ? y_gel + 2", T,
     "une_basse_en_travers_de_la_ligne_du_gel_passe_dessous", "une basse loin au-dessus de la ligne passe dessous"),
]
