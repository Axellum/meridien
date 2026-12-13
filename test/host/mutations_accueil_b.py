"""Mutations de la mise en page de l'accueil B (components/core/include/ecran/accueil_b.hpp, ADR-0032), lues par lancer.py --mutations.

Même format que MUTATIONS_ACCUEIL_CARTES : (fichier du noyau, texte exact à remplacer — il doit apparaître UNE fois —, remplacement, test qui
doit échouer, nom de la fonction de test qui doit être citée, ce que la mutation simule). Une mutation « non détectée » ou « détectée par
autre chose » fait échouer le lanceur.

Chaque mutation casse UNE règle écrite dans l'en-tête du fichier et dans l'ADR-0032 : l'échelle par le plus petit des deux rapports, la
rangée des pastilles prise sur le soleil, la largeur visée d'une colonne d'heure, les bords arrondis au plus proche, le portrait,
la deuxième rangée (sa place, et le rangement : passer à la ligne plutôt que couper, la forme courte, qui descend).
Choisies à la main : elles ne disent pas que « tout » est testé, seulement que ces règles-là le sont.
"""

T = "test_accueil_b.cpp"
A = "accueil_b.hpp"

MUTATIONS_ACCUEIL_B = [
    (A, "d.k_pm = kl < kh ? kl : kh;", "d.k_pm = kl > kh ? kl : kh;", T, "le_tab5_est_l_esquisse_a_l_echelle",
     "l'échelle prend le plus grand des deux rapports (l'écran déborde)"),
    (A, "inline constexpr int RANGEE_PASTILLES = 34;", "inline constexpr int RANGEE_PASTILLES = 30;", T,
     "la_rangee_des_pastilles_prend_sa_place_sur_le_soleil", "la rangée des pastilles n'a plus sa hauteur"),
    (A, "d.soleil = bords(u(12), u(392 + extra), u(312), B, k);", "d.soleil = bords(u(12), u(392), u(312), B, k);", T,
     "la_rangee_des_pastilles_prend_sa_place_sur_le_soleil", "la carte du soleil passe sous les tuiles descendues"),
    (A, "inline constexpr int COLONNE_HEURE = 84;", "inline constexpr int COLONNE_HEURE = 72;", T, "le_tab5_est_l_esquisse_a_l_echelle",
     "les colonnes des heures sont plus étroites que la carte (le Tab5 en montre 8 au lieu de 7)"),
    (A, "inline constexpr int NB_JOURS = 5;", "inline constexpr int NB_JOURS = 7;", T, "a_la_7b_c_est_l_esquisse",
     "la frise des jours en montre sept, étroits, au lieu de cinq (ADR-0039)"),
    (A, "inline constexpr int COLONNES_MAINTENANT = 2;", "inline constexpr int COLONNES_MAINTENANT = 3;", T, "a_la_7b_c_est_l_esquisse",
     "la case « maintenant » prend trois colonnes au lieu de deux (la carte : deux)"),
    (A, "    d.colonne = bords(x0, u(haut), xm, u(bas_heures), k);", "    d.colonne = bords(x0, u(haut), xm - u(4), u(bas_heures), k);",
     T, "rien_ne_se_recouvre_et_tout_tient_dans_l_ecran", "un trou entre la case « maintenant » et la frise : la courbe s'y coupe"),
    (A, "    d.n_heures = n - COLONNES_MAINTENANT;", "    d.n_heures = n;", T, "a_la_7b_c_est_l_esquisse",
     "la frise compte aussi les colonnes de la case « maintenant » : ses heures sont trop étroites"),
    (A, "inline constexpr int HAUTEUR_HEURES = 276;", "inline constexpr int HAUTEUR_HEURES = 200;", T, "a_la_7b_c_est_l_esquisse",
     "les heures reprennent leur ancienne hauteur : les deux frises ne sont plus équilibrées (choix d'Axel du 13/12/2026)"),
    (A, "inline constexpr int ECART_LEGENDE = 8;", "inline constexpr int ECART_LEGENDE = 0;", T, "a_la_7b_c_est_l_esquisse",
     "la légende de la pluie colle aux heures"),
    (A, "detail::heures_et_jours(d, u(12), R, 438 + dec, B, k);", "detail::heures_et_jours(d, u(12), R, 438, B, k);", T,
     "la_deuxieme_rangee_du_portrait_est_sous_le_lieu", "en portrait, les heures ne descendent pas sous la deuxième rangée"),
    (A, "return static_cast<int>((v >= 0 ? v + 500000 : v - 500000) / 1000000);", "return static_cast<int>(v / 1000000);", T,
     "le_tab5_est_l_esquisse_a_l_echelle", "les bords sont tronqués au lieu d'être arrondis"),
    (A, "d.portrait = hauteur > largeur;", "d.portrait = false;", T, "les_deux_portraits",
     "un écran en portrait reçoit la mise en page du paysage"),
    (A, "const std::int64_t tw = (R - u(12) - u(8)) / 2;", "const std::int64_t tw = (R - u(12)) / 2;", T, "les_deux_portraits",
     "les tuiles du portrait n'ont plus de gouttière entre elles"),
    (A, "x + static_cast<int>((static_cast<std::int64_t>(w) * i + n / 2) / n)", "x + w / n * i", T,
     "les_colonnes_se_touchent_sans_trou", "les colonnes des heures laissent un trou à droite"),
    (A, "    if (largeur <= 0 || hauteur <= 0) {\n        return d;\n    }", "    if (largeur <= 0) {\n        return d;\n    }", T,
     "les_entrees_invalides_ne_donnent_rien", "une hauteur négative donne une mise en page"),
    # La deuxième rangée (choix d'Axel du 09/12/2026).
    (A, "inline constexpr int PAS_RANGEE = 32;", "inline constexpr int PAS_RANGEE = 26;", T,
     "la_deuxieme_rangee_prend_sa_place_sur_le_soleil", "la deuxième rangée touche la première"),
    (A, "const int bas = 208 + extra - 6 - (n - 1 - i) * PAS_RANGEE;", "const int bas = 208 + extra - 6 - i * PAS_RANGEE;", T,
     "la_deuxieme_rangee_prend_sa_place_sur_le_soleil", "les deux rangées du paysage sont dans le désordre"),
    (A, "const int dec = n > 1 ? (n - 1) * PAS_RANGEE : 0;", "const int dec = 0;", T,
     "la_deuxieme_rangee_du_portrait_est_sous_le_lieu", "en portrait la deuxième rangée tombe sur l'heure et la météo"),
    (A, "for (int nr = 1; nr <= max_r; ++nr) {", "for (int nr = 1; nr <= 1; ++nr) {", T, "ce_qui_ne_tient_pas_passe_a_la_ligne",
     "les pastilles ne passent jamais à la ligne : elles sont coupées"),
    (A, "const detail::Cout k{c.deborde, c.coupe, nr, forme, deplacees, poids};",
     "const detail::Cout k{c.deborde, nr, c.coupe, forme, deplacees, poids};", T, "ce_qui_ne_tient_pas_passe_a_la_ligne",
     "une ligne coupée est préférée à deux rangées entières"),
    (A, "const detail::Cout k{c.deborde, c.coupe, nr, forme, deplacees, poids};",
     "const detail::Cout k{c.deborde, c.coupe, nr, forme, poids, deplacees};", T, "ce_qui_ne_tient_pas_passe_a_la_ligne",
     "« Exemple » descend avec la normale au lieu de rester en haut"),
    (A, "poids += 4 >> j;", "poids += 1 << j;", T, "ce_qui_ne_tient_pas_passe_a_la_ligne",
     "à place égale, la normale descend avant « Exemple »"),
    (A, "c.w[P_PERIMEE] = m.perimee_courte;", "c.w[P_PERIMEE] = m.w[P_PERIMEE];", T, "ce_qui_tient_reste_sur_une_ligne",
     "la forme courte des données périmées n'est jamais prise"),
    (A, "constexpr int libres[3] = {P_NORMALE, P_PERIMEE, P_EXEMPLE};", "constexpr int libres[3] = {P_NORMALE, P_PERIMEE, P_PAUSE};",
     T, "ce_qui_ne_tient_pas_passe_a_la_ligne", "« Exemple » ne descend jamais (« Auto en pause » peut quitter le mode)"),
]
