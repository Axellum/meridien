// Tests du calque du glissé des frises de l'accueil B : frises_calque.hpp (ADR-0035) — les tranches de la bande, les colonnes à
// poser pour une tranche (et leurs voisines), les coins du verre de la carte des heures qui entrent dans sa frise, et le partage d'un
// pixel entre le bord fixe de la carte et le verre où la frise glisse.
//
// Les nombres sont ceux de la 7B (bande des heures : 518 px pour 10 colonnes sur 72 heures, la frise d'avant la colonne « maintenant »
// de 128 unités, gardée pour ses calculs faits à la main ; jours : 688 px pour 7 sur 14 ; carte des heures (324, 12) 688 x 200, coins
// de 14 px, filet de 1 px ; frise des heures (459, 16) 549 x 192 : celles d'avant les cases du 13/12/2026), calculés à la main ; les
// cases, sur la bande des heures d'aujourd'hui (516 px pour 6 colonnes). Chaque test est évalué à la compilation ET à l'exécution.
#include "ecran/accueil_b.hpp"
#include "ecran/frises_calque.hpp"
#include "mini.hpp"

using namespace ecran::calque;
using ecran::glisse::Bande;
using ecran::glisse::Plage;

namespace {

constexpr Bande HEURES_7B = {518, 10, 72};
constexpr Bande JOURS_7B = {688, 7, 14};
constexpr Rect CARTE_HEURES_7B = {324, 12, 688, 200};
constexpr Rect FRISE_HEURES_7B = {459, 16, 549, 192}; // à droite de la colonne « maintenant » (128 unités et 3 d'écart)

constexpr Rect en_rect(const ecran::accueil_b::Rect &r) { return {r.x, r.y, r.w, r.h}; }

constexpr bool meme(const Rect &a, const Rect &b) { return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h; }

// ---- les tranches -----------------------------------------------------------------------------------------------------------------

constexpr int les_tranches_couvrent_la_bande() {
    // 72 heures : 3 730 px en tranches de 518 (la largeur de la frise) ; la dernière est plus courte.
    VERIFIER(ecran::glisse::bord(HEURES_7B, 72) == 3730);
    VERIFIER(nb_tranches(3730, 518) == 8);
    VERIFIER(tranche(3730, 518, 0).debut == 0 && tranche(3730, 518, 0).fin == 518);
    VERIFIER(tranche(3730, 518, 7).debut == 3626 && tranche(3730, 518, 7).fin == 3730);
    VERIFIER(tranche(3730, 518, 8).fin == 0 && tranche(3730, 518, -1).fin == 0);
    // 14 jours : 1 376 px, deux tranches pile.
    VERIFIER(ecran::glisse::bord(JOURS_7B, 14) == 1376);
    VERIFIER(nb_tranches(1376, 688) == 2);
    VERIFIER(tranche(1376, 688, 1).debut == 688 && tranche(1376, 688, 1).fin == 1376);
    // Bout à bout, sans trou ni recouvrement.
    for (const int largeur : {3730, 1376, 1, 517, 519}) {
        int x = 0;
        for (int i = 0; i < nb_tranches(largeur, 518); ++i) {
            const Tranche t = tranche(largeur, 518, i);
            VERIFIER(t.debut == x && t.fin > t.debut && t.fin - t.debut <= 518);
            x = t.fin;
        }
        VERIFIER(x == largeur);
    }
    VERIFIER(nb_tranches(0, 518) == 0 && nb_tranches(3730, 0) == 0);
    return 0;
}

// ---- les colonnes d'une tranche ----------------------------------------------------------------------------------------------------

constexpr int les_colonnes_d_une_tranche_et_leurs_voisines() {
    Plage p = colonnes(HEURES_7B, 0, 518);
    VERIFIER(p.premiere == 0 && p.derniere == 10); // les dix colonnes de la frise immobile, et la suivante
    p = colonnes(HEURES_7B, 518, 1036);
    VERIFIER(p.premiere == 9 && p.derniere == 20); // la colonne 10 commence pile à 518 : la 9 est la voisine de gauche
    p = colonnes(HEURES_7B, 3626, 3730);
    VERIFIER(p.premiere == 69 && p.derniere == 71); // la dernière tranche : pas de voisine au-delà de la bande
    p = colonnes(JOURS_7B, 0, 688);
    VERIFIER(p.premiere == 0 && p.derniere == 7);
    p = colonnes(JOURS_7B, 688, 1376);
    VERIFIER(p.premiere == 6 && p.derniere == 13);
    // Pour toute tranche : chaque colonne qui la touche est posée avec ses deux voisines, et rien de plus loin.
    for (const Bande &b : {HEURES_7B, JOURS_7B}) {
        const int largeur = ecran::glisse::bord(b, b.n_total);
        for (const int pas : {b.largeur, 97, 300}) {
            for (int i = 0; i < nb_tranches(largeur, pas); ++i) {
                const Tranche t = tranche(largeur, pas, i);
                const Plage c = colonnes(b, t.debut, t.fin);
                int touchees = 0;
                for (int k = 0; k < b.n_total; ++k) {
                    const bool touche = ecran::glisse::bord(b, k) < t.fin && ecran::glisse::bord(b, k + 1) > t.debut;
                    if (touche) {
                        ++touchees;
                        VERIFIER(c.premiere <= (k > 0 ? k - 1 : 0));
                        VERIFIER(c.derniere >= (k + 1 < b.n_total ? k + 1 : k));
                    }
                }
                VERIFIER(touchees > 0);
                VERIFIER(c.derniere - c.premiere + 1 <= touchees + 2);
            }
        }
    }
    return 0;
}

// Mode A : la bande porte aussi la courbe des températures, dont la pente en une colonne dépend de ses voisines ; chaque tranche pose
// trois voisines de chaque côté, bornées à la bande.
constexpr int trois_voisines_pour_la_courbe() {
    Plage p = colonnes(HEURES_7B, 259, 518, 3);
    VERIFIER(p.premiere == 2 && p.derniere == 12); // touchées : 5 à 9 (la 10 commence pile à 518)
    p = colonnes(HEURES_7B, 0, 259, 3);
    VERIFIER(p.premiere == 0 && p.derniere == 7); // touchées : 0 à 4 ; rien avant la bande
    p = colonnes(HEURES_7B, 3626, 3730, 3);
    VERIFIER(p.premiere == 67 && p.derniere == 71); // touchées : 70 et 71 ; rien après la bande
    p = colonnes(JOURS_7B, 344, 688, 3);
    VERIFIER(p.premiere == 0 && p.derniere == 9); // touchées : 3 à 6
    VERIFIER(colonnes(HEURES_7B, 518, 1036, 1).premiere == colonnes(HEURES_7B, 518, 1036).premiere);
    return 0;
}

constexpr int une_tranche_vide_ne_pose_rien() {
    VERIFIER(colonnes(HEURES_7B, 100, 100).derniere < colonnes(HEURES_7B, 100, 100).premiere);
    VERIFIER(colonnes(HEURES_7B, 3730, 4000).derniere < 0);
    VERIFIER(colonnes(HEURES_7B, -50, 0).derniere < 0);
    constexpr Bande invalide = {0, 10, 72};
    VERIFIER(colonnes(invalide, 0, 518).derniere < 0);
    return 0;
}

// ---- les coins du verre --------------------------------------------------------------------------------------------------------------

constexpr int deux_coins_de_la_carte_entrent_dans_la_frise_des_heures() {
    Rect c[4] = {};
    VERIFIER(coins(FRISE_HEURES_7B, CARTE_HEURES_7B, 14, c) == 2);
    VERIFIER(meme(c[0], Rect{997, 16, 11, 11}));  // en haut à droite : 15 px de côté, coupés par la frise
    VERIFIER(meme(c[1], Rect{997, 197, 11, 11})); // en bas à droite
    // Sur la vraie mise en page de la 7B et du Tab5 : la frise est à droite de la colonne « maintenant », seuls les deux coins de droite
    // y entrent, et pas plus grands que le rayon de la carte (14 unités) et son pixel d'anticrénelage.
    for (const int k : {0, 1}) {
        const ecran::accueil_b::Disposition d =
            k == 0 ? ecran::accueil_b::disposer(1024, 600, 0) : ecran::accueil_b::disposer(1280, 720, 0);
        const int rayon = (14 * d.k_pm + 999) / 1000;
        Rect r[4] = {};
        VERIFIER(coins(en_rect(d.frise), en_rect(d.heures), rayon, r) == 2);
        for (int i = 0; i < 2; ++i) {
            VERIFIER(r[i].x + r[i].w == d.frise.x + d.frise.w); // collé au bord droit de la frise
            VERIFIER(r[i].w <= rayon + 1 && r[i].h <= rayon + 1);
        }
        VERIFIER(r[0].y == d.frise.y && r[1].y + r[1].h == d.frise.y + d.frise.h);
    }
    // Une frise loin des coins n'en reçoit aucun.
    VERIFIER(coins(Rect{400, 50, 200, 100}, CARTE_HEURES_7B, 14, c) == 0);
    VERIFIER(coins(Rect{}, CARTE_HEURES_7B, 14, c) == 0);
    return 0;
}

constexpr int le_bord_fixe_et_le_verre_qui_glisse() {
    constexpr Rect k = CARTE_HEURES_7B;
    // Le coin haut droit de la frise est sur le filet de l'arc de la carte : fixe.
    VERIFIER(sur_le_bord(1007, 16, k, 14.0F, 1.0F));
    VERIFIER(sur_le_bord(1011, 12, k, 14.0F, 1.0F)); // le coin de la carte, hors du verre
    // Un peu plus loin du coin : le verre plein, où la frise glisse.
    VERIFIER(!sur_le_bord(1000, 20, k, 14.0F, 1.0F));
    VERIFIER(!sur_le_bord(700, 100, k, 14.0F, 1.0F));
    // Le long du bord droit : le filet (1011), son pixel d'anticrénelage (1010) ; 1009 est déjà du verre.
    VERIFIER(sur_le_bord(1011, 100, k, 14.0F, 1.0F));
    VERIFIER(sur_le_bord(1010, 100, k, 14.0F, 1.0F));
    VERIFIER(!sur_le_bord(1009, 100, k, 14.0F, 1.0F));
    // Le long du haut : le filet (12), l'anticrénelage (13), le verre (14).
    VERIFIER(sur_le_bord(700, 12, k, 14.0F, 1.0F));
    VERIFIER(sur_le_bord(700, 13, k, 14.0F, 1.0F));
    VERIFIER(!sur_le_bord(700, 14, k, 14.0F, 1.0F));
    // Hors de la carte : le bord (le ciel ne glisse pas non plus).
    VERIFIER(sur_le_bord(200, 100, k, 14.0F, 1.0F));
    // Un filet plus épais (le Tab5 : 1,2 px) recule le verre d'autant.
    VERIFIER(sur_le_bord(1009, 100, k, 16.8F, 1.2F) == false);
    VERIFIER(sur_le_bord(1010, 100, k, 16.8F, 1.2F));
    return 0;
}

// Les coins du ciel d'une frise (ADR-0039) : la frise des heures de la 7B, coins de 10 pixels (concentriques à ceux de la carte).
constexpr int les_coins_du_ciel() {
    constexpr Rect ciel = {459, 16, 549, 192};
    VERIFIER(couverture(700, 100, ciel, 10, 10) == 255);
    VERIFIER(couverture(459, 100, ciel, 10, 10) == 255 &&
             couverture(1007, 207, ciel, 0, 0) == 255); // côtés et coins droits
    VERIFIER(couverture(458, 100, ciel, 10, 10) == 0 && couverture(1008, 100, ciel, 10, 10) == 0); // dehors
    VERIFIER(couverture(459, 16, ciel, 10, 10) == 0);   // le coin : à 13,4 pixels du centre de l'arc
    VERIFIER(couverture(462, 19, ciel, 10, 10) == 255); // à 9,2 pixels : dedans
    VERIFIER(couverture(461, 18, ciel, 10, 10) == 0);   // à 10,6 pixels : dehors
    const int bord = couverture(461, 19, ciel, 10, 10); // à 9,92 pixels : le bord, en partie couvert
    VERIFIER(bord > 100 && bord < 200);
    // Le même bord des quatre côtés (symétrie), et seuls les coins demandés sont arrondis.
    VERIFIER(couverture(1007 - 2, 19, ciel, 10, 10) == bord && couverture(461, 207 - 3, ciel, 10, 10) == bord);
    VERIFIER(couverture(461, 19, ciel, 0, 10) == 255 && couverture(461, 204, ciel, 10, 0) == 255);
    // Un rayon plus grand que la moitié du rectangle est borné ; un rectangle vide ne couvre rien.
    VERIFIER(couverture(5, 5, Rect{0, 0, 10, 10}, 50, 50) == 255 && couverture(0, 0, Rect{0, 0, 10, 10}, 50, 50) == 0);
    // Étroit et haut : le rayon est borné par la largeur (5), pas seulement par la hauteur (20) ; le bas du rectangle reste plein au
    // milieu.
    VERIFIER(couverture(5, 38, Rect{0, 0, 10, 40}, 50, 50) == 255);
    VERIFIER(couverture(0, 0, Rect{}, 0, 0) == 0);
    return 0;
}

// Les cases (ADR-0042) : la bande des heures de la 7B, 516 px pour 6 colonnes de 86 px ; à 2 px du bord de leur colonne (4 px entre
// deux cases), coins de 9 px, hautes de 254 px.
constexpr int les_cases_et_leurs_ecarts() {
    constexpr Bande b = {516, 6, 72};
    // Entre deux cases, rien : les deux derniers pixels d'une colonne et les deux premiers de la suivante.
    VERIFIER(couverture_case(b, 0, 100, 254, 2, 9) == 0 && couverture_case(b, 1, 100, 254, 2, 9) == 0);
    VERIFIER(couverture_case(b, 2, 100, 254, 2, 9) == 255 && couverture_case(b, 83, 100, 254, 2, 9) == 255);
    VERIFIER(couverture_case(b, 84, 100, 254, 2, 9) == 0 && couverture_case(b, 87, 100, 254, 2, 9) == 0);
    VERIFIER(couverture_case(b, 88, 100, 254, 2, 9) == 255);
    // Les quatre coins arrondis, le même bord de chaque côté et d'une case à l'autre.
    VERIFIER(couverture_case(b, 2, 0, 254, 2, 9) == 0 && couverture_case(b, 2, 253, 254, 2, 9) == 0);
    VERIFIER(couverture_case(b, 83, 0, 254, 2, 9) == 0 && couverture_case(b, 83, 253, 254, 2, 9) == 0);
    const int bord = couverture_case(b, 4, 2, 254, 2, 9);
    VERIFIER(bord > 0 && bord < 255);
    VERIFIER(couverture_case(b, 81, 2, 254, 2, 9) == bord && couverture_case(b, 4, 251, 254, 2, 9) == bord);
    VERIFIER(couverture_case(b, 262, 2, 254, 2, 9) == bord);
    // Au-delà de la dernière colonne, avant la bande, ou une bande vide : rien.
    VERIFIER(couverture_case(b, 6192, 100, 254, 2, 9) == 0 && couverture_case(b, -1, 100, 254, 2, 9) == 0);
    VERIFIER(couverture_case(b, 6190, 100, 254, 2, 9) == 0 && couverture_case(b, 6189, 100, 254, 2, 9) == 255);
    VERIFIER(couverture_case(Bande{}, 10, 100, 254, 2, 9) == 0);
    // Des colonnes de largeur fractionnaire (549 px pour 10) : les cases suivent les bords arrondis de la bande (55, 110, 165).
    constexpr Bande f = {549, 10, 72};
    VERIFIER(couverture_case(f, 56, 100, 254, 2, 9) == 0 && couverture_case(f, 57, 100, 254, 2, 9) == 255);
    VERIFIER(couverture_case(f, 107, 100, 254, 2, 9) == 255 && couverture_case(f, 108, 100, 254, 2, 9) == 0);
    VERIFIER(couverture_case(f, 166, 100, 254, 2, 9) == 0 && couverture_case(f, 167, 100, 254, 2, 9) == 255);
    // Sans marge ni rayon, la case est toute sa colonne.
    VERIFIER(couverture_case(b, 0, 0, 254, 0, 0) == 255 && couverture_case(b, 86, 253, 254, 0, 0) == 255);
    return 0;
}

#define LISTE(X)                                                                                                       \
    X(les_tranches_couvrent_la_bande)                                                                                  \
    X(les_colonnes_d_une_tranche_et_leurs_voisines)                                                                    \
    X(trois_voisines_pour_la_courbe)                                                                                   \
    X(une_tranche_vide_ne_pose_rien)                                                                                   \
    X(deux_coins_de_la_carte_entrent_dans_la_frise_des_heures)                                                         \
    X(le_bord_fixe_et_le_verre_qui_glisse)                                                                             \
    X(les_coins_du_ciel)                                                                                               \
    X(les_cases_et_leurs_ecarts)

TESTS_A_LA_COMPILATION(LISTE)

} // namespace

int main() {
    static const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
