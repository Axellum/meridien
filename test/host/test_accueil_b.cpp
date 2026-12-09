// Tests de la mise en page de l'accueil B : accueil_b.hpp (ADR-0032) — l'esquisse validée en unités de la 7B, mise à l'échelle aux
// quatre tailles (1024 x 600, 1280 x 720, 720 x 1280, 600 x 1024), la rangée des pastilles, les colonnes des heures.
//
// Les valeurs attendues à la 7B sont celles de l'esquisse (brouillons/meridien-refonte/esquisses.js, esquisseB et esquisseBPortrait),
// relues à la main. Chaque test est évalué à la compilation ET à l'exécution.
#include <initializer_list>

#include "ecran/accueil_b.hpp"
#include "mini.hpp"

using namespace ecran::accueil_b;

namespace {

constexpr bool egal(const Rect &a, int x, int y, int w, int h) { return a.x == x && a.y == y && a.w == w && a.h == h; }

constexpr bool dans_l_ecran(const Rect &r, int largeur, int hauteur) {
    return r.w > 0 && r.h > 0 && r.x >= 0 && r.y >= 0 && r.x + r.w <= largeur && r.y + r.h <= hauteur;
}

// ---- la 7B : l'esquisse telle quelle --------------------------------------------------------------------------------------------

constexpr int a_la_7b_c_est_l_esquisse() {
    const Disposition d = disposer(1024, 600, false);
    VERIFIER(!d.portrait);
    VERIFIER(d.k_pm == 1000);
    VERIFIER(egal(d.carte, 12, 12, 300, 196));
    VERIFIER(egal(d.tuiles[T_VENT], 12, 216, 146, 80));
    VERIFIER(egal(d.tuiles[T_PRESSION], 166, 216, 146, 80));
    VERIFIER(egal(d.tuiles[T_HUMIDITE], 12, 304, 146, 80));
    VERIFIER(egal(d.tuiles[T_NUAGES], 166, 304, 146, 80));
    VERIFIER(egal(d.bloc_tuiles, 12, 216, 300, 168));
    VERIFIER(egal(d.soleil, 12, 392, 300, 196));
    VERIFIER(egal(d.heures, 324, 12, 688, 200));
    VERIFIER(egal(d.colonne, 328, 16, 156, 192));
    VERIFIER(egal(d.frise, 490, 16, 518, 192));
    VERIFIER(d.n_heures == 10);
    VERIFIER(egal(d.jours, 324, 220, 688, 368));
    VERIFIER(d.n_jours == 7);
    VERIFIER(d.pastilles.w == 0 && d.pastilles.h == 0); // rien à dire : pas de rangée
    return 0;
}

constexpr int la_rangee_des_pastilles_prend_sa_place_sur_le_soleil() {
    const Disposition sans = disposer(1024, 600, false);
    const Disposition avec = disposer(1024, 600, true);
    VERIFIER(egal(avec.carte, 12, 12, 300, 230));
    VERIFIER(egal(avec.pastilles, 22, 210, 280, 26));
    VERIFIER(egal(avec.tuiles[T_VENT], 12, 250, 146, 80));
    VERIFIER(egal(avec.tuiles[T_NUAGES], 166, 338, 146, 80));
    VERIFIER(egal(avec.soleil, 12, 426, 300, 162));
    // Les frises ne bougent pas.
    VERIFIER(egal(avec.heures, sans.heures.x, sans.heures.y, sans.heures.w, sans.heures.h));
    VERIFIER(egal(avec.jours, sans.jours.x, sans.jours.y, sans.jours.w, sans.jours.h));
    VERIFIER(avec.n_heures == sans.n_heures);
    return 0;
}

// ---- les autres tailles : l'échelle, et la place en plus aux frises ------------------------------------------------------------

constexpr int le_tab5_est_l_esquisse_a_l_echelle() {
    const Disposition d = disposer(1280, 720, false);
    VERIFIER(d.k_pm == 1200); // min(1280 / 1024, 720 / 600)
    VERIFIER(egal(d.carte, 14, 14, 360, 236));
    VERIFIER(d.heures.x + d.heures.w == 1280 - 14); // la marge de droite est de 12 unités
    VERIFIER(d.jours.y + d.jours.h == 720 - 14);
    VERIFIER(d.n_heures == 11); // une colonne de plus qu'à la 7B : la place en plus va à la frise
    VERIFIER(px(52, d.k_pm) == 62);
    return 0;
}

constexpr int les_deux_portraits() {
    const Disposition grand = disposer(720, 1280, false);
    VERIFIER(grand.portrait);
    VERIFIER(grand.k_pm == 1200); // min(720 / 600, 1280 / 1024)
    VERIFIER(egal(grand.carte, 14, 14, 692, 168));
    VERIFIER(grand.n_heures == 8);
    VERIFIER(grand.jours.y + grand.jours.h == 1280 - 14);
    const Disposition petit = disposer(600, 1024, false);
    VERIFIER(petit.k_pm == 1000);
    VERIFIER(egal(petit.carte, 12, 12, 576, 140));
    VERIFIER(egal(petit.pastilles, 48, 20, 530, 26)); // la ligne du lieu
    VERIFIER(egal(petit.tuiles[T_VENT], 12, 160, 284, 72));
    VERIFIER(egal(petit.tuiles[T_PRESSION], 304, 160, 284, 72));
    VERIFIER(egal(petit.tuiles[T_NUAGES], 304, 240, 284, 72));
    VERIFIER(egal(petit.soleil, 12, 320, 576, 110));
    VERIFIER(egal(petit.heures, 12, 438, 576, 200));
    VERIFIER(egal(petit.colonne, 16, 442, 140, 192));
    VERIFIER(egal(petit.frise, 162, 442, 422, 192));
    VERIFIER(petit.n_heures == 8);
    VERIFIER(egal(petit.jours, 12, 646, 576, 366));
    // En portrait la rangée des pastilles ne change rien (elles sont sur la ligne du lieu).
    const Disposition avec = disposer(600, 1024, true);
    VERIFIER(egal(avec.soleil, 12, 320, 576, 110));
    VERIFIER(egal(avec.carte, 12, 12, 576, 140));
    // 720 x 1280 est plus haut que 600 x 1024 à l'échelle : les jours prennent la hauteur en plus (en unités).
    VERIFIER(grand.jours.h * 1000 / grand.k_pm > petit.jours.h);
    return 0;
}

constexpr int rien_ne_se_recouvre_et_tout_tient_dans_l_ecran() {
    constexpr int tailles[4][2] = {{1024, 600}, {1280, 720}, {720, 1280}, {600, 1024}};
    for (const auto &t : tailles) {
        for (const bool pastilles : {false, true}) {
            const Disposition d = disposer(t[0], t[1], pastilles);
            const Rect cartes[] = {
                d.carte,  d.tuiles[T_VENT], d.tuiles[T_PRESSION], d.tuiles[T_HUMIDITE], d.tuiles[T_NUAGES], d.soleil,
                d.heures, d.jours};
            for (int i = 0; i < 8; ++i) {
                VERIFIER(dans_l_ecran(cartes[i], t[0], t[1]));
                for (int j = i + 1; j < 8; ++j) {
                    VERIFIER(!se_touchent(cartes[i], cartes[j]));
                }
            }
            VERIFIER(contient(d.heures, d.colonne));
            VERIFIER(contient(d.heures, d.frise));
            VERIFIER(!se_touchent(d.colonne, d.frise));
            VERIFIER(contient(d.bloc_tuiles, d.tuiles[T_VENT]) && contient(d.bloc_tuiles, d.tuiles[T_NUAGES]));
            if (d.pastilles.w > 0) {
                VERIFIER(contient(d.carte, d.pastilles));
            }
            // Une colonne d'heure garde au moins 46 unités (la valeur du vent et l'heure y tiennent).
            VERIFIER(d.frise.w * 1000 / d.k_pm / d.n_heures >= 46);
        }
    }
    return 0;
}

constexpr int les_colonnes_se_touchent_sans_trou() {
    const int x = 490, w = 518, n = 10;
    VERIFIER(bord_colonne(x, w, n, 0) == x);
    VERIFIER(bord_colonne(x, w, n, n) == x + w);
    for (int i = 0; i < n; ++i) {
        const int l = bord_colonne(x, w, n, i + 1) - bord_colonne(x, w, n, i);
        VERIFIER(l == 51 || l == 52);
    }
    VERIFIER(bord_colonne(x, w, 0, 3) == x);
    return 0;
}

constexpr int les_entrees_invalides_ne_donnent_rien() {
    const Disposition d = disposer(0, 600, true);
    VERIFIER(d.n_heures == 0);
    VERIFIER(d.carte.w == 0);
    const Disposition e = disposer(1024, -1, false);
    VERIFIER(e.n_heures == 0);
    VERIFIER(e.carte.w == 0 && e.jours.w == 0 && e.k_pm == Disposition{}.k_pm);
    return 0;
}

#define LISTE(X)                                                                                                       \
    X(a_la_7b_c_est_l_esquisse)                                                                                        \
    X(la_rangee_des_pastilles_prend_sa_place_sur_le_soleil)                                                            \
    X(le_tab5_est_l_esquisse_a_l_echelle)                                                                              \
    X(les_deux_portraits)                                                                                              \
    X(rien_ne_se_recouvre_et_tout_tient_dans_l_ecran)                                                                  \
    X(les_colonnes_se_touchent_sans_trou)                                                                              \
    X(les_entrees_invalides_ne_donnent_rien)

TESTS_A_LA_COMPILATION(LISTE)

} // namespace

int main() {
    static const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
