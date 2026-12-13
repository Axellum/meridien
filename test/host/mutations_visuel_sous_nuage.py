"""Mutations du classement « sous le nuage » des frises sans icônes (visuel_sous_nuage.hpp, ADR-0037), lues par lancer.py --mutations.

Même format que les autres fichiers de mutations : (fichier du noyau, texte exact à remplacer — il doit apparaître UNE fois —,
remplacement, test qui doit échouer, nom de la fonction de test qui doit être citée, ce que la mutation simule). Choisies à la main sur
les règles : le seuil de bruit de la pluie et ses paliers, la table des codes WMO, le genre d'AROME-PI qui décide, la grêle, le
brouillard (code, visibilité, pas sous une forte pluie), l'honnêteté (jamais de signe sans donnée), le semis (entier dans la zone,
au moins un symbole, formes par genre, densité) et l'éclair.
"""

T = "test_visuel_sous_nuage.cpp"
H = "visuel_sous_nuage.hpp"

MUTATIONS_VISUEL_SOUS_NUAGE = [
    # --- la quantité de pluie ---
    (H, "return cent < PLUIE_MODEREE_CENT ? 1 : (cent < PLUIE_FORTE_CENT ? 2 : 3);",
     "return cent <= PLUIE_MODEREE_CENT ? 1 : (cent < PLUIE_FORTE_CENT ? 2 : 3);",
     T, "la_quantite_de_pluie_donne_l_intensite", "0,43 mm/h passe dans le palier faible"),
    (H, "return cent < PLUIE_MODEREE_CENT ? 1 : (cent < PLUIE_FORTE_CENT ? 2 : 3);",
     "return cent < PLUIE_MODEREE_CENT ? 1 : (cent <= PLUIE_FORTE_CENT ? 2 : 3);",
     T, "la_quantite_de_pluie_donne_l_intensite", "3,7 mm/h passe dans le palier modéré"),
    (H, "if (cent < PLUIE_MIN_CENT)", "if (cent <= PLUIE_MIN_CENT)",
     T, "la_quantite_de_pluie_donne_l_intensite", "0,1 mm/h est du bruit"),
    (H, "    10; // 0,1 mm/h : en dessous", "    0; // 0,1 mm/h : en dessous",
     T, "la_quantite_de_pluie_donne_l_intensite", "le bruit de modèle (moins de 0,1 mm/h) est dessiné comme de la pluie"),
    # --- la table des codes WMO ---
    (H, "s.brouillard = 1;", "s.brouillard = 0;",
     T, "codes_de_la_table_wmo", "les codes 45 et 48 ne dessinent plus de brouillard"),
    (H, "        s.orage = true;\n        qui(Precip::Pluie, 2);", "        s.orage = true;\n        qui(Precip::Pluie, 1);",
     T, "codes_de_la_table_wmo", "l'orage 95 : une pluie faible au lieu de modérée"),
    (H, "qui(Precip::Grele, 3);", "qui(Precip::Grele, 2);",
     T, "codes_de_la_table_wmo", "l'orage avec forte grêle (99) devient modéré"),
    (H, "    case 98:\n        s.orage = true;\n        break;", "    case 98:\n        break;",
     T, "un_orage_dessine_l_eclair_et_la_pluie_ensemble", "le code 98 ne dessine plus l'éclair"),
    (H, "    case 63:\n    case 81:\n        qui(Precip::Pluie, 2);", "    case 63:\n    case 81:\n        qui(Precip::Neige, 2);",
     T, "codes_de_la_table_wmo", "la pluie modérée est dessinée en neige"),
    # --- le genre d'AROME-PI ---
    (H, "if (e.genre != visuel::GenreAromePi::Inconnu) {", "if (false) {",
     T, "le_quart_d_heure_d_arome_pi_decide_du_genre", "le quart d'heure d'AROME-PI ne décide plus du genre : le code de l'heure l'emporte"),
    (H, "    case G::PluieNeige:\n        return Precip::PluieNeige;", "    case G::PluieNeige:\n        return Precip::Pluie;",
     T, "le_quart_d_heure_d_arome_pi_decide_du_genre", "pluie et neige mêlées dessinée en pluie"),
    (H, "    case G::Bruine:\n        return Precip::Bruine;", "    case G::Bruine:\n        return Precip::Pluie;",
     T, "le_quart_d_heure_d_arome_pi_decide_du_genre", "la bruine d'AROME-PI dessinée en pluie"),
    (H, "q.pluie_cent_mm * 4", "q.pluie_cent_mm",
     T, "le_quart_d_heure_d_arome_pi_decide_du_genre", "un cumul de 15 minutes lu comme des mm/h"),
    (H, "                         ? 1\n                         : niveau_mm;", "                         ? 0\n                         : niveau_mm;",
     T, "le_quart_d_heure_d_arome_pi_decide_du_genre", "un genre de précipitation sans quantité ne dessine plus rien"),
    # --- honnêteté : jamais de signe sans donnée ---
    (H, "    if (niveau == 0)\n        p = Precip::Rien;\n", "",
     T, "le_quart_d_heure_d_arome_pi_decide_du_genre", "un signe d'intensité nulle est gardé : un genre sous le bruit dessine quand même"),
    (H, "return code >= 0 && code <= 99 ? code : INCONNU;", "return code >= 0 ? code : INCONNU;",
     T, "les_heures_et_la_serie_donnent_leur_creneau", "un code supérieur à 99 est gardé"),
    # --- la grêle ---
    (H, "e.grele_dix_kg_m2 >= GRELE_PETITE_DIX", "e.grele_dix_kg_m2 > GRELE_PETITE_DIX",
     T, "la_grele_diagnostiquee_l_emporte", "exactement 8 kg/m² ne fait plus de grêle"),
    (H, "e.grele_dix_kg_m2 >= GRELE_FORTE_DIX ? 3 : 2", "e.grele_dix_kg_m2 > GRELE_FORTE_DIX ? 3 : 2",
     T, "la_grele_diagnostiquee_l_emporte", "exactement 16 kg/m² reste une petite grêle"),
    # --- le brouillard ---
    (H, "e.visibilite_m < VISIBILITE_REDUITE_M ? 1 : 0", "e.visibilite_m <= VISIBILITE_REDUITE_M ? 1 : 0",
     T, "le_brouillard_peut_etre_seul", "exactement 1 000 m de visibilité fait du brouillard"),
    (H, "e.visibilite_m < VISIBILITE_TRES_REDUITE_M ? 2", "e.visibilite_m <= VISIBILITE_TRES_REDUITE_M ? 2",
     T, "le_brouillard_peut_etre_seul", "exactement 200 m de visibilité est « très réduite »"),
    (H, "if (p == Precip::Rien && e.visibilite_m >= 0) {",
     "if (e.visibilite_m >= 0) {",
     T, "le_brouillard_peut_etre_seul", "une forte pluie qui réduit la visibilité dessine aussi du brouillard"),
    (H, "if (p == Precip::Rien && e.visibilite_m >= 0) {", "if (p == Precip::Rien) {",
     T, "sans_donnee_aucun_signe_n_est_invente", "une visibilité inconnue est lue comme une visibilité nulle"),
    # --- le semis ---
    (H, "inline constexpr int DENSITE_PM[4] = {0, 450, 700, 950};", "inline constexpr int DENSITE_PM[4] = {0, 450, 450, 950};",
     T, "le_semis_est_stable_et_croit_avec_l_intensite", "l'intensité modérée est aussi dense que la faible"),
    (H, "if (W < 2 * dl || H < dh + db)", "if (W < dl || H < dh + db)",
     T, "les_symboles_restent_entiers_dans_la_zone", "une zone trop étroite pour un symbole entier en reçoit quand même"),
    (H, "if (posees == 0 && forcer_un) {", "if (false) {",
     T, "une_zone_qui_tient_un_symbole_en_a_au_moins_un", "une petite zone peut ne recevoir aucun symbole"),
    (H, "return rang % 2 == 0 ? Forme::Goutte : Forme::Flocon;", "return Forme::Goutte;",
     T, "chaque_genre_dessine_sa_forme", "la pluie et neige mêlées ne dessine que des gouttes"),
    (H, "    case Precip::Grele:\n        return Forme::Grain;", "    case Precip::Grele:\n        return Forme::Point;",
     T, "chaque_genre_dessine_sa_forme", "la grêle dessinée en points de bruine"),
    # --- le brouillard dessiné et l'éclair ---
    (H, "const int traits = niveau >= 2 ? 3 : 2;", "const int traits = 2;",
     T, "les_tirets_du_brouillard_restent_dans_la_zone", "le brouillard très épais n'a pas plus de traits"),
    (H, "const int voulue = k_pm * 115 / 100;", "const int voulue = k_pm * 100 / 100;",
     T, "l_eclair_tient_dans_sa_zone", "l'éclair n'est plus plus grand que les autres symboles"),
    (H, "const int permise = h * 1000 / 18;", "const int permise = h * 1000 / 12;",
     T, "l_eclair_tient_dans_sa_zone", "l'éclair dépasse d'une zone basse"),
    # --- la lecture partagée du code de l'heure (la fenêtre d'un jour et les frises) ---
    (H, "            return p.heures[k].code;", "            return INCONNU;",
     T, "le_code_de_l_heure_vient_de_hourly_puis_de_la_serie_jamais_d_un_jour", "`hourly` n'est plus lu"),
    (H, " && code_ou_inconnu(p.heures[k].code) != INCONNU) {", ") {",
     T, "le_code_de_l_heure_vient_de_hourly_puis_de_la_serie_jamais_d_un_jour", "une heure de `hourly` sans code masque la série"),
    (H, "const std::int64_t h = t - ((t % 3600) + 3600) % 3600; // l'heure UTC qui contient t", "const std::int64_t h = t;",
     T, "le_code_de_l_heure_vient_de_hourly_puis_de_la_serie_jamais_d_un_jour", "un instant au milieu de l'heure n'a pas de code"),
    (H, "if (p.serie_code_source == visuel::SourceSerieCode::Aucune || h < p.serie_code_debut_s ||",
     "if (h < p.serie_code_debut_s ||",
     T, "le_code_de_l_heure_vient_de_hourly_puis_de_la_serie_jamais_d_un_jour", "une source sans série des codes lit quand même la série"),
    (H, "        (h - p.serie_code_debut_s) % 3600 != 0) {", "        false) {",
     T, "le_code_de_l_heure_vient_de_hourly_puis_de_la_serie_jamais_d_un_jour", "une série qui ne commence pas à une heure ronde est lue"),
    (H, "if (i >= nb || (p.serie_code_source", "if ((p.serie_code_source",
     T, "le_code_de_l_heure_vient_de_hourly_puis_de_la_serie_jamais_d_un_jour", "la série est lue au-delà de son nombre d'heures"),
    (H, "(p.serie_code_source == visuel::SourceSerieCode::HeuresPuisJour && i >= p.serie_code_horaire_nb)", "false",
     T, "le_code_de_l_heure_vient_de_hourly_puis_de_la_serie_jamais_d_un_jour", "le code d'un jour se lit comme celui d'une heure"),
    (H, " && i >= p.serie_code_horaire_nb)", ")",
     T, "le_code_de_l_heure_vient_de_hourly_puis_de_la_serie_jamais_d_un_jour", "les heures vraiment horaires du repli ne sont plus lues"),
    (H, "return code_ou_inconnu(p.serie_code[i]); // CODE_INCONNU (255) : INCONNU", "return p.serie_code[i];",
     T, "le_code_de_l_heure_vient_de_hourly_puis_de_la_serie_jamais_d_un_jour", "une heure sans code (255) se lit comme un code"),
    # --- les couleurs ---
    (H, "c.goutte = pluie;", "c.goutte = neige;",
     T, "les_couleurs_sont_celles_du_theme", "la goutte a la couleur de la neige"),
    # --- les gouttes graduées (ADR-0041, la carte Vigie de Home Assistant) ---
    (H, "const int k_code = code_connu && c.precip == Precip::Pluie ? (c.intensite < 3 ? c.intensite : 3) : 1;",
     "const int k_code = 1;", T, "la_goutte_grossit_avec_la_pluie", "le code d'une forte pluie ne grossit plus la goutte"),
    (H, "s.palier = static_cast<std::uint8_t>(visuel::indice_radar(plus_grand(r, GOUTTE_DES_CENT[k])));",
     "s.palier = static_cast<std::uint8_t>(visuel::indice_radar(r));", T, "la_goutte_grossit_avec_la_pluie",
     "une goutte grossie par son code garde la couleur de la petite pluie mesurée"),
    (H, "return a == b && a.goutte == b.goutte && a.palier == b.palier;", "return a == b;", T,
     "la_goutte_grossit_avec_la_pluie", "deux pluies de tailles différentes sont dessinées comme une seule suite"),
    (H, "const int sx = detail::echelle(bruine ? 60 : GOUTTE_PAS_10[niveau], k_pm);",
     "const int sx = detail::echelle(bruine ? 60 : GOUTTE_PAS_10[1], k_pm);", T, "les_gouttes_se_serrent_avec_la_pluie",
     "les gouttes d'une forte pluie ne se serrent plus"),
]
