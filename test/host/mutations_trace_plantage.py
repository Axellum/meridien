"""Mutations du noyau « trace d'un plantage » (trace_plantage.hpp), lues par lancer.py --mutations. Même format que MUTATIONS.

Chaque mutation simule une erreur qui mettrait une donnée de la pile dans la trace, ferait passer une mémoire quelconque pour un
plantage, ou rendrait la ligne inutilisable. Non couvert : la capture pendant un vrai plantage (main/trace_plantage.cpp).
"""

TRACE = "trace_plantage.hpp"
T = "test_trace_plantage.cpp"

MUTATIONS_TRACE_PLANTAGE = [
    (TRACE, "|| !adresse_de_code(mot, plages)) {", ") {", T, "seules_les_adresses_du_code_sont_gardees",
     "une donnée de la pile (un mot de passe) finit dans la trace"),
    (TRACE, "return adresse_de_code(a, plages) ? a : 0u;", "return a;", T, "un_registre_hors_du_code_est_ecarte",
     "des lettres d'un texte qui a écrasé la pile sortent par pc ou ra"),
    (TRACE, "a < p.fin", "a <= p.fin", T, "seules_les_adresses_du_code_sont_gardees", "la fin de la plage de code est prise pour du code"),
    (TRACE, "a >= p.debut", "a > p.debut", T, "seules_les_adresses_du_code_sont_gardees", "la première adresse du code est refusée"),
    (TRACE, "if (t.nb_adresses >= MAX_ADRESSES ||", "if (t.nb_adresses > MAX_ADRESSES ||", T,
     "la_liste_pleine_garde_les_plus_recentes", "une adresse de trop est écrite hors du tableau"),
    (TRACE, "if (t.nb_adresses > 0 && t.adresses[t.nb_adresses - 1] == mot) {", "if (false) {", T,
     "une_adresse_repetee_ne_prend_qu_une_place", "une adresse répétée remplit la liste"),
    (TRACE, "(c >= ' ' && c <= '~') ? c : '?'", "c", T, "texte_coupe_et_nettoye", "un caractère de contrôle passe dans le journal"),
    (TRACE, "i + 1 < N && depuis", "i < N && depuis", T, "texte_coupe_et_nettoye", "un texte trop long n'a plus de zéro final"),
    (TRACE, "return t.marque == MARQUE && ", "return ", T, "une_memoire_quelconque_n_est_pas_une_trace",
     "une trace sans marque est acceptée"),
    (TRACE, "t.format == FORMAT && ", "", T, "une_memoire_quelconque_n_est_pas_une_trace", "une trace d'un autre format est acceptée"),
    (TRACE, " && t.somme == somme(t);", ";", T, "chaque_champ_compte_dans_la_somme", "une trace abîmée est acceptée"),
    (TRACE, "t.nb_adresses <= MAX_ADRESSES &&", "true &&", T, "une_trace_dangereuse_est_refusee", "le nombre d'adresses n'est pas borné"),
    (TRACE, "t.tache[sizeof t.tache - 1] == '\\0' && ", "", T, "une_trace_dangereuse_est_refusee", "un nom de tâche sans fin est accepté"),
    (TRACE, "t.detail[sizeof t.detail - 1] == '\\0' && ", "", T, "une_trace_dangereuse_est_refusee", "un texte sans fin est accepté"),
    (TRACE, "t.demarrage, t.total, t.elf, t.nb_adresses}", "t.demarrage, t.total, t.nb_adresses}", T,
     "chaque_champ_compte_dans_la_somme", "l'empreinte de l'ELF n'est pas protégée"),
    (TRACE, "for (int i = 28; i >= 0; i -= 4) {", "for (int i = 24; i >= 0; i -= 4) {", T, "la_ligne_dit_tout",
     "le premier chiffre des adresses manque"),
    (TRACE, "LIGNE_MAX = 640;", "LIGNE_MAX = 480;", T, "la_plus_longue_ligne_tient", "la ligne la plus longue est coupée"),
    (TRACE, "if (n + 1 < capacite) {", "if (n < capacite) {", T, "la_plus_longue_ligne_tient", "le zéro final sort du tampon"),
    ("api_reglages.hpp", "if (!s.dernier_plantage.empty())", "if (true)", "test_api_reglages.cpp", "systeme_decrit_l_appareil",
     "l'API annonce un plantage vide"),
]
