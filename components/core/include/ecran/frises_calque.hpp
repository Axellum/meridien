// Noyau pur : le CALQUE du glissé des frises de l'accueil B (ADR-0035 ; choix d'Axel du 10/12/2026 : « au calque »). Pendant le
// glissé, la frise qui suit le doigt n'est plus redessinée à chaque mouvement : l'image de TOUTE sa bande, préparée d'avance dans la
// PSRAM, est déplacée par-dessus et la cache (une image opaque déclarée couvrante : LVGL ne repeint qu'elle). Ce qui se décide sans
// LVGL est ici :
//   - les TRANCHES : la bande est dessinée par morceaux de la largeur de la frise, un morceau à la fois, pour ne jamais tenir l'écran
//     plus longtemps qu'un repeint de la frise ;
//   - les COLONNES d'une tranche : celles qui la touchent et une voisine de chaque côté (la ligne de la lumière va du milieu d'une
//     colonne au milieu de la suivante, une étiquette déborde un peu de sa colonne : sans la voisine, la tranche couperait le dessin) ;
//     trois quand la bande porte aussi la courbe des températures (mode A : sa pente en une colonne dépend de ses voisines) ;
//   - les COINS DU VERRE : la carte des heures a des coins arrondis qui entrent dans le rectangle de sa frise ; ils ne glissent pas avec
//     elle. Des morceaux fixes, opaques sur le filet de la carte et au-delà, transparents dans le verre, sont posés sur le calque.
// C++17 standard, aucun include ESP-IDF ni LVGL, évaluable à la compilation (test/host/test_frises_calque.cpp).
#pragma once

#include <cstdint>

#include "ecran/frises_glisse.hpp"

namespace ecran::calque {

struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
};

constexpr bool vide(const Rect &r) noexcept { return r.w <= 0 || r.h <= 0; }

// L'intersection de deux rectangles (vide s'ils ne se touchent pas).
constexpr Rect inter(const Rect &a, const Rect &b) noexcept {
    const int x0 = a.x > b.x ? a.x : b.x;
    const int y0 = a.y > b.y ? a.y : b.y;
    const int x1 = a.x + a.w < b.x + b.w ? a.x + a.w : b.x + b.w;
    const int y1 = a.y + a.h < b.y + b.h ? a.y + a.h : b.y + b.h;
    if (x1 <= x0 || y1 <= y0) {
        return {};
    }
    return {x0, y0, x1 - x0, y1 - y0};
}

// ---- les tranches -----------------------------------------------------------------------------------------------------------------

// La tranche `i` d'une bande large de `largeur` pixels coupée tous les `pas` pixels : [debut, fin) de la bande. La dernière est plus
// courte si `pas` ne tombe pas juste ; au-delà, une tranche vide.
struct Tranche {
    int debut = 0;
    int fin = 0;
};

constexpr int nb_tranches(int largeur, int pas) noexcept {
    return largeur > 0 && pas > 0 ? (largeur + pas - 1) / pas : 0;
}

constexpr Tranche tranche(int largeur, int pas, int i) noexcept {
    if (i < 0 || i >= nb_tranches(largeur, pas)) {
        return {};
    }
    const int debut = i * pas;
    return {debut, debut + pas < largeur ? debut + pas : largeur};
}

// ---- les colonnes d'une tranche -------------------------------------------------------------------------------------------------

// Les colonnes [premiere, derniere] de la bande `b` à poser pour dessiner [x0, x1) de la bande exactement comme la bande entière :
// celles qui touchent la tranche et `voisines` de chaque côté (bornées à la bande). Vide (derniere < premiere) pour une tranche vide
// ou hors de la bande.
constexpr glisse::Plage colonnes(const glisse::Bande &b, int x0, int x1, int voisines = 1) noexcept {
    glisse::Plage p;
    if (!glisse::valide(b) || x1 <= x0 || x1 <= 0 || x0 >= glisse::bord(b, b.n_total)) {
        return p;
    }
    int premiere = 0;
    while (premiere + 1 < b.n_total && glisse::bord(b, premiere + 1) <= x0) {
        ++premiere;
    }
    int derniere = premiere;
    while (derniere + 1 < b.n_total && glisse::bord(b, derniere + 1) < x1) {
        ++derniere;
    }
    p.premiere = premiere > voisines ? premiere - voisines : 0;
    p.derniere = derniere + voisines < b.n_total ? derniere + voisines : b.n_total - 1;
    return p;
}

// ---- les coins du verre -----------------------------------------------------------------------------------------------------------

// Les coins de la carte `carte` (rayon des coins : `rayon` pixels, arrondi au-dessus) qui entrent dans le rectangle `frise` : au plus
// quatre carrés de côté rayon + 1 (le pixel d'anticrénelage), coupés à la frise. Rend leur nombre ; `sortie` en reçoit autant.
constexpr int coins(const Rect &frise, const Rect &carte, int rayon, Rect (&sortie)[4]) noexcept {
    if (vide(frise) || vide(carte) || rayon < 0) {
        return 0;
    }
    const int c = rayon + 1;
    const Rect carres[4] = {{carte.x, carte.y, c, c},
                            {carte.x + carte.w - c, carte.y, c, c},
                            {carte.x, carte.y + carte.h - c, c, c},
                            {carte.x + carte.w - c, carte.y + carte.h - c, c, c}};
    int n = 0;
    for (const Rect &carre : carres) {
        const Rect r = inter(carre, frise);
        if (!vide(r)) {
            sortie[n++] = r;
        }
    }
    return n;
}

// Le pixel (x, y) de l'écran appartient au bord fixe de la carte : sur son filet (épaisseur `filet` pixels, dedans) ou au-delà, ou à
// un pixel du filet vers l'intérieur (l'anticrénelage de son bord intérieur). Sinon il est dans le verre plein, où la frise glisse.
// `rayon` : celui des coins de la carte, en pixels.
constexpr bool sur_le_bord(int x, int y, const Rect &carte, float rayon, float filet) noexcept {
    const float m = filet + 1.0F;
    const float px = static_cast<float>(x) + 0.5F; // le centre du pixel
    const float py = static_cast<float>(y) + 0.5F;
    const float x0 = static_cast<float>(carte.x) + m;
    const float y0 = static_cast<float>(carte.y) + m;
    const float x1 = static_cast<float>(carte.x + carte.w) - m;
    const float y1 = static_cast<float>(carte.y + carte.h) - m;
    if (px < x0 || px > x1 || py < y0 || py > y1) {
        return true;
    }
    // Le verre plein : le rectangle intérieur au filet, aux coins de rayon `rayon - m`.
    const float r = rayon - m > 0.0F ? rayon - m : 0.0F;
    const float cx = px < x0 + r ? x0 + r : (px > x1 - r ? x1 - r : px);
    const float cy = py < y0 + r ? y0 + r : (py > y1 - r ? y1 - r : py);
    const float dx = px - cx;
    const float dy = py - cy;
    return dx * dx + dy * dy > r * r;
}

// ---- les coins du ciel (ADR-0039) ---------------------------------------------------------------------------------------------------

namespace detail {
constexpr std::uint32_t racine(std::uint32_t v) noexcept {
    std::uint32_t r = 0;
    for (std::uint32_t bit = 1U << 30; bit != 0; bit >>= 2) {
        if (v >= r + bit) {
            v -= r + bit;
            r = (r >> 1) + bit;
        } else {
            r >>= 1;
        }
    }
    return r;
}
} // namespace detail

// La part (0..255) du pixel (x, y) couverte par le rectangle `r` aux coins arrondis : `rayon_haut` pour ses deux coins du haut,
// `rayon_bas` pour ceux du bas (pixels ; 0 : un coin droit). Le bord d'un coin est anticrénelé sur un pixel (la distance du centre du
// pixel à l'arc, bornée à un demi-pixel de chaque côté) ; les côtés droits tombent entre deux pixels. Le même calcul fait le masque de
// l'image du ciel d'une frise au repos et celui des coins fixes posés sur la bande du glissé : au glissé, rien ne saute.
constexpr int couverture(int x, int y, const Rect &r, int rayon_haut, int rayon_bas) noexcept {
    if (vide(r) || x < r.x || y < r.y || x >= r.x + r.w || y >= r.y + r.h) {
        return 0;
    }
    const bool haut = 2 * (y - r.y) < r.h;
    int rayon = haut ? rayon_haut : rayon_bas;
    rayon = rayon < 0 ? 0 : rayon;
    rayon = 2 * rayon > r.w ? r.w / 2 : rayon;
    rayon = 2 * rayon > r.h ? r.h / 2 : rayon;
    if (rayon == 0) {
        return 255;
    }
    const std::int64_t px = static_cast<std::int64_t>(x) * 256 + 128; // le centre du pixel, en 256es
    const std::int64_t py = static_cast<std::int64_t>(y) * 256 + 128;
    const std::int64_t x0 = static_cast<std::int64_t>(r.x + rayon) * 256;
    const std::int64_t x1 = static_cast<std::int64_t>(r.x + r.w - rayon) * 256;
    const std::int64_t cy =
        haut ? static_cast<std::int64_t>(r.y + rayon) * 256 : static_cast<std::int64_t>(r.y + r.h - rayon) * 256;
    if ((px >= x0 && px <= x1) || (haut ? py >= cy : py <= cy)) {
        return 255; // hors des carrés des coins
    }
    const std::int64_t dx = px < x0 ? x0 - px : px - x1;
    const std::int64_t dy = haut ? cy - py : py - cy;
    const auto d = static_cast<std::int64_t>(detail::racine(static_cast<std::uint32_t>(dx * dx + dy * dy)));
    std::int64_t v = static_cast<std::int64_t>(rayon) * 256 - d + 128; // 0..256 sur le pixel du bord
    v = v < 0 ? 0 : (v > 256 ? 256 : v);
    return static_cast<int>(v * 255 / 256);
}

// ---- les cases (13/12/2026, ADR-0042) ---------------------------------------------------------------------------------------------

// Les frises en cases (la carte Vigie de Home Assistant) : chaque colonne de la bande `b` porte une case, le rectangle de la colonne
// moins `marge` pixels de chaque côté, haute de `h` pixels, aux quatre coins de `rayon`. La part (0..255) du pixel (`x` depuis le bord
// gauche de la bande, `y` depuis le haut des cases) couverte par la case de sa colonne : 0 entre deux cases et hors de la bande. Le
// même calcul fait le masque du ciel au repos et le découpage des tranches de la bande du glissé : au glissé, rien ne saute.
constexpr int couverture_case(const glisse::Bande &b, int x, int y, int h, int marge, int rayon) noexcept {
    if (!glisse::valide(b) || x < 0 || x >= glisse::bord(b, b.n_total)) {
        return 0;
    }
    int i = static_cast<int>(static_cast<std::int64_t>(x) * b.n_visibles / b.largeur);
    i = i < 0 ? 0 : (i > b.n_total - 1 ? b.n_total - 1 : i);
    while (i > 0 && x < glisse::bord(b, i)) {
        --i;
    }
    while (i < b.n_total - 1 && x >= glisse::bord(b, i + 1)) {
        ++i;
    }
    const int x0 = glisse::bord(b, i) + marge;
    const Rect c = {x0, 0, glisse::bord(b, i + 1) - marge - x0, h};
    return couverture(x, y, c, rayon, rayon);
}

} // namespace ecran::calque
