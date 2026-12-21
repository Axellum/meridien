"""Mutations de la position qui quitte l'écran (position_envoyee.hpp, ADR-0047), lues par lancer.py --mutations.

Même format que les autres fichiers de mutations : (fichier du noyau, texte exact à remplacer — il doit apparaître UNE fois —, remplacement,
test qui doit échouer, nom de la fonction de test qui doit être citée, ce que la mutation simule). Choisies à la main sur les règles du
fichier : l'arrondi (au plus proche, la moitié loin de zéro, le signe), la maille de Vigie et sa valeur `cell`, l'écriture à deux décimales.
Que chaque requête appelle bien cette règle est vu par les mutations de son propre fichier (mutations_vigie.py, mutations_vigie_point.py,
mutations_climat.py, mutations_meteo_appareil.py, mutations_fournisseurs_natifs.py).
"""

T = "test_position_envoyee.cpp"
P = "position_envoyee.hpp"

MUTATIONS_POSITION_ENVOYEE = [
    # --- arrondi ---
    (P, "const std::int64_t r = (a + pas / 2) / pas * pas;", "const std::int64_t r = (a + pas / 2 - 1) / pas * pas;",
     T, "le_noeud_de_vigie_est_le_plus_proche_la_moitie_loin_de_zero", "la moitié est arrondie vers zéro"),
    (P, "const std::int64_t r = (a + pas / 2) / pas * pas;", "const std::int64_t r = a / pas * pas;",
     T, "le_noeud_de_vigie_est_le_plus_proche_la_moitie_loin_de_zero", "la coordonnée est tronquée au lieu d'être arrondie"),
    (P, "return static_cast<std::int32_t>(v < 0 ? -r : r);", "return static_cast<std::int32_t>(r);",
     T, "le_noeud_de_vigie_est_le_plus_proche_la_moitie_loin_de_zero", "une coordonnée négative perd son signe (l'ouest devient l'est)"),
    # --- la maille de Vigie et sa valeur `cell` ---
    (P, "inline constexpr std::int32_t NOEUD_VIGIE_E5 = 5000;", "inline constexpr std::int32_t NOEUD_VIGIE_E5 = 1000;",
     T, "le_noeud_de_vigie_est_le_plus_proche_la_moitie_loin_de_zero", "Vigie reçoit un nœud de 0,01 °, plus fin que sa prévision"),
    (P, 'inline constexpr std::string_view CELLULE_VIGIE = "0.05";', 'inline constexpr std::string_view CELLULE_VIGIE = "0.01";',
     T, "deux_lieux_de_la_meme_maille_donnent_les_memes_adresses", "`cell` ne dit plus la maille du nœud envoyé : Vigie refuse (422)"),
    # --- écriture à deux décimales ---
    (P, "std::int64_t c = pour_tiers_e5(v) / PAS_TIERS_E5;", "std::int64_t c = v / PAS_TIERS_E5;",
     T, "deux_decimales_sans_moins_devant_zero", "l'écriture tronque au lieu d'arrondir"),
    (P, "    if (c < 0) {", "    if (v < 0) {",
     T, "deux_decimales_sans_moins_devant_zero", "« -0.00 » pour un lieu un peu à l'ouest ou au sud de zéro"),
    (P, "    s.car(static_cast<char>('0' + (c % 100) / 10));\n", "",
     T, "deux_decimales_sans_moins_devant_zero", "le premier chiffre après la virgule disparaît (0.07 devient 0.7)"),
    (P, "    } while (entier > 0);", "    } while (false);",
     T, "deux_decimales_sans_moins_devant_zero", "seul le dernier chiffre de la partie entière est écrit (45.90 devient 5.90)"),
    (P, "inline constexpr std::size_t LONGITUDE_TEXTE_MAX = 7;", "inline constexpr std::size_t LONGITUDE_TEXTE_MAX = 6;",
     T, "deux_decimales_sans_moins_devant_zero", "les tampons des requêtes oublient un caractère de « -180.00 »"),
]
