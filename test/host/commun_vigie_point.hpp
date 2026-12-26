// Ce que partagent les tests de la météo de Vigie (test_vigie_point.cpp et test_vigie_point_*.cpp) : lire une réponse, la mettre à plat,
// en écrire une petite à la main. Plusieurs fichiers et non un : g++ évalue chaque lecture à la compilation et garde environ 0,1 Go
// pour chacune jusqu'à la fin du fichier. En un seul fichier il en demandait 16,2 Go, plus que la machine de GitHub (docs/depannage.md).
// Un nouveau test va dans le fichier de son sujet ; si ce fichier passe 4 Go (`lancer.py --durees` donne le plus gros processus), le couper.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "aplatir_fournisseurs.hpp"
#include "ecran/vigie_point.hpp"
#include "mini.hpp"

using namespace ecran;
using namespace ecran::meteo;
using fournisseurs_test::joindre;
using fournisseurs_test::longueur_totale;
using fournisseurs_test::Texte;
using sv = std::string_view;
namespace vp = ecran::vigie_point;
namespace vis = ecran::visuel;

namespace vigie_point_test {

// {nom, reçu à, latitude e5, longitude e5, fuseau, crédit}, dans l'ordre de LIEUX (controle_python_vigie_point.py).
struct Lieu {
    sv nom;
    long long recu;
    int lat;
    int lon;
    sv fuseau;
    sv credit;
};

struct Resultat {
    vp::Lecture lecture{};
    Meteo meteo{};
    vis::Previsions prev{};
};

constexpr Resultat lire(sv texte, long long recu, int lat, int lon, sv fuseau) {
    Resultat r;
    vp::Travail w;
    r.lecture = vp::analyser_point(texte, recu, vp::Lieu{lat, lon, fuseau}, w, r.meteo, r.prev);
    return r;
}
constexpr Resultat lire(sv texte, const Lieu &l) { return lire(texte, l.recu, l.lat, l.lon, l.fuseau); }

// ---- la météo lue en une liste de nombres, dans l'ordre de `lire()` de controle_python_vigie_point.py -------------------------

struct Plat {
    long long v[8192] = {};
    std::size_t n = 0;
    bool trop = false;
    constexpr void ajouter(long long x) noexcept {
        if (n < 8192)
            v[n++] = x;
        else
            trop = true;
    }
};

constexpr Plat aplatir(const Resultat &res) noexcept {
    Plat p;
    const Releve &r = res.meteo.releve;
    const Riche &q = res.meteo.riche;
    p.ajouter(r.instant_s);
    p.ajouter(r.decalage_utc_s);
    p.ajouter(r.temperature_dixiemes);
    p.ajouter(r.ressentie_dixiemes);
    p.ajouter(r.code_wmo);
    p.ajouter(r.jour ? 1 : 0);
    p.ajouter(r.vent_dixiemes_kmh);
    p.ajouter(r.rafales_dixiemes_kmh);
    p.ajouter(r.direction_vent_deg);
    p.ajouter(r.pression_dixiemes_hpa);
    p.ajouter(r.humidite_pct);
    p.ajouter(r.proba_precip_pct);
    p.ajouter(r.nb_jours);
    for (std::size_t i = 0; i < r.nb_jours; ++i) {
        const Jour &j = r.jours[i];
        p.ajouter(j.date_s);
        p.ajouter(j.code_wmo);
        p.ajouter(j.min_dixiemes);
        p.ajouter(j.max_dixiemes);
        p.ajouter(j.lever_s);
        p.ajouter(j.coucher_s);
        p.ajouter(j.uv_max_dixiemes);
        p.ajouter(j.proba_precip_max);
    }
    p.ajouter(q.precip_courante_dixiemes);
    p.ajouter(q.nuages_pct);
    p.ajouter(q.nb_heures);
    for (std::size_t i = 0; i < q.nb_heures; ++i) {
        const HeureRiche &h = q.heures[i];
        p.ajouter(h.debut_s);
        p.ajouter(h.temperature_dixiemes);
        p.ajouter(h.ressentie_dixiemes);
        p.ajouter(h.humidite_pct);
        p.ajouter(h.proba_pct);
        p.ajouter(h.precip_dixiemes_mm);
        p.ajouter(h.code_wmo);
        p.ajouter(h.nuages_pct);
        p.ajouter(h.vent_dixiemes_kmh);
        p.ajouter(h.rafales_dixiemes_kmh);
        p.ajouter(h.direction_deg);
        p.ajouter(h.uv_dixiemes);
        p.ajouter(h.jour ? 1 : 0);
    }
    p.ajouter(q.nb_jours);
    for (std::size_t i = 0; i < q.nb_jours; ++i) {
        const JourRiche &j = q.jours[i];
        p.ajouter(j.ressentie_min_dixiemes);
        p.ajouter(j.ressentie_max_dixiemes);
        p.ajouter(j.ensoleillement_min);
        p.ajouter(j.precip_dixiemes_mm);
        p.ajouter(j.neige_dixiemes_cm);
        p.ajouter(j.heures_precip);
        p.ajouter(j.vent_max_dixiemes_kmh);
        p.ajouter(j.rafales_max_dixiemes_kmh);
        p.ajouter(j.direction_dominante_deg);
    }
    p.ajouter(q.nb_quarts);
    p.ajouter(q.quarts_debut_s);
    for (std::size_t i = 0; i < q.nb_quarts; ++i)
        p.ajouter(q.quarts_dixiemes[i]);

    const vis::Previsions &v = res.prev;
    p.ajouter(static_cast<int>(v.source));
    p.ajouter(v.recu_s);
    p.ajouter(v.nuages_bas_pct);
    p.ajouter(v.nuages_moyens_pct);
    p.ajouter(v.nuages_hauts_pct);
    p.ajouter(v.nuages_total_pct);
    p.ajouter(v.aqi_eu);
    p.ajouter(v.nb_heures);
    for (int i = 0; i < v.nb_heures; ++i) {
        const vis::HeureFrise &h = v.heures[i];
        p.ajouter(h.instant_s);
        p.ajouter(h.temp_dix);
        p.ajouter(h.code);
        p.ajouter(h.jour);
        p.ajouter(h.pluie_cent_mm);
        p.ajouter(h.proba_pct);
        p.ajouter(h.vent_dix_kmh);
        p.ajouter(h.rafales_dix_kmh);
        p.ajouter(h.direction_deg);
        p.ajouter(h.nuages_bas_pct);
        p.ajouter(h.nuages_moyens_pct);
        p.ajouter(h.nuages_hauts_pct);
        p.ajouter(h.nuages_total_pct);
        p.ajouter(h.lumiere_wm2);
        p.ajouter(h.uv_dix);
    }
    p.ajouter(v.nb_jours);
    for (int i = 0; i < v.nb_jours; ++i) {
        const vis::JourFrise &j = v.jours[i];
        p.ajouter(j.date_s);
        p.ajouter(j.code);
        p.ajouter(j.min_dix);
        p.ajouter(j.max_dix);
        p.ajouter(j.pluie_dix_mm);
        p.ajouter(j.proba_pct);
        p.ajouter(j.ensoleillement_min);
        p.ajouter(j.vent_max_dix_kmh);
        p.ajouter(j.direction_deg);
        p.ajouter(j.uv_dix);
        p.ajouter(j.neige_dix_cm);
        p.ajouter(j.rafales_max_dix_kmh);
    }
    p.ajouter(v.nb_serie);
    p.ajouter(v.serie_debut_s);
    for (int i = 0; i < v.nb_serie; ++i) {
        p.ajouter(v.serie_pluie_cent_mm[i]);
        p.ajouter(v.serie_nuages_bas_pct[i]);
        p.ajouter(v.serie_nuages_moyens_pct[i]);
        p.ajouter(v.serie_nuages_hauts_pct[i]);
        p.ajouter(v.serie_lumiere_wm2[i]);
        p.ajouter(v.serie_temp_dix[i]);
    }
    p.ajouter(v.nb_proche);
    p.ajouter(v.proche_debut_s);
    p.ajouter(v.proche_pas_s);
    p.ajouter(static_cast<int>(v.proche_source));
    for (int i = 0; i < v.nb_proche; ++i)
        p.ajouter(v.proche_cent_mm_h[i]);
    p.ajouter(v.nb_aromepi);
    p.ajouter(v.aromepi_debut_s);
    p.ajouter(v.aromepi_pas_s);
    for (int i = 0; i < v.nb_aromepi; ++i) {
        const vis::PasAromePi &q = v.aromepi[i];
        p.ajouter(q.visibilite_m);
        p.ajouter(q.pluie_cent_mm);
        p.ajouter(q.rafales_kmh);
        p.ajouter(q.grele_dix_kg_m2);
        p.ajouter(static_cast<int>(q.genre));
    }
    p.ajouter(v.serie_code_nb);
    p.ajouter(v.serie_code_debut_s);
    p.ajouter(static_cast<int>(v.serie_code_source));
    p.ajouter(v.serie_code_horaire_nb);
    for (int i = 0; i < v.serie_code_nb; ++i)
        p.ajouter(v.serie_code[i]);
    p.ajouter(v.nb_lune);
    for (int i = 0; i < v.nb_lune; ++i) {
        const vis::PassageLune &l = v.lune[i];
        p.ajouter(l.lever_s);
        p.ajouter(l.culmination_s);
        p.ajouter(l.coucher_s);
        p.ajouter(l.hauteur_dix_deg);
        p.ajouter(l.eclairee_pm);
        p.ajouter(l.limbe_deg);
        p.ajouter(l.croissante ? 1 : 0);
    }
    return p;
}

constexpr bool egal(const char *a, sv b) {
    std::size_t i = 0;
    for (; i < b.size(); ++i)
        if (a[i] != b[i])
            return false;
    return a[i] == '\0';
}

// ---- petites réponses écrites à la main ---------------------------------------------------------------------------------------

using Doc = Texte<24576>;

constexpr long long T0 = 1796803200;   // 2026-12-09 08:00 UTC (09:00 à Paris ; à Lorient le soleil se lève à 07:50 UTC)
constexpr long long RECU = 1796806653; // 08:57:33 UTC
constexpr int LAT = 4774800, LON = -337000;

template <std::size_t CAP> constexpr void entier(Texte<CAP> &t, long long v) {
    char b[24] = {};
    int n = 0;
    const bool neg = v < 0;
    unsigned long long u = neg ? static_cast<unsigned long long>(-v) : static_cast<unsigned long long>(v);
    do {
        b[n++] = static_cast<char>('0' + u % 10);
        u /= 10;
    } while (u != 0);
    if (neg)
        t += "-";
    for (int i = n - 1; i >= 0; --i)
        t += sv(&b[i], 1);
}

constexpr sv RACINE =
    R"J("server_utc":1796806653,"utc_offset_s":3600,"weather_provider":"Météo-France (AROME, ARPEGE)",)J";
constexpr sv COURANT =
    R"("current":{"temp_c":12.3,"feels_like_c":10.0,"humidity_pct":80,"pressure_hpa":1013.2,"wind_kmh":10.0,)"
    R"("gust_kmh":20.0,"wind_deg":270,"rain_1h_mm":0.2,"weather_code":3,"uv_index":1.0,"aqi_eu":20})";
constexpr sv JOURS =
    R"([{"date":"2026-12-09","code":3,"tmin":8.0,"tmax":13.5,"rain_mm":1.2,"rain_probability_pct":40,)"
    R"("wind_max":30.0,"uv_max":1.0,"sunshine_h":2.5,"snowfall_cm":0.0},)"
    R"({"date":"2026-12-10","code":61,"tmin":7.0,"tmax":12.0,"rain_mm":5.0,"rain_probability_pct":90,)"
    R"("wind_max":40.0,"uv_max":0.5,"sunshine_h":0.0,"snowfall_cm":0.0},)"
    R"({"date":"2026-12-11","code":null,"tmin":null,"tmax":11.0,"rain_mm":null,"rain_probability_pct":null,)"
    R"("wind_max":null,"uv_max":null,"sunshine_h":null,"snowfall_cm":null}])";
constexpr sv PROCHE =
    R"({"interval_minutes":15,"horizon_minutes":60,"start_utc":1796806500,"mm_per_step":[0.16,0.0,0.25,0.0],)"
    R"("rate_5m_mm_h":null})";
constexpr sv PLUIE = R"({"start_utc":1796803200,"interval_minutes":60,"mm_per_step":[0.1,0.2,0.3,null,0.5]})";
constexpr sv CIEL = R"({"start_utc":1796803200,"interval_minutes":60,"cloud_low_pct":[1,2,3],"cloud_mid_pct":[4,5,6],)"
                    R"("cloud_high_pct":[7,8,9],"shortwave_wm2":[501,502,null]})";
constexpr sv TEMP = R"({"start_utc":1796803200,"interval_minutes":60,"temp_c":[5.5,null,-2.3]})";

struct Morceaux {
    sv racine = RACINE;
    sv courant = COURANT;
    int nb_heures = 30;
    long long t0 = T0;
    int k = -1;     // l'heure dont les champs de `surcharge` passent devant les autres (json_mini rend la première clé)
    sv surcharge{}; // « "cloud_cover_pct":150, »
    int saut = -1;  // l'heure à partir de laquelle les étiquettes sautent d'une heure de plus
    sv jours = JOURS; // `daily`
    sv proche = PROCHE;
    sv pluie = PLUIE;
    sv ciel = CIEL;
    sv temp = TEMP;
    sv code{};  // `code_hourly` (vigie-api du 10/12/2026) : absent par défaut, comme chez une Vigie plus ancienne
    sv court{}; // `short_term` (AROME-PI, France seulement) : absent par défaut
    sv lune{};  // `moon` (vigie-api#279, 13/12/2026) : absent par défaut
    sv orage{}; // `storms` (l'orage d'AROME, France) : absent par défaut
};

// Heure i, datée par son début comme chez Vigie (ADR 0080 de vigie_api) : température i,5 °C ; pluie de l'heure i + 1 mm ;
// probabilité i % ; UV i % 10 ; lumière 10 i W/m² ; nuages 50 % (bas 10, moyens 20, hauts 30) ; vent 10 km/h d'est, rafales 20 ;
// code 3 ; jour.
constexpr Doc fabriquer(const Morceaux &m) {
    Doc d;
    d += "{";
    d += m.racine;
    d += m.courant;
    d += R"(,"hourly":[)";
    for (int i = 0; i < m.nb_heures; ++i) {
        if (i > 0)
            d += ",";
        d += R"({"time_utc":)";
        entier(d, m.t0 + 3600LL * i + (m.saut >= 0 && i >= m.saut ? 3600 : 0));
        d += ",";
        if (i == m.k)
            d += m.surcharge;
        d += R"("temp_c":)";
        entier(d, i);
        d += R"(.5,"feels_like_c":-1.0,"precipitation_mm":)";
        entier(d, i + 1);
        d += R"(,"precipitation_probability_pct":)";
        entier(d, i);
        d += R"(,"wind_kmh":10.0,"wind_gust_kmh":20.0,"wind_deg":90,"cloud_cover_pct":50,"cloud_low_pct":10,)"
             R"("cloud_mid_pct":20,"cloud_high_pct":30,"uv_index":)";
        entier(d, i % 10);
        d += R"(,"shortwave_wm2":)";
        entier(d, 10 * i);
        d += R"(,"weather_code":3,"is_day":true})";
    }
    d += R"(],"daily":)";
    d += m.jours;
    d += R"(,"rain_nowcast":)";
    d += m.proche;
    d += R"(,"rain_hourly":)";
    d += m.pluie;
    d += R"(,"sky_hourly":)";
    d += m.ciel;
    d += R"(,"temp_hourly":)";
    d += m.temp;
    if (!m.code.empty()) {
        d += R"(,"code_hourly":)";
        d += m.code;
    }
    if (!m.court.empty()) {
        d += R"(,"short_term":)";
        d += m.court;
    }
    if (!m.lune.empty()) {
        d += R"(,"moon":)";
        d += m.lune;
    }
    if (!m.orage.empty()) {
        d += R"(,"storms":)";
        d += m.orage;
    }
    d += "}";
    return d;
}

constexpr Resultat lire_mini(const Morceaux &m, sv fuseau = "Europe/Paris", long long recu = RECU) {
    const Doc d = fabriquer(m);
    if (d.trop)
        return Resultat{};
    return lire(d.vue(), recu, LAT, LON, fuseau);
}

} // namespace vigie_point_test
