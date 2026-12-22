// Noyau pur : la MIRE DE GRIS du banc du « flash blanc » de la 7B (15/12/2026). C++17 standard, aucun include ESP-IDF ni LVGL, évaluable
// à la compilation (test/host/test_mire_gris.cpp).
//
// Pourquoi une mire : le flash est un saut de lumière de ≈ 50 ms, la même image dessus. On ne sait pas si c'est le rétroéclairage qui
// monte (toutes les zones multipliées par le même facteur de lumière) ou la dalle qui change de niveau de noir ou de courbe (les zones
// sombres montent beaucoup plus, en proportion, que les claires). Treize barres verticales de gris, filmées pendant que la carte fait
// ses requêtes, donnent la réponse : tools/analyser_mire.py compare, barre par barre, la lumière avant et au pic du flash.
// Depuis le 22/12/2026 les films déjà pris désignent la dalle : la mire ne sert plus qu'à le confirmer.
//
// Les barres sont de largeur égale (la dernière prend le reste), de pleine hauteur, du plus sombre à gauche au plus clair à droite. Un
// carré blanc au coin haut-gauche (sur la barre noire) dit au film où est le coin de la dalle. La zone de mesure de chaque barre laisse
// de côté le haut (où est le carré) et les bords (où le film déborde d'une barre sur l'autre) : tools/analyser_mire.py les reprend.
#pragma once

#include <cstdint>

namespace ecran::mire_gris {

inline constexpr int NB_BARRES = 13;

// Niveaux de gris sRGB 8 bits (R = G = B). Multiples de 8 : le Tab5 et la 7B reçoivent leurs pixels en RGB565 (5 bits de rouge et de
// bleu, 6 de vert) et un multiple de 8 y est exact sur les trois canaux, donc la barre reste un gris pur. 255 est le blanc.
inline constexpr std::uint8_t NIVEAUX[NB_BARRES] = {0, 8, 16, 24, 32, 48, 64, 96, 128, 160, 192, 224, 255};

inline constexpr int COTE_REPERE = 48; // le carré blanc du coin haut-gauche, en pixels de l'écran

inline constexpr int MARGE_HAUT_PCT = 15; // le haut d'une barre laissé de côté (le carré du repère y est)
inline constexpr int MARGE_COTE_PCT = 20; // de chaque côté d'une barre, en pourcentage de sa largeur

struct Zone {
    int x0; // inclus
    int y0;
    int x1; // exclu
    int y1;
};

// Largeur d'une barre ordinaire ; la dernière prend ce qui reste de la largeur de l'écran.
constexpr int largeur_barre(int largeur_ecran) noexcept { return largeur_ecran / NB_BARRES; }

constexpr int debut_barre(int i, int largeur_ecran) noexcept { return i * largeur_barre(largeur_ecran); }

constexpr int fin_barre(int i, int largeur_ecran) noexcept {
    return i >= NB_BARRES - 1 ? largeur_ecran : (i + 1) * largeur_barre(largeur_ecran);
}

// La barre qui porte la colonne `x` (hors de l'écran : -1).
constexpr int barre_de_la_colonne(int x, int largeur_ecran) noexcept {
    if (x < 0 || x >= largeur_ecran) {
        return -1;
    }
    for (int i = 0; i < NB_BARRES; ++i) {
        if (x < fin_barre(i, largeur_ecran)) {
            return i;
        }
    }
    return -1;
}

// Le rectangle où l'on mesure la barre `i` : à l'écart du haut et des bords de la barre.
constexpr Zone zone_de_mesure(int i, int largeur_ecran, int hauteur_ecran) noexcept {
    const int debut = debut_barre(i, largeur_ecran);
    const int fin = fin_barre(i, largeur_ecran);
    const int marge = (fin - debut) * MARGE_COTE_PCT / 100;
    return Zone{debut + marge, hauteur_ecran * MARGE_HAUT_PCT / 100, fin - marge, hauteur_ecran};
}

// Le gris de la barre `i`, en 0xRRGGBB. Hors des barres : noir.
constexpr std::uint32_t couleur_rgb(int i) noexcept {
    if (i < 0 || i >= NB_BARRES) {
        return 0;
    }
    const std::uint32_t n = NIVEAUX[i];
    return (n << 16) | (n << 8) | n;
}

inline constexpr std::uint32_t COULEUR_REPERE = 0xFFFFFF;

// Le plus grand écart entre les trois canaux d'un gris de `niveau` une fois réduit en RGB565 (rouge et bleu sur 5 bits, vert sur 6, bits
// bas à zéro) : 0 = la barre reste un gris pur. Le blanc (255) n'est pas exact (248, 252, 248) et ne sert pas à la mesure : il sature.
constexpr int ecart_de_teinte_rgb565(int niveau) noexcept {
    const int r = (niveau >> 3) << 3;
    const int g = (niveau >> 2) << 2;
    return g > r ? g - r : r - g;
}

} // namespace ecran::mire_gris
