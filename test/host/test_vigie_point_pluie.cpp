// Tests du noyau pur, sur de petites réponses de Vigie écrites à la main (vigie_point.hpp, ADR-0031) : la pluie proche, «
// il pleut » mesuré par le radar, et les séries de 14 jours (pluie et ciel) qui se tiennent seules.
// À part de test_vigie_point.cpp pour la mémoire de g++ : voir commun_vigie_point.hpp.
#include "commun_vigie_point.hpp"
#include "ecran/accueil_frises.hpp"

using namespace vigie_point_test;
namespace fr = ecran::frises;

namespace {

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

// `measured_fog` (ADR-0053) : lu seulement pour « fog », avec la position de la station, l'heure et l'âge permis ; sinon rien, et une
// lecture précédente s'efface.
constexpr int le_brouillard_mesure_se_lit_entier_ou_pas_du_tout() {
    const auto lire = [](sv bloc) {
        Texte<320> doc;
        doc += R"({"measured_fog":)";
        doc += bloc;
        doc += "}";
        vis::Previsions p{};
        p.brouillard_s = 1;
        p.brouillard_lat_e5 = 2;
        p.brouillard_lon_e5 = 3;
        p.brouillard_valable_s = 4;
        vp::detail::lire_brouillard(json::lire(doc.vue()).valeur, p);
        return p;
    };
    const vis::Previsions p =
        lire(R"({"status":"fog","station_lat":-43.62103,"station_lon":1.37885,"distance_km":6.1,"visibility_m":250,)"
             R"("measured_utc":1796806500,"max_age_minutes":30})");
    VERIFIER(p.brouillard_s == 1796806500 && p.brouillard_valable_s == 1800);
    VERIFIER(p.brouillard_lat_e5 == -4362103 && p.brouillard_lon_e5 == 137885);
    for (
        sv autre :
        {sv("null"),
         sv(R"({"status":"no_fog","station_lat":43.6,"station_lon":1.3,"measured_utc":1796806500,"max_age_minutes":30})"),
         sv(R"({"status":"fog","station_lon":1.3,"measured_utc":1796806500,"max_age_minutes":30})"),
         sv(R"({"status":"fog","station_lat":43.6,"station_lon":null,"measured_utc":1796806500,"max_age_minutes":30})"),
         sv(R"({"status":"fog","station_lat":143.6,"station_lon":1.3,"measured_utc":1796806500,"max_age_minutes":30})"),
         sv(R"({"status":"fog","station_lat":43.6,"station_lon":1.3,"measured_utc":12,"max_age_minutes":30})"),
         sv(R"({"status":"fog","station_lat":43.6,"station_lon":1.3,"measured_utc":1796806500})"),
         sv(R"({"status":"fog","station_lat":43.6,"station_lon":1.3,"measured_utc":1796806500,"max_age_minutes":100000})")}) {
        const vis::Previsions q = lire(autre);
        VERIFIER(q.brouillard_s == 0 && q.brouillard_lat_e5 == 0 && q.brouillard_lon_e5 == 0 &&
                 q.brouillard_valable_s == 0);
    }
    // Dans une réponse entière ; puis un autre fournisseur, qui ne mesure rien, l'efface.
    Morceaux m;
    m.racine = R"("server_utc":1796806653,"utc_offset_s":3600,"weather_provider":"X","measured_fog":{"status":"fog",)"
               R"("station_lat":43.6,"station_lon":1.3,"measured_utc":1796806500,"max_age_minutes":30},)";
    Resultat r = lire_mini(m);
    VERIFIER(r.lecture.ok() && r.prev.brouillard_s == 1796806500 && r.prev.brouillard_lat_e5 == 4360000);
    ecran::meteo::previsions_depuis_meteo(r.meteo, ecran::meteo::fournisseurs::Famille::OpenMeteo, "", r.prev);
    VERIFIER(r.prev.brouillard_s == 0);
    return 0;
}

constexpr int le_credit_de_meteosat_se_lit_avec_son_annee() {
    const auto an = [](sv credit) {
        Morceaux m;
        char racine[400] = {};
        std::size_t n = 0;
        for (const sv s :
             {sv(R"("server_utc":1796806653,"utc_offset_s":3600,"weather_provider":"X","weather_attribution":)"),
              credit, sv(",")})
            for (const char c : s)
                racine[n++] = c;
        m.racine = sv(racine, n);
        return static_cast<int>(lire_mini(m).prev.nuages_satellite_an);
    };
    VERIFIER(
        an(R"("Source: X | Contains modified EUMETSAT Meteosat Cloud Mask 2026 (https://view.eumetsat.int, CC BY 4.0). The")") ==
        2026);
    VERIFIER(an(R"("Source: X | Weather data by Open-Meteo.com")") == 0);
    VERIFIER(an(R"("Contains modified EUMETSAT Meteosat product 2026")") == 0); // les éclairs, pas les nuages
    VERIFIER(an(R"("Contains modified EUMETSAT Meteosat Cloud Mask [Year] x")") == 0);
    VERIFIER(an(R"("Contains modified EUMETSAT Meteosat Cloud Mask 20")") == 0);
    VERIFIER(an("null") == 0);
    // Un autre fournisseur, sans image, l'efface.
    Morceaux m;
    m.racine = R"("server_utc":1796806653,"utc_offset_s":3600,"weather_provider":"X",)"
               R"("weather_attribution":"EUMETSAT Meteosat Cloud Mask 2027",)";
    Resultat r = lire_mini(m);
    VERIFIER(r.prev.nuages_satellite_an == 2027);
    ecran::meteo::previsions_depuis_meteo(r.meteo, ecran::meteo::fournisseurs::Famille::OpenMeteo, "", r.prev);
    VERIFIER(r.prev.nuages_satellite_an == 0);
    return 0;
}

#define LISTE(X)                                                                                                       \
    X(la_pluie_proche_est_toujours_une_intensite)                                                                      \
    X(les_series_se_tiennent_seules)                                                                                   \
    X(la_pluie_mesuree_par_le_radar_passe_devant_le_pas_en_cours)                                                      \
    X(le_brouillard_mesure_se_lit_entier_ou_pas_du_tout)                                                               \
    X(le_credit_de_meteosat_se_lit_avec_son_annee)

TESTS_A_LA_COMPILATION(LISTE)

} // namespace

int main() {
    const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
