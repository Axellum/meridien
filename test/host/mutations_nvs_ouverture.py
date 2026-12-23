"""Mutations de l'ouverture de la mémoire des réglages (nvs_ouverture.hpp), lues par lancer.py --mutations (même format que MUTATIONS)."""

T = "test_nvs_ouverture.cpp"
H = "nvs_ouverture.hpp"

MUTATIONS_NVS_OUVERTURE = [
    (H, "return e == Etat::PagesPleines || e == Etat::AutreFormat;", "return e != Etat::Ouverte;", T,
     "une_erreur_qui_dure_demarre_sans_reglages_et_n_efface_pas", "toute erreur efface les réglages : l'ancien défaut"),
    (H, "return e == Etat::PagesPleines || e == Etat::AutreFormat;", "return e == Etat::PagesPleines;", T,
     "les_deux_cas_prevus_reformatent_une_fois_confirmes", "une partition d'un autre format ne s'ouvre plus jamais"),
    (H, " && e == precedent", "", T, "un_cas_prevu_vu_une_seule_fois_n_efface_pas", "l'erreur n'est pas confirmée avant d'effacer"),
    (H, "!r.effacement_tente && ", "", T, "jamais_deux_effacements", "la flash est effacée à chaque essai"),
    (H, "r.effacement_tente = true;", "", T, "un_effacement_rate_n_est_pas_retente_mais_il_est_dit",
     "un effacement est tenté sans être dit, et retenté"),
    (H, " && r.essais < ESSAIS_MAX", "", T, "jamais_d_effacement_au_dernier_essai",
     "la mémoire est effacée au dernier essai et jamais rouverte"),
    (H, "ESSAIS_MAX = 5;", "ESSAIS_MAX = 1;", T, "une_erreur_passagere_ne_fait_rien_perdre", "pas de nouvel essai"),
]
