"""Mutations du noyau « garde du Wi-Fi » (garde_wifi.hpp), lues par lancer.py --mutations. Même format que MUTATIONS.

Chaque mutation simule une garde qui laisse l'écran hors ligne, ou qui coupe une connexion qui marche ou qui est en train d'aboutir.
Non couvert : l'exécution (main/reseau.cpp).
"""

GARDE = "garde_wifi.hpp"
T = "test_garde_wifi.cpp"

MUTATIONS_GARDE_WIFI = [
    (GARDE, " || v.adresse) {", ") {", T, "en_ligne_elle_se_tait",
     "la garde coupe une connexion qui marche"),
    (GARDE, " || v.occupe", "", T, "elle_n_interrompt_ni_essai_ni_recherche",
     "la garde interrompt l'essai d'un nouveau réseau ou une recherche"),
    (GARDE, "!v.reseau_connu || ", "", T, "sans_reseau_connu_elle_se_tait", "un appareil neuf est relancé sans fin"),
    (GARDE, "        s.relancer = true;\n", "", T, "associe_sans_adresse_relance_apres_le_silence",
     "la garde ne relance jamais : l'écran reste hors ligne"),
    (GARDE, ">= g.silence_ms) {", "> g.silence_ms) {", T, "associe_sans_adresse_relance_apres_le_silence",
     "la relance vient une période trop tard"),
    (GARDE, " || g.coupures != v.coupures;", ";", T, "box_eteinte_la_boucle_normale_suffit",
     "la garde se mêle de la boucle normale quand la box est éteinte"),
    (GARDE, " || g.associe != v.associe", "", T, "une_association_compte_comme_un_signe",
     "la garde coupe une association toute fraîche"),
    (GARDE, "        s.relancer = true;\n        g.depuis_ms = maintenant_ms;\n", "        s.relancer = true;\n", T,
     "l_attente_double_puis_plafonne", "après une relance, les suivantes ne sont plus espacées comme prévu"),
    (GARDE, "g.silence_ms = g.silence_ms * 2 < SILENCE_MAX_MS ? g.silence_ms * 2 : SILENCE_MAX_MS;", "", T,
     "l_attente_double_puis_plafonne", "l'attente ne s'allonge pas"),
    (GARDE, "? g.silence_ms * 2 : SILENCE_MAX_MS;", "? g.silence_ms * 2 : g.silence_ms * 2;", T, "l_attente_double_puis_plafonne",
     "l'attente s'allonge sans fin"),
    (GARDE, "        g.depuis_ms = maintenant_ms;\n    } else if", "        g.depuis_ms = maintenant_ms;\n        g.silence_ms = SILENCE_MS;\n    } else if",
     T, "la_coupure_de_la_relance_ne_remet_pas_l_attente_a_zero", "la relance efface sa propre attente : elle revient toutes les 90 s"),
]
