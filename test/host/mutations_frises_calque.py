"""Mutations du calque du glissé des frises (components/core/include/ecran/frises_calque.hpp, ADR-0035), lues par lancer.py --mutations.

Même format que MUTATIONS_FRISES_GLISSE : (fichier du noyau, texte exact à remplacer — il doit apparaître UNE fois —, remplacement, test
qui doit échouer, nom de la fonction de test qui doit être citée, ce que la mutation simule). Une mutation « non détectée » ou « détectée
par autre chose » fait échouer le lanceur.

Chaque mutation casse UNE règle de l'en-tête : les tranches bout à bout, les colonnes d'une tranche et leurs voisines, la taille des
coins du verre, la marge d'anticrénelage du bord fixe. Choisies à la main : elles ne disent pas que « tout » est testé.
"""

T = "test_frises_calque.cpp"
C = "frises_calque.hpp"

MUTATIONS_FRISES_CALQUE = [
    # Les tranches.
    (C, "(largeur + pas - 1) / pas", "largeur / pas", T, "les_tranches_couvrent_la_bande",
     "la dernière tranche, plus courte, est oubliée : le bout de la bande n'est jamais dessiné"),
    (C, "return {debut, debut + pas < largeur ? debut + pas : largeur};", "return {debut, debut + pas};", T,
     "les_tranches_couvrent_la_bande", "la dernière tranche déborde de la bande (dessin hors de l'image)"),
    # Les colonnes d'une tranche.
    (C, "p.premiere = premiere > voisines ? premiere - voisines : 0;", "p.premiere = premiere;", T,
     "les_colonnes_d_une_tranche_et_leurs_voisines",
     "pas de voisine à gauche : la ligne de la lumière s'arrête au bord gauche de chaque tranche"),
    (C, "p.derniere = derniere + voisines < b.n_total ? derniere + voisines : b.n_total - 1;", "p.derniere = derniere;", T,
     "les_colonnes_d_une_tranche_et_leurs_voisines",
     "pas de voisine à droite : la ligne de la lumière s'arrête avant le bord droit de chaque tranche"),
    (C, "premiere > voisines ? premiere - voisines : 0", "premiere > 1 ? premiere - 1 : 0", T, "trois_voisines_pour_la_courbe",
     "le mode A n'a qu'une voisine à gauche : la courbe des températures change de pente au bord gauche de chaque tranche"),
    (C, "derniere + voisines < b.n_total ? derniere + voisines : b.n_total - 1", "derniere + 1 < b.n_total ? derniere + 1 : b.n_total - 1",
     T, "trois_voisines_pour_la_courbe",
     "le mode A n'a qu'une voisine à droite : la courbe des températures change de pente au bord droit de chaque tranche"),
    (C, "glisse::bord(b, premiere + 1) <= x0", "glisse::bord(b, premiere + 1) < x0", T,
     "les_colonnes_d_une_tranche_et_leurs_voisines", "une colonne qui finit pile au bord de la tranche compte comme touchée"),
    (C, "glisse::bord(b, derniere + 1) < x1", "glisse::bord(b, derniere + 1) <= x1", T,
     "les_colonnes_d_une_tranche_et_leurs_voisines", "une colonne qui commence pile au bord droit compte comme touchée"),
    # Les coins du verre.
    (C, "const int c = rayon + 1;", "const int c = rayon;", T, "deux_coins_de_la_carte_entrent_dans_la_frise_des_heures",
     "les coins fixes oublient le pixel d'anticrénelage de l'arc"),
    # Le bord fixe et le verre.
    (C, "const float m = filet + 1.0F;", "const float m = filet;", T, "le_bord_fixe_et_le_verre_qui_glisse",
     "le pixel d'anticrénelage du filet glisse avec la frise"),
    (C, "return dx * dx + dy * dy > r * r;", "return dx * dx + dy * dy > (r + 3.0F) * (r + 3.0F);", T,
     "le_bord_fixe_et_le_verre_qui_glisse", "l'arc du bord fixe est trop petit : le filet du coin glisse avec la frise"),
    # Les coins du ciel (ADR-0039).
    (C, "const bool haut = 2 * (y - r.y) < r.h;", "const bool haut = true;", T, "les_coins_du_ciel",
     "les coins du bas prennent le rayon de ceux du haut"),
    (C, "std::int64_t v = static_cast<std::int64_t>(rayon) * 256 - d + 128;", "std::int64_t v = static_cast<std::int64_t>(rayon) * 256 - d;",
     T, "les_coins_du_ciel", "le bord de l'arc est décalé d'un demi-pixel vers l'intérieur"),
    (C, "rayon = 2 * rayon > r.w ? r.w / 2 : rayon;", "", T, "les_coins_du_ciel",
     "un rayon plus large que le rectangle n'est plus borné"),
    # Les cases (ADR-0042).
    (C, "const int x0 = glisse::bord(b, i) + marge;", "const int x0 = glisse::bord(b, i);", T, "les_cases_et_leurs_ecarts",
     "la case touche le bord gauche de sa colonne : plus d'écart entre deux cases"),
    (C, "const Rect c = {x0, 0, glisse::bord(b, i + 1) - marge - x0, h};", "const Rect c = {x0, 0, glisse::bord(b, i + 1) - x0, h};", T,
     "les_cases_et_leurs_ecarts", "la case touche le bord droit de sa colonne"),
    (C, "return couverture(x, y, c, rayon, rayon);", "return couverture(x, y, c, rayon, 0);", T, "les_cases_et_leurs_ecarts",
     "les coins du bas des cases restent droits"),
]
