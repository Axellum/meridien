// Tests du noyau pur, sur de petites réponses de Vigie écrites à la main (vigie_point.hpp, ADR-0031) : la série des
// températures, placée sur les autres séries.
// À part de test_vigie_point.cpp pour la mémoire de g++ : voir commun_vigie_point.hpp.
#include "commun_vigie_point.hpp"

using namespace vigie_point_test;

namespace {

constexpr int la_serie_des_temperatures_se_place_sur_les_autres() {
    // la réponse minimale : trois températures sur la série de la pluie, la valeur nulle reste inconnue, après : inconnu
    const Resultat r = lire_mini(Morceaux{});
    VERIFIER(r.lecture.diag_temp_14j.ok() && r.prev.nb_serie == 5 && r.prev.serie_debut_s == T0);
    VERIFIER(r.prev.serie_temp_dix[0] == 55 && r.prev.serie_temp_dix[1] == vis::INCONNU_DIX);
    VERIFIER(r.prev.serie_temp_dix[2] == -23 && r.prev.serie_temp_dix[3] == vis::INCONNU_DIX);
    // une heure après la pluie : une case plus loin, et la série s'allonge jusqu'à elle
    Morceaux d;
    d.temp = R"({"start_utc":1796806800,"interval_minutes":60,"temp_c":[1,2,3,4,5,6]})";
    const Resultat s = lire_mini(d);
    VERIFIER(s.lecture.diag_temp_14j.ok() && s.prev.nb_serie == 7);
    VERIFIER(s.prev.serie_temp_dix[0] == vis::INCONNU_DIX && s.prev.serie_temp_dix[1] == 10 &&
             s.prev.serie_temp_dix[6] == 60);
    // une heure AVANT la pluie : la valeur d'avant la série est sautée, les suivantes gardent leur heure
    Morceaux a;
    a.temp = R"({"start_utc":1796799600,"interval_minutes":60,"temp_c":[9,10,11]})";
    const Resultat ra = lire_mini(a);
    VERIFIER(ra.lecture.diag_temp_14j.ok() && ra.prev.serie_temp_dix[0] == 100 && ra.prev.serie_temp_dix[1] == 110);
    // seule : elle pose le début de la série
    Morceaux seule;
    seule.pluie = "null";
    seule.ciel = "null";
    seule.temp = R"({"start_utc":1796806800,"interval_minutes":60,"temp_c":[-0.0,0.5]})";
    const Resultat rs = lire_mini(seule);
    VERIFIER(rs.lecture.diag_temp_14j.ok() && rs.prev.nb_serie == 2 && rs.prev.serie_debut_s == T0 + 3600);
    VERIFIER(rs.prev.serie_temp_dix[0] == 0 && rs.prev.serie_temp_dix[1] == 5);
    // absente (une Vigie d'avant le 10/12/2026) : inconnue, les autres séries restent
    Morceaux z;
    z.temp = "null";
    const Resultat rz = lire_mini(z);
    VERIFIER(rz.lecture.diag_temp_14j.erreur == Erreur::ChampAbsent && rz.lecture.diag_pluie_14j.ok());
    VERIFIER(rz.prev.serie_temp_dix[0] == vis::INCONNU_DIX && rz.prev.nb_serie == 5);
    // aucune valeur connue : rien
    Morceaux n;
    n.temp = R"({"start_utc":1796803200,"interval_minutes":60,"temp_c":[null,null]})";
    VERIFIER(lire_mini(n).lecture.diag_temp_14j.erreur == Erreur::ChampAbsent);
    // invraisemblable après une première valeur lue : refusée en entier
    Morceaux h;
    h.temp = R"({"start_utc":1796803200,"interval_minutes":60,"temp_c":[12.0,61.0]})";
    const Resultat rh = lire_mini(h);
    VERIFIER(rh.lecture.diag_temp_14j.erreur == Erreur::HorsPlage && rh.prev.serie_temp_dix[0] == vis::INCONNU_DIX);
    Morceaux f;
    f.temp = R"({"start_utc":1796803200,"interval_minutes":60,"temp_c":[-90.1]})";
    VERIFIER(lire_mini(f).lecture.diag_temp_14j.erreur == Erreur::HorsPlage);
    Morceaux g;
    g.temp = R"({"start_utc":1796803200,"interval_minutes":60,"temp_c":[60.0,-90.0]})";
    VERIFIER(lire_mini(g).lecture.diag_temp_14j.ok());
    // une demi-heure de décalage, un pas de 30 min, une liste qui n'en est pas une, toute avant la série : refusées
    Morceaux m;
    m.temp = R"({"start_utc":1796805000,"interval_minutes":60,"temp_c":[1]})";
    VERIFIER(lire_mini(m).lecture.diag_temp_14j.erreur == Erreur::TableauxIncoherents);
    Morceaux i;
    i.temp = R"({"start_utc":1796803200,"interval_minutes":30,"temp_c":[1]})";
    VERIFIER(lire_mini(i).lecture.diag_temp_14j.erreur == Erreur::HorsPlage);
    Morceaux l;
    l.temp = R"({"start_utc":1796803200,"interval_minutes":60,"temp_c":5})";
    VERIFIER(lire_mini(l).lecture.diag_temp_14j.erreur != Erreur::Aucune);
    Morceaux v;
    v.temp = R"({"start_utc":1796796000,"interval_minutes":60,"temp_c":[1,2]})";
    VERIFIER(lire_mini(v).lecture.diag_temp_14j.erreur == Erreur::TableauxIncoherents);
    return 0;
}

#define LISTE(X) X(la_serie_des_temperatures_se_place_sur_les_autres)

TESTS_A_LA_COMPILATION(LISTE)

} // namespace

int main() {
    const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
