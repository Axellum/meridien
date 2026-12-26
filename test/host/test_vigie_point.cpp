// Tests du noyau pur : la météo de Vigie, `GET /v1/point?…&compact=false` (vigie_point.hpp, vigie_point_requete.hpp, ADR-0031).
//
// Cinq RÉPONSES RÉELLES, capturées le 09/12/2026 à 16:40 UTC avec l'adresse du firmware d'alors, au millième de degré (le firmware
// envoie le nœud de 0,05 ° depuis ADR-0047 ; test/host/capturer_vigie_point.py),
// chaque heure datée par son début (ADR 0080 de vigie_api) : Lorient et Strasbourg (Météo-France AROME et ARPEGE, pluie proche du
// radar PIAF), Oslo et Adélaïde (Open-Meteo, pluie proche du modèle ; Adélaïde a un décalage d'une demi-heure), Fort-de-France
// (AROME Outre-mer : 39 heures dont la dernière sans valeurs de l'heure, nuages par étage, UV, lumière et `is_day` inconnus,
// `sky_hourly` nul, radar des Antilles sur une demi-heure). Les valeurs attendues sont recalculées par Python, qui relit
// les réponses sans rien du noyau (test/host/controle_python_vigie_point.py) : lever, coucher et « jour » à quelques minutes près
// (autre algorithme du soleil), la direction dominante d'un jour au degré près, tout le reste à l'unité. Les cas limites, de
// petites réponses écrites à la main, sont dans les autres test_vigie_point_*.cpp.
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "../../main/meteo_etat.h"
#include "aplatir_fournisseurs.hpp"
#include "commun_vigie_point.hpp"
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

using namespace vigie_point_test;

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

constexpr Lieu LIEUX[] = {
#include "donnees/lieux_vigie_point.inc"
};
constexpr std::size_t I_LORIENT = 0, I_STRASBOURG = 1, I_OSLO = 2, I_ADELAIDE = 3, I_FORT_DE_FRANCE = 4, I_BIARRITZ = 5;
static_assert(sizeof LIEUX / sizeof LIEUX[0] == 6, "lieux_vigie_point.inc : six lieux");

LUE(Resultat, R_LORIENT, lire(J_LORIENT.vue(), LIEUX[I_LORIENT]))
LUE(Resultat, R_STRASBOURG, lire(J_STRASBOURG.vue(), LIEUX[I_STRASBOURG]))
LUE(Resultat, R_OSLO, lire(J_OSLO.vue(), LIEUX[I_OSLO]))
LUE(Resultat, R_ADELAIDE, lire(J_ADELAIDE.vue(), LIEUX[I_ADELAIDE]))
LUE(Resultat, R_FORT_DE_FRANCE, lire(J_FORT_DE_FRANCE.vue(), LIEUX[I_FORT_DE_FRANCE]))
LUE(Resultat, R_BIARRITZ, lire(J_BIARRITZ.vue(), LIEUX[I_BIARRITZ]))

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
    X(lorient_et_strasbourg_ont_les_pas_d_arome_pi)                                                                    \
    X(sans_code_hourly_le_code_est_celui_de_chaque_heure_puis_celui_du_jour)                                           \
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
