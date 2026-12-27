// Tests du noyau pur, sur de petites réponses de Vigie écrites à la main (vigie_point.hpp, ADR-0031) : la Lune (`moon`) et
// l'orage d'AROME (`storms`).
// À part de test_vigie_point.cpp pour la mémoire de g++ : voir commun_vigie_point.hpp.
#include "commun_vigie_point.hpp"

using namespace vigie_point_test;

namespace {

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

// La basse de la nuit et la haute du jour (vigie-api, ADR-0142) : leur heure ; nulles ou illisibles : 0, sans refuser les jours.
constexpr int la_basse_de_la_nuit_et_la_haute_du_jour_donnent_leur_heure() {
    Morceaux m;
    m.jours =
        R"([{"date":"2026-12-09","code":3,"tmin":8.0,"tmax":13.5,"night_low":{"temp_c":8.0,"time_utc":1796796000,"whole":true},"day_high":{"temp_c":13.5,"time_utc":1796821200,"whole":true}}])";
    const Resultat dits = lire_mini(m);
    VERIFIER(dits.lecture.diag_frise_jours.ok() && dits.prev.jours[0].nuit_basse_s == 1796796000 &&
             dits.prev.jours[0].jour_haute_s == 1796821200);
    return 0;
}

constexpr int une_basse_nulle_ou_illisible_ne_refuse_pas_les_jours() {
    Morceaux m;
    m.jours =
        R"([{"date":"2026-12-09","code":3,"tmin":8.0,"tmax":13.5,"night_low":null,"day_high":{"temp_c":13.5,"time_utc":"midi"}}])";
    const Resultat muets = lire_mini(m);
    VERIFIER(muets.lecture.diag_frise_jours.ok() && muets.prev.jours[0].nuit_basse_s == 0 &&
             muets.prev.jours[0].jour_haute_s == 0);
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

#define LISTE(X)                                                                                                       \
    X(la_basse_de_la_nuit_et_la_haute_du_jour_donnent_leur_heure)                                                      \
    X(une_basse_nulle_ou_illisible_ne_refuse_pas_les_jours)                                                            \
    X(la_lune_se_lit_et_saute_ce_qui_ne_se_dessine_pas)                                                                \
    X(une_lune_mal_formee_vide_sa_section_seulement)                                                                   \
    X(l_orage_d_arome_se_lit_heure_par_heure)

TESTS_A_LA_COMPILATION(LISTE)

} // namespace

int main() {
    const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
