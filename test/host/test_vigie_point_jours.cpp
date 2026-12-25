// Tests du noyau pur, sur de petites réponses de Vigie écrites à la main (vigie_point.hpp, ADR-0031) : le temps présent
// sans lequel rien n'est utilisable, les jours qui commencent aujourd'hui, le fuseau inconnu.
// À part de test_vigie_point.cpp pour la mémoire de g++ : voir commun_vigie_point.hpp.
#include "commun_vigie_point.hpp"

using namespace vigie_point_test;

namespace {

constexpr int sans_courant_rien_n_est_utilisable() {
    Morceaux m;
    m.courant = R"("current":null)";
    const Resultat r = lire_mini(m);
    VERIFIER(!r.lecture.ok() && r.lecture.diag.erreur == Erreur::ChampAbsent);
    VERIFIER(r.meteo.releve.nb_jours == 0 && r.meteo.riche.nb_heures == 0 && r.prev.nb_heures == 0);
    VERIFIER(r.prev.source == vis::SourcePrevisions::Aucune && r.prev.nb_serie == 0 && r.prev.nb_proche == 0);
    Morceaux t;
    t.courant = R"("current":{"temp_c":null,"weather_code":3})";
    VERIFIER(lire_mini(t).lecture.diag.champ == "current.temp_c");
    Morceaux c;
    c.courant = R"("current":{"temp_c":5.0,"weather_code":null})";
    // absent, pas « hors plage » : la vérification commune de la météo signalerait le même champ, mais comme invraisemblable
    const Resultat rc = lire_mini(c);
    VERIFIER(rc.lecture.diag.erreur == Erreur::ChampAbsent && rc.lecture.diag.champ == "current.weather_code");
    Morceaux p;
    p.courant = R"("current":{"temp_c":5.0,"weather_code":3,"pressure_hpa":"haute"})";
    VERIFIER(lire_mini(p).lecture.diag.erreur == Erreur::MauvaisType);
    Morceaux h;
    h.courant = R"("current":{"temp_c":75.0,"weather_code":3})";
    const Resultat rh = lire_mini(h);
    VERIFIER(rh.lecture.diag.erreur == Erreur::HorsPlage);
    // les nuages du moment, lus avant le refus, ne restent pas dans des prévisions refusées
    VERIFIER(rh.prev.nuages_bas_pct == vis::INCONNU && rh.prev.nuages_total_pct == vis::INCONNU);
    Morceaux s;
    s.racine = R"("utc_offset_s":3600,)";
    VERIFIER(lire_mini(s).lecture.diag.champ == "server_utc");
    VERIFIER(lire(sv("[1,2]"), RECU, LAT, LON, "Europe/Paris").lecture.diag.erreur == Erreur::JsonInvalide);
    VERIFIER(lire(sv("{\"a\":"), RECU, LAT, LON, "Europe/Paris").lecture.diag.erreur == Erreur::JsonInvalide);
    // un courant minimal suffit : tout le reste est inconnu
    Morceaux n;
    n.courant = R"("current":{"temp_c":5.0,"weather_code":3})";
    const Resultat u = lire_mini(n);
    VERIFIER(u.lecture.ok() && u.meteo.releve.humidite_pct == INCONNU_ENTIER);
    VERIFIER(u.meteo.releve.pression_dixiemes_hpa == INCONNU_DIX &&
             u.meteo.riche.precip_courante_dixiemes == INCONNU_DIX);
    VERIFIER(u.prev.aqi_eu == vis::INCONNU && u.lecture.diag_air.erreur == Erreur::ChampAbsent);
    return 0;
}

constexpr int les_jours_commencent_aujourd_hui() {
    const Resultat r = lire_mini(Morceaux{});
    // le troisième jour n'a ni code ni minimum : il est dans les 14 jours (inconnu), pas dans les 7 de l'écran actuel
    VERIFIER(r.meteo.releve.nb_jours == 2 && r.prev.nb_jours == 3);
    const Jour &j = r.meteo.releve.jours[0];
    VERIFIER(j.date_s == 1796770800 && j.code_wmo == 3 && j.min_dixiemes == 80 && j.max_dixiemes == 135);
    VERIFIER(j.lever_s > j.date_s && j.coucher_s > j.lever_s && j.uv_max_dixiemes == 10 && j.proba_precip_max == 40);
    VERIFIER(r.meteo.riche.jours[0].ensoleillement_min == 150 && r.meteo.riche.jours[1].precip_dixiemes_mm == 50);
    const vis::JourFrise &f = r.prev.jours[2];
    VERIFIER(f.date_s == 1796943600 && f.code == vis::INCONNU && f.min_dix == vis::INCONNU_DIX && f.max_dix == 110);
    VERIFIER(f.pluie_dix_mm == vis::INCONNU_DIX && f.ensoleillement_min == vis::INCONNU && f.proba_pct == vis::INCONNU);
    // un jour d'hier en tête est sauté
    Morceaux h;
    h.jours =
        R"([{"date":"2026-12-08","code":3,"tmin":1.0,"tmax":2.0},{"date":"2026-12-09","code":2,"tmin":3.0,"tmax":4.0}])";
    const Resultat s = lire_mini(h);
    VERIFIER(s.lecture.diag_jours.ok() && s.prev.nb_jours == 1 && s.meteo.releve.jours[0].code_wmo == 2);
    // le premier jour n'est pas aujourd'hui, ou les jours ne se suivent pas : refusés
    Morceaux d;
    d.jours = R"([{"date":"2026-12-10","code":3,"tmin":1.0,"tmax":2.0}])";
    const Resultat t = lire_mini(d);
    VERIFIER(t.lecture.diag_jours.erreur == Erreur::TableauxIncoherents && t.prev.nb_jours == 0);
    VERIFIER(t.meteo.releve.nb_jours == 0 && t.lecture.ok() && t.meteo.riche.nb_heures == 24);
    Morceaux trou;
    trou.jours =
        R"([{"date":"2026-12-09","code":3,"tmin":1.0,"tmax":2.0},{"date":"2026-12-11","code":3,"tmin":1.0,"tmax":2.0}])";
    VERIFIER(lire_mini(trou).lecture.diag_frise_jours.erreur == Erreur::TableauxIncoherents);
    Morceaux faux;
    faux.jours = R"([{"date":"2026-02-30","code":3,"tmin":1.0,"tmax":2.0}])";
    VERIFIER(lire_mini(faux).lecture.diag_jours.erreur == Erreur::MauvaisType);
    // un minimum plus haut que le maximum : refusé dès la lecture, donc aussi dans les 14 jours (pas seulement par la
    // vérification de l'écran actuel)
    Morceaux inverse;
    inverse.jours = R"([{"date":"2026-12-09","code":3,"tmin":5.0,"tmax":2.0}])";
    const Resultat ri = lire_mini(inverse);
    VERIFIER(ri.lecture.diag_jours.erreur == Erreur::HorsPlage &&
             ri.lecture.diag_frise_jours.erreur == Erreur::HorsPlage);
    VERIFIER(ri.lecture.diag_frise_jours.champ == "daily.tmin" && ri.prev.nb_jours == 0);
    // l'ensoleillement est arrondi à la minute : 2,51 h = 150,6 min → 151
    Morceaux arrondi;
    arrondi.jours = R"([{"date":"2026-12-09","code":3,"tmin":1.0,"tmax":2.0,"sunshine_h":2.51}])";
    const Resultat ra = lire_mini(arrondi);
    VERIFIER(ra.meteo.riche.jours[0].ensoleillement_min == 151 && ra.prev.jours[0].ensoleillement_min == 151);
    Morceaux absent;
    absent.jours = "null";
    VERIFIER(lire_mini(absent).lecture.diag_jours.erreur == Erreur::ChampAbsent);
    // aujourd'hui sans code : l'écran actuel n'a aucun jour, et dit pourquoi ; les 14 jours restent
    Morceaux sans_code;
    sans_code.jours = R"([{"date":"2026-12-09","code":null,"tmin":1.0,"tmax":2.0}])";
    const Resultat u = lire_mini(sans_code);
    VERIFIER(u.meteo.releve.nb_jours == 0 && u.lecture.diag_jours.champ == "daily.code" && u.prev.nb_jours == 1);
    return 0;
}

constexpr int un_fuseau_inconnu_prend_le_decalage_de_la_reponse() {
    const Resultat r = lire_mini(Morceaux{}, "Mars/Olympus_Mons");
    VERIFIER(r.lecture.ok() && r.meteo.releve.fuseau[0] == '\0' && r.meteo.releve.decalage_utc_s == 3600);
    VERIFIER(r.meteo.releve.jours[0].date_s == 1796770800); // minuit à UTC+1
    Morceaux m;
    m.racine = R"("server_utc":1796806653,)";
    VERIFIER(lire_mini(m, "").lecture.diag.champ == "utc_offset_s");
    Morceaux h;
    h.racine = R"("server_utc":1796806653,"utc_offset_s":90000,)";
    // refusé par le lecteur de Vigie lui-même (son nom de champ), pas plus loin par la vérification commune
    const Resultat rh = lire_mini(h, "");
    VERIFIER(rh.lecture.diag.erreur == Erreur::HorsPlage && rh.lecture.diag.champ == "utc_offset_s");
    return 0;
}

#define LISTE(X)                                                                                                       \
    X(sans_courant_rien_n_est_utilisable)                                                                              \
    X(les_jours_commencent_aujourd_hui)                                                                                \
    X(un_fuseau_inconnu_prend_le_decalage_de_la_reponse)

TESTS_A_LA_COMPILATION(LISTE)

} // namespace

int main() {
    const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
