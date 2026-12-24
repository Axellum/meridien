// Tests de la pause des longs calculs de l'affichage (souffle.hpp).
//
// Chaque test est évalué à la compilation (static_assert) ET à l'exécution (voir mini.hpp).
#include <cstdint>

#include "ecran/souffle.hpp"
#include "mini.hpp"

namespace so = ecran::souffle;

namespace {

// Un calcul de `duree_ms`, coupé en colonnes de `colonne_ms`, qui part à `debut_ms` : la plus longue durée sans pause.
constexpr std::uint32_t plus_long_sans_pause(std::uint32_t debut_ms, std::uint32_t duree_ms, std::uint32_t colonne_ms) {
    so::Souffle s;
    s.dernier_ms = debut_ms;
    std::uint32_t pause = 0;
    std::uint32_t pire = 0;
    for (std::uint32_t t = colonne_ms; t <= duree_ms; t += colonne_ms) {
        if (t - pause > pire) {
            pire = t - pause;
        }
        if (s.il_est_temps(debut_ms + t)) {
            pause = t;
        }
    }
    return pire;
}

constexpr int un_dessin_de_dix_secondes_ne_garde_jamais_le_coeur_plus_de_202_ms() {
    VERIFIER(plus_long_sans_pause(1000, 10000, 2) <= 202);
    return 0;
}

constexpr int pas_de_pause_avant_200_ms() {
    so::Souffle s;
    s.dernier_ms = 1000;
    VERIFIER(!s.il_est_temps(1000));
    VERIFIER(!s.il_est_temps(1199));
    VERIFIER(s.il_est_temps(1200));
    VERIFIER(!s.il_est_temps(1201)); // la pause vient d'être faite
    return 0;
}

constexpr int le_compteur_repasse_par_zero_sans_trou() {
    VERIFIER(plus_long_sans_pause(0xFFFFFFFFU - 3000U, 10000, 2) <= 202);
    so::Souffle s;
    s.dernier_ms = 0xFFFFFFFFU - 49U;            // 50 ms avant zéro
    VERIFIER(!s.il_est_temps(0xFFFFFFFFU - 9U)); // 40 ms après, encore avant zéro
    VERIFIER(!s.il_est_temps(100));              // 150 ms après
    VERIFIER(s.il_est_temps(150));               // 200 ms après
    return 0;
}

} // namespace

#define LISTE(X)                                                                                                       \
    X(un_dessin_de_dix_secondes_ne_garde_jamais_le_coeur_plus_de_202_ms)                                               \
    X(pas_de_pause_avant_200_ms)                                                                                       \
    X(le_compteur_repasse_par_zero_sans_trou)

TESTS_A_LA_COMPILATION(LISTE)

int main() {
    static const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
