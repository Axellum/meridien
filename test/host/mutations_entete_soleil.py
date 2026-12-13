"""Mutations de la teinte des en-têtes des cases des frises (components/core/include/ecran/entete_soleil.hpp, la carte Vigie de Home
Assistant du 13/12/2026), lues par lancer.py --mutations.

Même format que MUTATIONS_ACCUEIL_B : (fichier du noyau, texte exact à remplacer — il doit apparaître UNE fois —, remplacement, test qui
doit échouer, nom de la fonction de test qui doit être citée, ce que la mutation simule). Une mutation « non détectée » ou « détectée par
autre chose » fait échouer le lanceur.

Chaque mutation casse UNE règle de l'en-tête : les seuils de la lumière lue comme du soleil, le milieu des pas de dix minutes, la part
d'une heure de lever, la nuit, la lumière inconnue, la part d'un jour, le verre sans soleil. Choisies à la main : elles ne disent pas que
« tout » est testé, seulement que ces règles-là le sont.
"""

T = "test_entete_soleil.cpp"
E = "entete_soleil.hpp"

MUTATIONS_ENTETE_SOLEIL = [
    (E, "inline constexpr int RIEN_SOUS_PM = 300;", "inline constexpr int RIEN_SOUS_PM = 0;", T,
     "rien_sous_trente_pour_cent_plein_des_quatre_vingts", "un ciel couvert dore l'en-tête"),
    (E, "inline constexpr int PLEIN_DES_PM = 800;", "inline constexpr int PLEIN_DES_PM = 1000;", T,
     "rien_sous_trente_pour_cent_plein_des_quatre_vingts", "le plein soleil n'est atteint qu'au ciel parfaitement clair"),
    (E, "if (part_ciel_clair_pm < 0) {\n        return INCONNUE;", "if (part_ciel_clair_pm < -1) {\n        return INCONNUE;", T,
     "rien_sous_trente_pour_cent_plein_des_quatre_vingts", "une lumière inconnue est lue comme une nuit"),
    (E, "est_leve(debut_s + PAS_S / 2 + static_cast<std::int64_t>(j) * PAS_S)",
     "est_leve(debut_s + static_cast<std::int64_t>(j) * PAS_S)", T, "les_pas_de_dix_minutes_ou_le_soleil_est_leve",
     "chaque pas est lu à son début au lieu de son milieu"),
    (E, "return s * (leves < PAS_PAR_HEURE ? leves : PAS_PAR_HEURE) / PAS_PAR_HEURE;", "return s;", T,
     "une_heure_de_lever_est_a_moitie_eclairee_au_plus", "une heure de lever est dorée comme une heure de plein jour"),
    (E, "if (leves <= 0) {\n        return 0; // la nuit", "if (leves < 0) {\n        return 0; // la nuit", T,
     "une_heure_de_lever_est_a_moitie_eclairee_au_plus", "la nuit, une lumière inconnue rend l'en-tête inconnu"),
    (E, "if (s == INCONNUE) {\n        return INCONNUE;\n    }\n    return s *", "if (s == INCONNUE) {\n        return 0;\n    }\n    return s *",
     T, "une_heure_de_lever_est_a_moitie_eclairee_au_plus", "une heure de jour sans lumière connue passe pour sans soleil"),
    (E, "if (ensoleillement_min < 0 || duree_jour_min <= 0) {", "if (ensoleillement_min < 0) {", T,
     "un_jour_ses_heures_de_soleil_sur_la_duree_du_jour", "une durée du jour nulle divise par zéro"),
    (E, "static_cast<std::int64_t>(ensoleillement_min) * 1000 / duree_jour_min), 0,\n                          1000);",
     "static_cast<std::int64_t>(ensoleillement_min) * 1000 / duree_jour_min), 0,\n                          2000);", T,
     "un_jour_ses_heures_de_soleil_sur_la_duree_du_jour", "plus de soleil que de jour n'est plus borné"),
    (E, "if (part_pm <= 0) {\n        return p.verre;", "if (part_pm < 0) {\n        return p.verre_soleil;", T,
     "le_verre_tire_vers_l_or", "une part inconnue dore l'en-tête"),
]
