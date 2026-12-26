// Tests du noyau pur : ce que dit le nom du service que Vigie relaie (`weather_provider`) : le crédit montré, et l'âge quand il dit la
// météo vieille (vigie_point.hpp, ADR-0052). À part de test_vigie_point.cpp pour la mémoire de g++ : voir commun_vigie_point.hpp.
#include "commun_vigie_point.hpp"
#include "ecran/meteo_synthese.hpp"

using namespace vigie_point_test;

namespace {

// La météo lue avec un autre service relayé (`weather_provider` remplacé), sur la réponse écrite à la main.
constexpr Resultat lire_relaye(sv fournisseur) {
    char racine[160] = {};
    std::size_t n = 0;
    for (const sv morceau :
         {sv(R"J("server_utc":1796806653,"utc_offset_s":3600,"weather_provider":")J"), fournisseur, sv("\",")})
        for (const char c : morceau)
            racine[n++] = c;
    Morceaux m;
    m.racine = sv(racine, n);
    return lire_mini(m);
}

constexpr int le_service_relaye_ne_change_pas_la_lecture() {
    // Toutes les sources de Vigie sont datées par le début de l'heure (ADR 0080 de vigie_api), son secours MET Norway comme
    // Open-Meteo et Météo-France : le nom du service ne change que le crédit, et l'âge quand il le dit vieux (ADR-0052).
    const Plat attendu = aplatir(lire_mini(Morceaux{}));
    VERIFIER(!attendu.trop && attendu.n > 100);
    for (const sv f : {sv("MET Norway (fallback)"), sv("MET Norway (fallback) (stale cache)"),
                       sv("Open-Meteo (stale cache)"), sv("Météo-France (AROME Outre-mer)"), sv("")}) {
        Resultat r = lire_relaye(f);
        r.prev.recu_s = RECU; // l'âge : une_vieille_meteo_de_vigie_est_dite_perimee
        const Plat lu = aplatir(r);
        VERIFIER(lu.n == attendu.n);
        for (std::size_t i = 0; i < lu.n; ++i)
            VERIFIER(lu.v[i] == attendu.v[i]);
    }
    return 0;
}

// Le nom montré (crédit, cache, accueil) n'a pas les mots que Vigie ajoute pour dire comment elle a eu la météo.
constexpr bool nom_montre(sv fournisseur, sv attendu) {
    const Resultat r = lire_relaye(fournisseur);
    return r.lecture.ok() && egal(r.prev.source_texte, attendu);
}

constexpr int le_nom_montre_n_a_pas_de_mot_technique() {
    VERIFIER(nom_montre("MET Norway (fallback)", "MET Norway"));
    VERIFIER(nom_montre("Open-Meteo (stale cache)", "Open-Meteo"));
    VERIFIER(nom_montre("MET Norway (fallback) (stale cache)", "MET Norway"));
    VERIFIER(nom_montre("Météo-France (AROME Outre-mer) (stale cache)", "Météo-France (AROME Outre-mer)"));
    VERIFIER(nom_montre("Météo-France (AROME, ARPEGE)", "Météo-France (AROME, ARPEGE)"));
    VERIFIER(nom_montre(" (stale cache)", "Vigie")); // il ne reste rien : Vigie elle-même
    return 0;
}

// Vigie donne l'âge exact depuis le 25/12/2026 (vigie-api#522) : il passe avant tout ce qui se déduit.
constexpr int l_age_que_donne_vigie_date_la_meteo() {
    const auto lire_agee = [](sv nom, sv ages) {
        char racine[240] = {};
        std::size_t n = 0;
        for (const sv s :
             {sv(R"J("server_utc":1796806653,"utc_offset_s":3600,"weather_provider":")J"), nom, sv("\","), ages})
            for (const char c : s)
                racine[n++] = c;
        Morceaux m;
        m.racine = sv(racine, n);
        return lire_mini(m);
    };
    const sv vieille = "Open-Meteo (stale cache)";
    // Trois heures : périmée, datée à la seconde.
    const Resultat r = lire_agee(vieille, R"("current_age_s":10800,"daily_age_s":10800,)");
    VERIFIER(r.lecture.ok() && r.meteo.releve.ancienne && r.meteo.releve.donnees_s == RECU - 10800);
    VERIFIER(r.prev.recu_s == RECU - 10800 && ecran::meteo::est_perime(r.meteo.releve, RECU, 0));
    // Vingt minutes : l'âge d'une réponse ordinaire, rien n'est grisé. Le nom n'a pas besoin de le dire aussi.
    const Resultat v = lire_agee("Open-Meteo", R"("current_age_s":1200,)");
    VERIFIER(v.meteo.releve.donnees_s == RECU - 1200 && !ecran::meteo::est_perime(v.meteo.releve, RECU, 0));
    // Seuls les jours datent : le moment est frais ; passé six heures, l'écran le dit, avec la date des jours.
    const Resultat j6 = lire_agee(vieille, R"("daily_age_s":21600,)");
    VERIFIER(!j6.meteo.releve.ancienne && j6.prev.recu_s == RECU);
    const Resultat j7 = lire_agee(vieille, R"("daily_age_s":21601,)");
    VERIFIER(j7.meteo.releve.ancienne && j7.meteo.releve.donnees_s == RECU - 21601);
    // La réponse à jour d'il y a dix minutes ne rajeunit pas un âge donné ; elle date celle qui n'en donne pas.
    for (const Resultat &agee : {r, j7}) {
        ecran::meteo::Releve p = agee.meteo.releve;
        ecran::meteo::dater_par_la_precedente(p, RECU - 600);
        VERIFIER(p.donnees_s == agee.meteo.releve.donnees_s && ecran::meteo::est_perime(p, RECU, 0));
    }
    ecran::meteo::Releve sans_age = lire_agee(vieille, "").meteo.releve;
    ecran::meteo::dater_par_la_precedente(sans_age, RECU - 600);
    VERIFIER(sans_age.donnees_s == RECU - 600);
    // L'appareil relit dans la même place : la réponse à jour d'après n'est plus grisée.
    Resultat suite = r;
    vp::Travail w;
    const Doc a_jour = fabriquer(Morceaux{});
    VERIFIER(
        vp::analyser_point(a_jour.vue(), RECU + 1200, vp::Lieu{LAT, LON, "Europe/Paris"}, w, suite.meteo, suite.prev)
            .ok());
    VERIFIER(!suite.meteo.releve.ancienne && !suite.meteo.releve.age_donne && suite.meteo.releve.donnees_s == 0);
    VERIFIER(!ecran::meteo::est_perime(suite.meteo.releve, RECU + 1200, 0) && suite.prev.recu_s == RECU + 1200);
    // En France, les premiers jours viennent d'une autre source, fraîche : le nom ne dit rien, l'écran non plus.
    VERIFIER(!lire_agee("Météo-France (AROME, ARPEGE)", R"("daily_age_s":259200,)").meteo.releve.ancienne);
    // Un âge illisible vaut un champ absent : il reste le nom du service.
    for (const sv faux : {sv(R"("current_age_s":null,)"), sv(R"("current_age_s":-1,)"), sv(R"("current_age_s":"3 h",)"),
                          sv(R"("current_age_s":99999999999,)")}) {
        const Resultat f = lire_agee(vieille, faux);
        VERIFIER(f.lecture.ok() && f.meteo.releve.ancienne && f.meteo.releve.donnees_s == 0);
        VERIFIER(!lire_agee("Open-Meteo", faux).meteo.releve.ancienne);
    }
    return 0;
}

// Une Vigie d'avant vigie-api#522 ne dit une météo vieille que dans le nom du service ; ce nom est effacé à l'écran, l'âge doit rester.
constexpr int une_vieille_meteo_de_vigie_est_dite_perimee() {
    constexpr long long QUART =
        1796806500 + 900; // la pluie du modèle commence un quart d'heure avant la réponse de la source
    const auto lire_vieille = [](sv nom, sv proche, long long recu) {
        char racine[200] = {};
        std::size_t n = 0;
        for (const sv s : {sv(R"J("server_utc":1796806653,"utc_offset_s":3600,"weather_provider":")J"), nom, sv("\",")})
            for (const char c : s)
                racine[n++] = c;
        Morceaux m;
        m.racine = sv(racine, n);
        m.proche = proche;
        return lire_mini(m, "Europe/Paris", recu);
    };
    const sv vieille = "Open-Meteo (stale cache)";
    // Fraîche : datée de sa réception.
    const Resultat f = lire_relaye("Open-Meteo");
    VERIFIER(!f.meteo.releve.ancienne && f.prev.recu_s == RECU);
    VERIFIER(!ecran::meteo::est_perime(f.meteo.releve, RECU + 60, 0));
    // Vieille de deux heures : périmée tout de suite, datée du quart d'heure de la source.
    const Resultat r = lire_vieille(vieille, PROCHE, QUART + 7200);
    VERIFIER(r.lecture.ok() && r.meteo.releve.ancienne && ecran::meteo::est_perime(r.meteo.releve, QUART + 7201, 0));
    VERIFIER(r.meteo.releve.donnees_s == QUART && r.prev.recu_s == QUART);
    VERIFIER(ecran::meteo::synthetiser(r.meteo.releve, QUART + 7201, 0).maj_s == QUART);
    // La pluie est récente (45 min pile) : c'est une autre partie qui est vieille, l'heure reste inconnue.
    VERIFIER(lire_vieille(vieille, PROCHE, QUART + 2700).meteo.releve.donnees_s == 0);
    VERIFIER(lire_vieille(vieille, PROCHE, QUART + 2700).meteo.releve.ancienne);
    VERIFIER(lire_vieille(vieille, PROCHE, QUART + 2701).meteo.releve.donnees_s == QUART);
    // La pluie du radar ne date pas le modèle.
    constexpr sv RADAR = R"({"interval_minutes":15,"horizon_minutes":60,"start_utc":1796806500,)"
                         R"("mm_per_step":[0.16,0.0,0.25,0.0],"rate_5m_mm_h":[1.0,1.0,1.0,1.0,1.0,1.0]})";
    const Resultat p = lire_vieille(vieille, RADAR, QUART + 7200);
    VERIFIER(p.prev.proche_source == vis::SourcePluieProche::Radar && p.meteo.releve.ancienne);
    VERIFIER(p.meteo.releve.donnees_s == 0 && p.prev.recu_s == 0);
    // Un nom trop long pour le crédit (48 octets) garde sa mention.
    VERIFIER(lire_relaye("Météo-France (AROME, ARPEGE), Open-Meteo, MET Norway (stale cache)").meteo.releve.ancienne);
    return 0;
}

#define LISTE(X)                                                                                                       \
    X(le_service_relaye_ne_change_pas_la_lecture)                                                                      \
    X(le_nom_montre_n_a_pas_de_mot_technique)                                                                          \
    X(une_vieille_meteo_de_vigie_est_dite_perimee) X(l_age_que_donne_vigie_date_la_meteo)

TESTS_A_LA_COMPILATION(LISTE)

} // namespace

int main() {
    const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
