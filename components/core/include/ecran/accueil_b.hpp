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
//   | lieu    alerte | 10 h 40 | 11 h 12 h ..|     | vent      | pression                         |
//   | 10:40  mercredi| (pluie  |             |     | humidité  | nuages                           |
//   | 11°  Averse    | par 5 min)            |     | soleil (arc, lever, coucher, lune)           |
//   | (pastilles)    +-----------------------+     | 10 h 40 | 11 h 12 h ...                      |
//   +-- vent --+ pression +-- 7 jours -------+     | 7 jours                                     |
//   | humidité | nuages   |                  |     +---------------------------------------------+
//   +-- soleil ----------+                   |
//
// Paysage : la rangée des pastilles (mode automatique, « sur la normale », « Exemple », données périmées) agrandit la carte du moment
// de 34 unités quand elle a quelque chose à dire, au détriment de la carte du soleil. Portrait : elles sont sur la ligne du lieu.
// Quand elles ne tiennent pas sur une ligne, elles passent sur une deuxième rangée (choix d'Axel du 09/12/2026) : 32 unités de plus,
// prises sur le soleil en paysage, sur les sept jours en portrait (la deuxième rangée y est sous la ligne du lieu, l'heure et la météo
// descendent d'autant). `ranger` dit quelle pastille va sur quelle rangée.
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
inline constexpr int PAS_RANGEE = 32;       // une rangée de plus : 26 unités de pastille et 6 d'écart
inline constexpr int MAX_RANGEES = 2;
// Les frises en cases (choix d'Axel du 13/12/2026, « A · 6 h, 5 jours » : les cases de la carte Vigie de Home Assistant, ADR-0042).
// Largeur visée d'une colonne d'heure, en unités : à la 7B, huit colonnes de 86 unités, dont deux pour la case « maintenant » et six
// heures (91 unités et une colonne « maintenant » de 128 avant).
inline constexpr int COLONNE_HEURE = 84;
// La case « maintenant » (de maintenant à + 1 h, avec la pluie par 5 min) : deux colonnes, comme la carte.
inline constexpr int COLONNES_MAINTENANT = 2;
// Les hauteurs : 276 unités d'heures ; un écart de 8, la légende de la pluie sur 18, puis les jours jusqu'en bas (274 unités à la 7B :
// les deux frises à peu près aussi hautes ; 200 et 368 avant).
inline constexpr int HAUTEUR_HEURES = 276;
inline constexpr int ECART_LEGENDE = 8;
inline constexpr int HAUTEUR_LEGENDE = 18;
inline constexpr int NB_JOURS = 5; // cinq jours visibles, plus larges ; les autres (14 au plus) au glissé (ADR-0039)

enum Tuile : int { T_VENT, T_PRESSION, T_HUMIDITE, T_NUAGES, T_NOMBRE };

struct Disposition {
    bool portrait = false;
    int k_pm = 1000; // échelle : pixels par unité, en millièmes
    Rect
        carte; // la carte du moment : lieu, alerte, heure, date, météo du moment (et la rangée des pastilles en paysage)
    Rect
        pastilles; // la place des pastilles (paysage : rangées en bas de la carte ; portrait : la ligne du lieu et celle d'en dessous)
    int rangees = 0;          // 0 (rien à dire), 1 ou 2
    Rect rangee[MAX_RANGEES]; // chaque rangée ; en portrait la première est la ligne du lieu (la ville la précède)
    int decalage = 0;         // portrait : pixels dont l'heure et la météo descendent sous la deuxième rangée
    Rect tuiles[T_NOMBRE];
    Rect bloc_tuiles; // les quatre tuiles ensemble : la grande carte d'une alerte orange ou rouge s'y pose
    Rect soleil;
    Rect heures; // les heures : la case « maintenant » et la frise
    Rect
        colonne; // les COLONNES_MAINTENANT colonnes de la case « maintenant » (la première heure et sa pluie), qui touchent la frise
    Rect frise; // les colonnes d'heures, à droite de la case « maintenant »
    int n_heures = 0;
    Rect legende; // la légende de la pluie, au-dessus des jours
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

// Les heures, la légende de la pluie et les jours, de `x0` à `x1` (millièmes d'unité), à partir de `haut` (unités) jusqu'à `bas`
// (millièmes) : les heures sur HAUTEUR_HEURES unités, en colonnes d'environ COLONNE_HEURE unités, dont COLONNES_MAINTENANT pour la
// case « maintenant » et une heure au moins pour la frise ; la légende sous un écart ; les jours jusqu'en bas.
constexpr void heures_et_jours(Disposition &d, std::int64_t x0, std::int64_t x1, int haut, std::int64_t bas,
                               int k) noexcept {
    const int bas_heures = haut + HAUTEUR_HEURES;
    const int haut_jours = bas_heures + ECART_LEGENDE + HAUTEUR_LEGENDE;
    d.heures = bords(x0, u(haut), x1, u(bas_heures), k);
    const int c = colonnes(x1 - x0);
    const int n = c > COLONNES_MAINTENANT ? c : COLONNES_MAINTENANT + 1;
    const std::int64_t xm = x0 + (x1 - x0) * COLONNES_MAINTENANT / n;
    d.colonne = bords(x0, u(haut), xm, u(bas_heures), k);
    d.frise = bords(xm, u(haut), x1, u(bas_heures), k);
    d.n_heures = n - COLONNES_MAINTENANT;
    d.legende = bords(x0, u(bas_heures + ECART_LEGENDE), x1, u(haut_jours), k);
    d.jours = bords(x0, u(haut_jours), x1, bas, k);
}

} // namespace detail

// La mise en page pour un écran de `largeur` x `hauteur` pixels. `rangees` : le nombre de rangées de pastilles (0 : rien à dire ; au
// plus MAX_RANGEES). En portrait la première est sur la ligne du lieu et ne change rien ; la deuxième, sous elle, fait tout descendre.
constexpr Disposition disposer(int largeur, int hauteur, int rangees) noexcept {
    using detail::bords;
    using detail::u;
    Disposition d;
    if (largeur <= 0 || hauteur <= 0) {
        return d;
    }
    const int n = rangees < 0 ? 0 : (rangees > MAX_RANGEES ? MAX_RANGEES : rangees);
    d.rangees = n;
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
        const int extra = n > 0 ? RANGEE_PASTILLES + (n - 1) * PAS_RANGEE : 0;
        d.carte = bords(u(12), u(12), u(312), u(208 + extra), k);
        // Les rangées en bas de la carte, la dernière à 6 unités du bord.
        for (int i = 0; i < n; ++i) {
            const int bas = 208 + extra - 6 - (n - 1 - i) * PAS_RANGEE;
            d.rangee[i] = bords(u(22), u(bas - 26), u(302), u(bas), k);
        }
        d.pastilles = n > 0 ? detail::reunion(d.rangee[0], d.rangee[n - 1]) : Rect{};
        for (int i = 0; i < T_NOMBRE; ++i) {
            const int c = i % 2;
            const int r = i / 2;
            d.tuiles[i] =
                bords(u(12 + c * 154), u(216 + extra + r * 88), u(12 + c * 154 + 146), u(216 + extra + r * 88 + 80), k);
        }
        d.soleil = bords(u(12), u(392 + extra), u(312), B, k);
        detail::heures_et_jours(d, u(324), R, 12, B, k);
    } else {
        // La deuxième rangée est sous la ligne du lieu : tout ce qui suit descend de `dec` unités, les sept jours rétrécissent.
        const int dec = n > 1 ? (n - 1) * PAS_RANGEE : 0;
        d.carte = bords(u(12), u(12), R, u(152 + dec), k);
        for (int i = 0; i < n; ++i) {
            d.rangee[i] = bords(u(48), u(20 + i * PAS_RANGEE), R - u(10), u(46 + i * PAS_RANGEE), k);
        }
        d.pastilles = bords(u(48), u(20), R - u(10), u(46 + dec), k); // la ligne du lieu (et celle d'en dessous)
        d.decalage = detail::en_px(u(dec), k);
        const std::int64_t tw = (R - u(12) - u(8)) / 2;
        for (int i = 0; i < T_NOMBRE; ++i) {
            const int c = i % 2;
            const int r = i / 2;
            const std::int64_t x = u(12) + c * (tw + u(8));
            d.tuiles[i] = bords(x, u(160 + dec + r * 80), x + tw, u(160 + dec + r * 80 + 72), k);
        }
        d.soleil = bords(u(12), u(320 + dec), R, u(430 + dec), k);
        detail::heures_et_jours(d, u(12), R, 438 + dec, B, k);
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

// ---- les pastilles : qui va sur quelle rangée -----------------------------------------------------------------------------------
//
// Dans l'ordre : le mode, « Auto en pause » et la normale à gauche ; les données périmées et « Exemple » à droite, collées au bord.
// Rien n'est masqué et aucune police n'est réduite. Le mode et « Auto en pause » restent sur la première rangée ; la normale, les
// données périmées et « Exemple » vont là où il reste le moins de texte coupé. Ordre de préférence : (1) le moins de pixels hors de
// la rangée, (2) le moins de texte coupé par « … », (3) le moins de rangées, (4) la forme longue des données périmées (elle dit
// l'heure), (5) le moins de pastilles déplacées, en déplaçant d'abord les dernières. Une rangée trop courte coupe le mode et la
// normale au prorata de leur longueur, puis les données périmées, jamais sous `plancher` pixels ; « Auto en pause » et « Exemple »
// ne le sont jamais.
enum Pastille : int { P_MODE, P_PAUSE, P_NORMALE, P_PERIMEE, P_EXEMPLE, P_NOMBRE };

struct Mesures {
    int w[P_NOMBRE] =
        {}; // largeurs en pixels, 0 : absente ; P_PERIMEE : la forme longue (« Données de 9 h 47 · périmées »)
    int perimee_courte = 0; // la forme courte (« Données périmées ») ; 0 : aucune
};

struct Rangement {
    int rangees = 0;           // 0 : rien à montrer
    int rangee[P_NOMBRE] = {}; // la rangée de chaque pastille (0 ou 1)
    int w[P_NOMBRE] = {};      // la largeur à dessiner, coupée si la place manque ; 0 : absente
    bool courte = false;       // les données périmées sous leur forme courte
    int coupe = 0;             // pixels de texte repris par « … », toutes rangées comprises
    int deborde = 0;           // pixels qui ne tiennent toujours pas
};

namespace detail {

// La largeur prise par la rangée `r` : ses pastilles et un écart entre deux voisines.
constexpr int occupe(const int *w, const int *rangee, int r, int ecart) noexcept {
    int somme = 0;
    int n = 0;
    for (int p = 0; p < P_NOMBRE; ++p) {
        if (w[p] > 0 && rangee[p] == r) {
            somme += w[p];
            ++n;
        }
    }
    return somme + (n > 1 ? (n - 1) * ecart : 0);
}

// Coupe la rangée `r` pour qu'elle tienne dans `largeur` : le mode et la normale au prorata, puis les données périmées.
constexpr void couper(int *w, const int *rangee, int r, int largeur, int ecart, int plancher) noexcept {
    constexpr int passes[2][3] = {{2, P_MODE, P_NORMALE}, {1, P_PERIMEE, P_PERIMEE}}; // { nombre, pastilles... }
    for (const auto &passe : passes) {
        const int exces = occupe(w, rangee, r, ecart) - largeur;
        if (exces <= 0) {
            return;
        }
        int souple = 0;
        for (int j = 1; j <= passe[0]; ++j) {
            const int p = passe[j];
            souple += rangee[p] == r && w[p] > plancher ? w[p] - plancher : 0;
        }
        for (int j = 1; j <= passe[0] && souple > 0; ++j) {
            const int p = passe[j];
            if (rangee[p] == r && w[p] > plancher) {
                const int part = ((w[p] - plancher) * exces + souple - 1) / souple;
                w[p] -= part < w[p] - plancher ? part : w[p] - plancher;
            }
        }
    }
}

struct Cout {
    int deborde, coupe, rangees, courte, deplacees, poids;
};

constexpr bool meilleur_que(const Cout &a, const Cout &b) noexcept {
    const int va[6] = {a.deborde, a.coupe, a.rangees, a.courte, a.deplacees, a.poids};
    const int vb[6] = {b.deborde, b.coupe, b.rangees, b.courte, b.deplacees, b.poids};
    for (int i = 0; i < 6; ++i) {
        if (va[i] != vb[i]) {
            return va[i] < vb[i];
        }
    }
    return false;
}

} // namespace detail

// Range les pastilles mesurées `m` sur au plus `max_rangees` rangées de `largeur[r]` pixels, `ecart` pixels entre deux pastilles.
constexpr Rangement ranger(const Mesures &m, const int (&largeur)[MAX_RANGEES], int ecart, int plancher,
                           int max_rangees) noexcept {
    Rangement meilleur;
    bool present = false;
    for (int p = 0; p < P_NOMBRE; ++p) {
        present = present || m.w[p] > 0;
    }
    if (!present) {
        return meilleur;
    }
    const int max_r = max_rangees < 1 ? 1 : (max_rangees > MAX_RANGEES ? MAX_RANGEES : max_rangees);
    const bool deux_formes = m.w[P_PERIMEE] > 0 && m.perimee_courte > 0 && m.perimee_courte < m.w[P_PERIMEE];
    constexpr int libres[3] = {P_NORMALE, P_PERIMEE, P_EXEMPLE}; // celles qui peuvent descendre
    detail::Cout cout_meilleur{};
    bool trouve = false;
    for (int nr = 1; nr <= max_r; ++nr) {
        for (int masque = 0; masque < (nr == 1 ? 1 : 8); ++masque) {
            for (int forme = 0; forme < (deux_formes ? 2 : 1); ++forme) {
                Rangement c;
                c.rangees = nr;
                c.courte = forme == 1;
                for (int p = 0; p < P_NOMBRE; ++p) {
                    c.w[p] = m.w[p];
                }
                if (c.courte) {
                    c.w[P_PERIMEE] = m.perimee_courte;
                }
                int deplacees = 0;
                int poids = 0;
                bool utile = true;
                for (int j = 0; j < 3; ++j) {
                    if ((masque & (1 << j)) != 0) {
                        utile = utile && c.w[libres[j]] > 0; // descendre une absente : ce rangement existe déjà
                        c.rangee[libres[j]] = 1;
                        ++deplacees;
                        poids += 4 >> j; // descendre la normale coûte plus que descendre « Exemple »
                    }
                }
                if (!utile || (nr == 2 && (deplacees == 0 || detail::occupe(c.w, c.rangee, 0, ecart) == 0))) {
                    continue; // une rangée vide
                }
                for (int r = 0; r < nr; ++r) {
                    const int avant = detail::occupe(c.w, c.rangee, r, ecart);
                    detail::couper(c.w, c.rangee, r, largeur[r], ecart, plancher);
                    const int apres = detail::occupe(c.w, c.rangee, r, ecart);
                    c.coupe += avant - apres;
                    c.deborde += apres > largeur[r] ? apres - largeur[r] : 0;
                }
                const detail::Cout k{c.deborde, c.coupe, nr, forme, deplacees, poids};
                if (!trouve || detail::meilleur_que(k, cout_meilleur)) {
                    meilleur = c;
                    cout_meilleur = k;
                    trouve = true;
                }
            }
        }
    }
    return meilleur;
}

} // namespace ecran::accueil_b
