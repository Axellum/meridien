"""Mutations des frises de l'accueil B (components/core/include/ecran/accueil_frises.hpp, ADR-0032), lues par lancer.py --mutations.

Même format que MUTATIONS_ACCUEIL_CARTES : (fichier du noyau, texte exact à remplacer — il doit apparaître UNE fois —, remplacement, test qui
doit échouer, nom de la fonction de test qui doit être citée, ce que la mutation simule). Une mutation « non détectée » ou « détectée par
autre chose » fait échouer le lanceur.

Chaque mutation casse UNE règle de l'en-tête du fichier et de l'ADR-0032 : le seuil et la force de la pluie, la part de soleil, le
sommet de la lumière, la pluie de l'heure (fenêtre, fin, trou, minutes) et le passage aux colonnes (l'heure en cours exclue, rien
d'inventé sans données). Les échelles communes (hauteur et couleur d'un bâtonnet, lueur, nuages, lumière) sont mutées avec
visuel_frises.hpp (mutations_visuel.py). Choisies à la main : elles ne disent pas que « tout »
est testé, seulement que ces règles-là le sont.
"""

T = "test_accueil_frises.cpp"
A = "accueil_frises.hpp"

MUTATIONS_ACCUEIL_FRISES = [
    # --- la pluie de l'heure sans pas (repli sur VueMeteo::pluie_dans_min) ---
    (A, "    if (dans_min == -1 || dans_min > HEURE_S / 60) {", "    if (dans_min == -1) {", T, "sans_pas_ce_que_dit_l_appareil",
     "une pluie dans 90 min est annoncée comme pluie de l'heure"),
    (A, "    if (pluvieux(cent_mm_h_heure)) {\n        r.force = force_pluie(cent_mm_h_heure);",
     "    {\n        r.force = force_pluie(cent_mm_h_heure);", T, "sans_pas_ce_que_dit_l_appareil",
     "une force est dite sans intensité connue"),
    # --- la pluie : seuil, force ---
    (A, "constexpr bool pluvieux(int cent_mm_h) noexcept { return visuel::connu(cent_mm_h) && visuel::pluie_visible(cent_mm_h); }",
     "constexpr bool pluvieux(int cent_mm_h) noexcept { return visuel::connu(cent_mm_h) && cent_mm_h > 0; }", T, "la_force_d_une_pluie",
     "une pluie de 0,05 mm/h compte comme pluie"),
    (A, "inline constexpr int PLUIE_FORTE_DES_CENT = 800;", "inline constexpr int PLUIE_FORTE_DES_CENT = 801;", T,
     "la_force_d_une_pluie", "une pluie de 8 mm/h n'est plus forte"),
    (A, "inline constexpr int PLUIE_MODEREE_DES_CENT = 200;", "inline constexpr int PLUIE_MODEREE_DES_CENT = 100;", T,
     "la_force_d_une_pluie", "une pluie de 1 mm/h est dite modérée (l'ancienne borne)"),
    # --- « il pleut » mesuré par le radar (ADR-0046) ---
    (A, "    if (m.etat == 0) {\n        return 0;", "    if (false) {\n        return 0;", T, "le_radar_mesure_le_pas_en_cours",
     "le radar mesure un ciel sec, et l'écran dit quand même qu'il pleut"),
    (A, "maintenant_s - p.radar_s <= MESURE_VALABLE_S", "maintenant_s - p.radar_s <= 3 * MESURE_VALABLE_S", T,
     "le_radar_mesure_le_pas_en_cours", "une image du radar d'une heure passe pour une mesure du moment"),
    (A, "    return visuel::connu(v) && v > r ? v : r;", "    return r;", T, "le_radar_mesure_le_pas_en_cours",
     "un radar faible efface la forte pluie que prévoit le pas en cours"),
    (A, "maintenant_s - p.radar_s <= MESURE_VALABLE_S && p.radar_s - maintenant_s <= MESURE_AVANCE_MAX_S",
     "maintenant_s - p.radar_s <= MESURE_VALABLE_S", T, "le_radar_mesure_le_pas_en_cours",
     "une image du radar datée d'une heure après l'horloge passe pour une mesure du moment"),
    (A, "MESURE_AVANCE_MAX_S = 300;", "MESURE_AVANCE_MAX_S = 360;", T, "le_radar_mesure_le_pas_en_cours",
     "une image du radar 6 minutes en avance sur l'horloge est prise"),
    (A, "return m.etat == 1 && visuel::connu(m.cent_mm_h); }", "return m.etat == 1; }", T, "le_radar_mesure_le_pas_en_cours",
     "un radar mouillé sans débit lu dit « Pluie faible » (la revue de Fable de #91)"),
    (A, "    r.force_connue = mesure.etat != 1 || debit_lu(mesure);", "    r.force_connue = true;", T,
     "le_radar_mesure_le_pas_en_cours", "le pas mesuré sans débit lu dit une force"),
    (A, "        r.force_connue = debit_lu(mesure);", "        r.force_connue = true;", T, "le_radar_mesure_le_pas_en_cours",
     "sans pas, le radar mouillé sans débit lu dit « faible »"),
    (A, "        r.force_connue = debit_lu(mesure);", "        r.force_connue = false;", T, "le_radar_mesure_le_pas_en_cours",
     "sans pas, le débit mesuré par le radar n'est plus dit (la revue de Fable de #91, mutant 5)"),
    (A, "    if (pluie_dix_mm < 10) {\n        s[k++] = '0';", "    if (false) {\n        s[k++] = '0';", T, "le_cumul_d_un_jour",
     "un cumul de 0,5 mm s'écrit « 5 mm »"),
    # --- part de soleil, sommet de la lumière ---
    (A, "inline constexpr int SOLEIL_INCONNU_PM = 300;", "inline constexpr int SOLEIL_INCONNU_PM = 0;", T, "la_part_de_soleil",
     "un temps inconnu devient un ciel sans soleil"),
    (A, "    if (!lieu.connu) {\n        return INCONNU;", "    if (false) {\n        return INCONNU;", T, "la_part_de_soleil",
     "sans lieu, le ciel clair d'un lieu inventé (0°, 0°)"),
    (A, "soleil::hauteur_deg(debut_s + 1800, lieu.latitude_deg", "soleil::hauteur_deg(debut_s, lieu.latitude_deg", T,
     "la_part_de_soleil", "le ciel clair du début de l'heure au lieu de son milieu"),
    (A, "    c.soleil_pm = soleil_de_l_heure(h.lumiere_wm2, h.instant_s, lieu);",
     "    c.soleil_pm = soleil_de_l_heure(h.lumiere_wm2, h.instant_s, Lieu{});", T,
     "la_frise_des_heures_commence_apres_l_heure_en_cours", "la lueur d'une heure oublie le lieu"),
    (A, "    return v < SOMMET_LUMIERE_MIN ? SOMMET_LUMIERE_MIN : v;", "    return v;", T, "le_sommet_de_la_lumiere",
     "la nuit polaire n'a plus de sommet minimal (une échelle nulle)"),
    # --- la pluie de l'heure ---
    (A, "    int fenetre = HEURE_S / pas_s;", "    int fenetre = PAS_PROCHE_MAX;", T, "un_trou_ne_dit_pas_que_la_pluie_finit",
     "la fenêtre des modèles (15 min) couvre trois heures au lieu d'une"),
    (A, "        if (!visuel::connu(cent_mm_h[k])) {\n            break; // un trou : on ne sait pas si elle s'arrête",
     "        if (false) {\n            break; // un trou : on ne sait pas si elle s'arrête", T,
     "un_trou_ne_dit_pas_que_la_pluie_finit", "un trou de données est pris pour la fin de la pluie"),
    (A, "        r.dans_min = static_cast<int>((attente + 59) / 60);", "        r.dans_min = static_cast<int>(attente / 60);", T,
     "une_pluie_a_venir_dit_dans_combien_de_minutes", "l'attente est arrondie vers le bas"),
    (A, "        const int v0 = k < nb_utile ? cent_mm_h[k] : INCONNU_DIX;", "        const int v0 = k < nb_utile ? cent_mm_h[k] : 0;", T,
     "la_fenetre_avance_avec_le_pas_en_cours", "au-delà de la série, les pas deviennent secs"),
    (A, "    if (courant_64 >= nb) {\n        return r; // tous les pas sont passés", "    if (courant_64 > nb) {\n        return r; // tous les pas sont passés",
     T, "une_heure_seche_ou_inconnue", "une série toute passée dit encore quelque chose"),
    # --- les colonnes ---
    (A, "            if (p->heures[i].instant_s <= maintenant_s) {\n                continue;",
     "            if (p->heures[i].instant_s < maintenant_s - HEURE_S) {\n                continue;",
     T, "la_frise_des_heures_commence_apres_l_heure_en_cours", "l'heure en cours est répétée dans la frise"),
    (A, "    c.nuages_pct[0] = h.nuages_hauts_pct;", "    c.nuages_pct[0] = h.nuages_bas_pct;", T,
     "la_frise_des_heures_commence_apres_l_heure_en_cours", "les traits des nuages hauts montrent les nuages bas"),
    (A, "                c.pluie_cent_mm_h[h] = visuel::connu(v) && v >= 0 ? v : INCONNU_DIX;",
     "                c.pluie_cent_mm_h[h] = visuel::connu(v) && v >= 0 ? v : 0;", T, "la_frise_des_jours_lit_les_series_d_une_heure",
     "une heure hors de la série devient une heure sèche"),
    (A, "                    c.nuages_pct[s][e] = compte > 0 ? (somme + compte / 2) / compte : INCONNU;",
     "                    c.nuages_pct[s][e] = compte > 0 ? (somme + compte / 2) / compte : 0;", T,
     "la_frise_des_jours_lit_les_series_d_une_heure", "un étage sans valeur devient un ciel clair"),
    (A, "            const bool fini =\n                i + 1 < nb ? p->jours[i + 1].date_s <= maintenant_s : j.date_s + 24 * HEURE_S <= maintenant_s;\n            if (fini) {",
     "            const bool fini = false;\n            if (fini) {", T,
     "la_frise_des_jours_lit_les_series_d_une_heure", "la frise commence à un jour déjà fini"),
    (A, "    return pluie_dix_mm >= 5 ? Cumul::Millimetres : Cumul::Sec;", "    return pluie_dix_mm > 5 ? Cumul::Millimetres : Cumul::Sec;", T,
     "le_cumul_d_un_jour", "0,5 mm devient « sec »"),
    # --- la couverture TOTALE de la frise des heures, quand aucune heure ne donne d'étage (ADR-0033, point 12) ---
    (A, "const bool a_etages = visuel::a_des_etages_de_nuages(*p, nb); // la même règle", "const bool a_etages = false; //", T,
     "avec_des_etages_la_frise_des_heures_ignore_la_couverture_totale", "la frise ajoute le trait de la couverture totale à des étages connus"),
    (A, "visuel::couche_de_nuages_pct(h, a_etages));", "h.nuages_total_pct);", T,
     "avec_des_etages_la_frise_des_heures_ignore_la_couverture_totale", "la frise lit la couverture totale sans la règle partagée"),
    (A, "visuel::couche_de_nuages_pct(h, a_etages));", "visuel::couche_de_nuages_pct(h, true));", T,
     "sans_etage_la_frise_des_heures_porte_la_couverture_totale", "la frise n'a jamais de trait de couverture"),
    (A, "std::int8_t couverture_pct = -1;", "std::int8_t couverture_pct = 0;", T,
     "avec_des_etages_la_frise_des_heures_ignore_la_couverture_totale", "une heure de l'accueil sans prévisions riches dessine un ciel dégagé de 0 %"),
    (A, "    c.nuages_pct[1] = h.nuages_moyens_pct;\n", "    c.nuages_pct[1] = h.nuages_moyens_pct != INCONNU ? h.nuages_moyens_pct : h.nuages_total_pct;\n", T,
     "sans_etage_la_frise_des_heures_porte_la_couverture_totale", "la couverture totale est posée sur la rangée « moyens » : une étiquette qui ment"),
    # --- la colonne « maintenant » (amendement du 10/12/2026 de l'ADR-0032) ---
    (A, "            if (h.instant_s <= maintenant_s && maintenant_s < h.instant_s + HEURE_S) {\n                c = detail_colonnes::colonne_de(h, a_etages, lieu);",
     "            if (h.instant_s > maintenant_s && h.instant_s <= maintenant_s + HEURE_S) {\n                c = detail_colonnes::colonne_de(h, a_etages, lieu);", T,
     "la_colonne_maintenant_prend_l_heure_en_cours_et_la_meteo_du_moment", "la colonne « maintenant » prend l'heure suivante des prévisions"),
    (A, "        if (visuel::connu(m.temp_dix)) {\n            c.temp_dix = m.temp_dix;", "        if (false) {\n            c.temp_dix = m.temp_dix;", T,
     "la_colonne_maintenant_prend_l_heure_en_cours_et_la_meteo_du_moment", "la colonne « maintenant » ne dit pas la température du moment"),
    (A, "        if (m.code >= 0) {", "        if (true) {", T,
     "la_colonne_maintenant_ne_devine_rien", "un temps du moment inconnu efface l'icône de l'heure"),
    (A, "            c.rafales_dix_kmh = m.rafales_dix_kmh;\n", "", T,
     "la_colonne_maintenant_prend_l_heure_en_cours_et_la_meteo_du_moment", "le vent du moment garde les rafales de l'heure"),
    (A, "    c.instant_s = maintenant_s;\n    return c;", "    return c;", T,
     "la_colonne_maintenant_prend_l_heure_en_cours_et_la_meteo_du_moment", "la colonne « maintenant » affiche l'heure ronde au lieu de maintenant"),
    (A, "    if (!trouvee && m.connue) {", "    if (false) {", T,
     "la_colonne_maintenant_ne_devine_rien", "sans prévisions riches, l'heure de l'accueil est oubliée"),
    # --- le brouillard mesuré (ADR-0053) ---
    (A, "maintenant_s - p.brouillard_s > p.brouillard_valable_s", "maintenant_s - p.brouillard_s > 2 * p.brouillard_valable_s", T,
     "le_brouillard_mesure_se_dit_trente_minutes_et_depuis_le_lieu", "un brouillard mesuré il y a une heure se dit encore"),
    (A, " ||\n        p.brouillard_s - maintenant_s > MESURE_AVANCE_MAX_S)", ")", T,
     "le_brouillard_mesure_se_dit_trente_minutes_et_depuis_le_lieu", "une mesure datée d'après l'horloge se dit"),
    (A, "KM_PAR_DEGRE * soleil::detail::cosinus((lat + lieu.latitude_deg) / 2 * soleil::detail::RAD)", "KM_PAR_DEGRE", T,
     "le_brouillard_mesure_se_dit_trente_minutes_et_depuis_le_lieu", "une station à l'est est dite trop loin"),
    (A, "    if (km > BROUILLARD_KM_MAX)\n        return r;\n", "", T,
     "le_brouillard_mesure_se_dit_trente_minutes_et_depuis_le_lieu", "une station à des centaines de kilomètres est dite proche"),
    # --- les cases sous le thème clair ---
    (A, "return &palette_de(t) == &PALETTE_CLAIRE ? visuel::kThemeCiel : t;", "return t;", T,
     "les_cases_ne_s_ecrivent_jamais_en_noir", "sous le thème clair, l'heure s'écrit en noir sur le ciel de nuit"),
    (A, "p.verre_frise = {PALETTE_SOMBRE.fond_point, 255};", "", T,
     "les_cases_ne_s_ecrivent_jamais_en_noir", "sous le thème clair et sans ciel, du blanc sur du blanc"),
    # --- les styles « Nuages » et « Classique » (ADR-0054) ---
    (A, "return pluvieux(cent_mm_h) ? (cent_mm_h + 5) / 10 : 0;", "return pluvieux(cent_mm_h) ? cent_mm_h / 10 : 0;", T,
     "la_pluie_d_une_heure_s_ecrit_des_qu_elle_se_voit", "la pluie d'une heure est tronquée au lieu d'être arrondie"),
    (A, "if (c[k - 1].lumiere_wm2 >= c[i].lumiere_wm2) {", "if (c[k - 1].lumiere_wm2 > c[i].lumiere_wm2) {", T,
     "une_heure_par_jour_ecrit_sa_lumiere", "deux heures égales écrivent toutes les deux leur lumière"),
    (A, "for (int k = i + 1; k < n && !nouveau_jour[k]; ++k) {", "for (int k = i + 1; k < n; ++k) {", T,
     "une_heure_par_jour_ecrit_sa_lumiere", "un lendemain plus clair efface la lumière d'aujourd'hui"),
    (A, "for (int k = i; k > 0 && !nouveau_jour[k]; --k) {", "for (int k = i; k > 0; --k) {", T,
     "une_heure_par_jour_ecrit_sa_lumiere", "une veille plus claire efface la lumière de demain"),
    (A, "i >= n || c[i].lumiere_wm2 < LUMIERE_A_ECRIRE_MIN) {", "i >= n || c[i].lumiere_wm2 < 0) {", T,
     "une_heure_par_jour_ecrit_sa_lumiere", "une fin de jour gris écrit sa lumière presque nulle"),
]
