// Tests du noyau pur : la météo de Vigie, `GET /v1/point?…&compact=false` (vigie_point.hpp, vigie_point_requete.hpp, ADR-0031).
//
// Cinq RÉPONSES RÉELLES, capturées le 09/12/2026 à 16:40 UTC avec l'adresse du firmware d'alors, au millième de degré (le firmware
// envoie le nœud de 0,05 ° depuis ADR-0047 ; test/host/capturer_vigie_point.py),
// chaque heure datée par son début (ADR 0080 de vigie_api) : Lorient et Strasbourg (Météo-France AROME et ARPEGE, pluie proche du
// radar PIAF), Oslo et Adélaïde (Open-Meteo, pluie proche du modèle ; Adélaïde a un décalage d'une demi-heure), Fort-de-France
// (AROME Outre-mer : 39 heures dont la dernière sans valeurs de l'heure, nuages par étage, UV, lumière et `is_day` inconnus,
// `sky_hourly` nul, radar des Antilles sur une demi-heure). Les valeurs attendues sont recalculées par Python, qui relit
// les réponses sans rien du noyau (test/host/controle_python_vigie_point.py) : lever, coucher et « jour » à quelques minutes près
// (autre algorithme du soleil), la direction dominante d'un jour au degré près, tout le reste à l'unité. Les cas limites sont de
// petites réponses écrites à la main.
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "../../main/meteo_etat.h"
#include "aplatir_fournisseurs.hpp"
#include "ecran/accueil_frises.hpp"
#include "ecran/meteo_detail.hpp"
#include "ecran/previsions_repli.hpp"
#include "ecran/vigie_point.hpp"
#include "ecran/vigie_point_requete.hpp"
#include "ecran/visuel_ciel72.hpp"
#include "mini.hpp"

using namespace ecran;
using namespace ecran::meteo;
using fournisseurs_test::joindre;
using fournisseurs_test::longueur_totale;
using fournisseurs_test::Texte;
using sv = std::string_view;
namespace vp = ecran::vigie_point;
namespace vis = ecran::visuel;
namespace fr = ecran::frises;
namespace ciel72 = ecran::ciel72;

namespace {

constexpr sv P_LORIENT[] = {
#include "donnees/vigie_point_lorient.inc"
};
constexpr auto J_LORIENT = joindre<longueur_totale(P_LORIENT)>(P_LORIENT);
constexpr sv P_STRASBOURG[] = {
#include "donnees/vigie_point_strasbourg.inc"
};
constexpr auto J_STRASBOURG = joindre<longueur_totale(P_STRASBOURG)>(P_STRASBOURG);
constexpr sv P_OSLO[] = {
#include "donnees/vigie_point_oslo.inc"
};
constexpr auto J_OSLO = joindre<longueur_totale(P_OSLO)>(P_OSLO);
constexpr sv P_ADELAIDE[] = {
#include "donnees/vigie_point_adelaide.inc"
};
constexpr auto J_ADELAIDE = joindre<longueur_totale(P_ADELAIDE)>(P_ADELAIDE);
constexpr sv P_FORT_DE_FRANCE[] = {
#include "donnees/vigie_point_fort_de_france.inc"
};
constexpr auto J_FORT_DE_FRANCE = joindre<longueur_totale(P_FORT_DE_FRANCE)>(P_FORT_DE_FRANCE);
constexpr sv P_BIARRITZ[] = {
#include "donnees/vigie_point_biarritz.inc"
};
constexpr auto J_BIARRITZ = joindre<longueur_totale(P_BIARRITZ)>(P_BIARRITZ);

constexpr long long ATT_LORIENT[][2] = {
#include "donnees/attendu_vigie_point_lorient.inc"
};
constexpr long long ATT_STRASBOURG[][2] = {
#include "donnees/attendu_vigie_point_strasbourg.inc"
};
constexpr long long ATT_OSLO[][2] = {
#include "donnees/attendu_vigie_point_oslo.inc"
};
constexpr long long ATT_ADELAIDE[][2] = {
#include "donnees/attendu_vigie_point_adelaide.inc"
};
constexpr long long ATT_FORT_DE_FRANCE[][2] = {
#include "donnees/attendu_vigie_point_fort_de_france.inc"
};
constexpr long long ATT_BIARRITZ[][2] = {
#include "donnees/attendu_vigie_point_biarritz.inc"
};

// {nom, reçu à, latitude e5, longitude e5, fuseau, crédit}, dans l'ordre de LIEUX (controle_python_vigie_point.py).
struct Lieu {
    sv nom;
    long long recu;
    int lat;
    int lon;
    sv fuseau;
    sv credit;
};
constexpr Lieu LIEUX[] = {
#include "donnees/lieux_vigie_point.inc"
};
constexpr std::size_t I_LORIENT = 0, I_STRASBOURG = 1, I_OSLO = 2, I_ADELAIDE = 3, I_FORT_DE_FRANCE = 4, I_BIARRITZ = 5;
static_assert(sizeof LIEUX / sizeof LIEUX[0] == 6, "lieux_vigie_point.inc : six lieux");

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

LUE(Resultat, R_LORIENT, lire(J_LORIENT.vue(), LIEUX[I_LORIENT]))
LUE(Resultat, R_STRASBOURG, lire(J_STRASBOURG.vue(), LIEUX[I_STRASBOURG]))
LUE(Resultat, R_OSLO, lire(J_OSLO.vue(), LIEUX[I_OSLO]))
LUE(Resultat, R_ADELAIDE, lire(J_ADELAIDE.vue(), LIEUX[I_ADELAIDE]))
LUE(Resultat, R_FORT_DE_FRANCE, lire(J_FORT_DE_FRANCE.vue(), LIEUX[I_FORT_DE_FRANCE]))
LUE(Resultat, R_BIARRITZ, lire(J_BIARRITZ.vue(), LIEUX[I_BIARRITZ]))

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

constexpr long long ecart(long long a, long long b) noexcept { return a > b ? a - b : b - a; }

// 0 si tout concorde ; 1 à 4 : une section refusée ; 5 : pas le bon nombre de valeurs ; 10000 + rang : la première valeur fausse.
template <std::size_t N> constexpr int comparer(const Resultat &r, const long long (&attendu)[N][2]) noexcept {
    if (!r.lecture.ok())
        return 1;
    if (!r.lecture.diag_heures.ok() || !r.lecture.diag_frise_heures.ok())
        return 2;
    if (!r.lecture.diag_jours.ok() || !r.lecture.diag_frise_jours.ok())
        return 3;
    if (!r.lecture.diag_quarts.ok() || !r.lecture.diag_proche.ok() || !r.lecture.diag_pluie_14j.ok())
        return 4;
    const Plat p = aplatir(r);
    if (p.trop || p.n != N)
        return 5;
    for (std::size_t i = 0; i < N; ++i) {
        if (ecart(p.v[i], attendu[i][0]) > attendu[i][1])
            return 10000 + static_cast<int>(i);
    }
    return verifier_meteo(r.meteo).ok() ? 0 : 6;
}

constexpr bool egal(const char *a, sv b) {
    std::size_t i = 0;
    for (; i < b.size(); ++i)
        if (a[i] != b[i])
            return false;
    return a[i] == '\0';
}

// ---- réponses réelles -----------------------------------------------------------------------------------------------------

constexpr int lorient_identique_a_python() { return comparer(R_LORIENT, ATT_LORIENT); }
constexpr int strasbourg_identique_a_python() { return comparer(R_STRASBOURG, ATT_STRASBOURG); }
constexpr int oslo_identique_a_python() { return comparer(R_OSLO, ATT_OSLO); }
constexpr int adelaide_identique_a_python() { return comparer(R_ADELAIDE, ATT_ADELAIDE); }
constexpr int fort_de_france_identique_a_python() { return comparer(R_FORT_DE_FRANCE, ATT_FORT_DE_FRANCE); }
constexpr int biarritz_identique_a_python() { return comparer(R_BIARRITZ, ATT_BIARRITZ); }

constexpr int le_credit_est_celui_que_vigie_donne() {
    const Resultat *r[] = {&R_LORIENT, &R_STRASBOURG, &R_OSLO, &R_ADELAIDE, &R_FORT_DE_FRANCE};
    for (std::size_t i = 0; i < 5; ++i) {
        VERIFIER(egal(r[i]->prev.source_texte, LIEUX[i].credit));
        VERIFIER(r[i]->prev.source == vis::SourcePrevisions::Vigie);
        VERIFIER(r[i]->prev.version == 0); // posée à la publication, pas par la lecture
        VERIFIER(r[i]->lecture.diag_air.ok() && r[i]->prev.aqi_eu >= 0);
    }
    return 0;
}

constexpr int ce_que_vigie_ne_donne_pas_reste_inconnu() {
    for (const Resultat *r : {&R_LORIENT, &R_STRASBOURG, &R_OSLO, &R_ADELAIDE, &R_FORT_DE_FRANCE}) {
        const Meteo &m = r->meteo;
        VERIFIER(m.releve.nb_jours == 7 && m.riche.nb_jours == 7 && m.riche.nb_heures == 24);
        for (std::size_t i = 0; i < m.riche.nb_heures; ++i)
            VERIFIER(m.riche.heures[i].humidite_pct == INCONNU_ENTIER);
        for (std::size_t i = 0; i < m.riche.nb_jours; ++i) {
            const JourRiche &j = m.riche.jours[i];
            VERIFIER(j.ressentie_min_dixiemes == INCONNU_DIX && j.ressentie_max_dixiemes == INCONNU_DIX);
            VERIFIER(j.rafales_max_dixiemes_kmh == INCONNU_DIX && j.heures_precip == INCONNU_ENTIER);
        }
        // au-delà des 72 heures de `hourly`, la direction dominante n'est pas devinée
        VERIFIER(m.riche.jours[6].direction_dominante_deg == INCONNU_ENTIER);
        VERIFIER(r->prev.jours[13].direction_deg == vis::INCONNU);
    }
    return 0;
}

constexpr int lorient_n_a_ni_probabilite_ni_uv_par_heure() {
    // Météo-France ne donne ni la probabilité de pluie ni l'UV heure par heure : inconnus, pas 0 (capture du 09/12/2026).
    const Resultat &r = R_LORIENT;
    for (int i = 0; i < r.prev.nb_heures; ++i)
        VERIFIER(r.prev.heures[i].proba_pct == vis::INCONNU && r.prev.heures[i].uv_dix == vis::INCONNU_DIX);
    VERIFIER(r.meteo.releve.proba_precip_pct == INCONNU_ENTIER);
    VERIFIER(r.prev.nb_heures == 72 && r.prev.nb_jours == 14 && r.prev.nb_serie == 336);
    // 335 heures de pluie, comme Vigie les donne (les 14 jours d'Open-Meteo perdent leur dernière heure), 336 de ciel : la 336e
    // heure de pluie reste inconnue, la 335e est lue
    VERIFIER(r.prev.serie_pluie_cent_mm[335] == vis::INCONNU_DIX &&
             r.prev.serie_pluie_cent_mm[334] != vis::INCONNU_DIX);
    return 0;
}

constexpr int lorient_a_la_temperature_de_chaque_heure() {
    // Lorient est recapturée le 10/12/2026 sur vigie-api ff2f225, la première qui donne `temp_hourly` (vigie-api#265) : ses 336
    // températures sont lues sur les heures des autres séries. Les quatre autres réponses sont d'une Vigie d'avant : le champ manque,
    // la série reste inconnue de bout en bout et le reste de la lecture n'en souffre pas (la frise garde ses deux courbes).
    const vis::Previsions &p = R_LORIENT.prev;
    VERIFIER(R_LORIENT.lecture.diag_temp_14j.ok() && p.nb_serie == 336 && p.serie_debut_s == 1796904000);
    for (int i = 0; i < p.nb_serie; ++i)
        VERIFIER(p.serie_temp_dix[i] >= 25 && p.serie_temp_dix[i] <= 138); // 2,5 à 13,8 °C dans la réponse
    VERIFIER(p.serie_temp_dix[0] == 137 && p.serie_temp_dix[335] == 52);
    for (const Resultat *r : {&R_STRASBOURG, &R_OSLO, &R_ADELAIDE, &R_FORT_DE_FRANCE}) {
        VERIFIER(r->lecture.diag_temp_14j.erreur == Erreur::ChampAbsent && r->lecture.ok());
        for (int i = 0; i < vis::PREV_SERIE_MAX; ++i)
            VERIFIER(r->prev.serie_temp_dix[i] == vis::INCONNU_DIX);
    }
    return 0;
}

constexpr int strasbourg_a_la_pluie_du_radar_par_pas_de_5_minutes() {
    const vis::Previsions &p = R_STRASBOURG.prev;
    VERIFIER(p.proche_source == vis::SourcePluieProche::Radar && p.proche_pas_s == 300 && p.nb_proche == 12);
    VERIFIER(p.proche_debut_s == 1796834400);
    VERIFIER(p.proche_cent_mm_h[5] == 156 && p.proche_cent_mm_h[4] == 0 && p.proche_cent_mm_h[6] == 0);
    VERIFIER(p.proche_cent_mm_h[0] == 0 && p.proche_cent_mm_h[11] == 0);
    // l'écran actuel garde ses quarts d'heure (cumuls) : 0,13 mm -> 1 dixième
    const Riche &q = R_STRASBOURG.meteo.riche;
    VERIFIER(q.nb_quarts == 4 && q.quarts_debut_s == 1796834400 && q.quarts_dixiemes[1] == 1 &&
             q.quarts_dixiemes[0] == 0);
    // la neige du jour est là (0,8 cm)
    VERIFIER(R_STRASBOURG.meteo.releve.temperature_dixiemes == 31);
    VERIFIER(R_STRASBOURG.prev.jours[0].neige_dix_cm == 8);
    return 0;
}

constexpr int oslo_a_la_pluie_du_modele_ramenee_a_l_heure() {
    // Quatre quarts d'heure d'Open-Meteo, secs à la capture : 0 mm/h, une valeur donnée (pas inconnue). Le premier quart d'heure
    // est déjà écoulé, il n'est pas retiré. La conversion en intensité est vérifiée sur une réponse écrite à la main.
    const vis::Previsions &p = R_OSLO.prev;
    VERIFIER(p.proche_source == vis::SourcePluieProche::Modele && p.proche_pas_s == 900 && p.nb_proche == 4);
    for (int i = 0; i < 4; ++i)
        VERIFIER(p.proche_cent_mm_h[i] == 0);
    VERIFIER(p.proche_debut_s == 1796832900 && p.proche_debut_s < p.recu_s - 900);
    return 0;
}

constexpr int adelaide_a_des_heures_qui_commencent_a_la_demi_heure() {
    const Resultat &r = R_ADELAIDE;
    VERIFIER(r.meteo.releve.decalage_utc_s == 37800);
    VERIFIER(r.prev.heures[0].instant_s % 3600 == 1800 && r.prev.serie_debut_s % 3600 == 1800);
    VERIFIER(r.prev.nb_serie == 335); // 335 heures dans `sky_hourly`, 334 de pluie : autant que Vigie en donne
    VERIFIER(r.prev.serie_pluie_cent_mm[334] == vis::INCONNU_DIX &&
             r.prev.serie_pluie_cent_mm[333] != vis::INCONNU_DIX);
    VERIFIER(r.prev.serie_lumiere_wm2[3] == 132 && r.prev.serie_lumiere_wm2[333] == 0);
    VERIFIER(r.prev.serie_lumiere_wm2[334] == vis::INCONNU); // un null de `sky_hourly` reste inconnu
    // le jour 0 local commence à minuit d'Adélaïde (UTC+10:30)
    VERIFIER((r.prev.jours[0].date_s + 37800) % 86400 == 0);
    // `hourly` n'a que 3 heures du jour 3 (moins de 12) : pas de vent dominant deviné ; il en a 21 du jour 0
    VERIFIER(r.prev.jours[3].direction_deg == vis::INCONNU && r.prev.jours[0].direction_deg != vis::INCONNU);
    return 0;
}

constexpr int fort_de_france_dit_ce_qui_manque() {
    const Resultat &r = R_FORT_DE_FRANCE;
    VERIFIER(r.lecture.diag_ciel_14j.erreur == Erreur::ChampAbsent); // `sky_hourly` est nul
    VERIFIER(r.prev.nb_heures == 39 && r.prev.nb_serie == 38);
    for (int i = 0; i < r.prev.nb_serie; ++i) {
        VERIFIER(r.prev.serie_nuages_bas_pct[i] == vis::PCT_INCONNU && r.prev.serie_lumiere_wm2[i] == vis::INCONNU);
        VERIFIER(r.prev.serie_pluie_cent_mm[i] != vis::INCONNU_DIX);
    }
    for (int i = 0; i < r.prev.nb_heures; ++i) {
        const vis::HeureFrise &h = r.prev.heures[i];
        VERIFIER(h.nuages_bas_pct == vis::INCONNU && h.lumiere_wm2 == vis::INCONNU && h.uv_dix == vis::INCONNU_DIX);
        VERIFIER(h.nuages_moyens_pct == vis::INCONNU && h.nuages_hauts_pct == vis::INCONNU); // aucun étage, jamais 0
        // mais la couverture TOTALE de chaque heure y est (`cloud_cover_pct`) : de quoi dessiner une couche unique
        VERIFIER(h.nuages_total_pct >= 0 && h.nuages_total_pct <= 100);
        VERIFIER(h.jour == 0 || h.jour == 1); // `is_day` est nul : le soleil de l'appareil le dit
    }
    VERIFIER(r.prev.heures[0].nuages_total_pct == 89); // 89 % à 16 h UTC, comme la réponse
    VERIFIER(r.prev.heures[38].nuages_total_pct ==
             0); // 0 % : une mesure donnée (la dernière heure n'a que ses valeurs de l'instant)
    VERIFIER(r.prev.nuages_bas_pct == vis::INCONNU && r.prev.nuages_total_pct != vis::INCONNU);
    VERIFIER(r.meteo.releve.ressentie_dixiemes == INCONNU_DIX);
    // la dernière heure n'a que ses valeurs de l'instant : celles de l'heure (pluie, rafale, code) sont nulles, donc inconnues,
    // jamais 0 ; l'écran actuel garde ses 24 heures
    const vis::HeureFrise &der = r.prev.heures[38];
    VERIFIER(der.temp_dix == 245 && der.vent_dix_kmh == 100);
    VERIFIER(der.pluie_cent_mm == vis::INCONNU_DIX && der.rafales_dix_kmh == vis::INCONNU_DIX &&
             der.code == vis::INCONNU);
    VERIFIER(r.prev.heures[37].code != vis::INCONNU && r.meteo.riche.nb_heures == 24);
    // radar des Antilles : six pas de 5 minutes, une demi-heure ; l'écran actuel a deux quarts d'heure
    VERIFIER(r.prev.proche_source == vis::SourcePluieProche::Radar && r.prev.nb_proche == 6);
    VERIFIER(r.meteo.riche.nb_quarts == 2);
    return 0;
}

// La page « 72 heures » lit ces prévisions : une réponse AVEC étages (les quatre autres) est dessinée en étages, celle d'AROME Outre-mer, qui ne
// donne que la couverture totale, en UNE couche (ADR-0033, point 12) ; l'une ne se déguise jamais en l'autre.
constexpr int la_page_72_heures_dessine_ce_que_chaque_reponse_donne() {
    const Resultat *r[] = {&R_LORIENT, &R_STRASBOURG, &R_OSLO, &R_ADELAIDE, &R_FORT_DE_FRANCE};
    for (std::size_t i = 0; i < 5; ++i) {
        const heure::Fuseau f = heure::fuseau_fixe(static_cast<std::int32_t>(r[i]->meteo.releve.decalage_utc_s));
        ciel72::Ciel c;
        ciel72::composer(ciel72::Entrees{&r[i]->prev, &f, LIEUX[i].lat, LIEUX[i].lon}, c);
        VERIFIER(c.nb == r[i]->prev.nb_heures && c.nb > 0);
        if (i == I_FORT_DE_FRANCE) {
            VERIFIER(!c.nuages_connus && c.couche_connue);
            for (int k = 0; k < c.nb; ++k) {
                VERIFIER(c.h[k].couche ==
                         r[i]->prev.heures[k].nuages_total_pct); // la couverture telle que Vigie la donne
                VERIFIER(c.h[k].nuage[ciel72::HAUT] == -1 && c.h[k].nuage[ciel72::MOYEN] == -1 &&
                         c.h[k].nuage[ciel72::BAS] == -1);
            }
        } else {
            VERIFIER(c.nuages_connus && !c.couche_connue);
            for (int k = 0; k < c.nb; ++k) {
                VERIFIER(c.h[k].couche == -1); // les étages parlent seuls, même si la couverture totale est là
                VERIFIER(r[i]->prev.heures[k].nuages_total_pct >= 0);
            }
        }
    }
    return 0;
}

// ---- la météo de Vigie traverse le cache et le contrat de l'écran sans devenir un zéro ------------------------------------------

constexpr int le_cache_garde_la_meteo_de_vigie() {
    for (const Resultat *r : {&R_LORIENT, &R_OSLO, &R_FORT_DE_FRANCE}) {
        std::uint8_t tampon[TAILLE_CACHE_RICHE_MAX] = {};
        const std::size_t n = serialiser_cache_meteo(r->meteo, 4774800, -337000, tampon, sizeof tampon);
        VERIFIER(n != 0);
        const LectureCacheMeteo l = deserialiser_cache_meteo(tampon, n);
        VERIFIER(l.ok());
        const fournisseurs_test::Plat avant = fournisseurs_test::aplatir(r->meteo);
        const fournisseurs_test::Plat apres = fournisseurs_test::aplatir(l.meteo);
        VERIFIER(!avant.trop && avant.n == apres.n);
        for (std::size_t i = 0; i < avant.n; ++i)
            VERIFIER(avant.v[i] == apres.v[i]);
    }
    return 0;
}

constexpr bool est_nan(float x) noexcept { return __builtin_isnan(x); }

constexpr int le_contrat_de_l_ecran_actuel_recoit_la_meteo_de_vigie() {
    MeteoDetail d{};
    remplir_detail(R_STRASBOURG.meteo, 1, R_STRASBOURG.meteo.releve.recu_a_s, 0, HistoPression{}, d);
    VERIFIER(d.valide && !d.perime);
    VERIFIER(d.nb_heures == 24 && d.nb_jours == 7);
    VERIFIER(!est_nan(d.courant.temperature_c) && !est_nan(d.courant.pression_hpa));
    for (int i = 0; i < d.nb_heures; ++i)
        VERIFIER(d.heures[i].humidite_pct == -1); // inconnue, pas 0
    VERIFIER(d.pluie.connue);                     // les quarts d'heure couvrent l'heure de réception
    return 0;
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

constexpr int une_reponse_minimale_se_lit_en_entier() {
    const Resultat r = lire_mini(Morceaux{});
    const vp::Lecture &a = r.lecture;
    VERIFIER(a.ok() && a.diag_heures.ok() && a.diag_jours.ok() && a.diag_quarts.ok() && a.diag_frise_heures.ok());
    VERIFIER(a.diag_frise_jours.ok() && a.diag_proche.ok() && a.diag_pluie_14j.ok() && a.diag_ciel_14j.ok() &&
             a.diag_temp_14j.ok() && a.diag_air.ok());
    const Releve &c = r.meteo.releve;
    VERIFIER(c.instant_s == RECU && c.temperature_dixiemes == 123 && c.code_wmo == 3 &&
             c.pression_dixiemes_hpa == 10132);
    VERIFIER(c.decalage_utc_s == 3600 && egal(c.fuseau, "Europe/Paris"));
    VERIFIER(r.meteo.riche.precip_courante_dixiemes == 2 && r.meteo.riche.nuages_pct == 50);
    VERIFIER(c.proba_precip_pct == 0); // la probabilité de l'heure en cours, à sa propre étiquette (rang 0)
    VERIFIER(r.prev.aqi_eu == 20 && r.prev.nuages_bas_pct == 10 && r.prev.nuages_total_pct == 50);
    // Ni `storms` ni `wet_now` (une Vigie plus ancienne) : aucune heure d'orage (il vient du code), aucune pluie mesurée.
    VERIFIER(r.prev.nb_orage == 0 && r.prev.orage_niveau[0] == -1 && r.prev.pluie_mesuree == -1);
    // -0.0 °C se lit 0
    Morceaux z;
    z.k = 0;
    z.surcharge = R"("temp_c":-0.0,)";
    const Resultat rz = lire_mini(z);
    VERIFIER(rz.lecture.diag_heures.ok() && rz.prev.heures[0].temp_dix == 0 &&
             rz.meteo.riche.heures[0].temperature_dixiemes == 0);
    return 0;
}

constexpr int les_valeurs_de_l_heure_sont_lues_a_leur_etiquette() {
    // Vigie date chaque heure par son début (ADR 0080 de vigie_api) : l'heure 0 [08:00, 09:00) UTC a la pluie, la probabilité,
    // l'UV et la lumière de l'étiquette 08:00 (rang 0), rien n'est recalé.
    const Resultat r = lire_mini(Morceaux{});
    const HeureRiche &h = r.meteo.riche.heures[0];
    VERIFIER(h.debut_s == T0 && h.temperature_dixiemes == 5);
    VERIFIER(h.precip_dixiemes_mm == 10 && h.proba_pct == 0 && h.uv_dixiemes == 0);
    VERIFIER(r.meteo.riche.heures[7].precip_dixiemes_mm == 80 && r.meteo.riche.heures[7].proba_pct == 7 &&
             r.meteo.riche.heures[7].uv_dixiemes == 70);
    const vis::HeureFrise &f = r.prev.heures[5];
    VERIFIER(f.instant_s == T0 + 5 * 3600 && f.temp_dix == 55);
    VERIFIER(f.pluie_cent_mm == 600 && f.proba_pct == 5 && f.uv_dix == 50 && f.lumiere_wm2 == 50);
    // la lumière des trois premières heures vient de `sky_hourly`, sauf quand il ne la donne pas
    VERIFIER(r.prev.heures[0].lumiere_wm2 == 501 && r.prev.heures[1].lumiere_wm2 == 502);
    VERIFIER(r.prev.heures[2].lumiere_wm2 == 20);
    // la dernière heure (rang 29) a ses valeurs, à sa propre étiquette
    VERIFIER(r.prev.nb_heures == 30 && r.prev.heures[29].pluie_cent_mm == 3000 && r.prev.heures[29].uv_dix == 90);
    VERIFIER(r.meteo.riche.nb_heures == 24);
    // la série de pluie : la valeur 0 porte sur l'heure 0, rien n'est retiré ; un null reste inconnu ; autant d'heures que données
    VERIFIER(r.prev.serie_debut_s == T0 && r.prev.nb_serie == 5);
    VERIFIER(r.prev.serie_pluie_cent_mm[0] == 10 && r.prev.serie_pluie_cent_mm[1] == 20);
    VERIFIER(r.prev.serie_pluie_cent_mm[3] == vis::INCONNU_DIX && r.prev.serie_pluie_cent_mm[4] == 50);
    VERIFIER(r.prev.serie_pluie_cent_mm[5] == vis::INCONNU_DIX);
    VERIFIER(r.prev.serie_nuages_bas_pct[0] == 1 && r.prev.serie_nuages_hauts_pct[2] == 9);
    VERIFIER(r.prev.serie_lumiere_wm2[2] == vis::INCONNU && r.prev.serie_nuages_bas_pct[3] == vis::PCT_INCONNU);
    // une seule heure de pluie suffit ; aucune : la série est refusée et dit pourquoi
    Morceaux une;
    une.pluie = R"({"start_utc":1796803200,"interval_minutes":60,"mm_per_step":[0.7]})";
    const Resultat ru = lire_mini(une);
    VERIFIER(ru.lecture.diag_pluie_14j.ok() && ru.prev.serie_pluie_cent_mm[0] == 70 && ru.prev.nb_serie == 3);
    Morceaux vide;
    vide.pluie = R"({"start_utc":1796803200,"interval_minutes":60,"mm_per_step":[]})";
    const Resultat rv = lire_mini(vide);
    VERIFIER(rv.lecture.diag_pluie_14j.erreur == Erreur::ChampAbsent &&
             rv.prev.serie_pluie_cent_mm[0] == vis::INCONNU_DIX);
    return 0;
}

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

// Vigie ne dit qu'une météo est vieille que dans le nom du service ; ce nom est effacé à l'écran, l'âge doit rester (ADR-0052).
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

constexpr int les_heures_finies_sont_sautees() {
    Morceaux m;
    m.t0 = T0 - 2 * 3600; // deux heures déjà finies à la réception
    const Resultat r = lire_mini(m);
    VERIFIER(r.lecture.diag_heures.ok());
    VERIFIER(r.prev.heures[0].instant_s == T0 && r.meteo.riche.heures[0].debut_s == T0 && r.prev.nb_heures == 28);
    VERIFIER(r.prev.heures[0].temp_dix == 25); // l'heure de rang 2 de la réponse
    // la probabilité du moment est celle de l'heure en cours (rang 2), la pluie de la frise aussi
    VERIFIER(r.meteo.releve.proba_precip_pct == 2 && r.prev.heures[0].pluie_cent_mm == 300);
    // toutes finies : aucune heure, et le diagnostic le dit ; le courant reste
    const Resultat f = lire_mini(Morceaux{}, "Europe/Paris", T0 + 40 * 3600);
    VERIFIER(f.lecture.ok() && f.prev.nb_heures == 0 &&
             f.lecture.diag_frise_heures.erreur == Erreur::TableauxIncoherents);
    return 0;
}

constexpr int un_null_reste_inconnu_jamais_zero() {
    Morceaux m;
    m.k = 0;
    m.surcharge = R"("cloud_cover_pct":null,"cloud_low_pct":null,"is_day":null,"wind_deg":null,"feels_like_c":null,)";
    const Resultat r = lire_mini(m);
    VERIFIER(r.lecture.ok() && r.lecture.diag_heures.ok());
    VERIFIER(r.meteo.riche.nuages_pct == INCONNU_ENTIER && r.prev.nuages_bas_pct == vis::INCONNU);
    VERIFIER(r.prev.nuages_moyens_pct == 20);
    const vis::HeureFrise &f = r.prev.heures[0];
    // `is_day` nul à 08:00 UTC : le soleil de l'appareil dit « jour » (lever à 07:50 UTC à Lorient)
    VERIFIER(f.nuages_bas_pct == vis::INCONNU && f.direction_deg == vis::INCONNU && f.jour == 1);
    VERIFIER(r.meteo.riche.heures[0].ressentie_dixiemes == INCONNU_DIX && r.meteo.riche.heures[0].jour);
    // … et « nuit » à 18:00 UTC (coucher à 16:21 UTC), alors que les heures voisines gardent le `is_day` de la réponse
    Morceaux nuit;
    nuit.k = 10;
    nuit.surcharge = R"("is_day":null,)";
    const Resultat rn = lire_mini(nuit);
    VERIFIER(rn.prev.heures[10].jour == 0 && !rn.meteo.riche.heures[10].jour);
    VERIFIER(rn.prev.heures[9].jour == 1 && rn.prev.heures[11].jour == 1);
    // une température inconnue : l'heure reste dans la frise (inconnue), l'écran actuel s'arrête avant
    Morceaux t;
    t.k = 3;
    t.surcharge = R"("temp_c":null,)";
    const Resultat s = lire_mini(t);
    VERIFIER(s.meteo.riche.nb_heures == 3 && s.prev.nb_heures == 30 && s.prev.heures[3].temp_dix == vis::INCONNU_DIX);
    // la première heure sans code : pas d'heure du tout à l'écran actuel, et pourquoi
    Morceaux c;
    c.k = 0;
    c.surcharge = R"("weather_code":null,)";
    const Resultat u = lire_mini(c);
    VERIFIER(u.meteo.riche.nb_heures == 0 && u.lecture.diag_heures.erreur == Erreur::ChampAbsent);
    VERIFIER(u.lecture.diag_heures.champ == "hourly.weather_code" && u.prev.heures[0].code == vis::INCONNU);
    return 0;
}

constexpr int une_heure_invraisemblable_vide_les_heures_seulement() {
    Morceaux m;
    m.k = 3;
    m.surcharge = R"("cloud_cover_pct":150,)";
    const Resultat r = lire_mini(m);
    VERIFIER(r.lecture.ok() && r.lecture.diag_jours.ok() && r.lecture.diag_proche.ok());
    VERIFIER(r.lecture.diag_heures.erreur == Erreur::HorsPlage &&
             r.lecture.diag_frise_heures.erreur == Erreur::HorsPlage);
    VERIFIER(r.meteo.riche.nb_heures == 0 && r.prev.nb_heures == 0);
    VERIFIER(r.meteo.riche.nuages_pct == INCONNU_ENTIER && r.prev.nuages_total_pct == vis::INCONNU);
    VERIFIER(r.meteo.releve.nb_jours == 2 && r.prev.nb_jours == 3);
    Morceaux u;
    u.k = 4;
    u.surcharge = R"("uv_index":"fort",)";
    VERIFIER(lire_mini(u).lecture.diag_heures.erreur == Erreur::MauvaisType);
    // une température horaire de 75 °C : la frise aussi est refusée, pas seulement l'écran actuel
    Morceaux tc;
    tc.k = 30 - 2;
    tc.surcharge = R"("temp_c":75.0,)";
    const Resultat rt = lire_mini(tc);
    VERIFIER(rt.lecture.diag_frise_heures.erreur == Erreur::HorsPlage && rt.prev.nb_heures == 0);
    Morceaux s;
    s.saut = 10;
    const Resultat t = lire_mini(s);
    VERIFIER(t.lecture.diag_heures.erreur == Erreur::TableauxIncoherents && t.prev.nb_heures == 0);
    return 0;
}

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

constexpr int la_pluie_proche_est_toujours_une_intensite() {
    // modèle : 0,16 mm en 15 min = 0,64 mm/h ; 0,25 mm = 1 mm/h
    const Resultat r = lire_mini(Morceaux{});
    VERIFIER(r.prev.proche_source == vis::SourcePluieProche::Modele && r.prev.proche_pas_s == 900);
    VERIFIER(r.prev.nb_proche == 4 && r.prev.proche_debut_s == 1796806500);
    VERIFIER(r.prev.proche_cent_mm_h[0] == 64 && r.prev.proche_cent_mm_h[2] == 100 && r.prev.proche_cent_mm_h[1] == 0);
    VERIFIER(r.meteo.riche.nb_quarts == 4 && r.meteo.riche.quarts_dixiemes[0] == 2 &&
             r.meteo.riche.quarts_dixiemes[2] == 3);
    // radar : les intensités telles quelles, au pas de 5 min ; un null reste inconnu
    Morceaux m;
    m.proche = R"({"interval_minutes":15,"start_utc":1796806500,"mm_per_step":[0.1,0.0,0.0,0.0],)"
               R"("rate_5m_mm_h":[1.25,null,0.005,0,0,0,0,0,0,0,0,0,7,8]})";
    const Resultat s = lire_mini(m);
    VERIFIER(s.prev.proche_source == vis::SourcePluieProche::Radar && s.prev.proche_pas_s == 300);
    VERIFIER(s.prev.nb_proche == 12); // au plus douze pas
    VERIFIER(s.prev.proche_cent_mm_h[0] == 125 && s.prev.proche_cent_mm_h[1] == vis::INCONNU_DIX);
    VERIFIER(s.prev.proche_cent_mm_h[2] == 1); // 0,005 mm/h arrondi au centième, moitié vers le haut
    // un pas de 10 minutes : pas des quarts d'heure pour l'écran actuel, mais une intensité × 6 pour les prévisions
    Morceaux d;
    d.proche = R"({"interval_minutes":10,"start_utc":1796806500,"mm_per_step":[0.1,0.2],"rate_5m_mm_h":null})";
    const Resultat t = lire_mini(d);
    VERIFIER(t.lecture.diag_quarts.erreur == Erreur::HorsPlage && t.meteo.riche.nb_quarts == 0);
    VERIFIER(t.lecture.diag_proche.ok() && t.prev.proche_pas_s == 600 && t.prev.proche_cent_mm_h[1] == 120);
    // un quart d'heure inconnu : l'écran actuel n'a pas de quarts (il n'admet pas d'inconnu), la frise le garde inconnu
    Morceaux q;
    q.proche = R"({"interval_minutes":15,"start_utc":1796806500,"mm_per_step":[0.1,null,0.0,0.0],"rate_5m_mm_h":null})";
    const Resultat u = lire_mini(q);
    VERIFIER(u.lecture.diag_quarts.erreur == Erreur::ChampAbsent && u.meteo.riche.nb_quarts == 0);
    VERIFIER(u.lecture.diag_proche.ok() && u.prev.proche_cent_mm_h[1] == vis::INCONNU_DIX && u.prev.nb_proche == 4);
    // pas de début : rien
    Morceaux sd;
    sd.proche = R"({"interval_minutes":15,"start_utc":null,"mm_per_step":null,"rate_5m_mm_h":null})";
    const Resultat v = lire_mini(sd);
    VERIFIER(v.lecture.diag_proche.erreur == Erreur::ChampAbsent && v.prev.nb_proche == 0 &&
             v.meteo.riche.nb_quarts == 0);
    VERIFIER(v.prev.proche_source == vis::SourcePluieProche::Aucune);
    // une intensité négative ou démesurée : refusée
    Morceaux n;
    n.proche = R"({"interval_minutes":15,"start_utc":1796806500,"mm_per_step":[0.1],"rate_5m_mm_h":[-1.0]})";
    VERIFIER(lire_mini(n).lecture.diag_proche.erreur == Erreur::HorsPlage);
    Morceaux g;
    g.proche = R"({"interval_minutes":15,"start_utc":1796806500,"mm_per_step":[0.1],"rate_5m_mm_h":[301.0]})";
    VERIFIER(lire_mini(g).lecture.diag_proche.erreur == Erreur::HorsPlage);
    // refusée après une première valeur lue : rien ne reste
    Morceaux a;
    a.proche = R"({"interval_minutes":15,"start_utc":1796806500,"mm_per_step":[0.1],"rate_5m_mm_h":[1.0,-1.0]})";
    const Resultat ra = lire_mini(a);
    VERIFIER(ra.lecture.diag_proche.erreur == Erreur::HorsPlage && ra.prev.nb_proche == 0);
    VERIFIER(ra.prev.proche_cent_mm_h[0] == vis::INCONNU_DIX &&
             ra.prev.proche_source == vis::SourcePluieProche::Aucune);
    return 0;
}

constexpr int les_series_se_tiennent_seules() {
    // sans pluie : le ciel donne la série seul, sa pluie reste inconnue
    Morceaux m;
    m.pluie = "null";
    const Resultat r = lire_mini(m);
    VERIFIER(r.lecture.diag_pluie_14j.erreur == Erreur::ChampAbsent && r.lecture.diag_ciel_14j.ok());
    VERIFIER(r.prev.nb_serie == 3 && r.prev.serie_debut_s == T0 && r.prev.serie_pluie_cent_mm[0] == vis::INCONNU_DIX);
    // un ciel qui commence une heure après la pluie est placé une case plus loin
    Morceaux d;
    d.ciel = R"({"start_utc":1796806800,"interval_minutes":60,"cloud_low_pct":[1,2,3,4,5],"cloud_mid_pct":[1,2,3,4,5],)"
             R"("cloud_high_pct":[1,2,3,4,5],"shortwave_wm2":[1,2,3,4,5]})";
    const Resultat s = lire_mini(d);
    VERIFIER(s.lecture.diag_ciel_14j.ok() && s.prev.nb_serie == 6);
    VERIFIER(s.prev.serie_nuages_bas_pct[0] == vis::PCT_INCONNU && s.prev.serie_nuages_bas_pct[1] == 1);
    VERIFIER(s.prev.serie_lumiere_wm2[5] == 5);
    // une demi-heure de décalage entre les deux : le ciel est refusé, la pluie reste
    Morceaux h;
    h.ciel =
        R"({"start_utc":1796805000,"interval_minutes":60,"cloud_low_pct":[1],"cloud_mid_pct":[1],"cloud_high_pct":[1],)"
        R"("shortwave_wm2":[1]})";
    const Resultat t = lire_mini(h);
    VERIFIER(t.lecture.diag_ciel_14j.erreur == Erreur::TableauxIncoherents && t.prev.nb_serie == 5);
    VERIFIER(t.prev.serie_nuages_bas_pct[0] == vis::PCT_INCONNU && t.prev.serie_pluie_cent_mm[0] == 10);
    // des colonnes de longueurs différentes, un pourcentage invraisemblable, un pas de 30 min : refusés
    Morceaux l;
    l.ciel =
        R"({"start_utc":1796803200,"interval_minutes":60,"cloud_low_pct":[1,2],"cloud_mid_pct":[1],"cloud_high_pct":[1],)"
        R"("shortwave_wm2":[1]})";
    VERIFIER(lire_mini(l).lecture.diag_ciel_14j.erreur == Erreur::TableauxIncoherents);
    Morceaux p;
    p.ciel =
        R"({"start_utc":1796803200,"interval_minutes":60,"cloud_low_pct":[101],"cloud_mid_pct":[1],"cloud_high_pct":[1],)"
        R"("shortwave_wm2":[1]})";
    VERIFIER(lire_mini(p).lecture.diag_ciel_14j.erreur == Erreur::HorsPlage);
    Morceaux i;
    i.pluie = R"({"start_utc":1796803200,"interval_minutes":30,"mm_per_step":[0.1,0.2]})";
    const Resultat u = lire_mini(i);
    VERIFIER(u.lecture.diag_pluie_14j.erreur == Erreur::HorsPlage && u.prev.nb_serie == 3);
    Morceaux n;
    n.pluie = R"({"start_utc":1796803200,"interval_minutes":60,"mm_per_step":[0.1,-0.2]})";
    VERIFIER(lire_mini(n).lecture.diag_pluie_14j.erreur == Erreur::HorsPlage);
    // ni l'un ni l'autre : pas de série
    Morceaux z;
    z.pluie = "null";
    z.ciel = "null";
    z.temp = "null";
    const Resultat v = lire_mini(z);
    VERIFIER(v.prev.nb_serie == 0 && v.prev.serie_debut_s == 0 && v.lecture.ok());
    return 0;
}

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

// ---- direction dominante ------------------------------------------------------------------------------------------------------

constexpr vp::Travail heures_de_vent(int n, int direction_a, int direction_b, int vent = 100) {
    vp::Travail w;
    w.nb_heures = static_cast<std::size_t>(n);
    for (int i = 0; i < n; ++i) {
        w.heures[i].t = T0 + 3600LL * i;
        w.heures[i].direction_deg = static_cast<std::int16_t>(i % 2 == 0 ? direction_a : direction_b);
        w.heures[i].vent_dix = static_cast<std::int16_t>(vent);
    }
    return w;
}

constexpr int la_direction_dominante_est_celle_de_la_somme_des_vents() {
    const std::int64_t fin = T0 + 86400;
    VERIFIER(vp::detail::direction_dominante(heures_de_vent(12, 90, 90), T0, fin) == 90);
    VERIFIER(vp::detail::direction_dominante(heures_de_vent(12, 350, 10), T0, fin) == 0); // autour du nord
    VERIFIER(vp::detail::direction_dominante(heures_de_vent(12, 0, 90), T0, fin) == 45);
    VERIFIER(vp::detail::direction_dominante(heures_de_vent(12, 200, 220), T0, fin) == 210);
    VERIFIER(vp::detail::direction_dominante(heures_de_vent(11, 90, 90), T0, fin) ==
             INCONNU_ENTIER); // trop peu d'heures
    VERIFIER(vp::detail::direction_dominante(heures_de_vent(12, 0, 180), T0, fin) == INCONNU_ENTIER); // vents opposés
    VERIFIER(vp::detail::direction_dominante(heures_de_vent(12, 90, 90, 0), T0, fin) == INCONNU_ENTIER); // calme
    // l'heure qui commence à la fin du jour (minuit du lendemain) n'en fait pas partie
    VERIFIER(vp::detail::direction_dominante(heures_de_vent(30, 90, 90), T0 + 12 * 3600, fin) == 90);
    VERIFIER(vp::detail::direction_dominante(heures_de_vent(30, 90, 90), T0 + 13 * 3600, fin) == INCONNU_ENTIER);
    // le plus fort l'emporte : 6 heures à 30 km/h du nord, 6 à 10 km/h de l'est
    vp::Travail w = heures_de_vent(12, 0, 90);
    for (int i = 0; i < 12; i += 2)
        w.heures[i].vent_dix = 300;
    VERIFIER(vp::detail::direction_dominante(w, T0, fin) == 18); // atan2(1, 3) = 18,4°
    VERIFIER(vp::detail::sinus_e4(30) == 5000 && vp::detail::cosinus_e4(60) == 5000 &&
             vp::detail::sinus_e4(270) == -10000);
    VERIFIER(vp::detail::cosinus_e4(180) == -10000 && vp::detail::sinus_e4(-90) == -10000 &&
             vp::detail::sinus_e4(450) == 10000);
    return 0;
}

// ---- repli : les prévisions tirées de la météo de l'écran actuel (previsions_repli.hpp) --------------------------------------

constexpr long long ecart_abs(long long a, long long b) { return a > b ? a - b : b - a; }

constexpr int le_repli_garde_ce_que_la_meteo_contient() {
    // La météo de l'écran actuel lue chez Vigie, relue comme si elle venait du cache : les 24 heures et les 7 jours sont ceux de la
    // frise de Vigie, le reste (étages de nuages, lumière, air, séries, pluie proche) est inconnu.
    const Resultat &r = R_STRASBOURG;
    vis::Previsions p;
    previsions_depuis_meteo(r.meteo, fournisseurs::Famille::Vigie, "Météo-France (AROME, ARPEGE)", p);
    VERIFIER(p.source == vis::SourcePrevisions::Vigie && egal(p.source_texte, "Météo-France (AROME, ARPEGE)"));
    VERIFIER(p.version == 0 && p.recu_s == r.prev.recu_s && !p.perimee);
    VERIFIER(p.nb_heures == 24 && p.nb_jours == 7 && p.nb_serie == 0 && p.nb_proche == 0);
    VERIFIER(p.nuages_total_pct == r.prev.nuages_total_pct && p.nuages_bas_pct == vis::INCONNU &&
             p.aqi_eu == vis::INCONNU);
    for (int i = 0; i < 24; ++i) {
        const vis::HeureFrise &a = p.heures[i];
        const vis::HeureFrise &b = r.prev.heures[i];
        VERIFIER(a.instant_s == b.instant_s && a.temp_dix == b.temp_dix && a.code == b.code && a.jour == b.jour);
        VERIFIER(a.proba_pct == b.proba_pct && a.vent_dix_kmh == b.vent_dix_kmh &&
                 a.rafales_dix_kmh == b.rafales_dix_kmh);
        VERIFIER(a.direction_deg == b.direction_deg && a.uv_dix == b.uv_dix);
        // la pluie de l'écran actuel est au dixième de mm, celle de la frise au centième
        VERIFIER((a.pluie_cent_mm == vis::INCONNU_DIX) == (b.pluie_cent_mm == vis::INCONNU_DIX));
        VERIFIER(a.pluie_cent_mm == vis::INCONNU_DIX || ecart_abs(a.pluie_cent_mm, b.pluie_cent_mm) <= 5);
        VERIFIER(a.nuages_bas_pct == vis::INCONNU && a.lumiere_wm2 == vis::INCONNU);
        // la couverture TOTALE de chaque heure passe telle quelle (les étages, eux, restent inconnus)
        VERIFIER(a.nuages_total_pct == b.nuages_total_pct && a.nuages_total_pct != vis::INCONNU);
        VERIFIER(a.nuages_moyens_pct == vis::INCONNU && a.nuages_hauts_pct == vis::INCONNU);
    }
    for (int i = 0; i < 7; ++i) {
        const vis::JourFrise &a = p.jours[i];
        const vis::JourFrise &b = r.prev.jours[i];
        VERIFIER(a.date_s == b.date_s && a.code == b.code && a.min_dix == b.min_dix && a.max_dix == b.max_dix);
        VERIFIER(a.pluie_dix_mm == b.pluie_dix_mm && a.proba_pct == b.proba_pct &&
                 a.ensoleillement_min == b.ensoleillement_min);
        VERIFIER(a.vent_max_dix_kmh == b.vent_max_dix_kmh && a.direction_deg == b.direction_deg &&
                 a.uv_dix == b.uv_dix);
        VERIFIER(a.neige_dix_cm == b.neige_dix_cm);
    }
    VERIFIER(p.serie_pluie_cent_mm[0] == vis::INCONNU_DIX && p.serie_nuages_bas_pct[0] == vis::PCT_INCONNU);
    VERIFIER(p.proche_cent_mm_h[0] == vis::INCONNU_DIX && p.proche_source == vis::SourcePluieProche::Aucune);
    // sans nom relayé, Vigie elle-même
    previsions_depuis_meteo(r.meteo, fournisseurs::Famille::Vigie, "", p);
    VERIFIER(egal(p.source_texte, "Vigie"));
    return 0;
}

constexpr int le_repli_d_un_modele_donne_la_pluie_proche_en_intensite() {
    // Les quarts d'heure de Strasbourg [0 ; 0,1 ; 0 ; 0] mm comme s'ils venaient d'Open-Meteo : 0,1 mm en 15 min = 0,4 mm/h.
    vis::Previsions p;
    previsions_depuis_meteo(R_STRASBOURG.meteo, fournisseurs::Famille::OpenMeteo, "ignoré", p);
    VERIFIER(p.source == vis::SourcePrevisions::OpenMeteo && egal(p.source_texte, "Open-Meteo"));
    VERIFIER(p.proche_source == vis::SourcePluieProche::Modele && p.proche_pas_s == 900 && p.nb_proche == 4);
    VERIFIER(p.proche_debut_s == R_STRASBOURG.meteo.riche.quarts_debut_s);
    VERIFIER(p.proche_cent_mm_h[0] == 0 && p.proche_cent_mm_h[1] == 40 && p.proche_cent_mm_h[4] == vis::INCONNU_DIX);
    previsions_depuis_meteo(R_STRASBOURG.meteo, fournisseurs::Famille::MetNo, "", p);
    VERIFIER(p.source == vis::SourcePrevisions::MetNo && egal(p.source_texte, "MET Norway"));
    previsions_depuis_meteo(R_STRASBOURG.meteo, fournisseurs::Famille::Nws, "", p);
    VERIFIER(p.source == vis::SourcePrevisions::Nws && egal(p.source_texte, "NWS"));
    return 0;
}

constexpr int le_repli_ne_change_pas_un_inconnu_en_zero() {
    // Une météo du NWS : pas de pression ni de probabilité, pas de compléments des jours, une heure sans pluie ni vent connus.
    Meteo m;
    m.releve.recu_a_s = RECU;
    m.releve.nb_jours = 1;
    m.releve.jours[0] =
        Jour{1796770800, 3, 80, 120, 1796800000, 1796830000, INCONNU_DIX, static_cast<std::int8_t>(PROBA_INCONNUE)};
    m.riche.nuages_pct = INCONNU_ENTIER;
    m.riche.nb_heures = 1;
    m.riche.heures[0].debut_s = T0;
    m.riche.heures[0].temperature_dixiemes = 55;
    m.riche.heures[0].code_wmo = 61;
    m.riche.heures[0].precip_dixiemes_mm = INCONNU_DIX;
    m.riche.heures[0].nuages_pct = INCONNU_ENTIER; // pas de couverture : inconnue, pas 0 %
    m.riche.heures[0].proba_pct = PROBA_INCONNUE;
    m.riche.heures[0].vent_dixiemes_kmh = INCONNU_DIX;
    m.riche.heures[0].rafales_dixiemes_kmh = INCONNU_DIX;
    m.riche.heures[0].direction_deg = INCONNU_ENTIER;
    m.riche.heures[0].uv_dixiemes = INCONNU_DIX;
    m.riche.heures[0].jour = false;
    vis::Previsions p;
    previsions_depuis_meteo(m, fournisseurs::Famille::Nws, "", p);
    const vis::HeureFrise &h = p.heures[0];
    VERIFIER(p.nb_heures == 1 && h.temp_dix == 55 && h.code == 61 && h.jour == 0);
    VERIFIER(h.pluie_cent_mm == vis::INCONNU_DIX && h.proba_pct == vis::INCONNU && h.vent_dix_kmh == vis::INCONNU_DIX);
    VERIFIER(h.rafales_dix_kmh == vis::INCONNU_DIX && h.direction_deg == vis::INCONNU && h.uv_dix == vis::INCONNU_DIX);
    VERIFIER(h.nuages_total_pct == vis::INCONNU);
    const vis::JourFrise &j = p.jours[0];
    VERIFIER(p.nb_jours == 1 && j.code == 3 && j.min_dix == 80 && j.max_dix == 120);
    VERIFIER(j.uv_dix == vis::INCONNU_DIX && j.proba_pct == vis::INCONNU);
    // pas de compléments des jours : ni pluie, ni soleil, ni vent du jour, ni neige (et pas 0)
    VERIFIER(j.pluie_dix_mm == vis::INCONNU_DIX && j.ensoleillement_min == vis::INCONNU &&
             j.vent_max_dix_kmh == vis::INCONNU_DIX);
    VERIFIER(j.direction_deg == vis::INCONNU && j.neige_dix_cm == vis::INCONNU_DIX);
    VERIFIER(p.nuages_total_pct == vis::INCONNU && p.nb_proche == 0 &&
             p.proche_source == vis::SourcePluieProche::Aucune);
    return 0;
}

constexpr int le_repli_garde_la_couverture_totale_de_chaque_heure() {
    // Une météo de modèle (Open-Meteo, MET Norway, NWS) ne donne que la couverture totale, par heure : un 0 est une mesure, une
    // couverture que la source ne donne pas reste inconnue (jamais un ciel dégagé de 0 %).
    Meteo m;
    m.releve.recu_a_s = RECU;
    m.riche.nuages_pct = 50;
    m.riche.nb_heures = 4;
    const int couvertures[4] = {0, 37, 100, INCONNU_ENTIER};
    for (int i = 0; i < 4; ++i) {
        m.riche.heures[i].debut_s = T0 + i * 3600;
        m.riche.heures[i].nuages_pct = static_cast<std::int16_t>(couvertures[i]);
    }
    for (const fournisseurs::Famille origine : {fournisseurs::Famille::OpenMeteo, fournisseurs::Famille::MetNo,
                                                fournisseurs::Famille::Nws, fournisseurs::Famille::Vigie}) {
        vis::Previsions p;
        previsions_depuis_meteo(m, origine, "", p);
        VERIFIER(p.nb_heures == 4);
        VERIFIER(p.heures[0].nuages_total_pct == 0 && p.heures[1].nuages_total_pct == 37);
        VERIFIER(p.heures[2].nuages_total_pct == 100 && p.heures[3].nuages_total_pct == vis::INCONNU);
        for (int i = 0; i < 4; ++i) {
            VERIFIER(p.heures[i].nuages_bas_pct == vis::INCONNU && p.heures[i].nuages_moyens_pct == vis::INCONNU &&
                     p.heures[i].nuages_hauts_pct == vis::INCONNU);
        }
        VERIFIER(p.heures[4].nuages_total_pct == vis::INCONNU); // une heure qui n'existe pas : rien
        // et la page « 72 heures » en fait UNE couche, jamais des étages
        const heure::Fuseau f = heure::fuseau_fixe(3600);
        ciel72::Ciel c;
        ciel72::composer(ciel72::Entrees{&p, &f, 4775000, -337000}, c);
        VERIFIER(c.nb == 4 && c.couche_connue && !c.nuages_connus);
        VERIFIER(c.h[0].couche == 0 && c.h[1].couche == 37 && c.h[2].couche == 100 && c.h[3].couche == -1);
    }
    return 0;
}

constexpr int un_nom_relaye_trop_long_est_coupe_sur_un_caractere() {
    // 46 « a » puis « é » (2 octets) : 48 octets, un de trop pour 47 + le zéro final ; le « é » n'est pas coupé en deux.
    char nom[49] = {};
    for (int i = 0; i < 46; ++i)
        nom[i] = 'a';
    nom[46] = static_cast<char>(0xC3);
    nom[47] = static_cast<char>(0xA9);
    vis::Previsions p;
    previsions_depuis_meteo(R_OSLO.meteo, fournisseurs::Famille::Vigie, sv(nom, 48), p);
    VERIFIER(p.source_texte[45] == 'a' && p.source_texte[46] == '\0');
    nom[46] = 'b';
    nom[47] = '\0';
    previsions_depuis_meteo(R_OSLO.meteo, fournisseurs::Famille::Vigie, sv(nom, 47), p);
    VERIFIER(p.source_texte[46] == 'b' && p.source_texte[47] == '\0'); // 47 octets : tout tient
    return 0;
}

// ---- requête et rythme ----------------------------------------------------------------------------------------------------------

constexpr int requete_lorient() {
    char s[vp::TAILLE_REQUETE_MAX] = {};
    const std::size_t n = vp::construire_requete("https://vigie.auxfilsdesidees.fr", 4774800, -336600, s, sizeof s);
    constexpr sv ATTENDU = "https://vigie.auxfilsdesidees.fr/v1/point?lat=47.75&lon=-3.35&cell=0.05&compact=false";
    VERIFIER(n == ATTENDU.size() && egal(s, ATTENDU));
    // la position part au nœud de 0,05 ° de la prévision, avec `cell` (ADR-0047)
    VERIFIER(vp::construire_requete("https://v.fr", -3492850, 13860070, s, sizeof s) > 0);
    VERIFIER(egal(s, "https://v.fr/v1/point?lat=-34.95&lon=138.60&cell=0.05&compact=false"));
    return 0;
}

constexpr int requete_refusee() {
    char s[vp::TAILLE_REQUETE_MAX] = {};
    VERIFIER(vp::construire_requete("", 100, 100, s, sizeof s) == 0);
    VERIFIER(vp::construire_requete("https://v.fr", 9000001, 0, s, sizeof s) == 0);
    VERIFIER(vp::construire_requete("https://v.fr", 0, -18000001, s, sizeof s) == 0);
    VERIFIER(vp::construire_requete("https://v.fr", 0, 0, s, 20) == 0);
    VERIFIER(vp::construire_requete("https://v.fr", 0, 0, nullptr, 100) == 0);
    VERIFIER(vp::construire_requete("https://v.fr", -9000000, -18000000, s, sizeof s) > 0);
    // l'adresse la plus longue et les coordonnées les plus longues tiennent dans TAILLE_REQUETE_MAX
    char longue[ecran::vigie::ADRESSE_MAX + 1] = {};
    for (std::size_t i = 0; i < ecran::vigie::ADRESSE_MAX; ++i)
        longue[i] = 'a';
    VERIFIER(vp::construire_requete(sv(longue, ecran::vigie::ADRESSE_MAX), -9000000, -18000000, s, sizeof s) ==
             vp::TAILLE_REQUETE_MAX - 1);
    return 0;
}

constexpr int le_rythme_respecte_l_instance_publique() {
    VERIFIER(vp::delai_avant_essai_s(0, false, 0) == 600);
    VERIFIER(vp::delai_avant_essai_s(0, false, 255) == 660); // un dixième d'aléa au plus
    VERIFIER(vp::delai_avant_essai_s(1, false, 0) == 300);
    VERIFIER(vp::delai_avant_essai_s(2, false, 0) == 600);
    VERIFIER(vp::delai_avant_essai_s(3, false, 0) == 1200);
    VERIFIER(vp::delai_avant_essai_s(4, false, 0) == 1800);
    VERIFIER(vp::delai_avant_essai_s(1000000, false, 0) == 1800);
    VERIFIER(vp::delai_avant_essai_s(1, true, 0) == 1800); // HTTP 429 ou 503 : une demi-heure au moins
    VERIFIER(vp::delai_avant_essai_s(1, true, 255) == 1980);
    // jamais plus vite que le `max-age` de 450 s de la réponse, ni plus de 10 requêtes par minute
    for (int e = 0; e < 8; ++e)
        VERIFIER(vp::delai_avant_essai_s(e, false, 0) >= 300 && (e > 0 || vp::delai_avant_essai_s(e, false, 0) > 450));
    return 0;
}

constexpr int la_memoire_de_travail_reste_petite() {
    VERIFIER(sizeof(vp::Travail) < 4 * 1024);
    VERIFIER(sizeof(vis::Previsions) <
             12 * 1024);                 // le contrat : les pas d'AROME-PI et les codes tiennent dans la même place
    VERIFIER(sizeof(vp::Lecture) < 360); // 14 diagnostics de 24 octets sur le PC (la Lune comprise), en PSRAM
    return 0;
}

// ---- AROME-PI : les pas de 15 minutes (`short_term`, France seulement ; ADR-0037) ------------------------------------------------

constexpr int lorient_et_strasbourg_ont_les_pas_d_arome_pi() {
    // Lorient (10/12/2026, 12:29 UTC) : 19 pas ; `time_utc` est la FIN du pas, le premier se termine à 12:30 : le début est une fois moins.
    const vis::Previsions &p = R_LORIENT.prev;
    VERIFIER(R_LORIENT.lecture.diag_aromepi.ok() && p.nb_aromepi == 19 && p.aromepi_pas_s == 900);
    VERIFIER(p.aromepi_debut_s == 1796905800 - 900);
    VERIFIER(p.aromepi[0].rafales_kmh == 49 && p.aromepi[0].visibilite_m == 20000 && p.aromepi[0].grele_dix_kg_m2 == 0);
    // « none » et 0,0 mm sont des mesures : Aucun et 0, pas des inconnus
    VERIFIER(p.aromepi[0].genre == vis::GenreAromePi::Aucun && p.aromepi[0].pluie_cent_mm == 0);
    int rafale_max = 0;
    int visibilite_min = 1 << 30;
    for (int i = 0; i < p.nb_aromepi; ++i) {
        VERIFIER(p.aromepi[i].genre == vis::GenreAromePi::Aucun); // rien ne tombe à Lorient ce jour-là
        rafale_max = p.aromepi[i].rafales_kmh > rafale_max ? p.aromepi[i].rafales_kmh : rafale_max;
        visibilite_min = p.aromepi[i].visibilite_m < visibilite_min ? p.aromepi[i].visibilite_m : visibilite_min;
    }
    VERIFIER(rafale_max == 57 && visibilite_min == 8257);
    VERIFIER(p.aromepi[19].genre == vis::GenreAromePi::Inconnu && p.aromepi[19].visibilite_m == vis::INCONNU);
    // Strasbourg : 22 pas, il pleut puis bruine puis pleut ; 0,1 kg/m² de grêle n'est pas de la grêle (le seuil est 8)
    const vis::Previsions &s = R_STRASBOURG.prev;
    VERIFIER(R_STRASBOURG.lecture.diag_aromepi.ok() && s.nb_aromepi == 22 && s.aromepi_debut_s == 1796834700 - 900);
    VERIFIER(s.aromepi[0].genre == vis::GenreAromePi::Pluie && s.aromepi[0].pluie_cent_mm == 8);
    VERIFIER(s.aromepi[0].grele_dix_kg_m2 == 1 && s.aromepi[0].rafales_kmh == 26);
    VERIFIER(s.aromepi[1].genre == vis::GenreAromePi::Bruine && s.aromepi[1].pluie_cent_mm == 6);
    VERIFIER(s.aromepi[3].genre == vis::GenreAromePi::Pluie && s.aromepi[3].pluie_cent_mm == 26);
    VERIFIER(s.aromepi[21].genre == vis::GenreAromePi::Pluie && s.aromepi[21].pluie_cent_mm == 5);
    // hors de France `short_term` est nul : aucun pas, et le reste de la lecture n'en souffre pas
    for (const Resultat *r : {&R_OSLO, &R_ADELAIDE, &R_FORT_DE_FRANCE}) {
        VERIFIER(r->lecture.diag_aromepi.erreur == Erreur::ChampAbsent && r->lecture.ok());
        VERIFIER(r->prev.nb_aromepi == 0 && r->prev.aromepi_pas_s == 0 && r->prev.aromepi_debut_s == 0);
        VERIFIER(r->prev.aromepi[0].genre == vis::GenreAromePi::Inconnu &&
                 r->prev.aromepi[0].visibilite_m == vis::INCONNU);
    }
    return 0;
}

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

// ---- le type de temps de chaque heure (`serie_code`, ADR-0037) ---------------------------------------------------------------

// Le jour local (rang dans `jours`) de l'instant t : celui dont [date_s, date_s du suivant) le contient, -1 si aucun.
constexpr int jour_de(const vis::Previsions &p, long long t) {
    for (int j = 0; j < p.nb_jours; ++j) {
        const long long fin = j + 1 < p.nb_jours ? p.jours[j + 1].date_s : p.jours[j].date_s + 25 * 3600;
        if (t >= p.jours[j].date_s && t < fin)
            return j;
    }
    return -1;
}

constexpr int sans_code_hourly_le_code_est_celui_de_chaque_heure_puis_celui_du_jour() {
    // Les cinq captures sont d'une Vigie qui ne donne pas encore `code_hourly` : le repli de 72 heures de `hourly`, puis le code du jour.
    for (const Resultat *r : {&R_LORIENT, &R_STRASBOURG, &R_OSLO, &R_ADELAIDE, &R_FORT_DE_FRANCE}) {
        const vis::Previsions &p = r->prev;
        VERIFIER(r->lecture.diag_code_14j.erreur == Erreur::ChampAbsent && r->lecture.ok());
        VERIFIER(p.serie_code_source == vis::SourceSerieCode::HeuresPuisJour);
        VERIFIER(p.serie_code_debut_s == p.serie_debut_s && p.serie_code_debut_s == p.heures[0].instant_s);
        VERIFIER(p.serie_code_horaire_nb ==
                 p.nb_heures); // le code est celui de l'heure aussi loin que `hourly` va, pas plus
        VERIFIER(p.serie_code_nb > p.serie_code_horaire_nb && p.serie_code_nb <= vis::PREV_SERIE_MAX);
        for (int k = 0; k < p.nb_heures; ++k)
            VERIFIER(p.serie_code[k] == (p.heures[k].code == vis::INCONNU ? vis::CODE_INCONNU : p.heures[k].code));
        for (int i = p.nb_heures; i < p.serie_code_nb; ++i) {
            const int j = jour_de(p, p.serie_code_debut_s + 3600LL * i);
            VERIFIER(j >= 0 &&
                     p.serie_code[i] == p.jours[j].code); // une heure plus loin : le code de son jour, rien d'autre
        }
        for (int i = p.serie_code_nb; i < vis::PREV_SERIE_MAX; ++i)
            VERIFIER(p.serie_code[i] == vis::CODE_INCONNU); // et le reste est inconnu, jamais 0 (ciel clair)
    }
    // Lorient : 72 heures, puis les heures des 4e à 14e jours jusqu'à la fin du 14e jour local (23 h UTC le 23/12)
    VERIFIER(R_LORIENT.prev.nb_heures == 72 && R_LORIENT.prev.serie_code_nb == 323);
    VERIFIER(R_LORIENT.prev.serie_code[72] == 51 && R_LORIENT.prev.serie_code[71] == R_LORIENT.prev.heures[71].code);
    // Fort-de-France : la dernière des 39 heures n'a pas de code (valeur de l'heure nulle) : INCONNU, et le code du jour ne la remplace
    // pas (elle est dans les heures de `hourly`)
    const vis::Previsions &f = R_FORT_DE_FRANCE.prev;
    VERIFIER(f.nb_heures == 39 && f.heures[38].code == vis::INCONNU && f.serie_code[38] == vis::CODE_INCONNU);
    VERIFIER(f.serie_code[37] != vis::CODE_INCONNU && f.serie_code_horaire_nb == 39);
    return 0;
}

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

// Une vraie réponse (Lorient, 10/12/2026) dans laquelle on glisse un `code_hourly` FABRIQUÉ : vigie-api ne le donne pas encore (sa PR est
// en cours) et les captures n'en ont pas. Seul ce champ est inventé ; tout le reste est la réponse réelle, octet pour octet.
constexpr int code_fabrique(int i) { return i < 72 ? (i % 5 == 0 ? 61 : 3) : (((i - 72) / 3) % 2 == 0 ? 51 : 3); }

constexpr int code_hourly_est_lu_dans_une_vraie_reponse() {
    Texte<70000> g;
    g += R"({"code_hourly":{"start_utc":1796904000,"interval_minutes":60,"code":[)";
    for (int i = 0; i < 336; ++i) {
        if (i > 0)
            g += ",";
        if (i == 100 || i == 335)
            g += "null";
        else
            entier(g, code_fabrique(i));
    }
    g += "]},";
    g += J_LORIENT.vue().substr(1);
    VERIFIER(!g.trop);
    const Resultat r = lire(g.vue(), LIEUX[I_LORIENT]);
    const vis::Previsions &p = r.prev;
    VERIFIER(r.lecture.ok() && r.lecture.diag_code_14j.ok() && r.lecture.diag_temp_14j.ok());
    VERIFIER(p.serie_code_source == vis::SourceSerieCode::CodeHourly);
    VERIFIER(p.serie_debut_s == 1796904000 && p.serie_code_debut_s == p.serie_debut_s && p.nb_serie == 336);
    VERIFIER(p.serie_code_nb == 335 &&
             p.serie_code_horaire_nb == 72); // la 336e heure est nulle ; horaire jusqu'à +72 h
    for (int i = 0; i < 335; ++i)
        VERIFIER(p.serie_code[i] == (i == 100 ? vis::CODE_INCONNU : code_fabrique(i)));
    VERIFIER(p.serie_code[335] == vis::CODE_INCONNU);
    // il l'emporte sur le code de `hourly` (3 à l'heure 0) ; la réponse réelle est lue comme avant pour le reste
    VERIFIER(p.heures[0].code == 3 && p.serie_code[0] == 61);
    VERIFIER(p.serie_temp_dix[0] == 137 && p.nb_aromepi == 19);
    // le grain : au-delà de +72 h, les pas voisins se répètent par 3 h, et `grain_source_h` le dit
    VERIFIER(vis::grain_source_h(72) == 3 && p.serie_code[72] == p.serie_code[74] &&
             p.serie_code[72] != p.serie_code[75]);
    return 0;
}

// ---- le grain réel des sources, vu dans les captures (ADR-0037) -------------------------------------------------------------

constexpr bool plateau(const vis::Previsions &p, int debut, int n) {
    for (int i = 1; i < n; ++i)
        if (p.serie_pluie_cent_mm[debut + i] != p.serie_pluie_cent_mm[debut])
            return false;
    return true;
}
// Un bloc de `pas` heures aligné sur des heures UTC multiples de `pas` (la pluie des modèles est répartie par blocs alignés sur 0, 3, 6, 12,
// 18 h UTC).
constexpr bool aligne(const vis::Previsions &p, int i, int pas) { return ((p.serie_debut_s / 3600 + i) % pas) == 0; }

constexpr int le_grain_reel_se_voit_dans_les_captures() {
    // la règle
    VERIFIER(vis::grain_source_h(0) == 1 && vis::grain_source_h(71) == 1 && vis::grain_source_h(72) == 3);
    VERIFIER(vis::grain_source_h(143) == 3 && vis::grain_source_h(144) == 6 && vis::grain_source_h(335) == 6);
    VERIFIER(vis::grain_source_h(-3) == 1);
    // Mesuré le 10/12/2026 sur la pluie (`rain_hourly`, centièmes de mm) de trois captures (Lorient et Strasbourg : Météo-France puis
    // Open-Meteo ; Oslo : Open-Meteo) : Adélaïde (sec) et Fort-de-France (38 heures) ne permettent aucune conclusion.
    for (const Resultat *r : {&R_LORIENT, &R_STRASBOURG, &R_OSLO}) {
        const vis::Previsions &p = r->prev;
        // 1) au-delà de +144 h : plateaux de 6 h alignés sur 0, 6, 12, 18 h UTC, chaque valeur répétée sur ses six heures
        int plateaux_non_nuls = 0;
        for (int i = vis::GRAIN_3H_JUSQU_A_H; i + 6 <= 330; ++i) {
            if (!aligne(p, i, 6))
                continue;
            VERIFIER(plateau(p, i, 6));
            plateaux_non_nuls += p.serie_pluie_cent_mm[i] > 0 ? 1 : 0;
        }
        VERIFIER(plateaux_non_nuls >= 8); // et ce n'est pas un résultat vide : il pleut dans la plupart
        // 2) avant +72 h : une valeur change à l'intérieur d'un bloc de 3 h aligné (Strasbourg, Lorient ; Oslo est sec au début)
        bool horaire_vu = false;
        for (int i = 0; i + 3 <= vis::GRAIN_1H_JUSQU_A_H && !horaire_vu; ++i)
            horaire_vu = aligne(p, i, 3) && !plateau(p, i, 3);
        VERIFIER(horaire_vu || r == &R_OSLO);
    }
    // 3) entre +72 h et +132 h : par pas de 3 h seulement (Lorient et Strasbourg) : deux moitiés de 3 h d'un bloc de 6 h aligné diffèrent
    for (const Resultat *r : {&R_LORIENT, &R_STRASBOURG}) {
        const vis::Previsions &p = r->prev;
        bool trois_heures_vu = false;
        for (int i = vis::GRAIN_1H_JUSQU_A_H; i + 6 <= 132; ++i)
            trois_heures_vu = trois_heures_vu || (aligne(p, i, 6) && plateau(p, i, 3) && plateau(p, i + 3, 3) &&
                                                  p.serie_pluie_cent_mm[i] != p.serie_pluie_cent_mm[i + 3]);
        VERIFIER(trois_heures_vu);
    }
    return 0;
}

// ---- le vent de chaque jour et la Lune (vigie-api#277 et #279, 13/12/2026) -------------------------------------------------

constexpr int biarritz_a_le_vent_et_la_rafale_de_chaque_jour() {
    const vis::Previsions &p = R_BIARRITZ.prev;
    VERIFIER(p.nb_jours == 14);
    // les 14 jours ont la direction et la rafale que Vigie donne, même au-delà des 72 heures de `hourly`
    for (int i = 0; i < p.nb_jours; ++i)
        VERIFIER(p.jours[i].direction_deg >= 0 && p.jours[i].direction_deg < 360 && p.jours[i].rafales_max_dix_kmh > 0);
    VERIFIER(p.jours[2].direction_deg == 98 && p.jours[2].rafales_max_dix_kmh == 234);   // lu tel quel, pas recalculé
    VERIFIER(p.jours[6].direction_deg == 241 && p.jours[6].rafales_max_dix_kmh == 1300); // la tempête du samedi
    // une Vigie plus ancienne : la rafale du jour reste inconnue, la direction vient des heures
    for (const Resultat *r : {&R_LORIENT, &R_STRASBOURG, &R_OSLO, &R_ADELAIDE, &R_FORT_DE_FRANCE})
        for (int i = 0; i < r->prev.nb_jours; ++i)
            VERIFIER(r->prev.jours[i].rafales_max_dix_kmh == vis::INCONNU_DIX);
    return 0;
}

constexpr int biarritz_a_les_passages_de_la_lune() {
    const vis::Previsions &p = R_BIARRITZ.prev;
    VERIFIER(R_BIARRITZ.lecture.diag_lune.ok() && p.nb_lune == 16);
    const vis::PassageLune &l = p.lune[0];
    VERIFIER(l.lever_s == 1797070503 && l.culmination_s == 1797086931 && l.coucher_s == 1797103746);
    VERIFIER(l.hauteur_dix_deg == 235 && l.eclairee_pm == 111 && l.croissante && l.limbe_deg == 99);
    for (int i = 0; i < p.nb_lune; ++i) {
        VERIFIER(p.lune[i].lever_s < p.lune[i].culmination_s && p.lune[i].culmination_s < p.lune[i].coucher_s);
        VERIFIER(i == 0 || p.lune[i].culmination_s > p.lune[i - 1].culmination_s);
    }
    // les captures d'avant vigie-api#279 n'ont pas de Lune : rien, et les autres sections restent lues
    for (const Resultat *r : {&R_LORIENT, &R_STRASBOURG, &R_OSLO, &R_ADELAIDE, &R_FORT_DE_FRANCE})
        VERIFIER(r->prev.nb_lune == 0 && r->lecture.diag_lune.erreur == Erreur::ChampAbsent && r->lecture.ok());
    return 0;
}

// La seule capture qui a le code de chaque heure (`code_hourly`, vigie-api du 10/12/2026) : il est lu tel quel, au-delà de `hourly`.
constexpr int biarritz_a_le_code_de_chaque_heure() {
    const vis::Previsions &p = R_BIARRITZ.prev;
    VERIFIER(R_BIARRITZ.lecture.diag_code_14j.ok());
    VERIFIER(p.serie_code_source == vis::SourceSerieCode::CodeHourly && p.serie_code_nb > p.nb_heures);
    return 0;
}

constexpr sv LUNE_DEBUT = R"({"passes":[)";
constexpr sv PASSE_0 = R"({"rise_utc":1796790000,"transit_utc":1796810000,"set_utc":1796830000,"altitude_deg":30.5,)"
                       R"("illuminated":0.5,"waxing":true,"bright_limb_deg":95})";

constexpr Resultat lire_lune(sv lune) {
    Morceaux m;
    m.lune = lune;
    return lire_mini(m);
}

constexpr int la_lune_se_lit_et_saute_ce_qui_ne_se_dessine_pas() {
    Texte<2048> t;
    t += LUNE_DEBUT;
    t += PASSE_0;
    // une Lune qui ne se couche pas (au-delà du cercle polaire) : sautée, pas refusée
    t += R"(,{"rise_utc":1796880000,"transit_utc":1796900000,"set_utc":null,"altitude_deg":12.0,"illuminated":0.6,)"
         R"("waxing":true,"bright_limb_deg":100})";
    // sans côté éclairé : celui d'une décroissante vue du nord (à gauche)
    t += R"(,{"rise_utc":1796970000,"transit_utc":1796990000,"set_utc":1797010000,"altitude_deg":20.0,)"
         R"("illuminated":0.7,"waxing":false})";
    t += "]}";
    const Resultat r = lire_lune(t.vue());
    VERIFIER(r.lecture.ok() && r.lecture.diag_lune.ok() && r.prev.nb_lune == 2);
    VERIFIER(r.prev.lune[0].eclairee_pm == 500 && r.prev.lune[0].hauteur_dix_deg == 305 &&
             r.prev.lune[0].limbe_deg == 95);
    VERIFIER(r.prev.lune[1].culmination_s == 1796990000 && !r.prev.lune[1].croissante &&
             r.prev.lune[1].limbe_deg == 270);
    // la même au sud de l'équateur : à droite
    Morceaux m;
    m.lune = t.vue();
    const Doc d = fabriquer(m);
    const Resultat sud = lire(d.vue(), RECU, -LAT, LON, "Europe/Paris");
    VERIFIER(sud.prev.nb_lune == 2 && sud.prev.lune[1].limbe_deg == 90 && sud.prev.lune[0].limbe_deg == 95);
    return 0;
}

// L'orage d'AROME (`storms.hours`, la carte Vigie de Home Assistant : `stormByHour`, vigie-api#401) : heure par heure depuis la
// première, son niveau par son mot ; une heure sans fin ronde ou sans nombre d'éclairs n'est pas couverte (-1), comme une heure absente.
constexpr int l_orage_d_arome_se_lit_heure_par_heure() {
    Morceaux m;
    m.orage =
        R"({"source_model":"arome","hours":[)"
        R"({"to_utc":1796806800,"lightning_per_100km2":0.0,"level":"none"},)"     // T0 + 1 h : [T0, T0 + 1 h)
        R"({"to_utc":1796810400,"lightning_per_100km2":0.2,"level":"possible"},)" // [T0 + 1 h, + 2 h)
        R"({"to_utc":1796814000,"lightning_per_100km2":1.5,"level":"likely"},)"   // [T0 + 2 h, + 3 h)
        R"({"to_utc":1796821200,"lightning_per_100km2":6.0,"level":"strong"},)"   // [T0 + 4 h, + 5 h) ; [+ 3 h) absente
        R"({"to_utc":1796824800,"lightning_per_100km2":null,"level":"strong"},)" // sans nombre d'éclairs : non couverte
        R"({"to_utc":1796826600,"lightning_per_100km2":9.0,"level":"strong"},)"  // pas une heure ronde : sautée
        R"({"to_utc":1796828400,"lightning_per_100km2":0.5,"level":"hail"},)"    // un autre mot : aucun
        R"({"to_utc":1796803200,"lightning_per_100km2":3.0,"level":"likely"},)"  // avant la première : sautée
        R"({"to_utc":1796979600,"lightning_per_100km2":3.0,"level":"likely"},)"  // [T0 + 48 h, + 49 h) : la 49e, sautée
        R"({"to_utc":1796983200,"lightning_per_100km2":3.0,"level":"likely"}]})"; // au-delà de 48 heures : sautée
    const Resultat r = lire_mini(m);
    VERIFIER(r.lecture.ok() && r.prev.orage_debut_s == T0 && r.prev.nb_orage == 7);
    const int attendu[7] = {0, 1, 2, -1, 3, -1, 0};
    for (int i = 0; i < 7; ++i) {
        VERIFIER(r.prev.orage_niveau[i] == attendu[i]);
    }
    VERIFIER(r.prev.orage_niveau[7] == -1 && r.prev.orage_niveau[vis::PREV_ORAGE_MAX - 1] == -1);
    // D'une autre forme : aucune heure (l'orage vient alors du code), et la lecture de la réponse n'échoue pas.
    Morceaux faux;
    faux.orage = R"({"hours":{}})";
    const Resultat rf = lire_mini(faux);
    VERIFIER(rf.lecture.ok() && rf.prev.nb_orage == 0 && rf.prev.orage_niveau[0] == -1);
    // Les autres formes, sur la seule section (une lecture complète par forme coûte une demi-minute de compilation en CI) ;
    // les prévisions gardent le reste d'une lecture précédente, que la section doit effacer. Sans `storms` : `une_reponse_minimale`.
    for (sv autre : {sv(R"({"storms":[]})"), sv(R"({"storms":{"hours":[{"level":"strong"}]}})"),
                     sv(R"({"storms":null})"), sv("{}")}) {
        vis::Previsions p{};
        p.nb_orage = 3;
        p.orage_debut_s = T0;
        p.orage_niveau[0] = 2;
        vp::detail::lire_orage(json::lire(autre).valeur, p);
        VERIFIER(p.nb_orage == 0 && p.orage_debut_s == 0 && p.orage_niveau[0] == -1);
    }
    return 0;
}

// « Il pleut » mesuré (`rain_nowcast.wet_now`, ADR 0100 de vigie-api ; ADR-0046) : le radar qui voit la pluie au lieu fait dire « Il
// pleut » même si le pas en cours de la prévision est sec ; le radar qui voit un ciel sec ne le fait pas dire, même si le pas pleut.
constexpr int la_pluie_mesuree_par_le_radar_passe_devant_le_pas_en_cours() {
    Morceaux m;
    m.proche = R"({"interval_minutes":15,"horizon_minutes":60,"start_utc":1796806500,"mm_per_step":[0.0,0.0,0.0,0.0],)"
               R"("rate_5m_mm_h":null,"wet_now":true,"wet_now_source":"radar","radar_utc":1796806500,"radar_mm_h":0.0,)"
               R"("radar_near_mm_h":1.2})";
    const Resultat r = lire_mini(m);
    VERIFIER(r.lecture.ok() && r.lecture.diag_proche.ok());
    VERIFIER(r.prev.pluie_mesuree == 1 && r.prev.radar_s == 1796806500 &&
             r.prev.radar_cent_mm_h == 120);                            // nul au lieu : à 1 km
    VERIFIER(r.prev.nb_proche == 4 && r.prev.proche_cent_mm_h[0] == 0); // le pas en cours est sec
    const fr::PluieHeure il_pleut =
        fr::pluie_de_l_heure(r.prev.proche_cent_mm_h, r.prev.nb_proche, r.prev.proche_debut_s, r.prev.proche_pas_s,
                             RECU, fr::mesure_de(r.prev, RECU));
    VERIFIER(il_pleut.genre == fr::Genre::EnCours && il_pleut.force == fr::Force::Faible &&
             il_pleut.force_connue); // « Il pleut »
    // Le radar voit un ciel sec : le pas en cours ne pleut pas, même si la prévision dit 2 mm/h.
    m.proche =
        R"({"interval_minutes":15,"horizon_minutes":60,"start_utc":1796806500,"mm_per_step":[0.5,0.0,0.0,0.0],)"
        R"("rate_5m_mm_h":null,"wet_now":false,"wet_now_source":"radar","radar_utc":1796806500,"radar_mm_h":0.0})";
    const Resultat s = lire_mini(m);
    VERIFIER(s.prev.pluie_mesuree == 0 && s.prev.proche_cent_mm_h[0] == 200);
    const fr::PluieHeure sec = fr::pluie_de_l_heure(s.prev.proche_cent_mm_h, s.prev.nb_proche, s.prev.proche_debut_s,
                                                    s.prev.proche_pas_s, RECU, fr::mesure_de(s.prev, RECU));
    VERIFIER(sec.genre == fr::Genre::Rien);
    // Pas de mesure : une autre source, une forme fausse, une image sans heure, ou rien (une Vigie plus ancienne :
    // `une_reponse_minimale`). Une autre source dans une réponse entière : la lecture n'échoue pas.
    constexpr sv PROCHE_SANS_MESURE =
        R"({"interval_minutes":15,"start_utc":1796806500,"mm_per_step":[0.0,0.0,0.0,0.0],"rate_5m_mm_h":null,)";
    Texte<320> modele;
    modele += PROCHE_SANS_MESURE;
    modele += R"("wet_now":true,"wet_now_source":"model","radar_utc":1796806500,"radar_mm_h":1.0})";
    Morceaux x;
    x.proche = modele.vue();
    const Resultat rx = lire_mini(x);
    VERIFIER(rx.lecture.ok() && rx.prev.pluie_mesuree == -1 && rx.prev.radar_cent_mm_h == vis::INCONNU_DIX);
    // Toutes les formes, sur la seule section (une lecture complète par forme coûte une demi-minute de compilation en CI) ; les
    // prévisions gardent la mesure d'une lecture précédente, que la section doit effacer.
    for (sv autre :
         {sv(R"("wet_now":true,"wet_now_source":"model","radar_utc":1796806500})"),
          sv(R"("wet_now":"yes","wet_now_source":"radar","radar_utc":1796806500})"),
          sv(R"("wet_now":true,"wet_now_source":"radar"})"),
          sv(R"("wet_now":true,"wet_now_source":"radar","radar_utc":"1796806500"})"), sv(R"("horizon":60})")}) {
        Texte<320> doc;
        doc += R"({"rain_nowcast":)";
        doc += PROCHE_SANS_MESURE;
        doc += autre;
        doc += "}";
        vis::Previsions p{};
        p.pluie_mesuree = 1;
        p.radar_s = 1796806500;
        p.radar_cent_mm_h = 120;
        vp::detail::lire_mesure(json::lire(doc.vue()).valeur, p);
        VERIFIER(p.pluie_mesuree == -1 && p.radar_s == 0 && p.radar_cent_mm_h == vis::INCONNU_DIX);
    }
    return 0;
}

constexpr int une_lune_mal_formee_vide_sa_section_seulement() {
    const auto refuse = [](sv lune, Erreur attendue) {
        const Resultat r = lire_lune(lune);
        if (!r.lecture.ok() || r.lecture.diag_lune.erreur != attendue || r.prev.nb_lune != 0)
            return false;
        for (const vis::PassageLune &l : r.prev.lune)
            if (l.culmination_s != 0 || l.eclairee_pm != 0)
                return false;
        return r.lecture.diag_pluie_14j.ok() && r.lecture.diag_frise_jours.ok();
    };
    Texte<2048> eclat; // une part éclairée de 1,2
    eclat += LUNE_DEBUT;
    eclat += PASSE_0;
    eclat +=
        R"(,{"rise_utc":1796880000,"transit_utc":1796900000,"set_utc":1796920000,"illuminated":1.2,"waxing":true})";
    eclat += "]}";
    VERIFIER(refuse(eclat.vue(), Erreur::HorsPlage));
    Texte<2048> ordre; // deux passages dans le désordre
    ordre += LUNE_DEBUT;
    ordre += PASSE_0;
    ordre +=
        R"(,{"rise_utc":1796700000,"transit_utc":1796720000,"set_utc":1796740000,"illuminated":0.4,"waxing":true})";
    ordre += "]}";
    VERIFIER(refuse(ordre.vue(), Erreur::TableauxIncoherents));
    VERIFIER(refuse(R"({"passes":[{"transit_utc":"midi","illuminated":0.4}]})", Erreur::MauvaisType));
    VERIFIER(refuse(R"({"passes":{}})", Erreur::MauvaisType));
    // un jour : la direction de 360 est le nord (0) ; une direction de 400 refuse les jours
    Morceaux m;
    m.jours =
        R"([{"date":"2026-12-09","code":3,"tmin":8.0,"tmax":13.5,"wind_max":30.0,"wind_deg":360,"gust_max":55.4}])";
    const Resultat r = lire_mini(m);
    VERIFIER(r.lecture.diag_frise_jours.ok() && r.prev.jours[0].direction_deg == 0 &&
             r.prev.jours[0].rafales_max_dix_kmh == 554);
    m.jours = R"([{"date":"2026-12-09","code":3,"tmin":8.0,"tmax":13.5,"wind_deg":400}])";
    VERIFIER(lire_mini(m).lecture.diag_frise_jours.erreur == Erreur::HorsPlage);
    return 0;
}

#define LISTE(X)                                                                                                       \
    X(lorient_identique_a_python)                                                                                      \
    X(strasbourg_identique_a_python)                                                                                   \
    X(oslo_identique_a_python)                                                                                         \
    X(adelaide_identique_a_python)                                                                                     \
    X(fort_de_france_identique_a_python)                                                                               \
    X(biarritz_identique_a_python)                                                                                     \
    X(biarritz_a_le_vent_et_la_rafale_de_chaque_jour)                                                                  \
    X(biarritz_a_les_passages_de_la_lune)                                                                              \
    X(biarritz_a_le_code_de_chaque_heure)                                                                              \
    X(la_lune_se_lit_et_saute_ce_qui_ne_se_dessine_pas)                                                                \
    X(une_lune_mal_formee_vide_sa_section_seulement)                                                                   \
    X(l_orage_d_arome_se_lit_heure_par_heure)                                                                          \
    X(la_pluie_mesuree_par_le_radar_passe_devant_le_pas_en_cours)                                                      \
    X(le_credit_est_celui_que_vigie_donne)                                                                             \
    X(ce_que_vigie_ne_donne_pas_reste_inconnu)                                                                         \
    X(lorient_n_a_ni_probabilite_ni_uv_par_heure)                                                                      \
    X(lorient_a_la_temperature_de_chaque_heure)                                                                        \
    X(strasbourg_a_la_pluie_du_radar_par_pas_de_5_minutes)                                                             \
    X(oslo_a_la_pluie_du_modele_ramenee_a_l_heure)                                                                     \
    X(adelaide_a_des_heures_qui_commencent_a_la_demi_heure)                                                            \
    X(fort_de_france_dit_ce_qui_manque)                                                                                \
    X(la_page_72_heures_dessine_ce_que_chaque_reponse_donne)                                                           \
    X(le_cache_garde_la_meteo_de_vigie)                                                                                \
    X(le_contrat_de_l_ecran_actuel_recoit_la_meteo_de_vigie)                                                           \
    X(une_reponse_minimale_se_lit_en_entier)                                                                           \
    X(les_valeurs_de_l_heure_sont_lues_a_leur_etiquette)                                                               \
    X(le_service_relaye_ne_change_pas_la_lecture)                                                                      \
    X(une_vieille_meteo_de_vigie_est_dite_perimee)                                                                     \
    X(le_nom_montre_n_a_pas_de_mot_technique)                                                                          \
    X(les_heures_finies_sont_sautees)                                                                                  \
    X(un_null_reste_inconnu_jamais_zero)                                                                               \
    X(une_heure_invraisemblable_vide_les_heures_seulement)                                                             \
    X(sans_courant_rien_n_est_utilisable)                                                                              \
    X(les_jours_commencent_aujourd_hui)                                                                                \
    X(un_fuseau_inconnu_prend_le_decalage_de_la_reponse)                                                               \
    X(la_pluie_proche_est_toujours_une_intensite)                                                                      \
    X(les_series_se_tiennent_seules)                                                                                   \
    X(la_serie_des_temperatures_se_place_sur_les_autres)                                                               \
    X(lorient_et_strasbourg_ont_les_pas_d_arome_pi)                                                                    \
    X(les_pas_d_arome_pi_se_lisent_tels_que_vigie_les_donne)                                                           \
    X(les_pas_d_arome_pi_faux_sont_refuses_sans_rien_garder)                                                           \
    X(sans_code_hourly_le_code_est_celui_de_chaque_heure_puis_celui_du_jour)                                           \
    X(la_serie_des_codes_se_place_sur_les_autres)                                                                      \
    X(code_hourly_est_lu_dans_une_vraie_reponse)                                                                       \
    X(le_grain_reel_se_voit_dans_les_captures)                                                                         \
    X(la_direction_dominante_est_celle_de_la_somme_des_vents)                                                          \
    X(le_repli_garde_la_couverture_totale_de_chaque_heure)                                                             \
    X(le_repli_garde_ce_que_la_meteo_contient)                                                                         \
    X(le_repli_d_un_modele_donne_la_pluie_proche_en_intensite)                                                         \
    X(le_repli_ne_change_pas_un_inconnu_en_zero)                                                                       \
    X(un_nom_relaye_trop_long_est_coupe_sur_un_caractere)                                                              \
    X(requete_lorient)                                                                                                 \
    X(requete_refusee)                                                                                                 \
    X(le_rythme_respecte_l_instance_publique)                                                                          \
    X(la_memoire_de_travail_reste_petite)

TESTS_A_LA_COMPILATION(LISTE)

} // namespace

int main() {
    const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
