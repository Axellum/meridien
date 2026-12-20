// Tests de la teinte des en-têtes des cases des frises de l'accueil B : entete_soleil.hpp (13/12/2026, la carte Vigie de Home
// Assistant, vigie-api main 3ff1afa : `headGlass`, `hourSun`). Les valeurs attendues sont calculées à la main sur les règles de la
// carte. Chaque test est évalué à la compilation ET à l'exécution.
#include <cstdint>

#include "ecran/entete_soleil.hpp"
#include "mini.hpp"

using namespace ecran::entete_soleil;

namespace {

// ---- la lumière lue comme du soleil -------------------------------------------------------------------------------------------------

constexpr int rien_sous_trente_pour_cent_plein_des_quatre_vingts() {
    VERIFIER(soleil_de_la_lumiere(0) == 0);
    VERIFIER(soleil_de_la_lumiere(300) == 0);   // un ciel couvert laisse passer un tiers de la lumière : pas de soleil
    VERIFIER(soleil_de_la_lumiere(550) == 500); // à mi-chemin
    VERIFIER(soleil_de_la_lumiere(800) == 1000);
    VERIFIER(soleil_de_la_lumiere(1000) == 1000);
    VERIFIER(soleil_de_la_lumiere(400) == 200);
    VERIFIER(soleil_de_la_lumiere(-1) == INCONNUE);
    return 0;
}

// ---- une heure ------------------------------------------------------------------------------------------------------------------

// Un soleil levé de 7 h 40 à 16 h 50 (l'heure de 7 h : deux pas levés, au milieu de 7 h 45 et 7 h 55 ; celle de 16 h : cinq, de 16 h 05
// à 16 h 45).
constexpr std::int64_t LEVER = 7 * 3600 + 40 * 60;
constexpr std::int64_t COUCHER = 16 * 3600 + 50 * 60;
constexpr bool leve(std::int64_t t) { return t > LEVER && t < COUCHER; }

constexpr int les_pas_de_dix_minutes_ou_le_soleil_est_leve() {
    VERIFIER(pas_leves(7 * 3600, leve) == 2);
    VERIFIER(pas_leves(12 * 3600, leve) == 6);
    VERIFIER(pas_leves(16 * 3600, leve) == 5);
    VERIFIER(pas_leves(17 * 3600, leve) == 0);
    VERIFIER(pas_leves(3 * 3600, leve) == 0);
    // Le milieu de chaque pas : un lever à 7 h 05 pile laisse le premier pas (milieu à 7 h 05) dans la nuit.
    VERIFIER(pas_leves(7 * 3600, [](std::int64_t t) { return t > 7 * 3600 + 300; }) == 5);
    VERIFIER(pas_leves(7 * 3600, [](std::int64_t t) { return t >= 7 * 3600 + 300; }) == 6);
    return 0;
}

constexpr int une_heure_de_lever_est_a_moitie_eclairee_au_plus() {
    // Plein soleil toute l'heure.
    VERIFIER(part_heure_pm(900, 6) == 1000);
    // Plein soleil, le soleil levé deux pas sur six : un tiers.
    VERIFIER(part_heure_pm(900, 2) == 333);
    VERIFIER(part_heure_pm(550, 3) == 250);
    // Couvert : rien, même en plein jour.
    VERIFIER(part_heure_pm(250, 6) == 0);
    // La nuit : le verre seul, même sans lumière connue.
    VERIFIER(part_heure_pm(900, 0) == 0);
    VERIFIER(part_heure_pm(-1, 0) == 0);
    // Levé, lumière inconnue : inconnue.
    VERIFIER(part_heure_pm(-1, 4) == INCONNUE);
    // Plus de six pas : six.
    VERIFIER(part_heure_pm(900, 9) == 1000);
    return 0;
}

// ---- un jour --------------------------------------------------------------------------------------------------------------------

constexpr int un_jour_ses_heures_de_soleil_sur_la_duree_du_jour() {
    VERIFIER(part_jour_pm(144, 540) == 266); // Biarritz le 13/12 : 2,4 h de soleil pour 9 h de jour
    VERIFIER(part_jour_pm(540, 540) == 1000);
    VERIFIER(part_jour_pm(600, 540) == 1000); // borné
    VERIFIER(part_jour_pm(0, 540) == 0);
    VERIFIER(part_jour_pm(-1, 540) == INCONNUE);
    VERIFIER(part_jour_pm(120, 0) == INCONNUE); // nuit polaire, ou durée inconnue
    VERIFIER(part_jour_pm(120, -1) == INCONNUE);
    return 0;
}

// ---- la teinte ------------------------------------------------------------------------------------------------------------------

constexpr int le_verre_tire_vers_l_or() {
    constexpr Palette p = kPalette;
    VERIFIER(teinte(p, 0) == 0x22304A);
    VERIFIER(teinte(p, INCONNUE) == 0x22304A);
    VERIFIER(teinte(p, 1000) == 0x8A680F); // l'or de la version C (vigie-api#404)
    // À mi-chemin, chaque composante au milieu (arrondie) : 0x22 -> 0x8A : 0x56 ; 0x30 -> 0x68 : 0x4C ; 0x4A -> 0x0F : 0x2D (44,5).
    VERIFIER(teinte(p, 500) == 0x564C2D);
    // Une autre palette est suivie.
    constexpr Palette q = {0x000000, 0xFFFFFF};
    VERIFIER(teinte(q, 1000) == 0xFFFFFF && teinte(q, 0) == 0x000000);
    return 0;
}

#define LISTE(X)                                                                                                       \
    X(rien_sous_trente_pour_cent_plein_des_quatre_vingts)                                                              \
    X(les_pas_de_dix_minutes_ou_le_soleil_est_leve)                                                                    \
    X(une_heure_de_lever_est_a_moitie_eclairee_au_plus)                                                                \
    X(un_jour_ses_heures_de_soleil_sur_la_duree_du_jour)                                                               \
    X(le_verre_tire_vers_l_or)

TESTS_A_LA_COMPILATION(LISTE)

} // namespace

int main() {
    static const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
