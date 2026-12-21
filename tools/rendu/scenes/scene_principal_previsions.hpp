// Banc de rendu : les données d'exemple de l'accueil B (ADR-0032), reprises de l'esquisse validée (brouillons/meridien-refonte,
// donnees.js) : Lorient, mercredi 9 décembre 2026, 10 h 40, averses, vent d'ouest. Inventées mais plausibles, à la forme de
// /v1/point de Vigie (72 heures, séries de 14 jours heure par heure, pluie proche par 5 min). À rendre avec
// -Instant 2026-12-09T09:40:00Z (10 h 40 en France).
//
// Deux formes des mêmes données : `Previsions` (le contrat ecran/visuel_previsions.hpp, rempli comme le lot « données » le fera) et
// `VueMeteo` (ce que l'accueil reçoit sans prévisions riches : 24 heures, 7 jours, quarts d'heure), pour la variante sans prévisions.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

#include "ecran/visuel_previsions.hpp"
#include "ecran/visuel_vue.hpp"
#include "horloge.h"
#include "scenes/scene_principal_donnees.hpp"

namespace donnees_b {

using ecran::visuel::INCONNU;
using ecran::visuel::INCONNU_DIX;

inline constexpr double LEVER = 8 + 47 / 60.0;
inline constexpr double COUCHER = 17 + 18 / 60.0;
inline constexpr double PI = 3.14159265358979;

enum Ciel { SOLEIL, ECLAIRCIES, AVERSES, PLUIE, PLUIE_FORTE, COUVERT, BROUILLARD, BRUINE };

struct Jour {
    Ciel c;
    int tx, tn;
    double sun;   // heures de soleil
    int v, d, g;  // vent max, d'où il vient, rafale (km/h, degrés)
    double p[24]; // pluie par heure, mm/h
};

// L'esquisse : 14 jours à partir d'aujourd'hui (mercredi 9 décembre).
inline const Jour JOURS[14] = {
    {AVERSES, 13, 6, 3.1, 30, 285, 52, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0.4, 2.6, 0.8, 0.2}},
    {ECLAIRCIES, 12, 5, 5.6, 15, 10, 28, {0, 0, 0, 0.4, 1.3, 2.6, 0.6}},
    {PLUIE_FORTE, 11, 8, 0.6, 45, 220, 72, {0, 0, 0,   0,   0,   0,   0, 0,   0, 0,   0,
                                            0, 0, 0.3, 0.6, 2.2, 5.5, 9, 3.1, 1, 0.3, 0.2}},
    {AVERSES, 10, 6, 2.4, 28, 270, 47, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.3, 1.1, 0, 0, 0, 0.5, 0.2}},
    {SOLEIL, 9, 2, 7.2, 10, 40, 18, {}},
    {BROUILLARD, 8, 1, 3.5, 6, 90, 12, {}},
    {COUVERT, 9, 5, 0.8, 14, 200, 25, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.2, 0.4, 0.6}},
    {PLUIE, 11, 7, 0.3, 32, 230, 55, {0.6, 1.2, 1.6, 1.1, 0.7, 0, 0, 0, 0.4, 0.9, 1.4, 0.6}},
    {ECLAIRCIES, 10, 5, 4.0, 20, 300, 35, {}},
    {AVERSES, 9, 4, 3.0, 25, 310, 44, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.8, 1.5, 0.4}},
    {SOLEIL, 8, 0, 6.8, 8, 60, 15, {}},
    {SOLEIL, 9, -1, 7.0, 6, 80, 12, {}},
    {COUVERT, 10, 4, 1.0, 12, 180, 22, {}},
    {PLUIE, 11, 7, 0.4, 30, 220, 50, {0, 0, 0, 0, 0, 0, 0.3, 0.8, 1.9, 2.4, 1.2, 0.5}},
};

// Les nuages par étage (bas, moyen, haut en %) des trois premiers jours, par tranches qui commencent à l'heure donnée.
struct Tranche {
    int h, b, m, hh;
};
inline const Tranche CIEL_J[3][8] = {
    {{0, 70, 50, 30},
     {9, 95, 70, 40},
     {12, 70, 40, 40},
     {13, 40, 20, 60},
     {14, 22, 10, 60},
     {16, 30, 10, 40},
     {17, 40, 20, 30},
     {21, 60, 40, 20}},
    {{0, 80, 60, 20},
     {3, 95, 80, 30},
     {7, 70, 40, 30},
     {10, 15, 5, 40},
     {17, 10, 0, 20},
     {99, 0, 0, 0},
     {99, 0, 0, 0},
     {99, 0, 0, 0}},
    {{0, 20, 10, 40},
     {9, 60, 50, 70},
     {13, 95, 90, 60},
     {21, 80, 60, 30},
     {99, 0, 0, 0},
     {99, 0, 0, 0},
     {99, 0, 0, 0},
     {99, 0, 0, 0}},
};

struct Etages {
    double b, m, h;
};

inline double borne(double v, double a, double b) { return std::max(a, std::min(b, v)); }

inline Etages ciel(int j, int h) {
    if (j < 3) {
        Tranche r = CIEL_J[j][0];
        for (const Tranche &t : CIEL_J[j]) {
            if (h >= t.h) {
                r = t;
            }
        }
        return {static_cast<double>(r.b), static_cast<double>(r.m), static_cast<double>(r.hh)};
    }
    static const double PAR_CIEL[8][3] = {{8, 0, 25},   {35, 20, 40}, {55, 40, 40},  {95, 85, 50},
                                          {98, 95, 60}, {90, 70, 40}, {100, 20, 10}, {50, 30, 30}};
    const double *c = PAR_CIEL[JOURS[j].c];
    const double o = std::sin(h * 1.7 + j) * 10;
    return {borne(c[0] + o, 0, 100), borne(c[1] - o, 0, 100), borne(c[2] + o, 0, 100)};
}

inline double clair(double t) {
    if (t <= LEVER || t >= COUCHER) {
        return 0;
    }
    return 330 * std::pow(std::sin(PI * (t - LEVER) / (COUCHER - LEVER)), 1.2);
}

inline const Jour &J(int k) { return JOURS[std::max(0, std::min(13, k))]; }

inline double temperature(int j, int h) {
    if (h < 7) {
        const Jour &d = J(j - 1);
        const Jour &n = J(j);
        return d.tx - (d.tx - n.tn) * (1 - std::cos(PI * (h + 24 - 14) / 17)) / 2;
    }
    const Jour &d = J(j);
    if (h <= 14) {
        return d.tn + (d.tx - d.tn) * (1 - std::cos(PI * (h - 7) / 7)) / 2;
    }
    const Jour &n = J(j + 1);
    return d.tx - (d.tx - n.tn) * (1 - std::cos(PI * (h - 14) / 17)) / 2;
}

inline bool de_jour(int h) { return h + 0.5 > LEVER && h + 0.5 < COUCHER; }

// Le code WMO de l'heure (l'esquisse : averses 80, pluie 63, forte 65, bruine 51, éclaircies 2, couvert 3, clair 0).
inline int code(int h, const Etages &s, double p) {
    if (p >= 4) {
        return 65;
    }
    if (p >= 0.3) {
        return s.b < 85 ? 80 : 63;
    }
    if (p > 0) {
        return 51;
    }
    const double c = std::max(s.b, s.m);
    (void)h;
    return c < 25 ? 0 : (c < 75 ? 2 : 3);
}

inline int code_du_jour(Ciel c) {
    static const int CODES[8] = {0, 2, 80, 63, 65, 3, 45, 51};
    return CODES[c];
}

struct Vent {
    int v, d, g;
};
inline Vent vent(int j, int h) {
    const Jour &d = JOURS[j];
    const double f = 0.55 + 0.45 * std::sin(PI * borne((h - 6) / 14.0, 0, 1));
    int dir = static_cast<int>(std::lround(d.d + std::sin(h / 3.0) * 15));
    dir = ((dir % 360) + 360) % 360;
    return {static_cast<int>(std::lround(d.v * f)), dir, static_cast<int>(std::lround(d.g * f))};
}

// La pluie par 5 minutes de 10 h 40 à 11 h 40 (mm/h), comme rate_5m_mm_h de /v1/point.
inline const double PLUIE_5[12] = {2.1, 2.8, 3.4, 2.6, 1.6, 0.9, 0.5, 0.2, 0.1, 0, 0, 0};

inline int arrondi(double v) { return static_cast<int>(std::lround(v)); }

// Les prévisions riches de l'esquisse. `maintenant_s` : 10 h 40 locale ; le minuit local du jour est retrouvé avec le fuseau du banc.
inline void previsions(int64_t maintenant_s, ecran::visuel::Previsions &p) {
    using namespace ecran::visuel;
    p = Previsions{};
    const int dec = ecran::horloge_decalage_s(maintenant_s);
    const int64_t minuit = donnees::minuit_local(maintenant_s, dec);
    p.version = 1;
    p.source = SourcePrevisions::Exemple;
    std::snprintf(p.source_texte, sizeof p.source_texte, "Exemple");
    p.recu_s = maintenant_s - 300;
    p.nuages_bas_pct = 90;
    p.nuages_moyens_pct = 60;
    p.nuages_hauts_pct = 40;
    p.nuages_total_pct = 75;
    // 72 heures à partir de l'heure en cours (10 h).
    const int premiere = static_cast<int>(((maintenant_s - minuit) / 3600));
    p.nb_heures = PREV_HEURES_MAX;
    for (int i = 0; i < p.nb_heures; ++i) {
        const int abs = premiere + i;
        const int j = abs / 24;
        const int h = abs % 24;
        const Etages s = ciel(j, h);
        const double pl = JOURS[j].p[h];
        const Vent w = vent(j, h);
        HeureFrise &f = p.heures[i];
        f.instant_s = minuit + static_cast<int64_t>(abs) * 3600;
        f.temp_dix = arrondi(temperature(j, h) * 10);
        f.code = code(h, s, pl);
        f.jour = de_jour(h) ? 1 : 0;
        f.pluie_cent_mm = arrondi(pl * 100);
        f.proba_pct = pl > 0 ? 80 : 10;
        f.vent_dix_kmh = w.v * 10;
        f.rafales_dix_kmh = w.g * 10;
        f.direction_deg = w.d;
        f.nuages_bas_pct = arrondi(s.b);
        f.nuages_moyens_pct = arrondi(s.m);
        f.nuages_hauts_pct = arrondi(s.h);
        f.lumiere_wm2 = arrondi(clair(h + 0.5) * (1 - 0.72 * std::max(s.b, s.m) / 100 - 0.12 * s.h / 100));
    }
    p.nb_jours = PREV_JOURS_MAX;
    for (int j = 0; j < p.nb_jours; ++j) {
        const Jour &d = JOURS[j];
        JourFrise &f = p.jours[j];
        f.date_s = minuit + static_cast<int64_t>(j) * 86400;
        f.code = code_du_jour(d.c);
        f.min_dix = d.tn * 10;
        f.max_dix = d.tx * 10;
        double cumul = 0;
        for (const double v : d.p) {
            cumul += v;
        }
        f.pluie_dix_mm = arrondi(cumul * 10);
        f.proba_pct = cumul > 0 ? 70 : 5;
        f.ensoleillement_min = arrondi(d.sun * 60);
        f.vent_max_dix_kmh = d.v * 10;
        f.direction_deg = d.d % 360;
    }
    p.nb_serie = PREV_SERIE_MAX;
    p.serie_debut_s = minuit;
    for (int k = 0; k < p.nb_serie; ++k) {
        const int j = k / 24;
        const int h = k % 24;
        const Etages s = ciel(j, h);
        const double frac = 0.5 - 0.5 * std::cos(PI * static_cast<double>((h + 18) % 24) / 12.0);
        p.serie_temp_dix[k] =
            static_cast<std::int16_t>(arrondi((JOURS[j].tn + (JOURS[j].tx - JOURS[j].tn) * frac) * 10.0));
        p.serie_pluie_cent_mm[k] = static_cast<std::int16_t>(arrondi(JOURS[j].p[h] * 100));
        p.serie_nuages_bas_pct[k] = static_cast<std::uint8_t>(arrondi(s.b));
        p.serie_nuages_moyens_pct[k] = static_cast<std::uint8_t>(arrondi(s.m));
        p.serie_nuages_hauts_pct[k] = static_cast<std::uint8_t>(arrondi(s.h));
        p.serie_lumiere_wm2[k] =
            static_cast<std::int16_t>(arrondi(clair(h + 0.5) * (1 - 0.72 * std::max(s.b, s.m) / 100)));
    }
    p.nb_proche = PREV_PROCHE_MAX;
    p.proche_debut_s = maintenant_s;
    p.proche_pas_s = 300;
    p.proche_source = SourcePluieProche::Radar;
    for (int i = 0; i < p.nb_proche; ++i) {
        p.proche_cent_mm_h[i] = static_cast<std::int16_t>(arrondi(PLUIE_5[i] * 100));
    }
}

// La météo du moment de l'esquisse et ce que l'accueil a sans prévisions riches (24 heures, 7 jours, quarts d'heure).
inline ecran::visuel::VueMeteo vue(int64_t maintenant_s) {
    using namespace ecran::visuel;
    VueMeteo v;
    const int dec = ecran::horloge_decalage_s(maintenant_s);
    const int64_t minuit = donnees::minuit_local(maintenant_s, dec);
    v.connue = true;
    v.instant_s = maintenant_s - 300;
    v.decalage_utc_s = dec;
    std::snprintf(v.ville, sizeof v.ville, "Lorient");
    v.code = 80;
    v.jour = true;
    v.temp_dix = 110;
    v.ressenti_dix = 90;
    v.min_dix = 60;
    v.max_dix = 130;
    v.vent_dix_kmh = 240;
    v.rafales_dix_kmh = 410;
    v.direction_deg = 280;
    v.humidite_pct = 86;
    v.pression_dix_hpa = 10120;
    v.tendance_dix_hpa_3h = 15;
    v.uv_dix = 10;
    v.proba_pluie_pct = 80;
    v.pluie_dix_mm = 26;
    v.pluie_dans_min = 0;
    v.lever_s = minuit + 8 * 3600 + 47 * 60;
    v.coucher_s = minuit + 17 * 3600 + 18 * 60;
    const int premiere = static_cast<int>((maintenant_s - minuit) / 3600);
    v.nb_heures = VUE_HEURES_MAX;
    for (int i = 0; i < v.nb_heures; ++i) {
        const int abs = premiere + i;
        const int j = abs / 24;
        const int h = abs % 24;
        const Etages s = ciel(j, h);
        const double pl = JOURS[j].p[h];
        HeurePrevue &f = v.heures[i];
        f.instant_s = minuit + static_cast<int64_t>(abs) * 3600;
        f.temp_dix = arrondi(temperature(j, h) * 10);
        f.code = code(h, s, pl);
        f.jour = de_jour(h);
        f.proba_pct = pl > 0 ? 80 : 10;
        f.pluie_dix_mm = arrondi(pl * 10);
    }
    v.nb_jours = 7;
    for (int j = 0; j < v.nb_jours; ++j) {
        const Jour &d = JOURS[j];
        JourPrevu &f = v.jours[j];
        f.date_s = minuit + static_cast<int64_t>(j) * 86400;
        f.code = code_du_jour(d.c);
        f.min_dix = d.tn * 10;
        f.max_dix = d.tx * 10;
        double cumul = 0;
        for (const double x : d.p) {
            cumul += x;
        }
        f.pluie_dix_mm = arrondi(cumul * 10);
        f.proba_pct = cumul > 0 ? 70 : 5;
        f.uv_dix = 10;
        f.vent_dix_kmh = d.v * 10;
        f.direction_deg = d.d % 360;
    }
    // Les quarts d'heure (dixièmes de mm tombés en 15 min) à partir de 10 h 30 : la pluie par 5 min ramenée au quart.
    v.nb_quarts = 6;
    v.quarts_debut_s = minuit + 10 * 3600 + 30 * 60;
    const int quarts[6] = {5, 7, 3, 0, 0, 0};
    for (int i = 0; i < v.nb_quarts; ++i) {
        v.quarts_dix_mm[i] = quarts[i];
    }
    return v;
}

// L'alerte de l'esquisse : « Vent », jaune.
inline ecran::vigie::Bandeau alerte(int64_t maintenant_s) {
    ecran::vigie::Bandeau b = donnees::alerte_vent(maintenant_s);
    b.phenomene = ecran::vigie::Phenomene::Vent;
    std::snprintf(b.texte, sizeof b.texte, "Vent");
    b.debut_s = 0;
    b.fin_s = 0;
    return b;
}

} // namespace donnees_b
