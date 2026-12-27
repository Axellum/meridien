// Noyau pur : les prévisions riches du nouvel accueil (`visuel::Previsions`, contrat visuel_previsions.hpp) tirées de la météo de
// l'écran actuel (`meteo::Meteo`), quand elles ne viennent pas de Vigie : repli sur Open-Meteo, MET Norway ou le NWS (« Automatique »
// quand Vigie ne répond pas, ou une source choisie), et relecture du cache NVS au démarrage (ADR-0031). C++17 standard, aucun include
// ESP-IDF ni LVGL, entiers seulement, évaluable à la compilation.
//
// Ce que `Meteo` contient passe tel quel : 24 heures (température, code, jour, pluie, probabilité, vent, rafales, direction, UV),
// 7 jours (code, minimum, maximum, pluie, probabilité, ensoleillement, vent maximal, vent dominant, UV, neige), la nébulosité du moment
// et de chaque heure (la couverture TOTALE : `HeureFrise::nuages_total_pct`, que les écrans dessinent comme une couche unique, ADR-0033
// point 12) et, pour un modèle, les quarts d'heure de pluie ramenés à une intensité (× 4). Ce qu'elle ne contient pas reste INCONNU,
// jamais 0 : nuages par étage, lumière, qualité de l'air, séries de 14 jours, heures au-delà de 24 et jours au-delà de 7. L'accueil
// cache ou se rabat sur `VueMeteo`, il n'invente rien.
//
// La pluie proche n'est remplie que pour une météo de modèle (Open-Meteo, MET Norway, NWS). Une météo de Vigie relue du cache n'a
// gardé que des cumuls de quarts d'heure : on ne sait plus s'ils venaient du radar ou du modèle, la frise attend la réponse suivante
// (dix minutes au plus) plutôt que de les attribuer au mauvais.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "ecran/fournisseurs_meteo.hpp"
#include "ecran/meteo_riche.hpp"
#include "ecran/visuel_previsions.hpp"

namespace ecran::meteo {

// Des prévisions vides : rien de connu, chaque série à INCONNU (jamais 0, qui serait une mesure).
constexpr void vider_previsions(visuel::Previsions &p) noexcept {
    p.version = 0;
    p.source = visuel::SourcePrevisions::Aucune;
    for (char &c : p.source_texte)
        c = '\0';
    p.recu_s = 0;
    p.perimee = false;
    p.nuages_bas_pct = visuel::INCONNU;
    p.nuages_moyens_pct = visuel::INCONNU;
    p.nuages_hauts_pct = visuel::INCONNU;
    p.nuages_total_pct = visuel::INCONNU;
    p.aqi_eu = visuel::INCONNU;
    p.nb_heures = 0;
    for (visuel::HeureFrise &h : p.heures)
        h = visuel::HeureFrise{};
    p.nb_jours = 0;
    for (visuel::JourFrise &j : p.jours)
        j = visuel::JourFrise{};
    p.nb_serie = 0;
    p.serie_debut_s = 0;
    for (int i = 0; i < visuel::PREV_SERIE_MAX; ++i) {
        p.serie_pluie_cent_mm[i] = static_cast<std::int16_t>(visuel::INCONNU_DIX);
        p.serie_nuages_bas_pct[i] = visuel::PCT_INCONNU;
        p.serie_nuages_moyens_pct[i] = visuel::PCT_INCONNU;
        p.serie_nuages_hauts_pct[i] = visuel::PCT_INCONNU;
        p.serie_lumiere_wm2[i] = static_cast<std::int16_t>(visuel::INCONNU);
        p.serie_temp_dix[i] = static_cast<std::int16_t>(visuel::INCONNU_DIX);
    }
    p.serie_code_nb = 0;
    p.serie_code_debut_s = 0;
    p.serie_code_source = visuel::SourceSerieCode::Aucune;
    p.serie_code_horaire_nb = 0;
    for (std::uint8_t &c : p.serie_code)
        c = visuel::CODE_INCONNU;
    p.nb_aromepi = 0;
    p.aromepi_debut_s = 0;
    p.aromepi_pas_s = 0;
    for (visuel::PasAromePi &q : p.aromepi)
        q = visuel::PasAromePi{};
    p.nb_proche = 0;
    p.proche_debut_s = 0;
    p.proche_pas_s = 0;
    p.proche_source = visuel::SourcePluieProche::Aucune;
    for (std::int16_t &v : p.proche_cent_mm_h)
        v = static_cast<std::int16_t>(visuel::INCONNU_DIX);
    p.pluie_mesuree = -1;
    p.radar_s = 0;
    p.radar_cent_mm_h = visuel::INCONNU_DIX;
    p.nuages_satellite_an = 0;
    p.brouillard_s = 0;
    p.brouillard_lat_e5 = 0;
    p.brouillard_lon_e5 = 0;
    p.brouillard_valable_s = 0;
    p.nb_lune = 0;
    for (visuel::PassageLune &l : p.lune)
        l = visuel::PassageLune{};
    p.nb_orage = 0;
    p.orage_debut_s = 0;
    for (std::int8_t &n : p.orage_niveau)
        n = -1;
}

constexpr visuel::SourcePrevisions source_previsions(fournisseurs::Famille f) noexcept {
    switch (f) {
    case fournisseurs::Famille::MetNo:
        return visuel::SourcePrevisions::MetNo;
    case fournisseurs::Famille::Nws:
        return visuel::SourcePrevisions::Nws;
    case fournisseurs::Famille::Vigie:
        return visuel::SourcePrevisions::Vigie;
    case fournisseurs::Famille::OpenMeteo:
        break;
    }
    return visuel::SourcePrevisions::OpenMeteo;
}

namespace detail_previsions {

// Une valeur en dixièmes de `Meteo` (INCONNU_DIX si inconnue) : la même convention que le contrat.
constexpr int dix(std::int16_t v) noexcept { return v == INCONNU_DIX ? visuel::INCONNU_DIX : v; }
// Un entier, un pourcentage ou un angle de `Meteo` (INCONNU_ENTIER ou PROBA_INCONNUE, tous deux négatifs, si inconnu).
constexpr int entier(int v) noexcept { return v < 0 ? visuel::INCONNU : v; }

} // namespace detail_previsions

// `p` reçoit les prévisions tirées de `m`. `origine` : le service qui a donné `m` ; `fournisseur` : pour Vigie, le service qu'elle
// relaie (`weather_provider`), sinon ignoré. La version reste à 0 : c'est la publication qui la pose.
constexpr void previsions_depuis_meteo(const Meteo &m, fournisseurs::Famille origine, std::string_view fournisseur,
                                       visuel::Previsions &p) noexcept {
    using detail_previsions::dix;
    using detail_previsions::entier;
    vider_previsions(p);
    const Releve &r = m.releve;
    const Riche &q = m.riche;
    p.source = source_previsions(origine);
    const fournisseurs::Attribution a = origine == fournisseurs::Famille::Vigie
                                            ? fournisseurs::attribution_vigie(fournisseur)
                                            : fournisseurs::attribution_de(origine);
    std::size_t n = 0;
    for (; n < a.nom.size() && n + 1 < visuel::PREV_SOURCE_MAX; ++n)
        p.source_texte[n] = a.nom[n];
    // Un nom trop long, coupé au milieu d'un caractère UTF-8 : on recule jusqu'au début de ce caractère (jamais un caractère cassé).
    if (n < a.nom.size()) {
        while (n > 0 && (static_cast<unsigned char>(a.nom[n]) & 0xC0U) == 0x80U)
            --n;
    }
    p.source_texte[n] = '\0';
    p.recu_s = instant_des_donnees(r);
    p.nuages_total_pct = entier(q.nuages_pct);

    const int nb_heures = q.nb_heures < visuel::PREV_HEURES_MAX ? q.nb_heures : visuel::PREV_HEURES_MAX;
    for (int i = 0; i < nb_heures; ++i) {
        const HeureRiche &h = q.heures[i];
        visuel::HeureFrise &f = p.heures[i];
        f.instant_s = h.debut_s;
        f.temp_dix = dix(h.temperature_dixiemes);
        f.code = entier(h.code_wmo);
        f.jour = h.jour ? 1 : 0;
        f.pluie_cent_mm = h.precip_dixiemes_mm == INCONNU_DIX ? visuel::INCONNU_DIX : h.precip_dixiemes_mm * 10;
        f.proba_pct = entier(h.proba_pct);
        f.vent_dix_kmh = dix(h.vent_dixiemes_kmh);
        f.rafales_dix_kmh = dix(h.rafales_dixiemes_kmh);
        f.direction_deg = entier(h.direction_deg);
        f.uv_dix = dix(h.uv_dixiemes);
        f.nuages_total_pct =
            entier(h.nuages_pct); // la couverture totale de l'heure ; les étages, eux, restent inconnus
    }
    p.nb_heures = nb_heures;

    const bool riche_jours = q.nb_jours > 0 && q.nb_jours == r.nb_jours;
    const int nb_jours = r.nb_jours < visuel::PREV_JOURS_MAX ? r.nb_jours : visuel::PREV_JOURS_MAX;
    for (int i = 0; i < nb_jours; ++i) {
        const Jour &j = r.jours[i];
        visuel::JourFrise &f = p.jours[i];
        f.date_s = j.date_s;
        f.code = entier(j.code_wmo);
        f.min_dix = dix(j.min_dixiemes);
        f.max_dix = dix(j.max_dixiemes);
        f.proba_pct = entier(j.proba_precip_max);
        f.uv_dix = dix(j.uv_max_dixiemes);
        if (riche_jours) {
            const JourRiche &c = q.jours[i];
            f.pluie_dix_mm = dix(c.precip_dixiemes_mm);
            f.ensoleillement_min = entier(c.ensoleillement_min);
            f.vent_max_dix_kmh = dix(c.vent_max_dixiemes_kmh);
            f.direction_deg = entier(c.direction_dominante_deg);
            f.neige_dix_cm = dix(c.neige_dixiemes_cm);
        }
    }
    p.nb_jours = nb_jours;

    // Pluie proche d'un modèle : cumuls de 15 minutes (dixièmes de mm) -> intensité (centièmes de mm/h) = × 10 × 4.
    if (origine != fournisseurs::Famille::Vigie && q.nb_quarts > 0) {
        const int nb = q.nb_quarts < visuel::PREV_PROCHE_MAX ? q.nb_quarts : visuel::PREV_PROCHE_MAX;
        for (int i = 0; i < nb; ++i)
            p.proche_cent_mm_h[i] = static_cast<std::int16_t>(
                q.quarts_dixiemes[i] == INCONNU_DIX ? visuel::INCONNU_DIX : q.quarts_dixiemes[i] * 40);
        p.nb_proche = nb;
        p.proche_debut_s = q.quarts_debut_s;
        p.proche_pas_s = 900;
        p.proche_source = visuel::SourcePluieProche::Modele;
    }
}

} // namespace ecran::meteo
