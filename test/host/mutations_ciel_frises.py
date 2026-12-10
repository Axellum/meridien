"""Mutations du ciel des frises de l'accueil B (components/core/include/ecran/ciel_frises.hpp et les options de la trame du ciel
qu'il ajoute, visuel_ciel72_trame.hpp, ADR-0039), lues par lancer.py --mutations.

Même format que MUTATIONS_FRISES_GLISSE : (fichier du noyau, texte exact à remplacer — il doit apparaître UNE fois —, remplacement, test
qui doit échouer, nom de la fonction de test qui doit être citée, ce que la mutation simule). Une mutation « non détectée » ou « détectée
par autre chose » fait échouer le lanceur.

Chaque mutation casse UNE règle de l'en-tête : le ciel de minuit à minuit, le grain de la source, les nuages d'une heure native à
l'autre, la lumière d'un bloc, les prévisions riches d'abord, l'inconnu qui reste inconnu, le repli au grain du jour, les blocs de
pluie qui ne se recouvrent pas, le voile, la lumière et le passé, les nappes de nuit et leur lissage. Choisies à la main : elles ne
disent pas que « tout » est testé.
"""

T = "test_ciel_frises.cpp"
C = "ciel_frises.hpp"
TR = "visuel_ciel72_trame.hpp"

MUTATIONS_CIEL_FRISES = [
    # Le ciel et le grain.
    (C, "debut = ciel72::detail::minuit_suivant(debut, *e.fuseau);", "debut += 86400 / 2;", T, "le_ciel_va_de_minuit_a_minuit",
     "les jours du ciel ne commencent plus à minuit"),
    (C, "return h < GRAIN_1H_JUSQU_A_H ? 1 : (h < GRAIN_3H_JUSQU_A_H ? 3 : 6);", "return h < GRAIN_1H_JUSQU_A_H ? 1 : 3;", T,
     "le_grain_suit_la_source", "au-delà de 144 h, le grain de 6 h est pris pour 3 h"),
    (C, "const int v = v0 < 0 ? -1 : (v1 < 0 ? v0 : v0 + ((v1 - v0) * pas * 2 + (v1 >= v0 ? g : -g)) / (2 * g));",
     "const int v = v0;", T, "au_dela_de_72_h_les_nuages_vont_d_une_heure_native_a_l_autre",
     "au-delà de 72 h, les nuages restent en marches d'escalier au lieu d'aller d'une heure native à la suivante"),
    (C, "const int part = somme_lum >= somme_clair ? 1000 : somme_lum * 1000 / somme_clair;", "const int part = 1000;", T,
     "la_lumiere_d_un_bloc_suit_le_ciel_clair", "la lumière d'un bloc de 3 ou 6 h ne suit plus la part de ciel clair mesurée"),
    # Ce que dit la source.
    (C, "        if (ih >= 0) {", "        if (false) {", T, "les_previsions_riches_d_abord",
     "la série de 14 jours passe devant les prévisions riches des premières heures"),
    (C, "h.nuage[k] = static_cast<std::int8_t>(v[k] >= 0 && v[k] <= 100 ? v[k] : -1);",
     "h.nuage[k] = static_cast<std::int8_t>(v[k] >= 0 && v[k] <= 100 ? v[k] : 0);", T, "une_valeur_inconnue_reste_inconnue",
     "un étage de nuages inconnu devient un ciel clair"),
    # Le repli au grain du jour.
    (C, "const int jd = ih < 0 && is < 0 ? detail::indice_jour(p, t) : -1;", "const int jd = -1;", T,
     "hors_des_series_le_jour_de_la_source", "hors des séries horaires, le jour de la source est ignoré : un ciel clair inventé"),
    (C, "h.couche = static_cast<std::int8_t>(100 - (part + 5) / 10);", "h.couche = static_cast<std::int8_t>((part + 5) / 10);", T,
     "hors_des_series_le_jour_de_la_source", "la part de soleil du jour est prise pour sa couverture de nuages"),
    (C, "                fin_bloc = tk;\n", "", T, "hors_des_series_le_jour_de_la_source",
     "un bloc de pluie de 6 h déborde sur le jour qui suit la fin de la série : deux blocs l'un sur l'autre"),
    # Les blocs et le voile.
    (C, "return a < f.nb_blocs && f.blocs[a].debut_s <= t ? a : -1;", "return a < f.nb_blocs ? a : -1;", T,
     "la_pluie_au_grain_de_sa_source", "un instant sec avant un bloc de pluie est pris dans ce bloc"),
    (C, "const int force = 33 + 69 * intensite_pm(f->blocs[b].cent_mm_h) / 1000;", "const int force = 33;", T,
     "la_pluie_voile_le_ciel_sous_le_nuage", "le voile de la pluie ne dépend plus de sa force"),
    # La lumière et le passé.
    (C, "if (lumiere_hauteur > 0 && t >= lumiere_depuis_s) {", "if (lumiere_hauteur > 0) {", T, "la_lumiere_et_le_passe",
     "l'aire de la lumière est dessinée dans le passé du jour"),
    (C, "if (passe_avant_s != 0 && t < passe_avant_s) {", "if (false) {", T, "la_lumiere_et_le_passe",
     "le passé du jour n'est plus éteint"),
    # Les options de la trame ajoutées pour les frises.
    (TR, "p.nappes_de_nuit ? entre(nappe_nuit, teinte, jour256) : teinte", "teinte", T, "la_nuit_les_nappes_sont_ardoise",
     "la nuit, les nappes des frises restent blanches"),
    (TR, "for (int j = i - lissage / 2; j <= i + lissage / 2; ++j) {", "for (int j = i; j <= i; ++j) {", T,
     "le_lissage_des_nappes", "les nappes de la frise des jours ne sont plus lissées"),
]
