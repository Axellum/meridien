// Tests du noyau pur : échelles communes des frises (pluie, radar, nuages, lumière, lueur) du nouvel accueil et des pages.
#include "ecran/visuel_frises.hpp"
#include "mini.hpp"

using namespace ecran::visuel;

namespace {

constexpr int le_logarithme_entier_est_juste_a_trois_millemes_pres() {
    VERIFIER(detail::log2_milli(0) == 0);
    VERIFIER(detail::log2_milli(1) == 0);
    VERIFIER(detail::log2_milli(2) == 1000);
    VERIFIER(detail::log2_milli(1024) == 10000);
    // log2(5) = 2,3219 ; log2(3200) = 11,6439 ; log2(3) = 1,5850 ; log2(100) = 6,6439
    VERIFIER(detail::log2_milli(5) >= 2319 && detail::log2_milli(5) <= 2325);
    VERIFIER(detail::log2_milli(3200) >= 11641 && detail::log2_milli(3200) <= 11647);
    VERIFIER(detail::log2_milli(3) >= 1582 && detail::log2_milli(3) <= 1588);
    VERIFIER(detail::log2_milli(100) >= 6641 && detail::log2_milli(100) <= 6647);
    int avant = 0;
    for (std::uint32_t x = 1; x <= 5000; ++x) { // croissante : un bâtonnet plus fort n'est jamais plus court
        const int v = detail::log2_milli(x);
        VERIFIER(v >= avant);
        avant = v;
    }
    return 0;
}

constexpr int les_batonnets_suivent_l_echelle_log_de_l_appli() {
    VERIFIER(hauteur_pluie_px(INCONNU_DIX, 100) == 0);
    VERIFIER(hauteur_pluie_px(-1, 100) == 0);
    VERIFIER(hauteur_pluie_px(0, 100) == 0);
    VERIFIER(hauteur_pluie_px(9, 100) == 0);       // 0,09 mm/h : invisible
    VERIFIER(hauteur_pluie_px(10, 100) == 11);     // 0,1 mm/h : log(2) / log(640) = 10,7 %
    VERIFIER(hauteur_pluie_px(10, 20) == 3);       // jamais moins de 3 px
    VERIFIER(hauteur_pluie_px(10, 2) == 2);        // sauf si la zone est plus petite
    VERIFIER(hauteur_pluie_px(100, 100) == 46);    // 1 mm/h : log(20) / log(640) = 46,3 %
    VERIFIER(hauteur_pluie_px(1000, 100) == 82);   // 10 mm/h : log(200) / log(640) = 82,0 %
    VERIFIER(hauteur_pluie_px(3200, 100) == 100);  // 32 mm/h : plein
    VERIFIER(hauteur_pluie_px(20000, 100) == 100); // au-delà : plein, pas plus
    VERIFIER(hauteur_pluie_px(500, 0) == 0);
    VERIFIER(hauteur_pluie_px(500, -4) == 0);
    int avant = 0;
    for (int r = 10; r <= 4000; ++r) {
        const int h = hauteur_pluie_px(r, 120);
        VERIFIER(h >= avant && h <= 120);
        avant = h;
    }
    return 0;
}

constexpr int la_couleur_radar_change_aux_paliers_de_l_appli() {
    VERIFIER(indice_radar(10) == 0);
    VERIFIER(indice_radar(49) == 0);
    VERIFIER(indice_radar(50) == 1);
    VERIFIER(indice_radar(99) == 1);
    VERIFIER(indice_radar(100) == 2);
    VERIFIER(indice_radar(200) == 3);
    VERIFIER(indice_radar(400) == 4);
    VERIFIER(indice_radar(800) == 5);
    VERIFIER(indice_radar(1600) == 6);
    VERIFIER(indice_radar(3199) == 6);
    VERIFIER(indice_radar(3200) == 7);
    VERIFIER(indice_radar(100000) == 7);
    VERIFIER(indice_radar(0) == 0 && indice_radar(INCONNU_DIX) == 0); // jamais hors du tableau
    for (const ThemePrincipal *t : THEMES) {
        VERIFIER(couleur_pluie(*t, 3200) == t->radar[7]);
        VERIFIER(couleur_pluie(*t, 120) == t->radar[2]);
    }
    return 0;
}

constexpr int les_traits_de_nuages_vont_du_rail_au_plein() {
    VERIFIER(opacite_nuage(0) == OPACITE_NUAGE_VIDE);
    VERIFIER(opacite_nuage(0) == 18);
    VERIFIER(opacite_nuage(50) == 117); // (0,07 + 0,39) × 255 = 117,3
    VERIFIER(opacite_nuage(100) == 217);
    VERIFIER(opacite_nuage(-1) == 0);
    VERIFIER(opacite_nuage(101) == 0);
    VERIFIER(opacite_nuage(PCT_INCONNU) == 0);
    for (int p = 1; p <= 100; ++p)
        VERIFIER(opacite_nuage(p) >= opacite_nuage(p - 1));
    return 0;
}

// ---- la couverture TOTALE comme une couche unique, quand la fenêtre n'a aucun étage (ADR-0033, point 12) ------------------------------

constexpr int une_fenetre_a_des_etages_des_qu_une_heure_en_donne_un() {
    Previsions p;
    p.nb_heures = 6;
    for (int i = 0; i < 6; ++i) {
        p.heures[i].nuages_total_pct = 90; // la couverture totale ne compte pas comme un étage
    }
    VERIFIER(!a_des_etages_de_nuages(p, 6)); // rien que des totaux : pas d'étage
    p.heures[4].nuages_moyens_pct = 0;       // 0 % est une mesure, pas un manque
    VERIFIER(a_des_etages_de_nuages(p, 6));
    p.heures[4].nuages_moyens_pct = INCONNU;
    p.heures[2].nuages_bas_pct = 100;
    VERIFIER(a_des_etages_de_nuages(p, 6));
    p.heures[2].nuages_bas_pct = INCONNU;
    p.heures[5].nuages_hauts_pct = 40;
    VERIFIER(a_des_etages_de_nuages(p, 6));
    // chacun des trois étages suffit seul, une valeur hors 0..100 n'en est pas une
    p.heures[5].nuages_hauts_pct = 101;
    VERIFIER(!a_des_etages_de_nuages(p, 6));
    p.heures[5].nuages_hauts_pct = -1;
    VERIFIER(!a_des_etages_de_nuages(p, 6));
    p.heures[5].nuages_hauts_pct = PCT_INCONNU;
    VERIFIER(!a_des_etages_de_nuages(p, 6));
    return 0;
}

constexpr int la_fenetre_se_lit_sur_les_heures_qu_on_dessine() {
    Previsions p;
    p.nb_heures = 6;
    p.heures[4].nuages_bas_pct = 30; // un étage à la 5e heure
    VERIFIER(a_des_etages_de_nuages(p, 6) && a_des_etages_de_nuages(p, 5));
    VERIFIER(!a_des_etages_de_nuages(p, 4) && !a_des_etages_de_nuages(p, 0)); // une fenêtre de 4 heures ne le voit pas
    VERIFIER(!a_des_etages_de_nuages(p, -3));
    // jamais au-delà des heures que les prévisions portent (ni au-delà des 72)
    Previsions court;
    court.nb_heures = 3;
    court.heures[4].nuages_bas_pct = 30; // hors de `nb_heures` : ignoré
    VERIFIER(!a_des_etages_de_nuages(court, 72));
    Previsions plein;
    plein.nb_heures = PREV_HEURES_MAX;
    plein.heures[PREV_HEURES_MAX - 1].nuages_hauts_pct = 10;
    VERIFIER(a_des_etages_de_nuages(plein, PREV_HEURES_MAX) && a_des_etages_de_nuages(plein, 500));
    return 0;
}

constexpr int la_couche_est_la_couverture_totale_quand_il_n_y_a_pas_d_etage() {
    HeureFrise h;
    VERIFIER(couche_de_nuages_pct(h, false) == INCONNU); // rien de connu : rien
    h.nuages_total_pct = 0;
    VERIFIER(couche_de_nuages_pct(h, false) == 0); // un ciel dégagé mesuré : 0, pas un manque
    h.nuages_total_pct = 89;
    VERIFIER(couche_de_nuages_pct(h, false) == 89);
    h.nuages_total_pct = 100;
    VERIFIER(couche_de_nuages_pct(h, false) == 100);
    VERIFIER(couche_de_nuages_pct(h, true) == INCONNU); // la fenêtre a des étages : eux seuls parlent
    h.nuages_total_pct = 101;
    VERIFIER(couche_de_nuages_pct(h, false) == INCONNU);
    h.nuages_total_pct = -7;
    VERIFIER(couche_de_nuages_pct(h, false) == INCONNU);
    h.nuages_total_pct = PCT_INCONNU;
    VERIFIER(couche_de_nuages_pct(h, false) == INCONNU);
    return 0;
}

constexpr int la_lumiere_monte_et_vire_a_l_or() {
    VERIFIER(part_lumiere_pm(-1, 400) == INCONNU);
    VERIFIER(part_lumiere_pm(INCONNU, 400) == INCONNU);
    VERIFIER(part_lumiere_pm(100, 0) == INCONNU);
    VERIFIER(part_lumiere_pm(0, 400) == 0);
    VERIFIER(part_lumiere_pm(200, 400) == 500);
    VERIFIER(part_lumiere_pm(400, 400) == 1000);
    VERIFIER(part_lumiere_pm(1000, 400) == 1080); // un pic dépasse un peu, pas plus
    VERIFIER(poids_or_lumiere_pm(0) == 0);
    VERIFIER(poids_or_lumiere_pm(500) == 616); // 0,5^0,7 = 0,616
    VERIFIER(poids_or_lumiere_pm(250) == 377); // entre 0,2^0,7 et 0,3^0,7
    VERIFIER(poids_or_lumiere_pm(1000) == 1000);
    VERIFIER(poids_or_lumiere_pm(1080) == 1000);
    VERIFIER(poids_or_lumiere_pm(-5) == 0);
    for (int p = 1; p <= 1000; ++p)
        VERIFIER(poids_or_lumiere_pm(p) >= poids_or_lumiere_pm(p - 1));
    for (const ThemePrincipal *t : THEMES) {
        VERIFIER(couleur_lumiere(*t, 0) == t->texte_4);
        VERIFIER(couleur_lumiere(*t, 1000) == t->lueur_soleil);
    }
    return 0;
}

constexpr int la_lueur_suit_le_soleil_le_jour_et_reste_bleue_la_nuit() {
    const ThemePrincipal &t = kThemeTableauSombre;
    const Lueur nuit = lueur(t, false, 900);
    VERIFIER(nuit.teinte == t.lueur_nuit);
    VERIFIER(nuit.opa_milieu == 37); // 0,16 × 0,9 × 255 = 36,7
    VERIFIER(nuit.opa_haut == 94);   // 0,16 × 2,3 × 255 = 93,8
    VERIFIER(nuit.opa_bas == 8);     // 0,03 × 255
    const Lueur gris = lueur(t, true, 0);
    VERIFIER(gris.teinte == t.lueur_nuage);
    VERIFIER(gris.opa_milieu == 25); // 0,11 × 0,9 × 255 = 25,2
    const Lueur or_ = lueur(t, true, 1000);
    VERIFIER(or_.teinte == t.lueur_soleil);
    VERIFIER(or_.opa_haut == 158);             // min(0,62 ; 0,32 × 2,3) × 255
    VERIFIER(or_.opa_milieu == 73);            // 0,32 × 0,9 × 255 = 73,4
    const Lueur inconnue = lueur(t, true, -1); // soleil inconnu : 30 % comme l'esquisse
    VERIFIER(inconnue.teinte == lueur(t, true, 300).teinte);
    const Lueur jour_renforce = lueur(t, true, 500, 1250); // colonnes des jours
    VERIFIER(jour_renforce.opa_milieu > lueur(t, true, 500).opa_milieu);
    VERIFIER(lueur(t, true, 5000).teinte == t.lueur_soleil); // borné
    return 0;
}

constexpr int chaque_theme_a_des_couleurs_de_frise() {
    for (const ThemePrincipal *t : THEMES) {
        for (int i = 0; i < NB_PALIERS_RADAR; ++i)
            VERIFIER(t->radar[i] != 0);
        VERIFIER(t->pluie_claire != 0 && t->lueur_soleil != 0 && t->lueur_nuage != 0 && t->lueur_nuit != 0);
        VERIFIER(t->texte_4 != 0 && t->creux != 0);
        VERIFIER(t->texte_4 != t->texte_3);
    }
    VERIFIER(static_cast<int>(sizeof(kThemeCiel.radar) / sizeof(kThemeCiel.radar[0])) == NB_PALIERS_RADAR);
    return 0;
}

constexpr int le_ciel_clair_suit_le_modele_de_haurwitz() {
    VERIFIER(ciel_clair_wm2(-10.0) == 0); // soleil couché
    VERIFIER(ciel_clair_wm2(0.0) == 0);
    VERIFIER(ciel_clair_wm2(3.0) == 0); // trop bas : pas de comparaison
    VERIFIER(ciel_clair_wm2(4.99) == 0);
    VERIFIER(ciel_clair_wm2(5.0) >= 44 && ciel_clair_wm2(5.0) <= 52);       // 1098 × sin 5° × exp(-0,059 / sin 5°) ≈ 47
    VERIFIER(ciel_clair_wm2(30.0) >= 484 && ciel_clair_wm2(30.0) <= 492);   // ≈ 487
    VERIFIER(ciel_clair_wm2(90.0) >= 1030 && ciel_clair_wm2(90.0) <= 1040); // ≈ 1035 au zénith
    int avant = 0;
    for (int deg = 5; deg <= 90; ++deg) { // plus le soleil monte, plus le ciel clair éclaire
        const int g = ciel_clair_wm2(static_cast<double>(deg));
        VERIFIER(g >= avant);
        avant = g;
    }
    return 0;
}

constexpr int la_part_de_ciel_clair_compare_la_lumiere_mesuree() {
    VERIFIER(part_ciel_clair_pm(500, 1000) == 500);
    VERIFIER(part_ciel_clair_pm(0, 1000) == 0); // nuit ou très couvert : une mesure
    VERIFIER(part_ciel_clair_pm(1000, 1000) == 1000);
    VERIFIER(part_ciel_clair_pm(1200, 1000) == 1000); // au-dessus du ciel clair : borné
    VERIFIER(part_ciel_clair_pm(INCONNU, 1000) == INCONNU);
    VERIFIER(part_ciel_clair_pm(-1, 1000) == INCONNU);
    VERIFIER(part_ciel_clair_pm(500, 0) == INCONNU); // pas de ciel clair à comparer (soleil bas)
    VERIFIER(part_ciel_clair_pm(500, -5) == INCONNU);
    return 0;
}

} // namespace

#define LISTE(X)                                                                                                       \
    X(le_logarithme_entier_est_juste_a_trois_millemes_pres)                                                            \
    X(les_batonnets_suivent_l_echelle_log_de_l_appli)                                                                  \
    X(la_couleur_radar_change_aux_paliers_de_l_appli)                                                                  \
    X(les_traits_de_nuages_vont_du_rail_au_plein)                                                                      \
    X(une_fenetre_a_des_etages_des_qu_une_heure_en_donne_un)                                                           \
    X(la_fenetre_se_lit_sur_les_heures_qu_on_dessine)                                                                  \
    X(la_couche_est_la_couverture_totale_quand_il_n_y_a_pas_d_etage)                                                   \
    X(la_lumiere_monte_et_vire_a_l_or)                                                                                 \
    X(la_lueur_suit_le_soleil_le_jour_et_reste_bleue_la_nuit)                                                          \
    X(chaque_theme_a_des_couleurs_de_frise)                                                                            \
    X(le_ciel_clair_suit_le_modele_de_haurwitz)                                                                        \
    X(la_part_de_ciel_clair_compare_la_lumiere_mesuree)

TESTS_A_LA_COMPILATION(LISTE)

int main() {
    static const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
