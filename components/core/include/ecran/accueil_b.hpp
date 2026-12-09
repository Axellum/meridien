// Noyau pur : la MISE EN PAGE de l'accueil B, « la colonne de gauche » (ADR-0032). C++17 standard, aucun include ESP-IDF ni LVGL,
// évaluable à la compilation (test/host/test_accueil_b.cpp).
//
// L'esquisse validée par Axel le 09/12/2026 (brouillons/meridien-refonte/esquisses.js, esquisseB et esquisseBPortrait) est dessinée
// en unités de la 7B : 1024 x 600 en paysage, 600 x 1024 en portrait. Un écran d'une autre taille la met à l'échelle par
// k = min(largeur / 1024, hauteur / 600) (portrait : / 600 et / 1024) ; la place en plus va aux frises (plus de colonnes d'heures,
// des jours plus larges ou plus hauts), jamais à des textes plus gros.
//
//   paysage                                       portrait
//   +-- maintenant --+-- heures -------------+     +-- maintenant (lieu, alerte, heure, météo) --+
//   | lieu    alerte | pluie | 11 h 12 h ... |     | vent      | pression                         |
//   | 10:40  mercredi|  de   |               |     | humidité  | nuages                           |
//   | 11°  Averse    | l'heure               |     | soleil (arc, lever, coucher, lune)           |
//   | (pastilles)    +-----------------------+     | pluie de l'heure | 11 h 12 h ...             |
//   +-- vent --+ pression +-- 7 jours -------+     | 7 jours                                     |
//   | humidité | nuages   |                  |     +---------------------------------------------+
//   +-- soleil ----------+                   |
//
// Paysage : la rangée des pastilles (mode automatique, « sur la normale », « Exemple », données périmées) agrandit la carte du moment
// de 34 unités quand elle a quelque chose à dire, au détriment de la carte du soleil. Portrait : elles sont sur la ligne du lieu.
#pragma once

#include <cstdint>

namespace ecran::accueil_b {

struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
};

constexpr bool contient(const Rect &a, const Rect &b) noexcept { // b est dans a
    return b.x >= a.x && b.y >= a.y && b.x + b.w <= a.x + a.w && b.y + b.h <= a.y + a.h;
}

constexpr bool se_touchent(const Rect &a, const Rect &b) noexcept { // les intérieurs se recouvrent
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

inline constexpr int REF_LONG = 1024;
inline constexpr int REF_COURT = 600;
inline constexpr int RANGEE_PASTILLES = 34; // unités ajoutées à la carte du moment en paysage
inline constexpr int COLONNE_HEURE = 52;    // largeur visée d'une colonne d'heure, en unités
inline constexpr int NB_JOURS = 7;

enum Tuile : int { T_VENT, T_PRESSION, T_HUMIDITE, T_NUAGES, T_NOMBRE };

struct Disposition {
    bool portrait = false;
    int k_pm = 1000; // échelle : pixels par unité, en millièmes
    Rect
        carte; // la carte du moment : lieu, alerte, heure, date, météo du moment (et la rangée des pastilles en paysage)
    Rect pastilles; // la place des pastilles (paysage : rangée en bas de la carte ; portrait : la ligne du lieu)
    Rect tuiles[T_NOMBRE];
    Rect bloc_tuiles; // les quatre tuiles ensemble : la grande carte d'une alerte orange ou rouge s'y pose
    Rect soleil;
    Rect heures;  // la carte de la frise des heures
    Rect colonne; // la colonne « maintenant » (la pluie de l'heure), dans la carte des heures
    Rect frise;   // les colonnes d'heures, à droite de la colonne « maintenant »
    int n_heures = 0;
    Rect jours;
    int n_jours = NB_JOURS;
};

namespace detail {

// Une longueur en MILLIÈMES d'unité -> pixels (arrondi au plus proche).
constexpr int en_px(std::int64_t milli_unites, int k_pm) noexcept {
    const std::int64_t v = milli_unites * k_pm;
    return static_cast<int>((v >= 0 ? v + 500000 : v - 500000) / 1000000);
}

// Un rectangle par ses BORDS en millièmes d'unité : deux rectangles qui se touchent en unités se touchent encore en pixels.
constexpr Rect bords(std::int64_t x0, std::int64_t y0, std::int64_t x1, std::int64_t y1, int k_pm) noexcept {
    const int px0 = en_px(x0, k_pm);
    const int py0 = en_px(y0, k_pm);
    return {px0, py0, en_px(x1, k_pm) - px0, en_px(y1, k_pm) - py0};
}

constexpr std::int64_t u(int unites) noexcept { return static_cast<std::int64_t>(unites) * 1000; }

constexpr Rect reunion(const Rect &a, const Rect &b) noexcept {
    const int x0 = a.x < b.x ? a.x : b.x;
    const int y0 = a.y < b.y ? a.y : b.y;
    const int x1 = a.x + a.w > b.x + b.w ? a.x + a.w : b.x + b.w;
    const int y1 = a.y + a.h > b.y + b.h ? a.y + a.h : b.y + b.h;
    return {x0, y0, x1 - x0, y1 - y0};
}

// Nombre de colonnes d'environ COLONNE_HEURE unités dans `largeur_milli` (au moins 1).
constexpr int colonnes(std::int64_t largeur_milli) noexcept {
    const std::int64_t n = (largeur_milli + u(COLONNE_HEURE) / 2) / u(COLONNE_HEURE);
    return n < 1 ? 1 : static_cast<int>(n);
}

} // namespace detail

// La mise en page pour un écran de `largeur` x `hauteur` pixels. `pastilles` : la rangée des pastilles a quelque chose à dire
// (paysage seulement ; en portrait elles sont sur la ligne du lieu et ne changent rien).
constexpr Disposition disposer(int largeur, int hauteur, bool pastilles) noexcept {
    using detail::bords;
    using detail::u;
    Disposition d;
    if (largeur <= 0 || hauteur <= 0) {
        return d;
    }
    d.portrait = hauteur > largeur;
    const int ref_l = d.portrait ? REF_COURT : REF_LONG;
    const int ref_h = d.portrait ? REF_LONG : REF_COURT;
    const int kl = largeur * 1000 / ref_l;
    const int kh = hauteur * 1000 / ref_h;
    d.k_pm = kl < kh ? kl : kh;
    if (d.k_pm <= 0) {
        return d;
    }
    const int k = d.k_pm;
    // L'écran en millièmes d'unité ; R et B sont les bords droit et bas utiles (marge de 12 unités).
    const std::int64_t wl = static_cast<std::int64_t>(largeur) * 1000000 / k;
    const std::int64_t hl = static_cast<std::int64_t>(hauteur) * 1000000 / k;
    const std::int64_t R = wl - u(12);
    const std::int64_t B = hl - u(12);

    if (!d.portrait) {
        const int extra = pastilles ? RANGEE_PASTILLES : 0;
        d.carte = bords(u(12), u(12), u(312), u(208 + extra), k);
        d.pastilles = pastilles ? bords(u(22), u(208 + extra - 32), u(302), u(208 + extra - 6), k) : Rect{};
        for (int i = 0; i < T_NOMBRE; ++i) {
            const int c = i % 2;
            const int r = i / 2;
            d.tuiles[i] =
                bords(u(12 + c * 154), u(216 + extra + r * 88), u(12 + c * 154 + 146), u(216 + extra + r * 88 + 80), k);
        }
        d.soleil = bords(u(12), u(392 + extra), u(312), B, k);
        d.heures = bords(u(324), u(12), R, u(212), k);
        d.colonne = bords(u(328), u(16), u(484), u(208), k);
        const std::int64_t x0 = u(490);
        const std::int64_t x1 = R - u(4);
        d.frise = bords(x0, u(16), x1, u(208), k);
        d.n_heures = detail::colonnes(x1 - x0);
        d.jours = bords(u(324), u(220), R, B, k);
    } else {
        d.carte = bords(u(12), u(12), R, u(152), k);
        d.pastilles = bords(u(48), u(20), R - u(10), u(46), k);
        const std::int64_t tw = (R - u(12) - u(8)) / 2;
        for (int i = 0; i < T_NOMBRE; ++i) {
            const int c = i % 2;
            const int r = i / 2;
            const std::int64_t x = u(12) + c * (tw + u(8));
            d.tuiles[i] = bords(x, u(160 + r * 80), x + tw, u(160 + r * 80 + 72), k);
        }
        d.soleil = bords(u(12), u(320), R, u(430), k);
        d.heures = bords(u(12), u(438), R, u(638), k);
        d.colonne = bords(u(16), u(442), u(156), u(634), k);
        const std::int64_t x0 = u(162);
        const std::int64_t x1 = R - u(4);
        d.frise = bords(x0, u(442), x1, u(634), k);
        d.n_heures = detail::colonnes(x1 - x0);
        d.jours = bords(u(12), u(646), R, B, k);
    }
    d.bloc_tuiles = detail::reunion(d.tuiles[T_VENT], d.tuiles[T_NUAGES]);
    return d;
}

// Une longueur de l'esquisse (en unités) -> pixels de l'écran.
constexpr int px(int unites, int k_pm) noexcept { return detail::en_px(detail::u(unites), k_pm); }

// Le bord gauche de la colonne `i` sur `n` dans [x, x + w) : les colonnes se touchent sans trou ni recouvrement.
constexpr int bord_colonne(int x, int w, int n, int i) noexcept {
    return n > 0 ? x + static_cast<int>((static_cast<std::int64_t>(w) * i + n / 2) / n) : x;
}

} // namespace ecran::accueil_b
