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
    (C, "poser_avec_tranches(t, fin_bloc, cent, detail::signe_bloc(p, t, fin_bloc, cent, jd < 0));",
     "poser_avec_tranches(t, fin_bloc, cent, detail::signe_bloc(p, t, fin_bloc, cent, true));", T,
     "le_code_d_un_jour_n_est_pas_celui_d_une_heure", "un bloc au grain du jour lit les codes horaires au lieu de sa pluie seule"),
    (C, "(genre_du_code ? 10 : 0)", "0", T, "le_type_de_temps_dit_ce_qui_tombe",
     "dans un bloc de 3 h, la pluie que suppose la quantité l'emporte sur la neige que le code annonce"),
    (C, "if (w > meilleur) {\n                s = h;", "if (meilleur < 0) {\n                s = h;", T,
     "le_type_de_temps_dit_ce_qui_tombe",
     "un bloc prend le signe de sa première heure au lieu du plus marquant"),
    (C, "(!mouille && s.vide())", "!mouille", T, "le_type_de_temps_dit_ce_qui_tombe",
     "une neige annoncée sans quantité, ou un brouillard sec, ne fait plus de bloc"),
    (C, "if (b < 0 || !f->blocs[b].mouille) {", "if (b < 0) {", T, "un_brouillard_sec_ne_voile_pas",
     "un brouillard sec voile le ciel du bleu de la pluie"),
    # Les quarts d'heure d'AROME-PI, et la pluie tranche par tranche (13/12/2026, la carte : `rainSlices`, vigie-api#286 et #288).
    (C, "const bool fine = (nr > 0 && a < r1 && b > r0) || (q1 > qe && a < q1 && b > qe);", "const bool fine = false;", T,
     "la_pluie_tranche_par_tranche", "une heure qui a des tranches fines garde la pluie de l'heure dans ses morceaux"),
    (C, "poser(da, db, debit, sous_nuage::avec_orage(sous_nuage::classer(cq), s.niveau_orage), mouille);",
     "poser(da, db, cent, s, mouille_heure);", T,
     "les_quarts_d_heure_d_arome_pi", "un quart d'heure prend la pluie et le genre de l'heure au lieu des siens"),
    (C, "poser_tranche(x, y, cent, mouille_heure && y > premiere_fine, s);", "poser_tranche(x, y, cent, mouille_heure, s);", T,
     "les_quarts_d_heure_d_arome_pi", "le passé de l'heure, avant la première tranche, garde la pluie de l'heure"),
    (C, "if (q.pluie_cent_mm == visuel::INCONNU_DIX && q.genre == visuel::GenreAromePi::Inconnu) {\n                reste(da, db);",
     "if (q.pluie_cent_mm == visuel::INCONNU_DIX && q.genre == visuel::GenreAromePi::Inconnu) {", T,
     "les_quarts_d_heure_d_arome_pi", "un quart d'heure inconnu fait un trou dans une pluie connue"),
    (C, "poser_tranche(da, db, v, v > 0, s);\n            } else {\n                reste(da, db);",
     "poser_tranche(da, db, v, v > 0, s);\n            } else {", T,
     "la_pluie_tranche_par_tranche", "un pas du radar inconnu fait un trou dans la pluie de l'heure"),
    (C, "        reste(t, b);\n    };", "    };", T, "les_quarts_d_heure_d_arome_pi",
     "le morceau d'heure après la dernière tranche fine disparaît"),
    (C, "poser_tranche(da, db, v, v > 0, s);", "poser_tranche(da, db, v, v >= 10, s);", T, "la_pluie_tranche_par_tranche",
     "un pas du radar sous 0,1 mm/h ne pleut plus (la carte : il pleut dès qu'il n'est pas nul)"),
    (C, "genre_mouille || (visuel::connu(q.pluie_cent_mm) && q.pluie_cent_mm >= 5)",
     "(visuel::connu(q.pluie_cent_mm) && q.pluie_cent_mm >= 5)", T, "la_pluie_tranche_par_tranche",
     "un quart d'heure que son genre dit pluvieux ne pleut plus sous 0,05 mm"),
    (C, "(visuel::connu(q.pluie_cent_mm) && q.pluie_cent_mm >= 5)", "(visuel::connu(q.pluie_cent_mm) && q.pluie_cent_mm >= 10)",
     T, "la_pluie_tranche_par_tranche", "un quart d'heure de 0,06 mm sans genre ne pleut plus"),
    (C, "bl.cent_mm_h = mouille ? (reel > visuel::PLUIE_VISIBLE_CENT ? reel : visuel::PLUIE_VISIBLE_CENT) : 0;",
     "bl.cent_mm_h = reel;", T, "la_pluie_tranche_par_tranche", "une tranche qui pleut sous 0,1 mm/h se dessine sous le seuil"),
    (C, "bl.cent_quantite = static_cast<std::int16_t>(reel);", "bl.cent_quantite = static_cast<std::int16_t>(bl.cent_mm_h);", T,
     "la_pluie_tranche_par_tranche", "la quantité d'une tranche est celle de son dessin (0,1 mm/h au moins)"),
    (C, "(r1 < q1 ? r1 : q1) : q0;\n    f.radar_debut_s = r0;", "q0 : q0;\n    f.radar_debut_s = r0;", T,
     "la_pluie_tranche_par_tranche", "AROME-PI repart de son début sous le radar au lieu de la fin du radar"),
    (C, "const int nr = p.proche_source == visuel::SourcePluieProche::Radar && p.proche_pas_s == PAS_RADAR_S",
     "const int nr = p.proche_pas_s == PAS_RADAR_S", T, "la_pluie_tranche_par_tranche",
     "la pluie proche d'un modèle est lue comme les pas du radar"),
    (C, "somme += static_cast<std::int64_t>(bl.cent_quantite) * (db - da);",
     "somme += static_cast<std::int64_t>(bl.cent_quantite) * (bl.fin_s - bl.debut_s);", T, "la_pluie_tranche_par_tranche",
     "une tranche coupée par le bord de la case compte en entier dans sa quantité"),
    (C, "if (debut_sources != 0 && t < debut_sources) {", "if (false) {", T, "les_tranches_de_la_barre",
     "la barre dessine des tranches avant le premier pas du radar"),
    (C, "e = r0 + ((t - r0) / PAS_RADAR_S + 1) * PAS_RADAR_S;", "e = t + PAS_RADAR_S;", T, "les_tranches_de_la_barre",
     "les tranches du radar ne tombent plus sur ses pas de 5 minutes"),
    (C, "c.code = heure.precip == Precip::Bruine\n                 ? 53\n", "c.code = heure.precip == Precip::Bruine\n                 ? 61\n",
     T, "le_signe_d_une_tranche",
     "la bruine de l'heure devient de la pluie dans ses tranches"),
    (C, "    if (!mouille) {\n        return s;\n    }\n", "", T, "le_signe_d_une_tranche",
     "une tranche sèche dessine des gouttes"),
    (C, "    s.orage = heure.orage;\n", "", T, "le_signe_d_une_tranche", "l'éclair de l'heure disparaît de ses tranches"),
    (C, "if (heure.precip != Precip::Rien && heure.precip != Precip::Pluie && heure.precip != Precip::Bruine) {", "if (false) {", T,
     "le_signe_d_une_tranche", "la neige de l'heure disparaît de ses tranches sèches"),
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
    (C, "    r.goutte = s.goutte;\n", "", T, "les_suites_de_signes_par_colonne",
     "ce_qui_tombe oublie la taille des gouttes graduées"),
    (C, "    r.palier = s.palier;\n", "", T, "les_suites_de_signes_par_colonne",
     "ce_qui_tombe oublie la couleur radar des gouttes graduées"),
    # Les options de la trame ajoutées pour les frises.
    (TR, "p.nappes_de_nuit ? entre(nappe_nuit, teinte, jour256) : teinte", "teinte", T, "la_nuit_les_nappes_sont_ardoise",
     "la nuit, les nappes des frises restent blanches"),
    (TR, "for (int j = i - lissage / 2; j <= i + lissage / 2; ++j) {", "for (int j = i; j <= i; ++j) {", T,
     "le_lissage_des_nappes", "les nappes de la frise des jours ne sont plus lissées"),
    # La pluie en voile et le vent en bande (ADR-0041, la carte Vigie de Home Assistant).
    (
        C,
        "if (visuel::connu(rafales_dix_kmh) && rafales_dix_kmh * 6 / 10 > v) {\n"
        "        v = rafales_dix_kmh * 6 / 10;\n"
        "    }\n"
        "    int k = 0;\n"
        "    for (int i = 0; i < 8; ++i) {",
        "if (false) {\n"
        "        v = rafales_dix_kmh * 6 / 10;\n"
        "    }\n"
        "    int k = 0;\n"
        "    for (int i = 0; i < 8; ++i) {",
        T,
        "le_vent_prend_la_teinte_de_sa_force",
        "la teinte de la bande du vent oublie sa rafale",
    ),
    (
        C,
        "if (visuel::connu(rafales_dix_kmh) && rafales_dix_kmh * 6 / 10 > v) {\n"
        "        v = rafales_dix_kmh * 6 / 10;\n"
        "    }\n"
        "    const int kmh = visuel::arrondi_dix(v);",
        "if (false) {\n"
        "        v = rafales_dix_kmh * 6 / 10;\n"
        "    }\n"
        "    const int kmh = visuel::arrondi_dix(v);",
        T,
        "la_teinte_des_chiffres_du_vent_suit_ses_paliers",
        "le fond de la bande du vent oublie sa rafale",
    ),
    (
        C,
        "if (kmh >= PALIERS_CHIFFRE_VENT_KMH[i]) {\n            k = i;",
        "if (kmh > PALIERS_CHIFFRE_VENT_KMH[i]) {\n            k = i;",
        T,
        "la_teinte_des_chiffres_du_vent_suit_ses_paliers",
        "un chiffre de vent pile sur un palier reste dans le palier inférieur",
    ),
    # L'orage : un éclair par jour, à son heure la plus forte (la carte Vigie de Home Assistant, `stormPeakIn`).
    (C, "        if (n > e.niveau) {\n            e.niveau = n;", "        if (n >= e.niveau && n > 0) {\n            e.niveau = n;", T,
     "un_eclair_par_jour_a_son_heure_la_plus_forte", "l'éclair d'un jour va à la dernière de ses heures les plus fortes"),
    (C, "const std::int64_t a = t0 > depuis_s ? t0 : depuis_s;", "const std::int64_t a = t0;", T,
     "un_eclair_par_jour_a_son_heure_la_plus_forte", "l'éclair d'aujourd'hui est posé sur une heure déjà passée"),
    (C, "rafales_dix_kmh >= vent_dix_kmh + 50;", "rafales_dix_kmh > vent_dix_kmh;", T, "le_vent_prend_la_teinte_de_sa_force",
     "la rafale se dit dès qu'elle dépasse la vitesse, même d'un dixième de km/h"),
    (C, "return h < mini ? mini : h;", "return h;", T, "le_voile_de_la_pluie_suit_ses_blocs",
     "une petite pluie visible fait un voile de moins de 3 pixels"),
    (C, "while (detail::mouille(f, b0 - 1) && detail::touche_precedent(f, b0)) {", "while (false) {", T,
     "le_voile_de_la_pluie_suit_ses_blocs", "le voile ne remonte plus au début de sa suite : il retombe à zéro entre deux heures de pluie"),
    (C, "ciel72::detail::rvb(pal.pluie_ciel[visuel::indice_radar(a.cent)]),", "ciel72::detail::rvb(pal.pluie_ciel[0]),", T,
     "le_voile_de_la_pluie_suit_ses_blocs", "le voile prend la couleur de la plus faible pluie, quelle que soit la sienne"),
    # La pluie écrite dans la classe du radar (la carte : `stripTone`, ADR-0046).
    (C, "return pal.quantite[visuel::indice_radar(milli_mm_en_une_heure / 10)];",
     "return pal.quantite[visuel::indice_radar(milli_mm_en_une_heure / 100)];", T, "la_pluie_ecrite_prend_la_classe_du_radar",
     "la pluie écrite prend la classe d'une pluie dix fois plus faible"),
]
