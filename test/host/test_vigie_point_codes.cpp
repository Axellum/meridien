// Tests du noyau pur, sur de petites réponses de Vigie écrites à la main (vigie_point.hpp, ADR-0031) : la série des codes
// du temps, placée sur les autres séries.
// À part de test_vigie_point.cpp pour la mémoire de g++ : voir commun_vigie_point.hpp.
#include "commun_vigie_point.hpp"

using namespace vigie_point_test;

namespace {

constexpr int la_serie_des_codes_se_place_sur_les_autres() {
    // la réponse minimale : cinq heures, la valeur nulle reste inconnue, le 0 (ciel clair) est un code, après : inconnu
    Morceaux d;
    d.code = R"({"start_utc":1796803200,"interval_minutes":60,"code":[3,null,61,0,95]})";
    const Resultat r = lire_mini(d);
    const vis::Previsions &p = r.prev;
    VERIFIER(r.lecture.diag_code_14j.ok() && p.serie_code_source == vis::SourceSerieCode::CodeHourly);
    VERIFIER(p.nb_serie == 5 && p.serie_debut_s == T0 && p.serie_code_debut_s == T0 && p.serie_code_nb == 5);
    VERIFIER(p.serie_code[0] == 3 && p.serie_code[1] == vis::CODE_INCONNU && p.serie_code[2] == 61);
    VERIFIER(p.serie_code[3] == 0 && p.serie_code[4] == 95 && p.serie_code[5] == vis::CODE_INCONNU);
    VERIFIER(p.serie_code_horaire_nb == 5); // moins de 72 heures : toutes sont horaires
    // une heure plus tard : une case plus loin ; les autres séries ne s'allongent pas pour elle (nb_serie), le code a son propre nombre
    d.code = R"({"start_utc":1796806800,"interval_minutes":60,"code":[10,11,12,13,14,15,16]})";
    const Resultat s = lire_mini(d);
    VERIFIER(s.lecture.diag_code_14j.ok() && s.prev.nb_serie == 5 && s.prev.serie_code_nb == 8);
    VERIFIER(s.prev.serie_code[0] == vis::CODE_INCONNU && s.prev.serie_code[1] == 10 && s.prev.serie_code[7] == 16);
    // une heure AVANT : la valeur d'avant la série est sautée
    d.code = R"({"start_utc":1796799600,"interval_minutes":60,"code":[9,10,11]})";
    const Resultat a = lire_mini(d);
    VERIFIER(a.lecture.diag_code_14j.ok() && a.prev.serie_code[0] == 10 && a.prev.serie_code[1] == 11);
    // seule : elle a son propre début, et ne pose ni `serie_debut_s` ni `nb_serie` (rien ne change pour les autres séries)
    Morceaux seule;
    seule.pluie = "null";
    seule.ciel = "null";
    seule.temp = "null";
    seule.code = R"({"start_utc":1796806800,"interval_minutes":60,"code":[1,2]})";
    const Resultat rs = lire_mini(seule);
    VERIFIER(rs.lecture.diag_code_14j.ok() && rs.prev.nb_serie == 0 && rs.prev.serie_debut_s == 0);
    VERIFIER(rs.prev.serie_code_debut_s == T0 + 3600 && rs.prev.serie_code_nb == 2 && rs.prev.serie_code[1] == 2);
    // refusée (une demi-heure de décalage, un code qui n'existe pas, un pas qui n'est pas d'une heure, rien de connu, absente) :
    // la section dit pourquoi, la série reste inconnue de bout en bout et le repli prend le relais
    struct {
        sv code;
        Erreur erreur;
    } const REFUS[] = {{R"({"start_utc":1796805000,"interval_minutes":60,"code":[1,2]})", Erreur::TableauxIncoherents},
                       {R"({"start_utc":1796803200,"interval_minutes":60,"code":[1,100]})", Erreur::HorsPlage},
                       {R"({"start_utc":1796803200,"interval_minutes":60,"code":[1,-1]})", Erreur::HorsPlage},
                       {R"({"start_utc":1796803200,"interval_minutes":180,"code":[1,2]})", Erreur::HorsPlage},
                       {R"({"start_utc":1796803200,"interval_minutes":60,"code":[null,null]})", Erreur::ChampAbsent},
                       {R"({"start_utc":1796803200,"interval_minutes":60,"code":["a"]})", Erreur::MauvaisType},
                       {R"({"start_utc":1796803200,"interval_minutes":60})", Erreur::ChampAbsent},
                       {R"({"interval_minutes":60,"code":[1]})", Erreur::ChampAbsent},
                       {"null", Erreur::ChampAbsent}};
    for (const auto &z : REFUS) {
        Morceaux m;
        m.code = z.code;
        const Resultat rz = lire_mini(m);
        VERIFIER(rz.lecture.ok() && rz.lecture.diag_code_14j.erreur == z.erreur);
        VERIFIER(rz.prev.serie_code_source == vis::SourceSerieCode::HeuresPuisJour); // le repli, pas la série refusée
        VERIFIER(rz.prev.serie_code[0] == 3 && rz.prev.serie_code[5] == 3); // le code de `hourly`, pas [1, 100]
        VERIFIER(rz.lecture.diag_pluie_14j.ok() && rz.prev.nb_serie == 5);
    }
    // sans `code_hourly` ni série : le repli par `hourly` (30 heures de code 3) puis le code du JOUR (le 10/12 : 61), jusqu'à la fin du
    // 10/12 local (22 h UTC) ; le 11/12 n'a pas de code : ses heures restent inconnues
    const Resultat z = lire_mini(Morceaux{});
    const vis::Previsions &pz = z.prev;
    VERIFIER(pz.serie_code_source == vis::SourceSerieCode::HeuresPuisJour && pz.serie_code_debut_s == T0);
    VERIFIER(pz.serie_code_horaire_nb == 30 && pz.serie_code_nb == 39);
    VERIFIER(pz.serie_code[29] == 3 && pz.serie_code[30] == 61 && pz.serie_code[38] == 61);
    VERIFIER(pz.serie_code[39] == vis::CODE_INCONNU);
    return 0;
}

#define LISTE(X) X(la_serie_des_codes_se_place_sur_les_autres)

TESTS_A_LA_COMPILATION(LISTE)

} // namespace

int main() {
    const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
