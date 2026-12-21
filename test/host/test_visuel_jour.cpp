// Tests du noyau pur de la fenêtre d'un jour (visuel_jour.hpp, ADR-0038) : la colonne touchée, la composition du jour de minuit à
// minuit, le grain réel de la source, les blocs de pluie, ce qui tombe sous le nuage (un signe par pas, les quarts d'heure d'AROME-PI),
// l'échelle de la courbe et les quatre tuiles.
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
namespace sn = ecran::sous_nuage;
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
    VERIFIER(!j.ciel.nuages_connus && !visuel::connu(j.temp_bas_dix));
    for (int i = 0; i < j.nb; ++i) {
        VERIFIER(j.ciel.h[i].lumiere_wm2 < 0); // aucune lumière : pas d'aire sous la courbe du soleil (ADR-0040)
    }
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

// La lumière de la série arrive dans le ciel du jour : l'aire dorée sous la courbe du soleil la lit là (ADR-0040).
constexpr int la_lumiere_de_la_serie_arrive_dans_le_ciel_du_jour() {
    const Banc b = composer_jour(PREV_LORIENT, LORIENT, 2, LORIENT.recu);
    const Jour &j = b.j;
    VERIFIER(j.ciel.h[13].lumiere_wm2 > 0); // la lumière mesurée de la série, au milieu du jour
    VERIFIER(j.ciel.h[0].lumiere_wm2 <= 0); // minuit : rien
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
    // La règle est celle du lot « données » (visuel::grain_source_h, ADR-0037, testée avec lui) ; ici, que la fenêtre la suit.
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

// ---- ce qui tombe sous le nuage ---------------------------------------------------------------------------------------------------

constexpr sn::Signe signe(sn::Precip p, int intensite, int brouillard = 0, bool orage = false) {
    sn::Signe s;
    s.precip = p;
    s.intensite = static_cast<std::uint8_t>(intensite);
    s.brouillard = static_cast<std::uint8_t>(brouillard);
    s.orage = orage;
    s.niveau_orage = orage ? 2 : 0; // un orage du code est probable (sous_nuage::niveau_orage)
    return s;
}

constexpr bool tranche_est(const Tranche &t, int debut_min, int fin_min, const sn::Signe &s, bool quart) {
    return t.debut_min == debut_min && t.fin_min == fin_min && t.signe == s && t.quart == quart;
}

// La série des codes : `code` à chaque heure, `source`, les `horaire` premières heures vraiment horaires.
constexpr void poser_codes(visuel::Previsions &p, int code, visuel::SourceSerieCode source, int horaire) {
    p.serie_code_nb = visuel::PREV_SERIE_MAX;
    p.serie_code_debut_s = p.serie_debut_s;
    p.serie_code_source = source;
    p.serie_code_horaire_nb = horaire;
    for (std::uint8_t &c : p.serie_code) {
        c = static_cast<std::uint8_t>(code);
    }
}

// L'éclair d'un pas suit la règle des frises (sous_nuage::niveau_orage, la carte Vigie de Home Assistant) : AROME l'emporte sur le code.
constexpr int l_eclair_d_un_pas_suit_la_regle_des_frises() {
    constexpr std::int64_t MINUIT = MINUIT_10_PARIS + 86400; // heure par heure
    Fausses f(MINUIT, MINUIT);
    poser_codes(f.p, 3, visuel::SourceSerieCode::CodeHourly, 72);
    f.p.serie_code[11] = 95; // orage avec pluie, mais AROME n'en voit pas
    f.p.serie_pluie_cent_mm[11] = 50;
    f.p.serie_code[12] = 95; // AROME ne couvre pas l'heure : le code
    f.p.orage_debut_s = MINUIT + 11 * 3600;
    f.p.nb_orage = 4;
    const std::int8_t arome[4] = {0, -1, 1, 3};
    for (int i = 0; i < 4; ++i) {
        f.p.orage_niveau[i] = arome[i];
    }
    const Jour j = composer_faux(f.p, PARIS);
    VERIFIER(j.blocs[11].signe == signe(sn::Precip::Pluie, 2));
    VERIFIER(j.blocs[12].signe.orage && j.blocs[12].signe.niveau_orage == 2);
    VERIFIER(j.blocs[13].signe.orage && j.blocs[13].signe.niveau_orage == 1 &&
             j.blocs[13].signe.precip == sn::Precip::Rien);
    VERIFIER(j.blocs[14].signe.niveau_orage == 3 && !j.blocs[10].signe.orage);
    for (int k = 0; k < j.nb_tranches; ++k) {
        VERIFIER(!j.tranches[k].signe.orage && j.tranches[k].signe.niveau_orage == 0); // l'éclair est celui du pas
    }
    return 0;
}

constexpr int un_signe_par_pas_d_apres_le_code_de_l_heure_et_sa_pluie() {
    constexpr std::int64_t MINUIT = MINUIT_10_PARIS + 86400; // heure par heure
    Fausses f(MINUIT, MINUIT);
    poser_codes(f.p, 3, visuel::SourceSerieCode::CodeHourly, 72);
    f.p.serie_code[2] = 71; // neige faible, sans pluie mesurée : le code dit qu'il tombe quelque chose
    f.p.serie_code[5] = 61; // pluie faible, mais 5 mm/h : forte
    f.p.serie_pluie_cent_mm[5] = 500;
    f.p.serie_code[8] = 45;  // brouillard
    f.p.serie_code[11] = 95; // orage avec pluie
    f.p.serie_pluie_cent_mm[11] = 50;
    f.p.serie_pluie_cent_mm[14] = 5;           // 0,05 mm/h sous un ciel couvert : du bruit, rien
    f.p.serie_code[17] = visuel::CODE_INCONNU; // aucun code : la pluie mesurée seule (2 mm/h)
    f.p.serie_pluie_cent_mm[17] = 200;
    const Jour j = composer_faux(f.p, PARIS);
    VERIFIER(j.nb_blocs == 24 && j.nb_quarts == 0);
    VERIFIER(j.blocs[2].signe == signe(sn::Precip::Neige, 1));
    VERIFIER(j.blocs[5].signe == signe(sn::Precip::Pluie, 3));
    VERIFIER(j.blocs[8].signe == signe(sn::Precip::Rien, 0, 1));
    VERIFIER(j.blocs[11].signe == signe(sn::Precip::Pluie, 2, 0, true));
    VERIFIER(j.blocs[14].signe.vide() && j.blocs[0].signe.vide());
    VERIFIER(j.blocs[17].signe == signe(sn::Precip::Pluie, 2));
    // Une tranche par pas qui a quelque chose à dessiner, dans l'ordre ; l'éclair reste celui du bloc.
    VERIFIER(j.nb_tranches == 5);
    VERIFIER(tranche_est(j.tranches[0], 120, 180, signe(sn::Precip::Neige, 1), false));
    VERIFIER(tranche_est(j.tranches[1], 300, 360, signe(sn::Precip::Pluie, 3), false));
    VERIFIER(tranche_est(j.tranches[2], 480, 540, signe(sn::Precip::Rien, 0, 1), false));
    VERIFIER(tranche_est(j.tranches[3], 660, 720, signe(sn::Precip::Pluie, 2), false));
    VERIFIER(tranche_est(j.tranches[4], 1020, 1080, signe(sn::Precip::Pluie, 2), false));
    // Au pas de 6 h, un seul signe pour le pas entier (le code de sa première heure, la pluie moyenne du pas).
    constexpr std::int64_t LOIN = MINUIT_10_PARIS + 7 * 86400;
    Fausses g(LOIN, LOIN - 150 * 3600);
    poser_codes(g.p, 63, visuel::SourceSerieCode::CodeHourly, 72);
    for (int i = 7; i < 13; ++i) {
        g.p.serie_pluie_cent_mm[150 + i] = 100;
    }
    const Jour k = composer_faux(g.p, PARIS);
    VERIFIER(k.nb_blocs == 5 && k.blocs[2].debut == 7 && k.blocs[2].fin == 13);
    VERIFIER(k.blocs[2].signe == signe(sn::Precip::Pluie, 2) && k.blocs[1].signe == signe(sn::Precip::Pluie, 2));
    VERIFIER(k.nb_tranches == 5 && tranche_est(k.tranches[2], 420, 780, signe(sn::Precip::Pluie, 2), false));
    // Une source sans série des codes (le repli d'Open-Meteo, MET Norway) : le code de chaque heure de `hourly`.
    Fausses h(MINUIT, MINUIT);
    h.p.nb_heures = 24;
    for (int i = 0; i < 24; ++i) {
        h.p.heures[i].instant_s = MINUIT + i * 3600;
        h.p.heures[i].code = 3;
    }
    h.p.heures[5].code = 71;
    const Jour m = composer_faux(h.p, PARIS);
    VERIFIER(m.blocs[5].signe == signe(sn::Precip::Neige, 1) && m.blocs[4].signe.vide() && m.nb_tranches == 1);
    // Les deux : le code de `hourly` d'abord (comme les frises B), la série des codes pour une heure qu'il ne connaît pas.
    poser_codes(h.p, 3, visuel::SourceSerieCode::CodeHourly, 72);
    h.p.serie_code[5] = 3;  // `hourly` dit 71 : la neige
    h.p.serie_code[7] = 71; // `hourly` ne connaît pas 7 h : la série
    h.p.heures[7].code = INCONNU;
    const Jour n = composer_faux(h.p, PARIS);
    VERIFIER(n.blocs[5].signe == signe(sn::Precip::Neige, 1) && n.blocs[7].signe == signe(sn::Precip::Neige, 1) &&
             n.nb_tranches == 2);
    return 0;
}

constexpr int le_code_d_un_jour_n_est_jamais_lu() {
    // Au-delà des 72 heures de `hourly`, une Vigie sans `code_hourly` ne donne que le code du JOUR : il ne dit pas ce qui tombe à une
    // heure donnée (ADR-0037). La pluie du pas se dessine seule, comme dans les frises B.
    constexpr std::int64_t MINUIT = MINUIT_10_PARIS + 7 * 86400;
    Fausses f(MINUIT, MINUIT - 150 * 3600);
    for (int i = 0; i < 13; ++i) {
        f.p.serie_pluie_cent_mm[150 + i] = static_cast<std::int16_t>(i < 7 ? 20 : 50);
    }
    poser_codes(f.p, 85, visuel::SourceSerieCode::HeuresPuisJour, 72); // averses de neige, le code du jour
    const Jour j = composer_faux(f.p, PARIS);
    VERIFIER(j.nb_blocs == 5);
    VERIFIER(j.blocs[0].signe == signe(sn::Precip::Pluie, 1) && j.blocs[1].signe == signe(sn::Precip::Pluie, 1));
    VERIFIER(j.blocs[2].signe == signe(sn::Precip::Pluie, 2));         // 0,5 mm/h
    VERIFIER(j.blocs[3].signe.vide() && j.nb_tranches == 3);           // un pas sec reste sec
    poser_codes(f.p, 53, visuel::SourceSerieCode::HeuresPuisJour, 72); // bruine
    VERIFIER(composer_faux(f.p, PARIS).blocs[2].signe == signe(sn::Precip::Pluie, 2));
    poser_codes(f.p, 95, visuel::SourceSerieCode::HeuresPuisJour,
                72); // orage : jamais un éclair sur chaque pas du jour
    VERIFIER(composer_faux(f.p, PARIS).blocs[2].signe == signe(sn::Precip::Pluie, 2));
    poser_codes(f.p, 45, visuel::SourceSerieCode::HeuresPuisJour,
                72); // brouillard : pas de brouillard toute la journée
    const Jour b = composer_faux(f.p, PARIS);
    VERIFIER(b.blocs[2].signe == signe(sn::Precip::Pluie, 2) && b.blocs[3].signe.vide());
    // Le même code, vraiment horaire (`code_hourly`), se dessine : l'éclair, l'intensité du code, la neige.
    poser_codes(f.p, 95, visuel::SourceSerieCode::CodeHourly, 72);
    VERIFIER(composer_faux(f.p, PARIS).blocs[3].signe == signe(sn::Precip::Pluie, 2, 0, true));
    poser_codes(f.p, 85, visuel::SourceSerieCode::CodeHourly, 72);
    VERIFIER(composer_faux(f.p, PARIS).blocs[0].signe.precip == sn::Precip::Neige);
    // Le repli dans ses 72 premières heures : le code de chaque heure de `hourly`, horaire.
    poser_codes(f.p, 95, visuel::SourceSerieCode::HeuresPuisJour, 336);
    VERIFIER(composer_faux(f.p, PARIS).blocs[3].signe == signe(sn::Precip::Pluie, 2, 0, true));
    return 0;
}

// Des quarts d'heure d'AROME-PI de 10 h 30 à 12 h 30 (heure de Paris, 9 h 30 à 11 h 30 UTC).
constexpr void poser_quarts(visuel::Previsions &p, std::int64_t debut_s) {
    p.nb_aromepi = 8;
    p.aromepi_debut_s = debut_s;
    p.aromepi_pas_s = 900;
    using G = visuel::GenreAromePi;
    const G genre[8] = {G::Aucun, G::Neige, G::Aucun, G::Inconnu, G::Pluie, G::Aucun, G::Pluie, G::Aucun};
    const int pluie[8] = {0, 10, 0, visuel::INCONNU_DIX, 100, 0, 30, 0};
    for (int k = 0; k < 8; ++k) {
        p.aromepi[k].genre = genre[k];
        p.aromepi[k].pluie_cent_mm = static_cast<std::int16_t>(pluie[k]);
    }
    p.aromepi[2].visibilite_m = 150;   // très réduite, et rien ne tombe
    p.aromepi[4].grele_dix_kg_m2 = 90; // de la grêle
}

constexpr int les_quarts_d_heure_d_arome_pi_remplacent_l_heure() {
    constexpr std::int64_t MINUIT = MINUIT_10_PARIS; // les heures du jour à Paris : i h = (i - 1) h UTC
    Fausses f(MINUIT, MINUIT);
    poser_codes(f.p, 3, visuel::SourceSerieCode::CodeHourly, 72);
    f.p.serie_code[10] = 61; // 10 h : pluie
    f.p.serie_code[11] = 45; // 11 h : brouillard
    f.p.serie_code[12] = 95; // 12 h : orage
    for (int i = 10; i < 14; ++i) {
        f.p.serie_pluie_cent_mm[i] = 100;
    }
    poser_quarts(f.p, MINUIT + 10 * 3600 + 1800);
    const Jour j = composer_faux(f.p, PARIS);
    VERIFIER(j.nb_quarts == 8 && j.blocs[12].signe.orage); // l'éclair de 12 h reste celui de l'heure
    VERIFIER(j.nb_tranches == 9);
    VERIFIER(tranche_est(j.tranches[0], 600, 630, signe(sn::Precip::Pluie, 2), false)); // 10 h, jusqu'au premier quart
    // 10 h 30 : AROME-PI dit « aucun » : rien, même si l'heure dit pluie (pas de tranche) ; 10 h 45 : de la neige (0,4 mm/h).
    VERIFIER(tranche_est(j.tranches[1], 645, 660, signe(sn::Precip::Neige, 1), true));
    // 11 h : rien ne tombe, visibilité de 150 m ; 11 h 15 : ni pluie ni genre connus : le signe de l'heure (sa pluie, son brouillard),
    // jamais un trou inventé (comme les frises B).
    VERIFIER(tranche_est(j.tranches[2], 660, 675, signe(sn::Precip::Rien, 0, 2), true));
    VERIFIER(j.blocs[11].signe == signe(sn::Precip::Pluie, 2, 1));
    VERIFIER(tranche_est(j.tranches[3], 675, 690, j.blocs[11].signe, false));
    // 11 h 30 : la grêle l'emporte sur la pluie ; le brouillard de l'heure reste (la brique : le code le dit, la visibilité non).
    VERIFIER(tranche_est(j.tranches[4], 690, 705, signe(sn::Precip::Grele, 3, 1), true));
    VERIFIER(tranche_est(j.tranches[5], 705, 720, signe(sn::Precip::Rien, 0, 1), true));
    VERIFIER(tranche_est(j.tranches[6], 720, 735, signe(sn::Precip::Pluie, 2),
                         true)); // l'orage de l'heure : pas d'éclair par quart
    // 12 h 15 : « aucun » sous l'orage de midi : rien par quart ; après les quarts, la fin de 12 h et 13 h, à l'heure.
    VERIFIER(tranche_est(j.tranches[7], 750, 780, signe(sn::Precip::Pluie, 2), false));
    VERIFIER(tranche_est(j.tranches[8], 780, 840, signe(sn::Precip::Pluie, 2), false));
    // Des quarts d'heure qui commencent la veille : seuls ceux du jour comptent.
    poser_quarts(f.p, MINUIT - 1800);
    const Jour v = composer_faux(f.p, PARIS);
    VERIFIER(v.nb_quarts == 6 && v.nb_tranches > 0 && v.tranches[0].quart && v.tranches[0].debut_min == 0);
    VERIFIER(tranche_est(v.tranches[0], 0, 15, signe(sn::Precip::Rien, 0, 2), true));
    // Un jour que les quarts d'heure ne touchent pas : aucun quart.
    poser_quarts(f.p, MINUIT + 86400);
    VERIFIER(composer_faux(f.p, PARIS).nb_quarts == 0);
    return 0;
}

constexpr int strasbourg_aujourd_hui_au_quart_d_heure() {
    // Strasbourg, mercredi 9 décembre, reçu à 16:40 UTC (17 h 40) : AROME-PI donne 22 quarts d'heure, de 17 h 30 à 23 h.
    const Banc b = composer_jour(PREV_STRASBOURG, STRASBOURG, 0, STRASBOURG.recu);
    const Jour &j = b.j;
    VERIFIER(j.indice == 0 && j.aujourdhui && j.jour_mois == 9 && j.nb_quarts == 22);
    // 17 h (bruine faible, 0,4 mm) jusqu'au premier quart ; puis pluie et bruine au quart d'heure (cumuls de 15 min × 4) ; les quarts
    // sous 0,1 mm/h ne dessinent rien ; après 23 h, l'heure (sèche).
    VERIFIER(j.nb_tranches == 9);
    VERIFIER(tranche_est(j.tranches[0], 1020, 1050, signe(sn::Precip::Bruine, 1), false));
    VERIFIER(tranche_est(j.tranches[1], 1050, 1065, signe(sn::Precip::Pluie, 1), true));
    VERIFIER(tranche_est(j.tranches[2], 1065, 1080, signe(sn::Precip::Bruine, 1), true));
    VERIFIER(tranche_est(j.tranches[3], 1080, 1095, signe(sn::Precip::Bruine, 1), true));
    VERIFIER(tranche_est(j.tranches[4], 1095, 1110, signe(sn::Precip::Pluie, 2), true)); // 0,26 mm en 15 min
    VERIFIER(tranche_est(j.tranches[5], 1110, 1125, signe(sn::Precip::Bruine, 1), true));
    VERIFIER(tranche_est(j.tranches[6], 1200, 1215, signe(sn::Precip::Pluie, 2), true));
    VERIFIER(tranche_est(j.tranches[7], 1215, 1230, signe(sn::Precip::Bruine, 1), true));
    VERIFIER(tranche_est(j.tranches[8], 1365, 1380, signe(sn::Precip::Pluie, 1), true));
    return 0;
}

constexpr int un_jour_lointain_ne_lit_pas_le_code_du_jour() {
    // Lorient, vendredi 18 : le code du jour est 53 (bruine), mais il n'est pas celui d'une heure : chaque pas de 6 h mouillé a sa
    // pluie, à l'intensité de sa pluie (les captures sont d'une Vigie sans `code_hourly`).
    const Banc b = composer_jour(PREV_LORIENT, LORIENT, 8, LORIENT.recu);
    const Jour &j = b.j;
    VERIFIER(PREV_LORIENT.serie_code_source == visuel::SourceSerieCode::HeuresPuisJour && j.nb_blocs == 5 &&
             j.nb_quarts == 0);
    VERIFIER(j.nb_tranches == 5);
    constexpr int bornes[5][3] = {{0, 60, 1}, {60, 420, 1}, {420, 780, 2}, {780, 1140, 1}, {1140, 1440, 1}};
    for (int k = 0; k < 5; ++k) {
        VERIFIER(j.blocs[k].signe == signe(sn::Precip::Pluie, bornes[k][2]));
        VERIFIER(tranche_est(j.tranches[k], bornes[k][0], bornes[k][1], signe(sn::Precip::Pluie, bornes[k][2]), false));
    }
    // Strasbourg, samedi 19 : le code du jour est 85 (averses de neige) : pas de flocons, la pluie de chaque pas mouillé.
    const Banc s = composer_jour(PREV_STRASBOURG, STRASBOURG, 10, STRASBOURG.recu);
    VERIFIER(s.j.jour_mois == 19 && s.j.grain_max == 6 && s.j.nb_tranches == 4 && s.j.blocs[0].signe.vide());
    VERIFIER(tranche_est(s.j.tranches[0], 60, 420, signe(sn::Precip::Pluie, 2), false));   // 0,9 mm/h
    VERIFIER(tranche_est(s.j.tranches[2], 780, 1140, signe(sn::Precip::Pluie, 1), false)); // 0,4 mm/h
    // Lorient aujourd'hui : 19 quarts d'heure, rien ne tombe et la visibilité reste au-dessus de 1 km : aucun quart ne dessine.
    const Banc a = composer_jour(PREV_LORIENT, LORIENT, 0, LORIENT.recu);
    VERIFIER(a.j.nb_quarts == 19);
    for (int k = 0; k < a.j.nb_tranches; ++k) {
        VERIFIER(!a.j.tranches[k].quart);
    }
    return 0;
}

constexpr int sans_previsions_sans_fuseau_ou_hors_des_jours_rien_n_est_compose() {
    Fausses f(MINUIT_10_PARIS, MINUIT_10_PARIS);
    f.p.serie_pluie_cent_mm[20] = 100;
    poser_quarts(f.p, MINUIT_10_PARIS + 10 * 3600 + 1800);
    visuel::Previsions travail{};
    Jour j{};
    // Un jour composé (aujourd'hui), puis chaque entrée sans jour : rien ne reste du jour d'avant (le ciel, « aujourd'hui », les blocs,
    // les tranches et les quarts d'heure), la fenêtre le recompose dans le même état sans le remettre à zéro (pas de Jour temporaire sur
    // la pile).
    const Entrees bonne{&f.p, &PARIS, 0, 0, 0, MINUIT_10_PARIS + 3600};
    const Entrees mauvaises[] = {{nullptr, &PARIS, 0, 0, 0, MINUIT_10_PARIS + 3600},
                                 {&f.p, nullptr, 0, 0, 0, MINUIT_10_PARIS + 3600},
                                 {&f.p, &PARIS, 0, 0, 1, MINUIT_10_PARIS + 3600},
                                 {&f.p, &PARIS, 0, 0, -1, MINUIT_10_PARIS + 3600}};
    for (const Entrees &m : mauvaises) {
        composer(bonne, travail, j);
        VERIFIER(j.indice == 0 && j.nb == 24 && j.ciel.nb == 24 && j.aujourdhui && j.nb_quarts == 8 &&
                 j.nb_tranches > 0);
        composer(m, travail, j);
        VERIFIER(j.indice == -1 && j.nb == 0 && j.nb_blocs == 0 && j.ciel.nb == 0 && j.ciel.nb_jours == 0 &&
                 !j.aujourdhui && j.nb_tranches == 0 && j.nb_quarts == 0);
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
    X(la_lumiere_de_la_serie_arrive_dans_le_ciel_du_jour)                                                              \
    X(un_changement_d_heure_donne_un_jour_de_23_ou_25_heures)                                                          \
    X(les_blocs_suivent_les_pas_de_la_source_et_une_heure_inconnue_les_coupe)                                          \
    X(le_grain_suit_l_ecart_au_debut_de_la_serie)                                                                      \
    X(la_pluie_seche_dit_pas_de_pluie_ou_moins_d_un_demi_millimetre)                                                   \
    X(une_journee_plate_garde_cinq_degres_d_echelle)                                                                   \
    X(un_signe_par_pas_d_apres_le_code_de_l_heure_et_sa_pluie)                                                         \
    X(l_eclair_d_un_pas_suit_la_regle_des_frises)                                                                      \
    X(le_code_d_un_jour_n_est_jamais_lu)                                                                               \
    X(les_quarts_d_heure_d_arome_pi_remplacent_l_heure)                                                                \
    X(strasbourg_aujourd_hui_au_quart_d_heure)                                                                         \
    X(un_jour_lointain_ne_lit_pas_le_code_du_jour)                                                                     \
    X(sans_previsions_sans_fuseau_ou_hors_des_jours_rien_n_est_compose)                                                \
    X(le_passe_d_aujourd_hui_est_estompe_dans_le_tampon_du_ciel)

TESTS_A_LA_COMPILATION(LISTE)

int main() {
    static const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
