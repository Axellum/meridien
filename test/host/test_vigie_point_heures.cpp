// Tests du noyau pur, sur de petites réponses de Vigie écrites à la main (vigie_point.hpp, ADR-0031) : chaque heure lue à
// sa propre étiquette, un `null` qui reste inconnu, une heure invraisemblable qui ne vide que sa section.
// À part de test_vigie_point.cpp pour la mémoire de g++ : voir commun_vigie_point.hpp.
#include "commun_vigie_point.hpp"

using namespace vigie_point_test;

namespace {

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

#define LISTE(X)                                                                                                       \
    X(une_reponse_minimale_se_lit_en_entier)                                                                           \
    X(les_valeurs_de_l_heure_sont_lues_a_leur_etiquette)                                                               \
    X(les_heures_finies_sont_sautees)                                                                                  \
    X(un_null_reste_inconnu_jamais_zero)                                                                               \
    X(une_heure_invraisemblable_vide_les_heures_seulement)

TESTS_A_LA_COMPILATION(LISTE)

} // namespace

int main() {
    const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
