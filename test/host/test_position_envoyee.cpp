// Tests du noyau pur : la position qui quitte l'écran (position_envoyee.hpp, ADR-0047).
//
// Vers Vigie, le nœud de 0,05 ° le plus proche ; vers les tiers, deux décimales. Deux lieux de la même maille donnent donc EXACTEMENT
// les mêmes adresses : rien de ce qui part ne distingue l'un de l'autre. Les valeurs attendues sont calculées à la main.
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "ecran/climat_requete.hpp"
#include "ecran/meteo_requete.hpp"
#include "ecran/meteo_requete_fournisseurs.hpp"
#include "ecran/position_envoyee.hpp"
#include "ecran/vigie_point_requete.hpp"
#include "ecran/vigie_requete.hpp"
#include "mini.hpp"

using namespace ecran::position_envoyee;
using sv = std::string_view;

namespace {

constexpr sv BASE = "https://vigie.auxfilsdesidees.fr";

// ---- arrondi ----------------------------------------------------------------------------------------------------------------------

constexpr int le_noeud_de_vigie_est_le_plus_proche_la_moitie_loin_de_zero() {
    VERIFIER(noeud_vigie_e5(0) == 0);
    VERIFIER(noeud_vigie_e5(2499) == 0);
    VERIFIER(noeud_vigie_e5(2500) == 5000); // la moitié s'éloigne de zéro
    VERIFIER(noeud_vigie_e5(-2499) == 0);
    VERIFIER(noeud_vigie_e5(-2500) == -5000);
    VERIFIER(noeud_vigie_e5(7499) == 5000);
    VERIFIER(noeud_vigie_e5(7500) == 10000);      // loin de zéro, jamais au pair
    VERIFIER(noeud_vigie_e5(4592370) == 4590000); // Chamonix : 45,9237 -> 45,90
    VERIFIER(noeud_vigie_e5(686940) == 685000);   // 6,8694 -> 6,85
    VERIFIER(noeud_vigie_e5(-448610) == -450000); // Brest : -4,4861 -> -4,50
    VERIFIER(noeud_vigie_e5(9000000) == 9000000); // les bornes sont des nœuds
    VERIFIER(noeud_vigie_e5(-18000000) == -18000000);
    VERIFIER(noeud_vigie_e5(17999999) == 18000000);
    return 0;
}

constexpr int vers_les_tiers_deux_decimales_la_moitie_loin_de_zero() {
    VERIFIER(pour_tiers_e5(0) == 0);
    VERIFIER(pour_tiers_e5(499) == 0);
    VERIFIER(pour_tiers_e5(500) == 1000);
    VERIFIER(pour_tiers_e5(-500) == -1000);
    VERIFIER(pour_tiers_e5(-499) == 0);
    VERIFIER(pour_tiers_e5(2500) == 3000); // loin de zéro, jamais au pair
    VERIFIER(pour_tiers_e5(4592370) == 4592000);
    VERIFIER(pour_tiers_e5(-18000000) == -18000000);
    return 0;
}

constexpr int tout_noeud_est_sur_la_grille_et_le_plus_proche() {
    // Un balayage de -2 à 2 degrés par pas de 37 cent-millièmes : chaque résultat est un multiple de la maille, à une demi-maille au
    // plus, et à une demi-maille pile seulement en s'éloignant de zéro.
    for (std::int32_t v = -200000; v <= 200000; v += 37) {
        const std::int32_t n = noeud_vigie_e5(v);
        const std::int32_t ecart = n > v ? n - v : v - n;
        VERIFIER(n % NOEUD_VIGIE_E5 == 0);
        VERIFIER(ecart <= NOEUD_VIGIE_E5 / 2);
        if (ecart == NOEUD_VIGIE_E5 / 2)
            VERIFIER((v > 0 && n > v) || (v < 0 && n < v));
        const std::int32_t t = pour_tiers_e5(v);
        const std::int32_t et = t > v ? t - v : v - t;
        VERIFIER(t % PAS_TIERS_E5 == 0 && et <= PAS_TIERS_E5 / 2);
        if (et == PAS_TIERS_E5 / 2)
            VERIFIER((v > 0 && t > v) || (v < 0 && t < v));
    }
    return 0;
}

// ---- écriture ---------------------------------------------------------------------------------------------------------------------

struct Texte {
    char t[16] = {};
    std::size_t n = 0;
    constexpr void car(char c) { t[n++] = c; }
    constexpr sv vue() const { return sv(t, n); }
};

constexpr sv ecrit(std::int32_t v, Texte &x) {
    x = Texte{};
    ecrire_centiemes(x, v);
    return x.vue();
}

constexpr int deux_decimales_sans_moins_devant_zero() {
    Texte x;
    VERIFIER(ecrit(0, x) == "0.00");
    VERIFIER(ecrit(-1, x) == "0.00"); // jamais « -0.00 »
    VERIFIER(ecrit(-499, x) == "0.00");
    VERIFIER(ecrit(-500, x) == "-0.01");
    VERIFIER(ecrit(4590000, x) == "45.90"); // le zéro final reste : un nœud s'écrit toujours avec deux chiffres
    VERIFIER(ecrit(685000, x) == "6.85");
    VERIFIER(ecrit(-450000, x) == "-4.50");
    VERIFIER(ecrit(7000, x) == "0.07"); // le zéro de tête reste
    VERIFIER(ecrit(9000000, x) == "90.00");
    VERIFIER(ecrit(-9000000, x) == "-90.00");
    VERIFIER(ecrit(-18000000, x) == "-180.00");
    VERIFIER(ecrit(17999999, x) == "180.00"); // la retenue passe aux trois chiffres
    VERIFIER(ecrit(-9000000, x).size() == LATITUDE_TEXTE_MAX);
    VERIFIER(ecrit(-18000000, x).size() == LONGITUDE_TEXTE_MAX);
    return 0;
}

// ---- deux lieux de la même maille ---------------------------------------------------------------------------------------------------

struct Adresses {
    char alertes[ecran::vigie::TAILLE_REQUETE_MAX] = {};
    char point[ecran::vigie_point::TAILLE_REQUETE_MAX] = {};
    char normales[ecran::climat::TAILLE_REQUETE_MAX] = {};
    char open_meteo[ecran::meteo::TAILLE_REQUETE_MAX] = {};
    char metno[ecran::meteo::fournisseurs::TAILLE_REQUETE_METNO_MAX] = {};
    char nws[ecran::meteo::fournisseurs::TAILLE_REQUETE_NWS_POINTS_MAX] = {};
    std::size_t n_alertes = 0, n_point = 0, n_normales = 0, n_open_meteo = 0, n_metno = 0, n_nws = 0;

    constexpr bool vigie_egale(const Adresses &b) const {
        return n_alertes > 0 && n_point > 0 && n_normales > 0 && sv(alertes, n_alertes) == sv(b.alertes, b.n_alertes) &&
               sv(point, n_point) == sv(b.point, b.n_point) && sv(normales, n_normales) == sv(b.normales, b.n_normales);
    }
    constexpr bool tiers_egale(const Adresses &b) const {
        return n_open_meteo > 0 && n_metno > 0 && n_nws > 0 &&
               sv(open_meteo, n_open_meteo) == sv(b.open_meteo, b.n_open_meteo) &&
               sv(metno, n_metno) == sv(b.metno, b.n_metno) && sv(nws, n_nws) == sv(b.nws, b.n_nws);
    }
};

// `avec_tiers` faux : seulement les trois adresses de Vigie (le balayage d'une maille n'a pas à construire 81 adresses d'Open-Meteo).
constexpr Adresses adresses(std::int32_t lat, std::int32_t lon, bool avec_tiers = true) {
    Adresses a;
    a.n_alertes = ecran::vigie::construire_requete(BASE, lat, lon, "fr", a.alertes, sizeof a.alertes);
    a.n_point = ecran::vigie_point::construire_requete(BASE, lat, lon, a.point, sizeof a.point);
    a.n_normales = ecran::climat::construire_requete(BASE, lat, lon, a.normales, sizeof a.normales);
    if (!avec_tiers)
        return a;
    a.n_open_meteo = ecran::meteo::construire_requete(lat, lon, a.open_meteo, sizeof a.open_meteo);
    a.n_metno = ecran::meteo::fournisseurs::construire_requete_metno(lat, lon, a.metno, sizeof a.metno);
    a.n_nws = ecran::meteo::fournisseurs::construire_requete_nws_points(lat, lon, a.nws, sizeof a.nws);
    return a;
}

constexpr int deux_lieux_de_la_meme_maille_donnent_les_memes_adresses() {
    // Chamonix (45,9237 ; 6,8694) et un lieu à moins de 2 km dans la même maille de 0,05 ° (45,9101 ; 6,8605) : Vigie reçoit le même
    // nœud des trois routes.
    const Adresses a = adresses(4592370, 686940);
    const Adresses b = adresses(4591010, 686050);
    VERIFIER(a.vigie_egale(b));
    VERIFIER(sv(a.point, a.n_point) ==
             "https://vigie.auxfilsdesidees.fr/v1/point?lat=45.90&lon=6.85&cell=0.05&compact=false");
    VERIFIER(sv(a.alertes, a.n_alertes) ==
             "https://vigie.auxfilsdesidees.fr/v1/vigilances?lat=45.90&lon=6.85&lang=fr,en");
    VERIFIER(sv(a.normales, a.n_normales) == "https://vigie.auxfilsdesidees.fr/v1/climate/normals?lat=45.90&lon=6.85");
    VERIFIER(!a.tiers_egale(b)); // les tiers reçoivent deux décimales : 45,92 et 45,91
    // Un lieu de la même maille de 0,01 ° (45,9249 ; 6,8651) : les tiers aussi reçoivent la même chose.
    const Adresses c = adresses(4592490, 686510);
    VERIFIER(a.vigie_egale(c) && a.tiers_egale(c));
    VERIFIER(sv(a.nws, a.n_nws) == "https://api.weather.gov/points/45.92,6.87");
    VERIFIER(sv(a.metno, a.n_metno) ==
             "https://api.met.no/weatherapi/locationforecast/2.0/complete?lat=45.92&lon=6.87");
    VERIFIER(sv(a.open_meteo, a.n_open_meteo).substr(0, 69) ==
             "https://api.open-meteo.com/v1/forecast?latitude=45.92&longitude=6.87&");
    // De part et d'autre d'une frontière de maille : deux nœuds différents.
    VERIFIER(!adresses(4592499, 686940).vigie_egale(adresses(4592500, 686940)));
    return 0;
}

constexpr int toute_la_maille_donne_les_adresses_de_son_noeud() {
    // Neuf latitudes et neuf longitudes réparties dans la maille du nœud (48,40 ; -4,50), bords compris : toujours les mêmes adresses
    // vers Vigie, celles du nœud lui-même.
    const Adresses noeud = adresses(4840000, -450000, false);
    for (std::int32_t dlat = -2499; dlat <= 2499; dlat += 624)
        for (std::int32_t dlon = -2499; dlon <= 2499; dlon += 624)
            VERIFIER(adresses(4840000 + dlat, -450000 + dlon, false).vigie_egale(noeud));
    // Juste au-delà : le nœud voisin.
    VERIFIER(!adresses(4842500, -450000, false).vigie_egale(noeud));
    VERIFIER(!adresses(4840000, -452500, false).vigie_egale(noeud));
    return 0;
}

} // namespace

#define LISTE(X)                                                                                                       \
    X(le_noeud_de_vigie_est_le_plus_proche_la_moitie_loin_de_zero)                                                     \
    X(vers_les_tiers_deux_decimales_la_moitie_loin_de_zero)                                                            \
    X(tout_noeud_est_sur_la_grille_et_le_plus_proche)                                                                  \
    X(deux_decimales_sans_moins_devant_zero)                                                                           \
    X(deux_lieux_de_la_meme_maille_donnent_les_memes_adresses)                                                         \
    X(toute_la_maille_donne_les_adresses_de_son_noeud)

TESTS_A_LA_COMPILATION(LISTE)

int main() {
    const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
