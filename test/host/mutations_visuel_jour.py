"""Mutations de la fenêtre d'un jour (visuel_jour.hpp, ADR-0038), lues par lancer.py --mutations.

Même format que les autres fichiers de mutations : (fichier du noyau, texte exact à remplacer — il doit apparaître UNE fois —,
remplacement, test qui doit échouer, nom de la fonction de test qui doit être citée, ce que la mutation simule). Choisies à la
main sur les règles de la fenêtre : la colonne touchée suit la frise, les heures du jour viennent de la série puis de `hourly`, le
grain réel de la source (1, 3, 6 h) et ce que la fenêtre en dit, les blocs de pluie alignés sur les pas de la source, les tuiles
(cumul « sec », heures de pluie, vent et extrêmes heure par heure seulement si le jour entier l'est), l'échelle de la courbe et de la
lumière, l'abscisse d'un jour de 25 heures.
"""

T = "test_visuel_jour.cpp"
J = "visuel_jour.hpp"

MUTATIONS_VISUEL_JOUR = [
    # --- la colonne touchée ---
    (J, "i + 1 < nb ? p.jours[i + 1].date_s <= maintenant_s", "i + 1 < nb ? p.jours[i].date_s <= maintenant_s",
     T, "la_colonne_touchee_est_le_jour_de_la_frise", "aujourd'hui est sauté : le toucher ouvre le lendemain"),
    (J, ": p.jours[i].date_s + 24 * HEURE_S <= maintenant_s;", ": false;",
     T, "la_colonne_touchee_est_le_jour_de_la_frise", "le dernier jour reste une colonne après sa fin"),
    # --- les heures du jour ---
    (J, "if (visuel::connu(p.serie_temp_dix[k])) {", "if (false) {",
     T, "vendredi_dix_huit_est_connu_par_six_heures", "la température de la série de 14 jours est oubliée"),
    (J, "if (visuel::connu(pluie) && pluie >= 0) {", "if (false) {",
     T, "vendredi_dix_huit_est_connu_par_six_heures", "la pluie de la série de 14 jours est oubliée"),
    (J, "j.aujourdhui = e.maintenant_s >= j.debut_s && e.maintenant_s < j.fin_s;",
     "j.aujourdhui = e.maintenant_s < j.fin_s;",
     T, "aujourd_hui_commence_a_minuit_et_son_passe_est_vide", "un jour à venir se dit « aujourd'hui »"),
    # --- le grain ---
    (J, "return heures_depuis_debut < 72 ? 1 : (heures_depuis_debut < 144 ? 3 : 6);",
     "return heures_depuis_debut < 73 ? 1 : (heures_depuis_debut < 144 ? 3 : 6);",
     T, "le_grain_suit_l_ecart_au_debut_de_la_serie", "la 73e heure se dit connue heure par heure"),
    (J, "*grain = k >= 0 ? grain_source_h(k) : (a != nullptr ? 1 : 0);", "*grain = k >= 0 ? 1 : (a != nullptr ? 1 : 0);",
     T, "vendredi_dix_huit_est_connu_par_six_heures", "un jour connu par 6 h est dessiné comme heure par heure"),
    (J, "j.grain[i] = static_cast<std::int8_t>(connue ? g : 0);", "j.grain[i] = static_cast<std::int8_t>(g);",
     T, "le_grain_suit_l_ecart_au_debut_de_la_serie", "une heure dont rien n'est connu se dit connue heure par heure"),
    (J, "j.heure_grain = j.grain[i] == j.grain_max ? i : -1;", "j.heure_grain = i;",
     T, "un_jour_mele_dit_ou_le_grain_change_et_ses_extremes_restent_ceux_du_jour",
     "l'heure où le grain change est toujours minuit"),
    (J, "return j.grain_max == 1 ? TexteGrain::HeureParHeure : TexteGrain::ParPas;",
     "return j.grain_max == 1 ? TexteGrain::ParPas : TexteGrain::HeureParHeure;",
     T, "samedi_douze_est_connu_heure_par_heure", "la fenêtre dit le contraire du grain"),
    # --- les blocs de pluie ---
    (J, "(j.debut_s + static_cast<std::int64_t>(fin) * HEURE_S) / HEURE_S / g == pas", "pas >= 0",
     T, "vendredi_dix_huit_est_connu_par_six_heures", "les blocs ne suivent plus les pas de la source : 6 h dès minuit"),
    (J, "j.grain[fin] == g && j.ciel.h[fin].pluie_cent >= 0 &&", "j.grain[fin] == g &&",
     T, "les_blocs_suivent_les_pas_de_la_source_et_une_heure_inconnue_les_coupe",
     "une heure sans pluie connue est comptée dans le bloc"),
    (J, "b.pluie_cent = static_cast<std::int16_t>((somme + (fin - i) / 2) / (fin - i));",
     "b.pluie_cent = static_cast<std::int16_t>(somme / (fin - i));",
     T, "les_blocs_suivent_les_pas_de_la_source_et_une_heure_inconnue_les_coupe",
     "l'intensité d'un bloc est tronquée au lieu d'être arrondie"),
    # --- les tuiles ---
    (J, "t.texte_pluie = d.pluie_dix_mm == 0 ? TextePluie::PasDePluie : TextePluie::MoinsDUnDemi;",
     "t.texte_pluie = TextePluie::PasDePluie;",
     T, "un_jour_mele_dit_ou_le_grain_change_et_ses_extremes_restent_ceux_du_jour",
     "0,1 mm de pluie s'écrit « pas de pluie »"),
    (J, "j.grain_max == 1 && t.heures_pluie > 0) {", "j.grain_max == 1) {",
     T, "la_pluie_seche_dit_pas_de_pluie_ou_moins_d_un_demi_millimetre", "la tuile écrit « 0 h de pluie » sous un cumul"),
    (J, "const int n = visuel::borner(x_fin, 0, largeur);", "const int n = visuel::borner(x_fin + 1, 0, largeur);",
     T, "le_passe_d_aujourd_hui_est_estompe_dans_le_tampon_du_ciel", "l'estompe déborde d'un pixel sur le présent"),
    (J, "const int r2 = r + (cr - r) * pm / 1000;", "const int r2 = r;",
     T, "le_passe_d_aujourd_hui_est_estompe_dans_le_tampon_du_ciel", "le rouge n'est pas estompé"),
    (J, "} else if (j.grain_max > 1) {", "} else if (j.grain_max > 6) {",
     T, "vendredi_dix_huit_est_connu_par_six_heures", "un plateau de 6 h se compte comme 24 heures de pluie"),
    (J, "vent_entier = vent_entier && h.vent_dix >= 0;", "vent_entier = true;",
     T, "un_jour_mele_dit_ou_le_grain_change_et_ses_extremes_restent_ceux_du_jour",
     "le vent le plus fort est cherché dans un jour dont la moitié des heures manque"),
    (J, "bas = j.ciel.h[i].temp_dix < j.ciel.h[bas].temp_dix ? i : bas;",
     "bas = j.ciel.h[i].temp_dix <= j.ciel.h[bas].temp_dix ? i : bas;",
     T, "une_journee_plate_garde_cinq_degres_d_echelle", "à égalité, le minimum est à la dernière heure"),
    (J, "t.tmin_dix = d.min_dix;", "t.tmin_dix = INCONNU_DIX;",
     T, "aujourd_hui_commence_a_minuit_et_son_passe_est_vide", "aujourd'hui perd son minimum"),
    (J, "if (date_s > 0 && p.jours[i].date_s == date_s) {", "if (p.jours[i].date_s >= date_s) {",
     T, "vendredi_dix_huit_est_connu_par_six_heures", "la fenêtre prend le jour suivant quand le sien a disparu"),
    (J, "j.temp_fin_dix = detail::heure_du_jour(p, j.fin_s, &g_fin).temp_dix;",
     "j.temp_fin_dix = detail::heure_du_jour(p, j.fin_s - HEURE_S, &g_fin).temp_dix;",
     T, "samedi_douze_est_connu_heure_par_heure", "la courbe se ferme sur la dernière heure du jour, pas sur minuit"),
    (J, "    j.ciel.nb = 0;\n    j.ciel.nb_jours = 0;\n", "",
     T, "sans_previsions_sans_fuseau_ou_hors_des_jours_rien_n_est_compose", "le ciel du jour d'avant reste quand le jour manque"),
    (J, "    j.ciel.nb_jours = 0;\n    j.aujourdhui = false;\n", "    j.ciel.nb_jours = 0;\n",
     T, "sans_previsions_sans_fuseau_ou_hors_des_jours_rien_n_est_compose", "« aujourd'hui » reste quand le jour manque"),
    # --- les échelles ---
    (J, "const int marge = amp < AMPLITUDE_MIN_DIX ? (AMPLITUDE_MIN_DIX - amp) / 2 : 0;", "const int marge = 0;",
     T, "samedi_douze_est_connu_heure_par_heure", "une journée plate n'est plus centrée dans l'échelle"),
    (J, "hauteur_deg(t + HEURE_S / 2, lat, lon)", "hauteur_deg(t + HEURE_S, lat, lon)",
     T, "la_lumiere_d_un_ciel_clair_donne_le_haut_de_l_echelle", "le ciel clair est pris à la fin de l'heure"),
    (J, "j.haut_lumiere_wm2 = detail::max_i(j.haut_lumiere_wm2, clair);", "(void)clair;",
     T, "en_ete_l_echelle_de_la_lumiere_suit_le_ciel_clair", "en été, le ciel clair sort de l'échelle"),
    (J, "return static_cast<int>((t - j.debut_s) * 1000 / (j.fin_s - j.debut_s));",
     "return static_cast<int>((t - j.debut_s) * 1000 / 86400);",
     T, "un_changement_d_heure_donne_un_jour_de_23_ou_25_heures", "un jour de 25 heures déborde de l'axe"),
]
