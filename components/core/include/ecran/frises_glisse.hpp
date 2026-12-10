// Noyau pur : le GLISSÉ DES FRISES de l'accueil B (ADR-0035). Les frises des heures et des jours défilent au doigt sur toute la
// fenêtre de la source (72 heures, ou 35 ou 24 ; 14 jours, ou 7) ; la colonne « maintenant » de la carte des heures reste fixe.
// Ce qui se décide sans LVGL est ici :
//   - la BANDE : la place de chaque colonne dans la bande qui défile, au même arrondi que les colonnes d'une frise immobile ;
//   - les BUTÉES et l'ALIGNEMENT : le décalage suit le doigt entre « maintenant » et les dernières colonnes, puis s'aligne au lâcher
//     sur la colonne entière la plus proche, sans élan ni fondu (préférence d'Axel : tout instantané) ;
//   - le GESTE : un glissé horizontal qui commence sur une frise la fait défiler ; un glissé vertical ou ailleurs ne fait rien de
//     neuf ; un appui court (le doigt n'a jamais dépassé le seuil) ouvre toujours la page entière, un glissé jamais ;
//   - le RETOUR seul à « maintenant » après 30 s sans toucher l'écran ;
//   - l'ANCRE : de nouvelles données arrivent pendant qu'une frise est déplacée ; la colonne de gauche est retrouvée par son instant,
//     sinon la frise revient à « maintenant » (jamais une colonne fausse) ;
//   - l'ÉCHELLE des températures pendant le mouvement : celle des colonnes d'une fenêtre alignée, mêlée à celle de la suivante en
//     proportion du chemin fait (au repos, celle des colonnes visibles : la frise à « maintenant » est celle d'avant, au pixel).
// C++17 standard, aucun include ESP-IDF ni LVGL, évaluable à la compilation (test/host/test_frises_glisse.cpp).
#pragma once

#include <cstdint>
#include <initializer_list>

namespace ecran::glisse {

// ---- la bande ------------------------------------------------------------------------------------------------------------------

// Une frise de `n_total` colonnes dont `n_visibles` tiennent dans `largeur` pixels. La colonne i occupe [bord(i), bord(i + 1)) de la
// bande ; l'écran en montre [decalage, decalage + largeur). Les `n_visibles` premières sont exactement les colonnes de la frise
// immobile (accueil_b::bord_colonne, frises_ui::geometrie_*), et toute fenêtre alignée fait exactement `largeur` pixels :
// bord(k + n_visibles) = bord(k) + largeur, parce que `largeur` est entier.
struct Bande {
    int largeur = 0;
    int n_visibles = 0;
    int n_total = 0;
};

constexpr bool valide(const Bande &b) noexcept { return b.largeur > 0 && b.n_visibles > 0 && b.n_total > 0; }

// Le bord gauche de la colonne `i` depuis le bord gauche de la bande (`i` = n_total : le bord droit de la dernière).
constexpr int bord(const Bande &b, int i) noexcept {
    if (b.n_visibles <= 0) {
        return 0;
    }
    return static_cast<int>((static_cast<std::int64_t>(b.largeur) * i + b.n_visibles / 2) / b.n_visibles);
}

// La dernière colonne qu'on peut amener au bord gauche : la fenêtre montre alors les `n_visibles` dernières.
constexpr int colonne_max(const Bande &b) noexcept {
    return valide(b) && b.n_total > b.n_visibles ? b.n_total - b.n_visibles : 0;
}

// Les butées : de 0 (« maintenant ») au décalage qui montre les dernières colonnes.
constexpr int decalage_max(const Bande &b) noexcept { return bord(b, colonne_max(b)); }

constexpr int borner(const Bande &b, int decalage) noexcept {
    const int m = decalage_max(b);
    return decalage < 0 ? 0 : (decalage > m ? m : decalage);
}

// Une frise dont toutes les colonnes tiennent dans la fenêtre ne défile pas.
constexpr bool defile(const Bande &b) noexcept { return decalage_max(b) > 0; }

// La colonne alignée à gauche de (ou sous) `decalage` : la plus grande k <= colonne_max telle que bord(k) <= decalage.
constexpr int colonne_gauche(const Bande &b, int decalage) noexcept {
    const int d = borner(b, decalage);
    const int m = colonne_max(b);
    int k = 0;
    while (k < m && bord(b, k + 1) <= d) {
        ++k;
    }
    return k;
}

// Au lâcher : la colonne dont le bord gauche est le plus près du décalage (à mi-chemin : la suivante).
constexpr int colonne_alignee(const Bande &b, int decalage) noexcept {
    const int d = borner(b, decalage);
    const int k = colonne_gauche(b, d);
    if (k < colonne_max(b) && bord(b, k + 1) - d <= d - bord(b, k)) {
        return k + 1;
    }
    return k;
}

constexpr int aligner(const Bande &b, int decalage) noexcept { return bord(b, colonne_alignee(b, decalage)); }

// La part du chemin faite de la fenêtre alignée `colonne_gauche` à la suivante, en millièmes (0 : alignée).
constexpr int fraction_pm(const Bande &b, int decalage) noexcept {
    const int d = borner(b, decalage);
    const int k = colonne_gauche(b, d);
    const int pas = bord(b, k + 1) - bord(b, k);
    if (k >= colonne_max(b) || pas <= 0) {
        return 0;
    }
    return static_cast<int>(static_cast<std::int64_t>(d - bord(b, k)) * 1000 / pas);
}

// Les colonnes dont une partie au moins est dans la fenêtre [decalage, decalage + largeur) : [premiere, derniere] (vide si
// derniere < premiere). Au repos et aligné sur k : exactement k à k + n_visibles - 1.
struct Plage {
    int premiere = 0;
    int derniere = -1;
};

constexpr Plage visibles(const Bande &b, int decalage) noexcept {
    Plage p;
    if (!valide(b)) {
        return p;
    }
    const int d = borner(b, decalage);
    int i = 0;
    while (i < b.n_total && bord(b, i + 1) <= d) {
        ++i;
    }
    p.premiere = i;
    while (i < b.n_total && bord(b, i) < d + b.largeur) {
        ++i;
    }
    p.derniere = i - 1;
    return p;
}

// La colonne (son rang dans la bande, 0..n_total - 1) sous le pixel `x` de la frise (0 : son bord gauche), la frise étant décalée de
// `decalage` ; -1 hors de la frise ([0, largeur)) ou au-delà de la dernière colonne. Le toucher d'un jour (la fenêtre du jour) et le
// dessin lisent les mêmes bords : ceux de `bord`.
constexpr int colonne_sous(const Bande &b, int decalage, int x) noexcept {
    if (!valide(b) || x < 0 || x >= b.largeur) {
        return -1;
    }
    const int bx = borner(b, decalage) + x; // le pixel de la bande
    if (bx >= bord(b, b.n_total)) {
        return -1;
    }
    int i = static_cast<int>(static_cast<std::int64_t>(bx) * b.n_visibles / b.largeur);
    i = i < 0 ? 0 : (i > b.n_total - 1 ? b.n_total - 1 : i);
    while (i > 0 && bx < bord(b, i)) {
        --i;
    }
    while (i < b.n_total - 1 && bx >= bord(b, i + 1)) {
        ++i;
    }
    return i;
}

// ---- le geste --------------------------------------------------------------------------------------------------------------------

enum class Frise : std::int8_t { Aucune = -1, Heures = 0, Jours = 1 };

// Rien : pas de doigt. Indecis : posé, pas encore sorti du seuil (un lâcher est un appui court). Glisse : un glissé horizontal commencé
// sur une frise qui défile, qui la fait suivre le doigt. Autre : le doigt a bougé autrement (vertical, ou ailleurs, ou sur une frise
// qui ne défile pas) : rien de neuf, et ce n'est plus un appui court.
enum class Geste : std::uint8_t { Rien, Indecis, Glisse, Autre };

struct Doigt {
    Geste geste = Geste::Rien;
    Frise frise = Frise::Aucune; // la frise sous le doigt quand il s'est posé
    int x0 = 0, y0 = 0;          // où il s'est posé
    int x_prise = 0;   // où le glissé a été reconnu : la frise suit le doigt à partir de là, sans sauter du seuil
    int decalage0 = 0; // le décalage de la frise quand le glissé a été reconnu
};

constexpr Doigt poser(Frise frise, int x, int y) noexcept {
    Doigt d;
    d.geste = Geste::Indecis;
    d.frise = frise;
    d.x0 = x;
    d.y0 = y;
    d.x_prise = x;
    return d;
}

// Le doigt est en (x, y) : le geste se décide la première fois qu'il sort du seuil (la même distance que roue::a_glisse, sans racine
// carrée), une fois pour toutes. `decalage` : celui de la frise sous le doigt à cet instant ; `peut_defiler` : elle a plus de colonnes
// que sa fenêtre.
constexpr Doigt bouger(const Doigt &d, int x, int y, int seuil, int decalage, bool peut_defiler) noexcept {
    if (d.geste != Geste::Indecis) {
        return d;
    }
    const int dx = x - d.x0;
    const int dy = y - d.y0;
    if (dx * dx + dy * dy <= seuil * seuil) {
        return d;
    }
    Doigt n = d;
    const int adx = dx < 0 ? -dx : dx;
    const int ady = dy < 0 ? -dy : dy;
    if (d.frise != Frise::Aucune && peut_defiler && adx > ady) {
        n.geste = Geste::Glisse;
        n.x_prise = x;
        n.decalage0 = decalage;
    } else {
        n.geste = Geste::Autre;
    }
    return n;
}

// Le décalage pendant le glissé : la frise suit le doigt (il va à gauche, les colonnes suivantes arrivent), entre les butées.
constexpr int suivre(const Bande &b, const Doigt &d, int x) noexcept {
    return borner(b, d.decalage0 - (x - d.x_prise));
}

// Un appui court ouvre la page entière : seulement si le doigt n'est jamais sorti du seuil.
constexpr bool appui_court(const Doigt &d) noexcept { return d.geste == Geste::Indecis; }

// ---- le retour seul à « maintenant » ---------------------------------------------------------------------------------------------

inline constexpr std::uint32_t RETOUR_MS = 30000;

// Une frise déplacée revient seule à « maintenant » quand personne ne l'a touchée depuis RETOUR_MS. Les instants sont ceux d'un
// compteur de millisecondes qui reboucle (le tick de LVGL) : la différence non signée reste juste au rebouclage.
constexpr bool doit_revenir(int decalage, bool doigt_dessus, std::uint32_t maintenant_ms,
                            std::uint32_t dernier_toucher_ms) noexcept {
    return decalage != 0 && !doigt_dessus &&
           static_cast<std::uint32_t>(maintenant_ms - dernier_toucher_ms) >= RETOUR_MS;
}

// ---- l'ancre : de nouvelles données pendant qu'une frise est déplacée ------------------------------------------------------------

// La colonne de gauche (son instant) et les pixels dont elle est déjà sortie à gauche.
struct Ancre {
    bool posee =
        false; // faux : la frise est à « maintenant » (elle y reste, quelles que soient les nouvelles colonnes)
    std::int64_t instant = 0;
    int reste = 0;
};

constexpr Ancre ancre(const Bande &b, int decalage, const std::int64_t *instants, int n) noexcept {
    Ancre a;
    const int d = borner(b, decalage);
    if (d == 0 || instants == nullptr) {
        return a;
    }
    const int k = colonne_gauche(b, d);
    if (k >= n) {
        return a;
    }
    a.posee = true;
    a.instant = instants[k];
    a.reste = d - bord(b, k);
    return a;
}

// Le décalage qui remet la colonne de l'ancre à la même place dans les nouvelles colonnes ; 0 (« maintenant ») si elle n'y est plus
// (passée, ou la source ne la donne plus). Toujours entre les butées de la nouvelle bande.
constexpr int reancrer(const Bande &b, const Ancre &a, const std::int64_t *instants, int n) noexcept {
    if (!a.posee || instants == nullptr) {
        return 0;
    }
    for (int k = 0; k < n && k < b.n_total; ++k) {
        if (instants[k] == a.instant) {
            return borner(b, bord(b, k) + a.reste);
        }
    }
    return 0;
}

// ---- l'échelle des températures --------------------------------------------------------------------------------------------------

// L'étendue des températures connues (dixièmes de degré) de colonnes ; `connue` faux : aucune.
struct Etendue {
    bool connue = false;
    int bas = 0;
    int haut = 0;
};

// L'étendue des valeurs connues (différentes de `inconnu`) des colonnes [premiere, premiere + n) de une ou deux séries.
constexpr Etendue etendue(const int *serie_a, const int *serie_b, int n_total, int premiere, int n,
                          int inconnu) noexcept {
    Etendue e;
    for (int i = premiere < 0 ? 0 : premiere; i < premiere + n && i < n_total; ++i) {
        for (const int *s : {serie_a, serie_b}) {
            if (s == nullptr || s[i] == inconnu) {
                continue;
            }
            if (!e.connue) {
                e.connue = true;
                e.bas = s[i];
                e.haut = s[i];
            } else {
                e.bas = s[i] < e.bas ? s[i] : e.bas;
                e.haut = s[i] > e.haut ? s[i] : e.haut;
            }
        }
    }
    return e;
}

// `a` mêlée à `b` pour `pm` millièmes (0 : a ; 1000 : b), arrondi au plus proche. Une étendue inconnue laisse l'autre.
constexpr Etendue meler(const Etendue &a, const Etendue &b, int pm) noexcept {
    if (!a.connue) {
        return b;
    }
    if (!b.connue || pm <= 0) {
        return a;
    }
    if (pm >= 1000) {
        return b;
    }
    const auto mix = [pm](int u, int v) {
        const std::int64_t s = static_cast<std::int64_t>(u) * (1000 - pm) + static_cast<std::int64_t>(v) * pm;
        return static_cast<int>(s >= 0 ? (s + 500) / 1000 : (s - 500) / 1000);
    };
    return Etendue{true, mix(a.bas, b.bas), mix(a.haut, b.haut)};
}

// L'échelle d'une frise au décalage `decalage` : celle de la fenêtre alignée à gauche, mêlée à celle de la suivante en proportion du
// chemin fait. Alignée (au repos), c'est exactement l'étendue de ses `n_visibles` colonnes : la frise d'avant au pixel.
constexpr Etendue echelle(const Bande &b, int decalage, const int *serie_a, const int *serie_b, int inconnu) noexcept {
    const int k = colonne_gauche(b, decalage);
    const Etendue e0 = etendue(serie_a, serie_b, b.n_total, k, b.n_visibles, inconnu);
    const int pm = fraction_pm(b, decalage);
    if (pm <= 0) {
        return e0;
    }
    const Etendue e1 = etendue(serie_a, serie_b, b.n_total, k + 1, b.n_visibles, inconnu);
    return meler(e0, e1, pm);
}

} // namespace ecran::glisse
