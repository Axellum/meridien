"""Mutations de l'âge de la météo (age_meteo.hpp, meteo_synthese.hpp, vigie_point.hpp, accueil_frises.hpp ; ADR-0052), lues par
lancer.py --mutations. Même format que MUTATIONS_ACCUEIL_FRISES : (fichier du noyau, texte exact présent UNE fois, remplacement, test
qui doit échouer, fonction citée ou None, ce que la mutation simule).
"""

T = "test_age_meteo.cpp"
P = "test_vigie_point_service.cpp"
F = "test_accueil_frises.cpp"
A = "age_meteo.hpp"
S = "meteo_synthese.hpp"
V = "vigie_point.hpp"
H = "accueil_frises.hpp"

MUTATIONS_AGE_METEO = [
    (A, "age < HEURE_SEULE_MAX_S", "age <= HEURE_SEULE_MAX_S", T, "a_partir_d_un_jour_la_date",
     "un jour plus tard, « 7 h 52 » se lit comme ce matin"),
    (A, "if (donnees_s > 0) {", "if (true) {", T, "sans_instant_la_phrase_courte", "un relevé sans heure est daté de 1970"),
    (A, "maintenant_s > 0 && age >= 0", "maintenant_s > 0", T, "a_partir_d_un_jour_la_date",
     "une horloge qui a reculé donne une heure à venir"),
    (S, "    if (r.ancienne && (r.donnees_s <= 0 || ", "    if (false && (r.donnees_s <= 0 || ", T, "la_source_qui_se_dit_vieille_est_crue",
     "la vieille météo de Vigie s'affiche comme fraîche"),
    (S, "depuis_s < GRACE_SANS_RESEAU_S", "depuis_s <= GRACE_SANS_RESEAU_S", T, "sans_reseau_l_essai_du_vaut_trois_echecs",
     "la minute de grâce déborde"),
    (S, "        empeche = retenu;", "        empeche = false;", T, "sans_reseau_l_essai_du_vaut_trois_echecs",
     "le retour du réseau rajeunit la météo avant toute réponse"),
    (S, "        empeche = retenu;", "", T, "une_coupure_entre_deux_essais_ne_compte_que_tant_qu_elle_dure",
     "une coupure brève périme la météo du NWS pour une heure"),
    (S, "return empeche && echecs_consecutifs < ECHECS_POUR_PERIME ? ECHECS_POUR_PERIME : echecs_consecutifs;",
     "return echecs_consecutifs;", T, "une_coupure_perime_la_meteo_a_trente_minutes",
     "Wi-Fi coupé, la météo reste actuelle deux heures"),
    (S, "r.donnees_s <= 0 || maintenant_s - r.donnees_s > AGE_PERIME_PAR_ECHECS_S", "true", T,
     "une_vieille_reponse_est_datee_par_la_precedente", "une météo de 19 minutes est grisée"),
    (S, "a_jour_s > r.donnees_s && a_jour_s <= r.recu_a_s", "a_jour_s <= r.recu_a_s", T,
     "une_vieille_reponse_est_datee_par_la_precedente", "une date plus vieille remplace celle de la réponse"),
    (V, 'if (lire_age(racine.champ("current_age_s"), age)) {', "if (false) {", P, "l_age_que_donne_vigie_date_la_meteo",
     "l'âge que donne Vigie est ignoré : « périmée » sans date, même pour vingt minutes"),
    (V, "age <= JOURS_VIEUX_S)", "false)", P, "l_age_que_donne_vigie_date_la_meteo", "des jours vieux d'une heure grisent tout l'écran"),
    (V, "age <= JOURS_VIEUX_S)", "true)", P, "l_age_que_donne_vigie_date_la_meteo", "des jours vieux ne se disent jamais"),
    (V, "&& age_s >= 0 && age_s <= AGE_LISIBLE_MAX_S", "", P, "l_age_que_donne_vigie_date_la_meteo", "un âge négatif ou absurde date la météo"),
    (S, "r.ancienne && !r.age_donne && a_jour_s", "r.ancienne && a_jour_s", P, "l_age_que_donne_vigie_date_la_meteo",
     "une réponse reçue il y a dix minutes rajeunit une météo de trois heures"),
    (V, "        r.age_donne = true;\n", "", P, "l_age_que_donne_vigie_date_la_meteo", "l'âge du moment est remplacé"),
    (V, "    r.age_donne = jours_dates;\n", "", P, "l_age_que_donne_vigie_date_la_meteo", "l'âge des jours est remplacé"),
    (V, "    m.releve.ancienne = false;", "    ", P, "l_age_que_donne_vigie_date_la_meteo",
     "après une seule réponse périmée, la météo à jour reste grisée jusqu'au redémarrage"),
    (V, "r.recu_a_s - quart > AGE_NORMAL_D_UN_QUART_S", "true", P, "une_vieille_meteo_de_vigie_est_dite_perimee",
     "une pluie fraîche date une météo qui ne l'est pas"),
    (V, "p.proche_source == visuel::SourcePluieProche::Modele && ", "", P, "une_vieille_meteo_de_vigie_est_dite_perimee",
     "l'heure du radar date le modèle"),
    (H, "return donnees_s > 0 && maintenant_s - donnees_s <= meteo::DELAI_QUARTS_PERIMES_S;", "return true;", F,
     "une_pluie_proche_de_plus_de_trente_minutes_se_tait", "« Pluie dans 10 min » d'une prévision de 45 min"),
    (H, "!p->perimee && pluie_proche_sure", "pluie_proche_sure", F, "une_pluie_proche_de_plus_de_trente_minutes_se_tait",
     "des prévisions périmées annoncent encore la pluie"),
    (H, "    if (!m.connue || !m.perimee || maintenant_s <= 0) {\n        return;", "    if (true) {\n        return;", F,
     "une_meteo_perimee_donne_la_prevision_de_l_heure", "la température d'hier reste en grand"),
    (H, "!m.perimee || maintenant_s <= 0", "!m.perimee", F, "une_meteo_perimee_donne_la_prevision_de_l_heure",
     "au démarrage, la météo du cache est effacée"),
    (H, "    m.ressenti_dix = INCONNU_DIX;\n", "", F, "une_meteo_perimee_donne_la_prevision_de_l_heure",
     "le ressenti d'hier reste à côté de la prévision"),
]
