"""Mutations de la hauteur réelle du soleil et de la Lune dans les frises de l'accueil B (components/core/include/ecran/ciel_hauteurs.hpp
et ce que visuel_ciel72_trame.hpp en dessine, ADR-0044), lues par lancer.py --mutations.

Même format que MUTATIONS_CIEL_FRISES : (fichier du noyau, texte exact à remplacer — il doit apparaître UNE fois —, remplacement, test
qui doit échouer, nom de la fonction de test qui doit être citée, ce que la mutation simule). Une mutation « non détectée » ou « détectée
par autre chose » fait échouer le lanceur.

Chaque mutation casse UNE règle : l'échelle (le jour le plus haut de l'année), le sommet du jour, l'angle horaire, l'horloge des deux
jours de référence et leur inversion au sud, la nuit polaire, le lieu absent, la hauteur de la Lune (sa formule, sa durée, son
transit), la Lune sans hauteur qui garde l'ancien dessin, le disque tenu dans la bande, les graduations et les pointillés. Choisies à
la main : elles ne disent pas que « tout » est testé.
"""

T = "test_ciel_hauteurs.cpp"
H = "ciel_hauteurs.hpp"
TR = "visuel_ciel72_trame.hpp"

MUTATIONS_CIEL_HAUTEURS = [
    # L'échelle.
    (H, "const double ref = 90.0 - a + 23.44;", "const double ref = 90.0 - a + 20.0;", T,
     "l_echelle_est_le_jour_le_plus_haut_de_l_annee", "l'échelle ne compte plus l'obliquité de 23,44° : 90 − latitude + 20°"),
    (H, "return detail::arrondi((ref > 90.0 ? 90.0 : ref) * 10.0);", "return detail::arrondi(ref * 10.0);", T,
     "l_echelle_est_le_jour_le_plus_haut_de_l_annee", "l'échelle dépasse 90° sous les tropiques (le soleil n'est jamais plus haut)"),
    # Le soleil du jour.
    (H, "const double H = static_cast<double>(t - midi) * (2.0 * detail::PI / 86400.0);",
     "const double H = static_cast<double>(t - midi) * (detail::PI / 86400.0);", T,
     "le_tableau_suit_le_calcul_complet_du_soleil", "l'angle horaire tourne de 7,5° par heure au lieu de 15°"),
    (H, "const std::int64_t midi = (s.lever_s + s.coucher_s) / 2;", "const std::int64_t midi = s.lever_s + 3 * 3600;", T,
     "le_tableau_suit_le_calcul_complet_du_soleil", "le midi solaire est trois heures après le lever, pas au milieu du jour"),
    (H, "h.sommet_dix[j] = static_cast<std::int16_t>(detail::borner(detail::arrondi(haut * 10.0), 0, 900));",
     "h.sommet_dix[j] = static_cast<std::int16_t>(detail::borner(detail::arrondi(haut * 9.0), 0, 900));", T,
     "le_sommet_du_jour_est_celui_d_astronomy_engine", "le sommet du jour écrit en neuvièmes de degré au lieu de dixièmes"),
    (H, "return part_de_ref_pm(a + (b - a) * f / PAS_S, h.ref_dix);", "return part_de_ref_pm(a, h.ref_dix);", T,
     "l_arc_de_decembre_est_bas", "le soleil saute d'un quart d'heure à l'autre au lieu de s'interpoler"),
    # Les deux jours de référence.
    (H, "std::int16_t *v = (saison == 0) == nord ? h.ref_haut_pm : h.ref_bas_pm;",
     "std::int16_t *v = saison == 0 ? h.ref_haut_pm : h.ref_bas_pm;", T, "les_deux_jours_de_reference",
     "au sud, le plus haut de l'année reste le 21 juin (c'est le 21 décembre)"),
    (H, "jours_depuis_epoch(l.an, mois, 21) * 86400 - decalage;", "jours_depuis_epoch(l.an, mois, 21) * 86400;", T,
     "les_deux_jours_de_reference", "les jours de référence sont sur l'horloge UTC, pas sur celle du ciel"),
    # La Lune.
    (H, "inline constexpr double TOUR_LUNE_RAD_S = 14.49 * RAD / 3600.0;", "inline constexpr double TOUR_LUNE_RAD_S = 8.0 * RAD / 3600.0;",
     T, "une_lune_plus_haute_que_le_soleil_depasse_la_bande_jusqu_a_1_2", "la Lune tourne de 8° par heure au lieu de 14,49°"),
    (H, "const double s = detail::borner_d(soleil::detail::sinus(alt_deg * detail::RAD) * u, 0.0, 1.0);",
     "const double s = detail::borner_d(u * 0.5, 0.0, 1.0);", T,
     "la_hauteur_de_la_lune_est_celle_d_astronomy_engine_a_un_degre_pres", "la Lune oublie sa hauteur au transit"),
    (H, "const bool avant = t < l.culmination_s;", "const bool avant = t < (l.lever_s + l.coucher_s) / 2;", T,
     "le_transit_de_la_lune_n_est_pas_au_milieu_du_passage", "le transit de la Lune est pris au milieu du passage"),
    (H, "|| !h.lune_connue[i] || t <= l.lever_s", "|| t <= l.lever_s", T, "sans_hauteur_au_transit_l_ancien_dessin_reste",
     "une Lune sans hauteur au transit reçoit une hauteur de zéro"),
    (H, "if (l.hauteur_dix_deg == static_cast<std::int16_t>(visuel::INCONNU_DIX) ||", "if (false ||", T,
     "sans_hauteur_au_transit_l_ancien_dessin_reste", "une hauteur inconnue au transit est lue comme une vraie hauteur"),
    (H, "if (c.nb <= 0 || !(lat >= -90.0 && lat <= 90.0) || !(lon >= -180.0 && lon <= 180.0)) {", "if (c.nb <= 0) {", T,
     "sans_lieu_ou_sans_heure_rien_n_est_pose", "un lieu absent ou hors du globe pose quand même des hauteurs"),
    # Le dessin.
    (TR, "return pm < 0 || hr == nullptr ? pm : ciel_hauteurs::soleil_pm(*hr, t);", "return pm;", T, "l_arc_de_decembre_est_bas",
     "l'arc garde la parabole même quand la hauteur réelle est posée"),
    (TR, "return lune_vraie(j) ? ciel_hauteurs::lune_pm(*hr, j, l, t) * p.h_soleil * 256 / 1000", "return false ? 0",
     T, "la_lune_suit_sa_hauteur_dans_le_dessin", "l'arc de la Lune garde l'ancien dessin même avec sa hauteur"),
    (TR, "const int cy_q8 = H * 256 - haut_lune_q8(j, l, l.culmination_s);", "const int cy_q8 = H * 256 - hm_q8;", T,
     "le_disque_de_la_lune_est_sur_son_arc_a_toute_hauteur", "le disque reste aux quatre cinquièmes de la bande, hors de son arc"),
    (TR, "const int cy_q8 = H * 256 - haut_lune_q8(j, l, l.culmination_s);",
     "const int cy_q8 = H * 256 - (haut_lune_q8(j, l, l.culmination_s) > p.h_soleil * 256 - r_lune_q8 ? p.h_soleil * 256 - r_lune_q8 : haut_lune_q8(j, l, l.culmination_s));",
     T, "le_disque_de_la_lune_est_sur_son_arc_a_toute_hauteur",
     "le disque est tenu dans la bande (l'ancien choix) : il reste sous le sommet de son arc"),
    (TR, "const int cy_q8 = H * 256 - haut_lune_q8(j, l, l.culmination_s);",
     "const int cy_q8 = H * 256 - haut_lune_q8(j, l, (l.lever_s + l.coucher_s) / 2);", T,
     "le_disque_de_la_lune_est_sur_son_arc_a_toute_hauteur", "le disque prend la hauteur du milieu du passage, pas celle du transit"),
    (TR, "static_cast<int>(abscisse_q8(l.culmination_s));", "static_cast<int>(abscisse_q8((l.lever_s + l.coucher_s) / 2));", T,
     "le_disque_de_la_lune_est_sur_son_arc_a_toute_hauteur", "le disque est posé au milieu du lever et du coucher, pas à l'instant du transit"),
    (H, "return detail::borner_d(soleil::detail::arc_sinus(s) / detail::RAD / ref_deg, 0.0, 1.2);",
     "return detail::borner_d(soleil::detail::arc_sinus(s) / detail::RAD / ref_deg, 0.0, 1.0);", T,
     "une_lune_plus_haute_que_le_soleil_depasse_la_bande_jusqu_a_1_2", "la hauteur de la Lune est tenue à 1 : l'arc s'aplatit au sommet"),
    (H, "detail::borner(detail::arrondi(v * 1000.0), 0, LUNE_MAX_PM));", "detail::borner(detail::arrondi(v * 1000.0), 0, 1000));", T,
     "une_lune_plus_haute_que_le_soleil_depasse_la_bande_jusqu_a_1_2", "le tableau de la Lune est tenu à 1000 ‰ : le disque sous le sommet"),
    (TR, "if (p.references && p.soleil && hr != nullptr) {", "if (false) {", T, "les_pointilles_et_les_graduations",
     "les deux jours de référence ne sont plus dessinés"),
    (TR, "const Rvb couleur = rvb(haut == 0 ? pal.ref_haut : pal.ref_bas);", "const Rvb couleur = rvb(pal.ref_haut);", T,
     "les_pointilles_et_les_graduations", "les deux jours de référence sont de la même couleur"),
    (TR, "if (deg * 10 >= hr->ref_dix - 20) {", "if (false) {", T, "les_pointilles_et_les_graduations",
     "un trait de 60° au haut de la bande à 52° de latitude, où le soleil n'y monte pas"),
    (TR, "const int yg_q8 = H * 256 - deg * 10 * p.h_soleil * 256 / hr->ref_dix;", "const int yg_q8 = H * 256 - deg * 10 * p.h_soleil * 256 / 900;",
     T, "les_pointilles_et_les_graduations", "les graduations sont placées sur une échelle de 90° au lieu de celle du lieu"),
]
