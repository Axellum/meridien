"""Mutations du glissé des frises (components/core/include/ecran/frises_glisse.hpp, ADR-0035), lues par lancer.py --mutations.

Même format que MUTATIONS_ACCUEIL_B : (fichier du noyau, texte exact à remplacer — il doit apparaître UNE fois —, remplacement, test qui
doit échouer, nom de la fonction de test qui doit être citée, ce que la mutation simule). Une mutation « non détectée » ou « détectée par
autre chose » fait échouer le lanceur.

Chaque mutation casse UNE règle écrite dans l'en-tête et dans l'ADR-0035 : la bande au même arrondi que la frise immobile, les butées,
l'alignement sur la colonne la plus proche, la part du chemin, les colonnes visibles, le geste (horizontal, une fois pour toutes, sans
sauter du seuil, appui court), le retour après 30 s, l'ancre, l'échelle en mouvement. Choisies à la main : elles ne disent pas que
« tout » est testé, seulement que ces règles-là le sont.
"""

T = "test_frises_glisse.cpp"
G = "frises_glisse.hpp"

MUTATIONS_FRISES_GLISSE = [
    # La bande et les butées.
    (G, "(static_cast<std::int64_t>(b.largeur) * i + b.n_visibles / 2) / b.n_visibles", "(static_cast<std::int64_t>(b.largeur) * i) / b.n_visibles",
     T, "la_bande_prolonge_la_frise_immobile", "les colonnes de la bande ne sont plus celles de la frise immobile (bords tronqués)"),
    (G, "b.n_total > b.n_visibles ? b.n_total - b.n_visibles : 0", "b.n_total > b.n_visibles ? b.n_total - b.n_visibles + 1 : 0", T,
     "les_butees", "la butée de droite laisse passer une colonne de trop (un trou au bout de la frise)"),
    (G, "return decalage < 0 ? 0 : (decalage > m ? m : decalage);", "return decalage > m ? m : decalage;", T, "les_butees",
     "pas de butée à gauche : la frise part avant « maintenant »"),
    # L'alignement au lâcher.
    (G, "if (k < colonne_max(b) && bord(b, k + 1) - d <= d - bord(b, k)) {", "if (k < colonne_max(b) && bord(b, k + 1) - d < d - bord(b, k)) {",
     T, "l_alignement_va_a_la_colonne_la_plus_proche", "à mi-chemin, la frise revient en arrière au lieu d'aller à la suivante"),
    (G, "        return k + 1;\n    }\n    return k;", "        return k;\n    }\n    return k;", T,
     "l_alignement_va_a_la_colonne_la_plus_proche", "au lâcher, la frise s'aligne toujours sur la colonne de gauche, même la plus loin"),
    (G, "return static_cast<int>(static_cast<std::int64_t>(d - bord(b, k)) * 1000 / pas);",
     "return static_cast<int>(static_cast<std::int64_t>(d - bord(b, k)) * 100 / pas);", T, "colonne_gauche_et_part_du_chemin",
     "la part du chemin est comptée en centièmes au lieu de millièmes"),
    (G, "while (i < b.n_total && bord(b, i) < d + b.largeur) {", "while (i < b.n_total && bord(b, i) <= d + b.largeur) {", T,
     "les_colonnes_visibles", "la colonne qui commence au bord droit compte comme visible : la frise au repos n'est plus celle d'avant"),
    # Le geste.
    (G, "if (dx * dx + dy * dy <= seuil * seuil) {", "if (dx * dx + dy * dy < seuil * seuil) {", T, "un_appui_court_reste_un_appui_court",
     "un doigt pile au seuil n'est plus un appui court"),
    (G, "if (d.frise != Frise::Aucune && peut_defiler && adx > ady) {", "if (d.frise != Frise::Aucune && peut_defiler && adx >= ady) {", T,
     "un_glisse_vertical_ou_ailleurs_ne_fait_rien", "un glissé en diagonale exacte fait défiler la frise"),
    (G, "if (d.frise != Frise::Aucune && peut_defiler && adx > ady) {", "if (d.frise != Frise::Aucune && adx > ady) {", T,
     "un_glisse_vertical_ou_ailleurs_ne_fait_rien", "une frise qui ne peut pas défiler prend le glissé (et perd l'appui court)"),
    (G, "        n.x_prise = x;\n", "", T, "un_glisse_horizontal_fait_defiler_la_frise",
     "la frise suit le doigt depuis le point de pose : elle saute de la longueur du seuil"),
    (G, "return borner(b, d.decalage0 - (x - d.x_prise));", "return borner(b, d.decalage0 + (x - d.x_prise));", T,
     "un_glisse_horizontal_fait_defiler_la_frise", "la frise part à l'opposé du doigt"),
    (G, "    if (d.geste != Geste::Indecis) {\n        return d;\n    }", "    if (d.geste == Geste::Rien) {\n        return d;\n    }", T,
     "un_glisse_horizontal_fait_defiler_la_frise", "le geste se redécide à chaque mouvement : un glissé devient « autre » en chemin"),
    (G, "constexpr bool appui_court(const Doigt &d) noexcept { return d.geste == Geste::Indecis; }",
     "constexpr bool appui_court(const Doigt &d) noexcept { return d.geste != Geste::Glisse; }", T,
     "un_glisse_vertical_ou_ailleurs_ne_fait_rien", "un glissé vertical sur une frise ouvre la page entière"),
    # Le retour seul.
    (G, "inline constexpr std::uint32_t RETOUR_MS = 30000;", "inline constexpr std::uint32_t RETOUR_MS = 20000;", T,
     "le_retour_seul_apres_trente_secondes", "la frise revient après 20 s au lieu de 30"),
    (G, "return decalage != 0 && !doigt_dessus &&", "return decalage != 0 &&", T, "le_retour_seul_apres_trente_secondes",
     "la frise revient sous le doigt qui la tient"),
    (G, "static_cast<std::uint32_t>(maintenant_ms - dernier_toucher_ms) >= RETOUR_MS",
     "static_cast<std::int64_t>(maintenant_ms) - dernier_toucher_ms >= RETOUR_MS", T, "le_retour_seul_apres_trente_secondes",
     "au rebouclage du compteur (49 jours), la frise ne revient plus"),
    # L'ancre.
    (G, "    if (d == 0 || instants == nullptr) {\n        return a;", "    if (instants == nullptr) {\n        return a;", T,
     "sans_sa_colonne_la_frise_revient_a_maintenant", "une frise à « maintenant » s'accroche à une heure au lieu de suivre le temps"),
    (G, "a.reste = d - bord(b, k);", "a.reste = 0;", T, "la_frise_deplacee_garde_sa_colonne",
     "de nouvelles données pendant le glissé font sauter la frise sous le doigt"),
    (G, "return borner(b, bord(b, k) + a.reste);", "return bord(b, k) + a.reste;", T, "l_ancre_reste_entre_les_butees",
     "après de nouvelles données plus courtes, la frise reste au-delà de sa butée"),
    # L'échelle des températures.
    (G, "if (s == nullptr || s[i] == inconnu) {", "if (s == nullptr) {", T, "les_valeurs_inconnues_ne_comptent_pas",
     "une valeur inconnue étire l'échelle (un zéro inventé)"),
    (G, "for (int i = premiere < 0 ? 0 : premiere; i < premiere + n && i < n_total; ++i) {",
     "for (int i = premiere < 0 ? 0 : premiere; i <= premiere + n && i < n_total; ++i) {", T, "au_repos_l_echelle_est_celle_de_la_fenetre",
     "l'échelle au repos compte une colonne de trop : la frise à « maintenant » n'est plus celle d'avant"),
    (G, "return static_cast<int>(s >= 0 ? (s + 500) / 1000 : (s - 500) / 1000);", "return static_cast<int>(s / 1000);", T,
     "meler_arrondit_au_plus_proche", "le mélange des échelles est tronqué au lieu d'être arrondi"),
    (G, "    return meler(e0, e1, pm);\n}", "    return e1;\n}", T, "en_mouvement_l_echelle_passe_d_une_fenetre_a_l_autre",
     "l'échelle saute à celle de la fenêtre suivante dès le premier pixel"),
    (G, "const Etendue e1 = etendue(serie_a, serie_b, b.n_total, k + 1, b.n_visibles, inconnu);",
     "const Etendue e1 = etendue(serie_a, serie_b, b.n_total, k + 2, b.n_visibles, inconnu);", T,
     "en_mouvement_l_echelle_passe_d_une_fenetre_a_l_autre", "en mouvement, l'échelle vise la fenêtre d'après la suivante"),
    # Le jour sous le doigt (ADR-0039).
    (G, "    if (bx >= bord(b, b.n_total)) {\n        return -1;\n    }\n", "", T, "colonne_sous_suit_les_bords",
     "un toucher après le dernier jour (source courte) ouvre le dernier jour"),
    (G, "const int bx = borner(b, decalage) + x; // le pixel de la bande", "const int bx = x; // le pixel de la bande", T,
     "colonne_sous_suit_les_bords", "frise glissée, le toucher ouvre le jour de la fenêtre et non celui de la bande"),
    (G, "    while (i < b.n_total - 1 && bx >= bord(b, i + 1)) {\n        ++i;\n    }\n    return i;\n}\n\n// ---- le geste",
     "    while (i < b.n_total - 1 && bx > bord(b, i + 1)) {\n        ++i;\n    }\n    return i;\n}\n\n// ---- le geste", T,
     "colonne_sous_suit_les_bords", "le bord gauche d'un jour ouvre le jour d'avant"),
]
