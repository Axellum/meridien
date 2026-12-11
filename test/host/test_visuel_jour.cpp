// Tests du noyau pur de la fenêtre d'un jour (visuel_jour.hpp, ADR-0038) : la colonne touchée, la composition du jour de minuit à
// minuit, le grain réel de la source, les blocs de pluie, l'échelle de la courbe et les quatre tuiles.
//
// Les jours viennent des RÉPONSES RÉELLES de Vigie de test/host/donnees/ (LISEZMOI_vigie_point.md) : Lorient, reçue le 10/12/2026 à
// 12:29:25 UTC (avec `temp_hourly`), Strasbourg et Fort-de-France, reçues le 09/12/2026 vers 16:41 UTC (sans `temp_hourly`). Les
// valeurs attendues ont été recalculées à la main en Python depuis les JSON (série de 14 jours d'abord, `hourly` ensuite ; heure par
// heure jusqu'à +72 h, par 3 h jusqu'à +144 h, par 6 h au-delà) ; elles retrouvent l'esquisse F1 d'Axel (vendredi 18 à Lorient :
// « 9° · 12° », « à 23 h · à 12 h », 7 mm « connue par 6 h »). Les cas limites (changement d'heure, blocs, échelles) sont de petites
// prévisions écrites à la main.
//
// Chaque test est évalué à la compilation (static_assert) ET à l'exécution (voir mini.hpp).
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "aplatir_fournisseurs.hpp"
#include "ecran/accueil_frises.hpp"
#include "ecran/fuseaux.hpp"
#include "ecran/heure_lieu.hpp"
#include "ecran/meteo_riche.hpp"
#include "ecran/vigie_point.hpp"
#include "ecran/visuel_jour.hpp"
#include "mini.hpp"

using namespace ecran::jour;
namespace visuel = ecran::visuel;
namespace heure = ecran::heure;
namespace frises = ecran::frises;
namespace vp = ecran::vigie_point;
using fournisseurs_test::joindre;
using fournisseurs_test::longueur_totale;
using sv = std::string_view;

namespace {

constexpr sv P_LORIENT[] = {
#include "donnees/vigie_point_lorient.inc"
};
constexpr auto J_LORIENT = joindre<longueur_totale(P_LORIENT)>(P_LORIENT);
constexpr sv P_STRASBOURG[] = {
#include "donnees/vigie_point_strasbourg.inc"
};
constexpr auto J_STRASBOURG = joindre<longueur_totale(P_STRASBOURG)>(P_STRASBOURG);
constexpr sv P_FORT_DE_FRANCE[] = {
#include "donnees/vigie_point_fort_de_france.inc"
};
constexpr auto J_FORT_DE_FRANCE = joindre<longueur_totale(P_FORT_DE_FRANCE)>(P_FORT_DE_FRANCE);

// {reçu à (UNIX), latitude e5, longitude e5, fuseau} : ceux de lieux_vigie_point.inc.
struct Lieu {
    std::int64_t recu;
    std::int32_t lat;
    std::int32_t lon;
    sv iana;
};
constexpr Lieu LORIENT{1796905765LL, 4774800, -337000, "Europe/Paris"};
constexpr Lieu STRASBOURG{1796834448LL, 4858000, 775000, "Europe/Paris"};
constexpr Lieu FORT_DE_FRANCE{1796834473LL, 1461610, -6105880, "America/Martinique"};

constexpr heure::Fuseau fuseau_de(sv iana) { return heure::analyser_tz(ecran::fuseaux::posix_pour(iana)).fuseau; }

constexpr visuel::Previsions lire(sv texte, const Lieu &l) {
    visuel::Previsions p{};
    ecran::meteo::Meteo m{};
    vp::Travail w;
    (void)vp::analyser_point(texte, l.recu, vp::Lieu{l.lat, l.lon, l.iana}, w, m, p);
    return p;
}

constexpr visuel::Previsions PREV_LORIENT = lire(J_LORIENT.vue(), LORIENT);
constexpr visuel::Previsions PREV_STRASBOURG = lire(J_STRASBOURG.vue(), STRASBOURG);
constexpr visuel::Previsions PREV_FORT_DE_FRANCE = lire(J_FORT_DE_FRANCE.vue(), FORT_DE_FRANCE);

constexpr heure::Fuseau PARIS = fuseau_de("Europe/Paris");

// Minuit du 10/12/2026 à Paris (UTC+1), en UTC.
constexpr std::int64_t MINUIT_10_PARIS = 1796857200LL;

struct Banc {
    visuel::Previsions travail{};
    Jour j{};
};

constexpr Banc composer_jour(const visuel::Previsions &p, const Lieu &l, int jour, std::int64_t maintenant) {
    Banc b;
    const heure::Fuseau f = fuseau_de(l.iana);
    composer(Entrees{&p, &f, l.lat, l.lon, jour, maintenant}, b.travail, b.j);
    return b;
}

// ---- la colonne touchée -------------------------------------------------------------------------------------------------------

// La colonne `c` de la frise est le jour `indice_de_colonne(c)` : la même règle que `frises::colonnes_jours`, comparée sur tous les jours.
constexpr bool meme_frise(const visuel::Previsions &p, std::int64_t maintenant) {
    frises::ColonneJour c[visuel::PREV_JOURS_MAX] = {};
    const int n = frises::colonnes_jours(&p, visuel::VueMeteo{}, maintenant, 511, c, visuel::PREV_JOURS_MAX);
    if (nombre_de_colonnes(p, maintenant, visuel::PREV_JOURS_MAX) != n) {
        return false;
    }
    for (int k = 0; k < n; ++k) {
        const int i = indice_de_colonne(p, maintenant, k);
        if (i < 0 || p.jours[i].date_s != c[k].date_s) {
            return false;
        }
    }
    return indice_de_colonne(p, maintenant, n) == -1 && indice_de_colonne(p, maintenant, -1) == -1;
}

constexpr int la_colonne_touchee_est_le_jour_de_la_frise() {
    VERIFIER(PREV_LORIENT.nb_jours == 14 && PREV_STRASBOURG.nb_jours == 14);
    VERIFIER(meme_frise(PREV_LORIENT, LORIENT.recu));
    VERIFIER(indice_de_colonne(PREV_LORIENT, LORIENT.recu, 0) == 0); // aujourd'hui
    VERIFIER(indice_de_colonne(PREV_LORIENT, LORIENT.recu, 13) == 13);
    VERIFIER(nombre_de_colonnes(PREV_LORIENT, LORIENT.recu, 7) == 7); // au plus n_max
    // La réponse de Strasbourg date du 9 : le 11 à 17 h 40, les deux premiers jours sont finis et la frise commence au 11.
    const std::int64_t le_11 = STRASBOURG.recu + 2 * 86400;
    VERIFIER(meme_frise(PREV_STRASBOURG, le_11));
    VERIFIER(indice_de_colonne(PREV_STRASBOURG, le_11, 0) == 2);
    VERIFIER(nombre_de_colonnes(PREV_STRASBOURG, le_11, 14) == 12);
    VERIFIER(meme_frise(PREV_FORT_DE_FRANCE, FORT_DE_FRANCE.recu));
    // Le dernier jour reste une colonne jusqu'à la fin de ses 24 heures, puis la frise est vide.
    const std::int64_t fin = PREV_LORIENT.jours[13].date_s + 24 * 3600;
    VERIFIER(meme_frise(PREV_LORIENT, fin - 1) && nombre_de_colonnes(PREV_LORIENT, fin - 1, 14) == 1);
    VERIFIER(meme_frise(PREV_LORIENT, fin) && nombre_de_colonnes(PREV_LORIENT, fin, 14) == 0);
    VERIFIER(indice_de_colonne(visuel::Previsions{}, LORIENT.recu, 0) == -1);
    return 0;
}

// ---- les jours réels ------------------------------------------------------------------------------------------------------------

constexpr int aujourd_hui_commence_a_minuit_et_son_passe_est_vide() {
    const Banc b = composer_jour(PREV_LORIENT, LORIENT, 0, LORIENT.recu);
    const Jour &j = b.j;
    VERIFIER(j.indice == 0 && j.debut_s == MINUIT_10_PARIS && j.fin_s == MINUIT_10_PARIS + 86400 && j.nb == 24);
    VERIFIER(j.aujourdhui);
    VERIFIER(j.jour_semaine == 4 && j.jour_mois == 10 && j.mois == 12 && j.an == 2026); // jeudi 10 décembre 2026
    // Les séries partent de l'heure en cours (12 h UTC, 13 h à Lorient) : les treize premières heures ne sont dans aucune.
    for (int i = 0; i < 13; ++i) {
        VERIFIER(j.grain[i] == 0 && !visuel::connu(j.ciel.h[i].temp_dix) && !visuel::connu(j.ciel.h[i].pluie_cent));
    }
    VERIFIER(j.grain[13] == 1 && j.ciel.h[13].temp_dix == 137 && j.ciel.h[13].heure == 13);
    VERIFIER(j.ciel.h[23].temp_dix == 119 && j.ciel.h[16].vent_dix == 232);
    VERIFIER(j.grain_min == 1 && j.grain_max == 1 && j.heure_grain == -1);
    VERIFIER(texte_grain(j) == TexteGrain::HeureParHeure);
    // La courbe ne couvre pas le jour : les extrêmes et le vent sont ceux du jour de la source, sans heure.
    const Tuiles &t = j.tuiles;
    VERIFIER(t.tmin_dix == 107 && t.tmax_dix == 138 && t.heure_tmin == -1 && t.heure_tmax == -1);
    VERIFIER(t.vent_dix == 232 && t.heure_vent == -1 && !visuel::connu(t.rafales_dix));
    VERIFIER(t.pluie_dix_mm == 0 && t.texte_pluie == TextePluie::PasDePluie);
    VERIFIER(t.soleil_min == 0 && t.uv_dix == 2);
    // Les blocs de pluie : une heure chacun, seulement là où la pluie est connue.
    VERIFIER(j.nb_blocs == 11 && j.blocs[0].debut == 13 && j.blocs[10].fin == 24 && j.blocs[0].grain == 1);
    // Le lendemain n'est pas « aujourd'hui ».
    VERIFIER(!composer_jour(PREV_LORIENT, LORIENT, 1, LORIENT.recu).j.aujourdhui);
    VERIFIER(
        !composer_jour(PREV_LORIENT, LORIENT, 0, 0).j.aujourdhui); // l'heure inconnue : aucun jour n'est aujourd'hui
    return 0;
}

constexpr int samedi_douze_est_connu_heure_par_heure() {
    const Banc b = composer_jour(PREV_LORIENT, LORIENT, 2, LORIENT.recu);
    const Jour &j = b.j;
    VERIFIER(j.indice == 2 && j.debut_s == MINUIT_10_PARIS + 2 * 86400 && j.nb == 24 && !j.aujourdhui);
    VERIFIER(j.jour_semaine == 6 && j.jour_mois == 12);
    for (int i = 0; i < 24; ++i) {
        VERIFIER(j.grain[i] == 1);
    }
    VERIFIER(texte_grain(j) == TexteGrain::HeureParHeure);
    // La pluie de la série (0,9 mm à minuit, 0,3 à 1 h et à 19 h), une heure par bloc.
    VERIFIER(j.ciel.h[0].pluie_cent == 90 && j.ciel.h[1].pluie_cent == 30 && j.ciel.h[19].pluie_cent == 30);
    VERIFIER(j.nb_blocs == 24 && j.blocs[0].pluie_cent == 90 && j.blocs[19].pluie_cent == 30 &&
             j.blocs[2].pluie_cent == 0);
    const Tuiles &t = j.tuiles;
    VERIFIER(t.pluie_dix_mm == 19 && t.texte_pluie == TextePluie::HeuresDePluie && t.heures_pluie == 3);
    // Le vent de `hourly` couvre le jour : le plus fort à 17 h, la plus forte rafale du jour.
    VERIFIER(t.vent_dix == 141 && t.heure_vent == 17 && t.rafales_dix == 241);
    VERIFIER(t.direction_vent == j.ciel.h[17].direction && t.direction_vent >= 0);
    // La courbe couvre le jour : 10,0 ° à 0 h, 12,6 ° à 14 h (la première des deux heures à 12,6 °).
    VERIFIER(t.tmin_dix == 100 && t.heure_tmin == 0 && t.tmax_dix == 126 && t.heure_tmax == 14);
    VERIFIER(t.soleil_min == 84 && t.uv_dix == 14);
    // L'échelle : 2,6 °C d'écart, élargie à 5 °C autour du milieu.
    VERIFIER(j.temp_bas_dix == 88 && j.temp_haut_dix == 138);
    VERIFIER(j.temp_fin_dix == 109); // dimanche 13 à 0 h : le point qui ferme la courbe
    VERIFIER(hauteur_temp_pm(j, 88) == 0 && hauteur_temp_pm(j, 138) == 1000 && hauteur_temp_pm(j, 113) == 500);
    // Le ciel du jour : le lever (vers 8 h 52) et le coucher (vers 17 h 21) de Lorient le 12 décembre (soleil.hpp, testé ailleurs).
    VERIFIER(j.ciel.nb == 24 && j.ciel.nb_jours == 1 && j.ciel.jours[0].debut_s == j.debut_s);
    const heure::HeureLocale lever = heure::en_heure_locale(j.ciel.jours[0].soleil.lever_s, fuseau_de(LORIENT.iana));
    const heure::HeureLocale coucher =
        heure::en_heure_locale(j.ciel.jours[0].soleil.coucher_s, fuseau_de(LORIENT.iana));
    VERIFIER(lever.heure == 8 && lever.minute >= 40 && coucher.heure == 17 && coucher.minute >= 10 &&
             coucher.minute <= 30);
    VERIFIER(j.ciel.nuages_connus);
    return 0;
}

constexpr int vendredi_dix_huit_est_connu_par_six_heures() {
    const Banc b = composer_jour(PREV_LORIENT, LORIENT, 8, LORIENT.recu);
    const Jour &j = b.j;
    VERIFIER(j.indice == 8 && j.jour_semaine == 5 && j.jour_mois == 18 && j.nb == 24);
    VERIFIER(j.grain_min == 6 && j.grain_max == 6 && texte_grain(j) == TexteGrain::ParPas);
    // La pluie par pas de 6 h alignés sur 0, 6, 12 et 18 h UTC (1, 7, 13, 19 h à Lorient) : le premier pas est coupé par minuit.
    VERIFIER(j.nb_blocs == 5);
    constexpr int attendu[5][4] = {{0, 1, 6, 10}, {1, 7, 6, 20}, {7, 13, 6, 70}, {13, 19, 6, 10}, {19, 24, 6, 20}};
    for (int k = 0; k < 5; ++k) {
        VERIFIER(j.blocs[k].debut == attendu[k][0] && j.blocs[k].fin == attendu[k][1] &&
                 j.blocs[k].grain == attendu[k][2] && j.blocs[k].pluie_cent == attendu[k][3]);
    }
    const Tuiles &t = j.tuiles;
    // Un plateau réparti sur 6 heures n'est pas « 24 h de pluie » : la tuile dit le pas.
    VERIFIER(t.pluie_dix_mm == 70 && t.texte_pluie == TextePluie::ConnueParPas && t.grain_pluie == 6);
    // `hourly` s'arrête à +72 h : le vent est celui du jour, sans heure ni rafale.
    VERIFIER(t.vent_dix == 416 && t.heure_vent == -1 && !visuel::connu(t.rafales_dix));
    // `temp_hourly` couvre le jour : 8,7 ° à 23 h, 12,0 ° à 12 h (l'esquisse : « 9° · 12° », « à 23 h · à 12 h »).
    VERIFIER(t.tmin_dix == 87 && t.heure_tmin == 23 && t.tmax_dix == 120 && t.heure_tmax == 12);
    VERIFIER(t.soleil_min == 378);
    VERIFIER(j.temp_fin_dix == 86); // samedi 19 à 0 h
    // Le jour se retrouve par sa date dans chaque réponse.
    VERIFIER(indice_du_jour(PREV_LORIENT, j.debut_s) == 8 && indice_du_jour(PREV_LORIENT, j.debut_s + 3600) == -1);
    VERIFIER(indice_du_jour(PREV_LORIENT, 0) == -1);
    return 0;
}

constexpr int un_jour_mele_dit_ou_le_grain_change_et_ses_extremes_restent_ceux_du_jour() {
    // Strasbourg, samedi 12 : `hourly` et la série heure par heure jusqu'à +72 h (16 h UTC, 17 h à Strasbourg), puis par 3 h ; sans
    // `temp_hourly`, la courbe s'arrête à 17 h.
    const Banc b = composer_jour(PREV_STRASBOURG, STRASBOURG, 3, STRASBOURG.recu);
    const Jour &j = b.j;
    VERIFIER(j.indice == 3 && j.jour_mois == 12 && j.nb == 24);
    VERIFIER(j.grain[16] == 1 && j.grain[17] == 3 && j.grain[23] == 3);
    VERIFIER(j.grain_min == 1 && j.grain_max == 3 && j.heure_grain == 17 && texte_grain(j) == TexteGrain::Mele);
    VERIFIER(j.ciel.h[16].temp_dix == 27 && !visuel::connu(j.ciel.h[17].temp_dix) && !visuel::connu(j.temp_fin_dix));
    VERIFIER(j.nb_blocs == 20 && j.blocs[17].debut == 17 && j.blocs[17].fin == 19 && j.blocs[18].fin == 22 &&
             j.blocs[19].fin == 24);
    const Tuiles &t = j.tuiles;
    VERIFIER(t.tmin_dix == -18 && t.tmax_dix == 36 && t.heure_tmin == -1 && t.heure_tmax == -1);
    VERIFIER(t.vent_dix == 148 && t.heure_vent == -1);
    // 0,1 mm : « sec » pour la frise, mais quelques gouttes sont prévues.
    VERIFIER(t.pluie_dix_mm == 1 && t.texte_pluie == TextePluie::MoinsDUnDemi);
    // L'échelle tient les températures connues (−0,3 à 3,5 °C) : 5 °C centrés.
    VERIFIER(j.temp_bas_dix == j.ciel.temp_min_dix - (50 - (j.ciel.temp_max_dix - j.ciel.temp_min_dix)) / 2);
    VERIFIER(j.temp_haut_dix - j.temp_bas_dix == 50);
    return 0;
}

constexpr int un_jour_sans_aucune_heure_garde_ses_tuiles_et_ne_dit_aucun_grain() {
    // Fort-de-France, samedi 12 : AROME Outre-mer s'arrête après 39 heures, sans série du ciel.
    const Banc b = composer_jour(PREV_FORT_DE_FRANCE, FORT_DE_FRANCE, 3, FORT_DE_FRANCE.recu);
    const Jour &j = b.j;
    VERIFIER(j.indice == 3 && j.jour_mois == 12 && j.nb == 24);
    VERIFIER(j.debut_s == 1797048000LL); // minuit à la Martinique (UTC−4)
    VERIFIER(j.grain_max == 0 && texte_grain(j) == TexteGrain::Aucun && j.nb_blocs == 0);
    VERIFIER(!j.ciel.nuages_connus && !j.lumiere_connue && !visuel::connu(j.temp_bas_dix));
    VERIFIER(hauteur_temp_pm(j, 250) == -1);
    const Tuiles &t = j.tuiles;
    VERIFIER(t.tmin_dix == 240 && t.tmax_dix == 297 && t.vent_dix == 197 && t.heure_vent == -1);
    VERIFIER(t.pluie_dix_mm == 24 && t.texte_pluie == TextePluie::CumulDuJour);
    VERIFIER(t.uv_dix == 68 && t.soleil_min == 648);
    // Le 10 n'a pas d'ensoleillement : il reste inconnu (jamais 0 h de soleil).
    VERIFIER(composer_jour(PREV_FORT_DE_FRANCE, FORT_DE_FRANCE, 1, FORT_DE_FRANCE.recu).j.tuiles.soleil_min ==
             visuel::INCONNU);
    return 0;
}

constexpr int la_lumiere_d_un_ciel_clair_donne_le_haut_de_l_echelle() {
    const Banc b = composer_jour(PREV_LORIENT, LORIENT, 2, LORIENT.recu);
    const Jour &j = b.j;
    VERIFIER(j.lumiere_connue);
    int haut = 0;
    for (int i = 0; i < j.nb; ++i) {
        haut = j.clair_wm2[i] > haut ? j.clair_wm2[i] : haut;
    }
    VERIFIER(j.clair_wm2[0] == 0 && j.clair_wm2[23] == 0); // la nuit
    // Le midi solaire de Lorient est vers 13 h 07 (heure d'hiver) : l'heure de 13 h est la plus claire ; en décembre, le soleil est bas.
    VERIFIER(haut > 150 && haut < HAUT_LUMIERE_MIN_WM2 && j.clair_wm2[13] == haut);
    VERIFIER(j.haut_lumiere_wm2 == HAUT_LUMIERE_MIN_WM2);
    VERIFIER(j.ciel.h[13].lumiere_wm2 >= 0); // la lumière mesurée de la série
    return 0;
}

// ---- les cas limites ------------------------------------------------------------------------------------------------------------

// Des prévisions inventées : un seul jour (minuit local `minuit_s`), une série de 336 heures qui part de `debut_serie_s`, sans
// `heures` ; la pluie de chaque heure est `pluie[k]` (centièmes), la température 10 °C.
struct Fausses {
    visuel::Previsions p{};
    constexpr Fausses(std::int64_t minuit_s, std::int64_t debut_serie_s) {
        p.version = 1;
        p.nb_jours = 1;
        p.jours[0].date_s = minuit_s;
        p.jours[0].pluie_dix_mm = 30;
        p.jours[0].min_dix = 50;
        p.jours[0].max_dix = 150;
        p.nb_serie = visuel::PREV_SERIE_MAX;
        p.serie_debut_s = debut_serie_s;
        for (int k = 0; k < visuel::PREV_SERIE_MAX; ++k) {
            p.serie_pluie_cent_mm[k] = 0;
            p.serie_nuages_bas_pct[k] = visuel::PCT_INCONNU;
            p.serie_nuages_moyens_pct[k] = visuel::PCT_INCONNU;
            p.serie_nuages_hauts_pct[k] = visuel::PCT_INCONNU;
            p.serie_lumiere_wm2[k] = visuel::INCONNU;
            p.serie_temp_dix[k] = 100;
        }
    }
};

constexpr Jour composer_faux(const visuel::Previsions &p, const heure::Fuseau &f) {
    visuel::Previsions travail{};
    Jour j{};
    composer(Entrees{&p, &f, 4774800, -337000, 0, 0}, travail, j);
    return j;
}

constexpr int en_ete_l_echelle_de_la_lumiere_suit_le_ciel_clair() {
    // Le 21 juin, le soleil de midi monte à 66 ° à Lorient : un ciel clair donne bien plus que 320 W/m², et l'échelle le suit.
    constexpr std::int64_t JUIN = 1781992800LL; // 21/06/2026, 0 h à Paris (UTC+2)
    VERIFIER(heure::en_heure_locale(JUIN, PARIS).jour == 21 && heure::en_heure_locale(JUIN, PARIS).heure == 0);
    const Fausses f(JUIN, JUIN);
    const Jour e = composer_faux(f.p, PARIS);
    int ete = 0;
    for (int i = 0; i < e.nb; ++i) {
        ete = e.clair_wm2[i] > ete ? e.clair_wm2[i] : ete;
    }
    VERIFIER(ete > 800 && e.haut_lumiere_wm2 == ete);
    return 0;
}

constexpr int un_changement_d_heure_donne_un_jour_de_23_ou_25_heures() {
    // 29/03/2026 : 0 h à Paris = 23 h UTC la veille (UTC+1) ; à 2 h il est 3 h.
    constexpr std::int64_t PRINTEMPS = 1774738800LL;
    VERIFIER(heure::en_heure_locale(PRINTEMPS, PARIS).heure == 0 &&
             heure::en_heure_locale(PRINTEMPS, PARIS).jour == 29);
    const Fausses a(PRINTEMPS, PRINTEMPS);
    const Jour ja = composer_faux(a.p, PARIS);
    VERIFIER(ja.indice == 0 && ja.nb == 23 && ja.ciel.nb == 23);
    VERIFIER(ja.ciel.h[1].heure == 1 && ja.ciel.h[2].heure == 3 && ja.ciel.h[22].heure == 23);
    // 25/10/2026 : 0 h à Paris = 22 h UTC la veille (UTC+2) ; à 3 h il est 2 h.
    constexpr std::int64_t AUTOMNE = 1792879200LL;
    VERIFIER(heure::en_heure_locale(AUTOMNE, PARIS).heure == 0 && heure::en_heure_locale(AUTOMNE, PARIS).jour == 25);
    const Fausses b(AUTOMNE, AUTOMNE);
    const Jour jb = composer_faux(b.p, PARIS);
    VERIFIER(jb.indice == 0 && jb.nb == 25 && jb.ciel.nb == 25);
    VERIFIER(jb.ciel.h[2].heure == 2 && jb.ciel.h[3].heure == 2 && jb.ciel.h[24].heure == 23);
    VERIFIER(position_pm(jb, AUTOMNE) == 0 && position_pm(jb, AUTOMNE + 25 * 3600) == 1000);
    VERIFIER(position_pm(jb, AUTOMNE - 3600) == 0 &&
             position_pm(jb, AUTOMNE + 30 * 3600) == 1000); // bornée aux minuits
    VERIFIER(position_pm(jb, AUTOMNE + 5 * 3600) == 200);
    return 0;
}

constexpr int les_blocs_suivent_les_pas_de_la_source_et_une_heure_inconnue_les_coupe() {
    // Un jour d'hiver à Paris qui commence 150 heures après le début de la série : tout au pas de 6 h.
    constexpr std::int64_t MINUIT = MINUIT_10_PARIS + 7 * 86400; // jeudi 17 décembre, 23 h UTC la veille
    Fausses f(MINUIT, MINUIT - 150 * 3600);
    for (int i = 0; i < 24; ++i) {
        const int k = 150 + i;
        f.p.serie_pluie_cent_mm[k] = static_cast<std::int16_t>(i < 7 ? 20 : (i < 13 ? 40 + i : 0));
    }
    f.p.serie_pluie_cent_mm[150 + 16] = visuel::INCONNU_DIX; // 16 h locale : une heure sans pluie connue
    const Jour j = composer_faux(f.p, PARIS);
    VERIFIER(j.grain_min == 6 && j.grain_max == 6);
    // Pas de 6 h UTC : 18..23 h UTC la veille (minuit seul), 0..5, 6..11, 12..17 (coupé à 15 h, 17 h UTC), 18..23.
    VERIFIER(j.nb_blocs == 6);
    VERIFIER(j.blocs[0].debut == 0 && j.blocs[0].fin == 1 && j.blocs[0].pluie_cent == 20);
    VERIFIER(j.blocs[1].debut == 1 && j.blocs[1].fin == 7 && j.blocs[1].pluie_cent == 20);
    // 47 + 48 + … + 52 = 297 sur 6 heures : 49,5, arrondi à 50.
    VERIFIER(j.blocs[2].debut == 7 && j.blocs[2].fin == 13 && j.blocs[2].pluie_cent == 50);
    VERIFIER(j.blocs[3].debut == 13 && j.blocs[3].fin == 16 && j.blocs[4].debut == 17 && j.blocs[4].fin == 19);
    VERIFIER(j.blocs[5].debut == 19 && j.blocs[5].fin == 24 && j.blocs[5].grain == 6);
    // Au grain de 3 h (de +72 à +144 h), les pas sont de 3 h alignés sur 0, 3, 6… h UTC.
    Fausses g(MINUIT, MINUIT - 100 * 3600);
    const Jour j3 = composer_faux(g.p, PARIS);
    VERIFIER(j3.grain_min == 3 && j3.grain_max == 3 && j3.nb_blocs == 9);
    VERIFIER(j3.blocs[0].fin == 1 && j3.blocs[1].debut == 1 && j3.blocs[1].fin == 4 && j3.blocs[8].fin == 24);
    return 0;
}

constexpr int le_grain_suit_l_ecart_au_debut_de_la_serie() {
    VERIFIER(grain_source_h(0) == 1 && grain_source_h(71) == 1);
    VERIFIER(grain_source_h(72) == 3 && grain_source_h(143) == 3);
    VERIFIER(grain_source_h(144) == 6 && grain_source_h(335) == 6);
    // Un jour à cheval sur +72 h : heure par heure, puis par 3 h, et la fenêtre dit où.
    constexpr std::int64_t MINUIT = MINUIT_10_PARIS + 3 * 86400;
    const Fausses f(MINUIT, MINUIT - 62 * 3600);
    const Jour j = composer_faux(f.p, PARIS);
    VERIFIER(j.grain[9] == 1 && j.grain[10] == 3 && j.heure_grain == 10 && texte_grain(j) == TexteGrain::Mele);
    VERIFIER(j.tuiles.texte_pluie == TextePluie::ConnueParPas && j.tuiles.grain_pluie == 3);
    // Une heure de la série dont rien n'est connu n'a pas de grain (et ne dit pas « heure par heure »).
    Fausses g(MINUIT, MINUIT);
    g.p.serie_pluie_cent_mm[3] = visuel::INCONNU_DIX;
    g.p.serie_temp_dix[3] = visuel::INCONNU_DIX;
    const Jour k = composer_faux(g.p, PARIS);
    VERIFIER(k.grain[2] == 1 && k.grain[3] == 0 && k.grain[4] == 1 && k.grain_min == 1 && k.grain_max == 1);
    return 0;
}

constexpr int la_pluie_seche_dit_pas_de_pluie_ou_moins_d_un_demi_millimetre() {
    constexpr std::int64_t MINUIT = MINUIT_10_PARIS + 86400;
    Fausses f(MINUIT, MINUIT); // heure par heure
    f.p.jours[0].pluie_dix_mm = 0;
    VERIFIER(composer_faux(f.p, PARIS).tuiles.texte_pluie == TextePluie::PasDePluie);
    f.p.jours[0].pluie_dix_mm = 4;
    VERIFIER(composer_faux(f.p, PARIS).tuiles.texte_pluie == TextePluie::MoinsDUnDemi);
    f.p.jours[0].pluie_dix_mm = 5;
    // 0,5 mm au cumul, mais aucune heure de pluie visible dans la série : jamais « 0 h de pluie ».
    VERIFIER(composer_faux(f.p, PARIS).tuiles.texte_pluie == TextePluie::CumulDuJour);
    f.p.serie_pluie_cent_mm[8] = 20;
    VERIFIER(composer_faux(f.p, PARIS).tuiles.texte_pluie == TextePluie::HeuresDePluie);
    VERIFIER(composer_faux(f.p, PARIS).tuiles.heures_pluie == 1);
    f.p.jours[0].pluie_dix_mm = visuel::INCONNU_DIX;
    VERIFIER(composer_faux(f.p, PARIS).tuiles.texte_pluie == TextePluie::Rien);
    // Une heure de pluie inconnue : le jour n'est plus connu en entier, la tuile ne compte pas ses heures.
    f.p.jours[0].pluie_dix_mm = 30;
    f.p.serie_pluie_cent_mm[5] = visuel::INCONNU_DIX;
    VERIFIER(composer_faux(f.p, PARIS).tuiles.texte_pluie == TextePluie::CumulDuJour);
    return 0;
}

constexpr int une_journee_plate_garde_cinq_degres_d_echelle() {
    constexpr std::int64_t MINUIT = MINUIT_10_PARIS + 86400;
    Fausses f(MINUIT, MINUIT);
    const Jour j = composer_faux(f.p, PARIS); // 10 °C toute la journée
    VERIFIER(j.temp_bas_dix == 75 && j.temp_haut_dix == 125 && hauteur_temp_pm(j, 100) == 500);
    VERIFIER(j.tuiles.tmin_dix == 100 && j.tuiles.heure_tmin == 0 &&
             j.tuiles.heure_tmax == 0); // à égalité, la première heure
    for (int i = 0; i < 24; ++i) {
        f.p.serie_temp_dix[i] = static_cast<std::int16_t>(i * 10); // 0 à 23 °C
    }
    const Jour k = composer_faux(f.p, PARIS);
    VERIFIER(k.temp_bas_dix == 0 && k.temp_haut_dix == 230 && hauteur_temp_pm(k, 230) == 1000);
    VERIFIER(hauteur_temp_pm(k, 300) == 1000 && hauteur_temp_pm(k, -50) == 0); // bornée
    VERIFIER(hauteur_temp_pm(k, visuel::INCONNU_DIX) == -1);
    VERIFIER(k.tuiles.heure_tmin == 0 && k.tuiles.heure_tmax == 23);
    return 0;
}

constexpr int sans_previsions_sans_fuseau_ou_hors_des_jours_rien_n_est_compose() {
    const Fausses f(MINUIT_10_PARIS, MINUIT_10_PARIS);
    visuel::Previsions travail{};
    Jour j{};
    // Un jour composé (aujourd'hui), puis chaque entrée sans jour : rien ne reste du jour d'avant (le ciel, « aujourd'hui », les blocs),
    // la fenêtre le recompose dans le même état sans le remettre à zéro (pas de Jour temporaire sur la pile).
    const Entrees bonne{&f.p, &PARIS, 0, 0, 0, MINUIT_10_PARIS + 3600};
    const Entrees mauvaises[] = {{nullptr, &PARIS, 0, 0, 0, MINUIT_10_PARIS + 3600},
                                 {&f.p, nullptr, 0, 0, 0, MINUIT_10_PARIS + 3600},
                                 {&f.p, &PARIS, 0, 0, 1, MINUIT_10_PARIS + 3600},
                                 {&f.p, &PARIS, 0, 0, -1, MINUIT_10_PARIS + 3600}};
    for (const Entrees &m : mauvaises) {
        composer(bonne, travail, j);
        VERIFIER(j.indice == 0 && j.nb == 24 && j.ciel.nb == 24 && j.aujourdhui);
        composer(m, travail, j);
        VERIFIER(j.indice == -1 && j.nb == 0 && j.nb_blocs == 0 && j.ciel.nb == 0 && j.ciel.nb_jours == 0 &&
                 !j.aujourdhui);
    }
    composer(Entrees{&f.p, &PARIS, 0, 0, 0, 0}, travail, j);
    VERIFIER(j.indice == 0 && j.nb == 24 && !j.aujourdhui);
    VERIFIER(position_pm(Jour{}, MINUIT_10_PARIS) == 0);
    return 0;
}

constexpr int le_passe_d_aujourd_hui_est_estompe_dans_le_tampon_du_ciel() {
    // Un tampon de 4 x 2 pixels (pas de ligne de 5) : blanc, estompé vers le noir à 50 % à gauche de x = 2.
    std::uint16_t px[10] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0x1234, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0x1234};
    estomper_rgb565(px, 5, 4, 2, 2, 0x000000, 500);
    const std::uint16_t moitie =
        static_cast<std::uint16_t>((16 << 11) | (32 << 5) | 16); // 255 - 127 = 128 : 16, 32, 16
    VERIFIER(px[0] == moitie && px[1] == moitie && px[5] == moitie && px[6] == moitie);
    VERIFIER(px[2] == 0xFFFF && px[3] == 0xFFFF && px[7] == 0xFFFF && px[8] == 0xFFFF); // le présent et l'avenir
    VERIFIER(px[4] == 0x1234 && px[9] == 0x1234);                                       // hors de la largeur
    // À 0 ‰, un pixel ne change pas (aller-retour 5/6 bits -> 8 bits exact) ; x_fin est borné à la largeur.
    std::uint16_t q[4] = {0x1234, 0xABCD, 0x0841, 0xF81F};
    estomper_rgb565(q, 4, 4, 1, 99, 0xFFFFFF, 0);
    VERIFIER(q[0] == 0x1234 && q[1] == 0xABCD && q[2] == 0x0841 && q[3] == 0xF81F);
    estomper_rgb565(q, 4, 4, 1, 99, 0xFFFFFF, 1000);
    VERIFIER(q[0] == 0xFFFF && q[3] == 0xFFFF);
    estomper_rgb565(q, 3, 4, 1, 4, 0x000000, 1000); // pas de ligne trop court : refusé
    VERIFIER(q[0] == 0xFFFF);
    return 0;
}

} // namespace

#define LISTE(X)                                                                                                       \
    X(la_colonne_touchee_est_le_jour_de_la_frise)                                                                      \
    X(aujourd_hui_commence_a_minuit_et_son_passe_est_vide)                                                             \
    X(samedi_douze_est_connu_heure_par_heure)                                                                          \
    X(vendredi_dix_huit_est_connu_par_six_heures)                                                                      \
    X(un_jour_mele_dit_ou_le_grain_change_et_ses_extremes_restent_ceux_du_jour)                                        \
    X(un_jour_sans_aucune_heure_garde_ses_tuiles_et_ne_dit_aucun_grain)                                                \
    X(la_lumiere_d_un_ciel_clair_donne_le_haut_de_l_echelle)                                                           \
    X(en_ete_l_echelle_de_la_lumiere_suit_le_ciel_clair)                                                               \
    X(un_changement_d_heure_donne_un_jour_de_23_ou_25_heures)                                                          \
    X(les_blocs_suivent_les_pas_de_la_source_et_une_heure_inconnue_les_coupe)                                          \
    X(le_grain_suit_l_ecart_au_debut_de_la_serie)                                                                      \
    X(la_pluie_seche_dit_pas_de_pluie_ou_moins_d_un_demi_millimetre)                                                   \
    X(une_journee_plate_garde_cinq_degres_d_echelle)                                                                   \
    X(sans_previsions_sans_fuseau_ou_hors_des_jours_rien_n_est_compose)                                                \
    X(le_passe_d_aujourd_hui_est_estompe_dans_le_tampon_du_ciel)

TESTS_A_LA_COMPILATION(LISTE)

int main() {
    static const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
