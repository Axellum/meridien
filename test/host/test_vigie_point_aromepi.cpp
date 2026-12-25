// Tests du noyau pur, sur de petites réponses de Vigie écrites à la main (vigie_point.hpp, ADR-0031) : les pas de 15
// minutes d'AROME-PI (`short_term`, France seulement).
// À part de test_vigie_point.cpp pour la mémoire de g++ : voir commun_vigie_point.hpp.
#include "commun_vigie_point.hpp"

using namespace vigie_point_test;

namespace {

constexpr sv COURT_DEBUT =
    R"({"source_model":"meteofrance-arome-pi","run_utc":1796803200,"interval_minutes":15,"horizon_minutes":60,"steps":[)";
constexpr sv PAS0 =
    R"({"time_utc":1796806500,"wind_gust_kmh":30,"hail_kg_m2":0.0,"visibility_m":20000,"precipitation":"none","rain_mm":0.0})";
constexpr sv PAS1 =
    R"({"time_utc":1796807400,"wind_gust_kmh":62,"hail_kg_m2":9.5,"visibility_m":800,"precipitation":"hail","rain_mm":null})";
constexpr sv PAS2 =
    R"({"time_utc":1796808300,"wind_gust_kmh":10,"hail_kg_m2":0.0,"visibility_m":150,"precipitation":"wet_snow","rain_mm":1.25})";
// un genre que cette liste ne connaît pas, une rafale nulle (une mesure) : Inconnu, 0
constexpr sv PAS3 =
    R"({"time_utc":1796809200,"wind_gust_kmh":0,"hail_kg_m2":0.0,"visibility_m":1000,"precipitation":"something_new","rain_mm":0.0})";

constexpr Resultat lire_court(sv court) {
    Morceaux m;
    m.court = court;
    return lire_mini(m);
}

constexpr int les_pas_d_arome_pi_se_lisent_tels_que_vigie_les_donne() {
    Texte<2048> t;
    t += COURT_DEBUT;
    t += PAS0;
    t += ",";
    t += PAS1;
    t += ",";
    t += PAS2;
    t += ",";
    t += PAS3;
    t += "]}";
    const Resultat r = lire_court(t.vue());
    const vis::Previsions &p = r.prev;
    VERIFIER(r.lecture.ok() && r.lecture.diag_aromepi.ok() && p.nb_aromepi == 4 && p.aromepi_pas_s == 900);
    VERIFIER(p.aromepi_debut_s == 1796806500 - 900); // la FIN du premier pas moins 15 min
    VERIFIER(p.aromepi[0].genre == vis::GenreAromePi::Aucun && p.aromepi[0].rafales_kmh == 30);
    VERIFIER(p.aromepi[0].pluie_cent_mm == 0 && p.aromepi[0].visibilite_m == 20000);
    VERIFIER(p.aromepi[1].genre == vis::GenreAromePi::Grele && p.aromepi[1].grele_dix_kg_m2 == 95);
    VERIFIER(p.aromepi[1].visibilite_m == 800 && p.aromepi[1].rafales_kmh == 62);
    VERIFIER(p.aromepi[1].pluie_cent_mm == vis::INCONNU_DIX); // `rain_mm` nul : inconnu, jamais 0
    VERIFIER(p.aromepi[2].genre == vis::GenreAromePi::NeigeFondue && p.aromepi[2].pluie_cent_mm == 125);
    VERIFIER(p.aromepi[2].visibilite_m == 150);
    VERIFIER(p.aromepi[3].genre == vis::GenreAromePi::Inconnu && p.aromepi[3].rafales_kmh == 0);
    VERIFIER(p.aromepi[3].visibilite_m == 1000);
    VERIFIER(p.aromepi[4].genre == vis::GenreAromePi::Inconnu && p.aromepi[4].rafales_kmh == vis::INCONNU);
    // tous les genres que Vigie écrit, chacun à son rang (vigie-api, app/models/shortterm.py : PrecipitationKind)
    struct {
        sv nom;
        vis::GenreAromePi genre;
    } const GENRES[] = {{"none", vis::GenreAromePi::Aucun},
                        {"rain", vis::GenreAromePi::Pluie},
                        {"drizzle", vis::GenreAromePi::Bruine},
                        {"freezing", vis::GenreAromePi::Verglacante},
                        {"snow", vis::GenreAromePi::Neige},
                        {"wet_snow", vis::GenreAromePi::NeigeFondue},
                        {"rain_snow", vis::GenreAromePi::PluieNeige},
                        {"ice_pellets", vis::GenreAromePi::GlaceGranules},
                        {"snow_pellets", vis::GenreAromePi::NeigeRoulee},
                        {"hail", vis::GenreAromePi::Grele},
                        {"unknown", vis::GenreAromePi::Inconnu}};
    for (const auto &g : GENRES) {
        Texte<2048> u;
        u += COURT_DEBUT;
        u += R"({"time_utc":1796806500,"wind_gust_kmh":1,"hail_kg_m2":0.0,"visibility_m":9000,"precipitation":")";
        u += g.nom;
        u += R"(","rain_mm":0.5}]})";
        const Resultat s = lire_court(u.vue());
        VERIFIER(s.lecture.diag_aromepi.ok() && s.prev.nb_aromepi == 1 && s.prev.aromepi[0].genre == g.genre);
    }
    // les champs nuls d'un pas restent inconnus, le pas reste lu
    Texte<2048> n;
    n += COURT_DEBUT;
    n +=
        R"({"time_utc":1796806500,"wind_gust_kmh":null,"hail_kg_m2":null,"visibility_m":null,"precipitation":null,"rain_mm":null}]})";
    const Resultat rn = lire_court(n.vue());
    VERIFIER(rn.lecture.diag_aromepi.ok() && rn.prev.nb_aromepi == 1);
    const vis::PasAromePi &q = rn.prev.aromepi[0];
    VERIFIER(q.rafales_kmh == vis::INCONNU && q.grele_dix_kg_m2 == vis::INCONNU_DIX && q.visibilite_m == vis::INCONNU);
    VERIFIER(q.genre == vis::GenreAromePi::Inconnu && q.pluie_cent_mm == vis::INCONNU_DIX);
    return 0;
}

constexpr int les_pas_d_arome_pi_faux_sont_refuses_sans_rien_garder() {
    const auto refuse = [](sv court, Erreur attendue) {
        const Resultat r = lire_court(court);
        if (!r.lecture.ok() || r.lecture.diag_aromepi.erreur != attendue || r.prev.nb_aromepi != 0)
            return false;
        for (const vis::PasAromePi &q : r.prev.aromepi)
            if (q.genre != vis::GenreAromePi::Inconnu || q.visibilite_m != vis::INCONNU ||
                q.pluie_cent_mm != vis::INCONNU_DIX)
                return false;
        return r.lecture.diag_pluie_14j.ok(); // les autres sections ne souffrent pas de la section refusée
    };
    Texte<2048> trou; // un pas de 30 min manque : on ne décale pas un pas à la place d'un autre
    trou += COURT_DEBUT;
    trou += PAS0;
    trou += ",";
    trou += PAS2;
    trou += "]}";
    VERIFIER(refuse(trou.vue(), Erreur::TableauxIncoherents));
    Texte<2048> rafale; // une rafale de 401 km/h
    rafale += COURT_DEBUT;
    rafale += PAS0;
    rafale +=
        R"(,{"time_utc":1796807400,"wind_gust_kmh":401,"hail_kg_m2":0.0,"visibility_m":9000,"precipitation":"none","rain_mm":0.0}]})";
    VERIFIER(refuse(rafale.vue(), Erreur::HorsPlage));
    Texte<2048> grele; // une grêle négative
    grele += COURT_DEBUT;
    grele +=
        R"({"time_utc":1796806500,"wind_gust_kmh":1,"hail_kg_m2":-0.5,"visibility_m":9000,"precipitation":"none","rain_mm":0.0}]})";
    VERIFIER(refuse(grele.vue(), Erreur::HorsPlage));
    Texte<2048> vue; // une visibilité de 200 km
    vue += COURT_DEBUT;
    vue +=
        R"({"time_utc":1796806500,"wind_gust_kmh":1,"hail_kg_m2":0.0,"visibility_m":200000,"precipitation":"none","rain_mm":0.0}]})";
    VERIFIER(refuse(vue.vue(), Erreur::HorsPlage));
    Texte<2048> mauvais; // un pas qui n'est pas un objet
    mauvais += COURT_DEBUT;
    mauvais += R"(12]})";
    VERIFIER(refuse(mauvais.vue(), Erreur::MauvaisType));
    VERIFIER(refuse(R"({"interval_minutes":30,"steps":[]})", Erreur::HorsPlage));
    VERIFIER(refuse(R"({"interval_minutes":15,"steps":[]})", Erreur::ChampAbsent)); // le profil compact : aucun pas
    VERIFIER(refuse(R"({"interval_minutes":15})", Erreur::ChampAbsent));
    VERIFIER(refuse(R"({"steps":[]})", Erreur::ChampAbsent));
    VERIFIER(refuse("null", Erreur::ChampAbsent)); // hors de France
    VERIFIER(refuse("12", Erreur::MauvaisType));
    // plus de pas qu'une demi-journée de quarts d'heure : les 24 premiers, jamais un débordement
    Texte<8192> trop;
    trop += COURT_DEBUT;
    for (int i = 0; i < 26; ++i) {
        if (i > 0)
            trop += ",";
        trop += R"({"time_utc":)";
        entier(trop, 1796806500LL + 900LL * i);
        trop += R"(,"wind_gust_kmh":)";
        entier(trop, i);
        trop += R"(,"hail_kg_m2":0.0,"visibility_m":9000,"precipitation":"rain","rain_mm":0.1})";
    }
    trop += "]}";
    const Resultat r = lire_court(trop.vue());
    VERIFIER(!trop.trop && r.lecture.diag_aromepi.ok() && r.prev.nb_aromepi == vis::PREV_AROMEPI_MAX);
    VERIFIER(r.prev.aromepi[23].rafales_kmh == 23 && r.prev.aromepi[23].genre == vis::GenreAromePi::Pluie);
    return 0;
}

#define LISTE(X)                                                                                                       \
    X(les_pas_d_arome_pi_se_lisent_tels_que_vigie_les_donne)                                                           \
    X(les_pas_d_arome_pi_faux_sont_refuses_sans_rien_garder)

TESTS_A_LA_COMPILATION(LISTE)

} // namespace

int main() {
    const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
