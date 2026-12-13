"""Mutations du ciel des frises de l'accueil B (components/core/include/ecran/ciel_frises.hpp et les options de la trame du ciel
qu'il ajoute, visuel_ciel72_trame.hpp, ADR-0039), lues par lancer.py --mutations.

Même format que MUTATIONS_FRISES_GLISSE : (fichier du noyau, texte exact à remplacer — il doit apparaître UNE fois —, remplacement, test
qui doit échouer, nom de la fonction de test qui doit être citée, ce que la mutation simule). Une mutation « non détectée » ou « détectée
par autre chose » fait échouer le lanceur.

Chaque mutation casse UNE règle de l'en-tête : le ciel de minuit à minuit, le grain de la source, les nuages d'une heure native à
l'autre, la lumière d'un bloc, les prévisions riches d'abord, l'inconnu qui reste inconnu, le repli au grain du jour, les blocs de
pluie qui ne se recouvrent pas, le voile, la lumière et le passé, ce qui tombe (le type de temps de l'heure, jamais celui du jour ; le
plus marquant d'un bloc), les quarts d'heure d'AROME-PI et leurs rafales, les suites dessinées colonne par colonne, les nappes de nuit
et leur lissage. Choisies à la main : elles ne disent pas que « tout » est testé.
"""

T = "test_ciel_frises.cpp"
C = "ciel_frises.hpp"
TR = "visuel_ciel72_trame.hpp"
S = "visuel_sous_nuage.hpp"

MUTATIONS_CIEL_FRISES = [
    # Le ciel et le grain.
    (C, "debut = ciel72::detail::minuit_suivant(debut, *e.fuseau);", "debut += 86400 / 2;", T, "le_ciel_va_de_minuit_a_minuit",
     "les jours du ciel ne commencent plus à minuit"),
    (C, "return visuel::grain_source_h(h < 100000 ? static_cast<int>(h) : 100000);", "return h < 72 ? 1 : 3;", T,
     "le_grain_suit_la_source", "une copie locale du grain qui ne suit plus la source : au-delà de 144 h, 3 h au lieu de 6 h"),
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
    (C, "const int force = 33 + 69 * intensite_pm(bl.cent_mm_h) / 1000;", "const int force = 33;", T,
     "la_pluie_voile_le_ciel_sous_le_nuage", "le voile de la pluie ne dépend plus de sa force"),
    # La teinte du voile : bleue le jour, l'ombre du ciel la nuit, au milieu du créneau (13/12/2026, vigie-api#274).
    (C, "rvb(ciel72::teinte_voile_pluie(f->ciel, bl.debut_s, bl.fin_s, pal.voile_pluie, pal.voile_pluie_nuit))",
     "rvb(pal.voile_pluie)", T, "la_nuit_le_voile_de_la_pluie_est_sombre",
     "la nuit, le voile de la pluie reste bleu et éclaircit le ciel"),
    (TR, "detail::entre(detail::rvb(nuit), detail::rvb(jour), jour256)",
     "detail::entre(detail::rvb(jour), detail::rvb(nuit), jour256)", T, "la_nuit_le_voile_de_la_pluie_est_sombre",
     "le voile prend l'ombre le jour et le bleu la nuit"),
    (TR, "detail::crepuscule_pm(c, debut_s + (fin_s - debut_s) / 2)", "detail::crepuscule_pm(c, debut_s)", T,
     "la_nuit_le_voile_de_la_pluie_est_sombre", "la teinte suit le début du créneau de pluie au lieu de son milieu"),
    # La lumière arrive dans le ciel (la trame la dessine sous la courbe du soleil, ADR-0040) ; le passé.
    (C, "        h.lumiere_wm2 = static_cast<std::int16_t>(lum);", "        h.lumiere_wm2 = static_cast<std::int16_t>(visuel::INCONNU);", T,
     "la_lumiere_d_un_bloc_suit_le_ciel_clair", "la lumière des frises n'arrive plus dans le ciel : l'arc reste vide"),
    (C, "if (passe_avant_s != 0 && t < passe_avant_s) {", "if (false) {", T, "le_passe_est_eteint",
     "le passé du jour n'est plus éteint"),
    # Ce qui tombe (ADR-0037) : le type de temps de l'heure, jamais celui du jour. La lecture du code de l'heure est partagée avec la
    # fenêtre d'un jour (sous_nuage::code_heure, testée aussi par test_visuel_sous_nuage) : ces deux-là la cassent vue des frises.
    (S, "            return p.heures[k].code;", "            return INCONNU;", T, "le_type_de_temps_dit_ce_qui_tombe",
     "la série des codes passe devant le type de temps des prévisions riches"),
    (S, "(p.serie_code_source == visuel::SourceSerieCode::HeuresPuisJour && i >= p.serie_code_horaire_nb)", "false", T,
     "le_code_d_un_jour_n_est_pas_celui_d_une_heure", "le code du jour du repli de Vigie est dessiné comme celui de chaque heure"),
    (C, "poser_avec_quarts(t, fin_bloc, cent, detail::signe_bloc(p, t, fin_bloc, cent, jd < 0));",
     "poser_avec_quarts(t, fin_bloc, cent, detail::signe_bloc(p, t, fin_bloc, cent, true));", T,
     "le_code_d_un_jour_n_est_pas_celui_d_une_heure", "un bloc au grain du jour lit les codes horaires au lieu de sa pluie seule"),
    (C, "(genre_du_code ? 10 : 0)", "0", T, "le_type_de_temps_dit_ce_qui_tombe",
     "dans un bloc de 3 h, la pluie que suppose la quantité l'emporte sur la neige que le code annonce"),
    (C, "if (w > meilleur) {\n            s = h;", "if (meilleur < 0) {\n            s = h;", T, "le_type_de_temps_dit_ce_qui_tombe",
     "un bloc prend le signe de sa première heure au lieu du plus marquant"),
    (C, "(!visuel::pluie_visible(cent) && s.vide())", "!visuel::pluie_visible(cent)", T, "le_type_de_temps_dit_ce_qui_tombe",
     "une neige annoncée sans quantité, ou un brouillard sec, ne fait plus de bloc"),
    (C, "if (b < 0 || !visuel::pluie_visible(f->blocs[b].cent_mm_h)) {", "if (b < 0) {", T, "un_brouillard_sec_ne_voile_pas",
     "un brouillard sec voile le ciel du bleu de la pluie"),
    # Les quarts d'heure d'AROME-PI.
    (C, "if (b <= q0 || a >= q1) {", "if (true) {", T, "les_quarts_d_heure_d_arome_pi",
     "les quarts d'heure d'AROME-PI ne remplacent plus l'heure qu'ils couvrent"),
    (C, "poser(da, db, cq.pluie_cent_mm_h, sous_nuage::classer(cq));", "poser(da, db, cent, s);", T,
     "les_quarts_d_heure_d_arome_pi", "un quart d'heure prend la pluie et le genre de l'heure au lieu des siens"),
    (C, "poser(a, q0, cent, s);\n", "", T, "les_quarts_d_heure_d_arome_pi",
     "le morceau d'heure avant le premier quart d'heure disparaît"),
    (C, "poser(da, db, cent, s);\n                continue;", "continue;", T, "les_quarts_d_heure_d_arome_pi",
     "un quart d'heure inconnu fait un trou dans une pluie connue"),
    (C, "poser(q1, b, cent, s);\n", "", T, "les_quarts_d_heure_d_arome_pi",
     "le morceau d'heure après le dernier quart d'heure disparaît"),
    (C, "if (k0 + 4 > nq) {", "if (k0 >= nq) {", T, "les_rafales_au_quart_d_heure",
     "la rafale d'une heure lit un quart d'heure au-delà de ceux qu'AROME-PI a servis"),
    (C, "if (r < 0) {\n            return visuel::INCONNU_DIX;", "if (r < 0) {\n            continue;", T,
     "les_rafales_au_quart_d_heure", "une heure dont un quart n'a pas de rafale mêle AROME-PI et l'heure"),
    # Les suites dessinées colonne par colonne.
    (C, "if (ouverte && sous_nuage::meme_dessin(s, courant)) {", "if (ouverte && s.vide() == courant.vide()) {", T,
     "les_suites_de_signes_par_colonne", "deux pas voisins de signes différents font une seule suite"),
    (C, "if (w > meilleur) {\n            s = x;", "if (w > 0 && meilleur == 0) {\n            s = x;", T,
     "les_suites_de_signes_par_colonne", "une heure de la frise des jours prend le premier de ses quarts au lieu du plus marquant"),
    (C, "fn(debut, a2, courant);", "fn(debut, t1, courant);", T, "les_suites_de_signes_par_colonne",
     "une suite déborde sur celle qui la suit, jusqu'au bout de la colonne"),
    (C, "const std::int64_t a2 = a > depuis_s ? a : depuis_s;", "const std::int64_t a2 = a;", T,
     "les_suites_de_signes_par_colonne", "les signes sont dessinés dans le passé du jour"),
    # Les options de la trame ajoutées pour les frises.
    (TR, "p.nappes_de_nuit ? entre(nappe_nuit, teinte, jour256) : teinte", "teinte", T, "la_nuit_les_nappes_sont_ardoise",
     "la nuit, les nappes des frises restent blanches"),
    (TR, "for (int j = i - lissage / 2; j <= i + lissage / 2; ++j) {", "for (int j = i; j <= i; ++j) {", T,
     "le_lissage_des_nappes", "les nappes de la frise des jours ne sont plus lissées"),
    # La pluie en voile et le vent en bande (ADR-0041, la carte Vigie de Home Assistant).
    (C, "if (visuel::connu(rafales_dix_kmh) && rafales_dix_kmh * 6 / 10 > v) {", "if (false) {", T,
     "le_vent_prend_la_teinte_de_sa_force", "la teinte de la bande du vent oublie sa rafale"),
    (C, "rafales_dix_kmh >= vent_dix_kmh + 50;", "rafales_dix_kmh > vent_dix_kmh;", T, "le_vent_prend_la_teinte_de_sa_force",
     "la rafale se dit dès qu'elle dépasse la vitesse, même d'un dixième de km/h"),
    (C, "return h < mini ? mini : h;", "return h;", T, "le_voile_de_la_pluie_suit_ses_blocs",
     "une petite pluie visible fait un voile de moins de 3 pixels"),
    (C, "while (detail::mouille(f, b0 - 1) && detail::touche_precedent(f, b0)) {", "while (false) {", T,
     "le_voile_de_la_pluie_suit_ses_blocs", "le voile ne remonte plus au début de sa suite : il retombe à zéro entre deux heures de pluie"),
    (C, "ciel72::detail::rvb(pal.pluie_ciel[visuel::indice_radar(a.cent)]),", "ciel72::detail::rvb(pal.pluie_ciel[0]),", T,
     "le_voile_de_la_pluie_suit_ses_blocs", "le voile prend la couleur de la plus faible pluie, quelle que soit la sienne"),
]
