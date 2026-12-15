// Tests de la mire de gris du banc du « flash blanc » de la 7B : mire_gris.hpp (15/12/2026). Ce que ces tests prouvent : les treize barres
// couvrent l'écran sans trou ni recouvrement, aux deux tailles de carte ; chaque gris est exact en RGB565 (la barre reste un gris pur
// sur la dalle) ; les zones de mesure restent dans leur barre, à l'écart du carré du repère. Chaque test est évalué à la compilation ET
// à l'exécution.
#include <cstdint>

#include "ecran/mire_gris.hpp"
#include "mini.hpp"

using namespace ecran::mire_gris;

namespace {

constexpr int LARGEURS[] = {1024, 1280}; // la 7B et le Tab5 (les deux seules cartes)
constexpr int HAUTEURS[] = {600, 720};

// ---- les niveaux ------------------------------------------------------------------------------------------------------------------

constexpr int les_niveaux_montent_du_noir_au_blanc() {
    VERIFIER(NIVEAUX[0] == 0);
    VERIFIER(NIVEAUX[NB_BARRES - 1] == 255);
    for (int i = 1; i < NB_BARRES; ++i) {
        VERIFIER(NIVEAUX[i] > NIVEAUX[i - 1]);
    }
    return 0;
}

constexpr int deux_niveaux_voisins_restent_distincts_en_rgb565() {
    // Cinq bits de rouge : deux niveaux de moins de 8 d'écart tomberaient sur la même valeur de la dalle.
    for (int i = 1; i < NB_BARRES; ++i) {
        VERIFIER((NIVEAUX[i] >> 3) > (NIVEAUX[i - 1] >> 3));
    }
    return 0;
}

constexpr int chaque_gris_est_un_gris_pur_en_rgb565_sauf_le_blanc() {
    for (int i = 0; i < NB_BARRES - 1; ++i) {
        VERIFIER(ecart_de_teinte_rgb565(NIVEAUX[i]) == 0);
        VERIFIER(NIVEAUX[i] % 8 == 0);
    }
    VERIFIER(ecart_de_teinte_rgb565(255) == 4); // 248, 252, 248 : le blanc sature, il ne sert pas à la mesure
    return 0;
}

constexpr int la_couleur_d_une_barre_a_trois_canaux_egaux() {
    for (int i = 0; i < NB_BARRES; ++i) {
        const std::uint32_t c = couleur_rgb(i);
        VERIFIER(((c >> 16) & 0xFF) == NIVEAUX[i]);
        VERIFIER(((c >> 8) & 0xFF) == NIVEAUX[i]);
        VERIFIER((c & 0xFF) == NIVEAUX[i]);
    }
    VERIFIER(couleur_rgb(-1) == 0);
    VERIFIER(couleur_rgb(NB_BARRES) == 0);
    VERIFIER(couleur_rgb(NB_BARRES - 1) == 0xFFFFFF);
    return 0;
}

// ---- les barres sur l'écran ---------------------------------------------------------------------------------------------------------

constexpr int les_barres_couvrent_l_ecran_sans_trou_ni_recouvrement() {
    for (const int largeur : LARGEURS) {
        VERIFIER(debut_barre(0, largeur) == 0);
        VERIFIER(fin_barre(NB_BARRES - 1, largeur) == largeur);
        for (int i = 0; i < NB_BARRES; ++i) {
            VERIFIER(fin_barre(i, largeur) > debut_barre(i, largeur));
            if (i > 0) {
                VERIFIER(debut_barre(i, largeur) == fin_barre(i - 1, largeur));
            }
        }
    }
    return 0;
}

constexpr int toutes_les_barres_ont_la_meme_largeur_la_derniere_prend_le_reste() {
    for (const int largeur : LARGEURS) {
        const int w = largeur_barre(largeur);
        for (int i = 0; i < NB_BARRES - 1; ++i) {
            VERIFIER(fin_barre(i, largeur) - debut_barre(i, largeur) == w);
        }
        const int derniere = fin_barre(NB_BARRES - 1, largeur) - debut_barre(NB_BARRES - 1, largeur);
        VERIFIER(derniere >= w);
        VERIFIER(derniere < w + NB_BARRES); // le reste d'une division par treize : moins de treize pixels
    }
    VERIFIER(largeur_barre(1024) == 78); // la 7B
    VERIFIER(fin_barre(NB_BARRES - 1, 1024) - debut_barre(NB_BARRES - 1, 1024) == 88);
    return 0;
}

constexpr int chaque_colonne_est_a_une_seule_barre() {
    for (const int largeur : LARGEURS) {
        for (int x = 0; x < largeur; ++x) {
            const int i = barre_de_la_colonne(x, largeur);
            VERIFIER(i >= 0 && i < NB_BARRES);
            VERIFIER(x >= debut_barre(i, largeur) && x < fin_barre(i, largeur));
        }
        VERIFIER(barre_de_la_colonne(-1, largeur) == -1);
        VERIFIER(barre_de_la_colonne(largeur, largeur) == -1);
    }
    return 0;
}

// ---- le repère et les zones de mesure --------------------------------------------------------------------------------------------------

constexpr int le_carre_du_repere_tient_dans_la_barre_noire() {
    for (const int largeur : LARGEURS) {
        VERIFIER(COTE_REPERE <= fin_barre(0, largeur) - debut_barre(0, largeur));
    }
    VERIFIER(NIVEAUX[0] == 0); // le carré blanc se détache d'un fond noir
    return 0;
}

constexpr int une_zone_de_mesure_reste_dans_sa_barre_a_l_ecart_du_bord() {
    for (int k = 0; k < 2; ++k) {
        const int largeur = LARGEURS[k];
        const int hauteur = HAUTEURS[k];
        for (int i = 0; i < NB_BARRES; ++i) {
            const Zone z = zone_de_mesure(i, largeur, hauteur);
            const int debut = debut_barre(i, largeur);
            const int fin = fin_barre(i, largeur);
            VERIFIER(z.x1 > z.x0 && z.y1 > z.y0);
            // Du jeu de chaque côté : le film déborde d'une barre sur l'autre.
            VERIFIER(z.x0 - debut >= (fin - debut) * MARGE_COTE_PCT / 100);
            VERIFIER(fin - z.x1 >= (fin - debut) * MARGE_COTE_PCT / 100);
            VERIFIER(z.y1 == hauteur);
            // Les zones ne se touchent pas : un pixel mesuré n'appartient qu'à une barre.
            if (i > 0) {
                VERIFIER(z.x0 > zone_de_mesure(i - 1, largeur, hauteur).x1);
            }
        }
    }
    return 0;
}

constexpr int la_zone_de_mesure_evite_le_carre_du_repere() {
    for (int k = 0; k < 2; ++k) {
        const Zone z = zone_de_mesure(0, LARGEURS[k], HAUTEURS[k]);
        // Le carré occupe (0,0)-(COTE_REPERE,COTE_REPERE) : la zone commence sous lui.
        VERIFIER(z.y0 >= COTE_REPERE);
    }
    return 0;
}

} // namespace

#define LISTE(X)                                                                                                       \
    X(les_niveaux_montent_du_noir_au_blanc)                                                                            \
    X(deux_niveaux_voisins_restent_distincts_en_rgb565)                                                                \
    X(chaque_gris_est_un_gris_pur_en_rgb565_sauf_le_blanc)                                                             \
    X(la_couleur_d_une_barre_a_trois_canaux_egaux)                                                                     \
    X(les_barres_couvrent_l_ecran_sans_trou_ni_recouvrement)                                                           \
    X(toutes_les_barres_ont_la_meme_largeur_la_derniere_prend_le_reste)                                                \
    X(chaque_colonne_est_a_une_seule_barre)                                                                            \
    X(le_carre_du_repere_tient_dans_la_barre_noire)                                                                    \
    X(une_zone_de_mesure_reste_dans_sa_barre_a_l_ecart_du_bord)                                                        \
    X(la_zone_de_mesure_evite_le_carre_du_repere)

TESTS_A_LA_COMPILATION(LISTE)

int main() {
    const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
