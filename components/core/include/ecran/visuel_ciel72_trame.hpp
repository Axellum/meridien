// Noyau pur : le CIEL de la page « 72 heures » dessiné pixel par pixel dans un tampon RGB565 (ADR-0033). Le fond du ciel (jour ou nuit
// selon la lumière), les étoiles voilées par les nuages, la lueur de l'aube et du crépuscule, la courbe du soleil et, dessous, la lumière
// prévue (une aire dorée qui la remplit au grand soleil, ADR-0040), et les trois nappes de nuages (épaisseur = couverture ; une seule, celle du milieu, pour la couverture totale d'une source sans étages)
// dont les bords suivent la couverture heure après heure : tout ce que LVGL
// dessinerait en plusieurs centaines de formes se calcule ici colonne par colonne, dans l'ordre où on les empile, puis la page pose le
// résultat d'un seul coup (une image). Entiers seulement, aucune allocation, évaluable à la compilation (test_visuel_ciel72.cpp) ;
// C++17 standard, aucun include ESP-IDF ni LVGL. L'écran dessine le reste (pluie, textes, courbes) par-dessus, avec LVGL.
//
// Le tampon est le ciel, du haut de la zone à l'horizon (`Trame::hauteur_ciel`), puis, s'il est plus haut, un PROLONGEMENT sous l'horizon :
// la teinte jour ou nuit de chaque colonne continue derrière les rangées du bas (températures, pluie, vent), en s'estompant vers la
// couleur du sol (`prolongement_haut_256` à l'horizon, `prolongement_bas_256` au bas du tampon). Les rangées du ciel ne dépendent pas du
// prolongement. Format RGB565 (5-6-5) avec un tramage ordonné 4 x 4 : sans lui, le dégradé du ciel de nuit (de 0x131D36 à 0x060A18) se
// lirait en bandes. Les quantités du dessin de référence (rayons, épaisseurs) sont celles d'une zone de 212 pixels de haut ;
// `Trame::echelle_pm` les met à l'échelle de l'écran.
//
// Les frises de l'accueil B (ciel_frises.hpp, ADR-0039) dessinent le MÊME ciel, sur un autre axe du temps : des colonnes (une heure, un
// jour de minuit à minuit) posées sur une bande qui glisse (`Axe`, les bords de glisse::bord), dessinée par fenêtres ou par tranches
// (`Trame::colonne_0`) au même pixel d'une fois à l'autre (le tramage suit la colonne de l'axe, pas celle du tampon). Le travail d'une
// colonne vit dans `Travail` (3,8 Ko) : l'appelant le donne quand la pile est comptée (la tâche LVGL), sinon il est sur la pile. Un
// `Supplement` peut peindre dans la colonne avant les nappes et après le prolongement (la pluie, l'horizon, le passé : ciel_frises.hpp).
#pragma once

#include <cstdint>

#include "ecran/ciel_hauteurs.hpp"
#include "ecran/frises_glisse.hpp"
#include "ecran/visuel_astres.hpp"
#include "ecran/visuel_ciel72.hpp"

namespace ecran::ciel72 {

inline constexpr int TRAME_H_MAX = 768; // hauteur maximale du tampon (au-delà, le bas n'est pas dessiné)

// Choix d'Axel (09/12/2026) : la teinte jour ou nuit des colonnes descend jusqu'en bas de la page, derrière les rangées du bas (températures,
// lumière, pluie, vent), en s'estompant. Part de la teinte, sur 256, à l'horizon puis au bas du tampon. 60/256 au plus à l'horizon : au-delà,
// le rouge d'une forte chaleur passe sous 4,5:1 sur le bleu du jour (test_visuel_ciel72.cpp).
inline constexpr int PROLONGEMENT_HAUT_256 = 60;
inline constexpr int PROLONGEMENT_BAS_256 = 31;

// L'axe du temps d'une frise : la colonne `i` couvre [instants[i], instants[i + 1]) et les pixels [bord(i), bord(i + 1)) de sa bande,
// bord = glisse::bord({largeur, n_visibles, n}, i) : les mêmes bords que les colonnes de la frise, au pixel.
struct Axe {
    const std::int64_t *instants =
        nullptr;     // n + 1 instants croissants (UTC) : le début de chaque colonne, puis la fin de la dernière
    int n = 0;       // colonnes
    int largeur = 0; // la largeur de la frise, pixels (`n_visibles` colonnes)
    int n_visibles = 1;
};

struct Trame {
    int largeur = 0;      // pixels du tampon
    int hauteur = 0;      // pixels du tampon : le ciel, puis le prolongement sous l'horizon
    int hauteur_ciel = 0; // pixels du ciel, de haut en bas jusqu'à l'horizon ; 0 (ou `hauteur`) : pas de prolongement
    int prolongement_haut_256 =
        0; // part de la teinte de la colonne à l'horizon (0 : le sol nu, 256 : la teinte entière)
    int prolongement_bas_256 = 0; // la même, au bas du tampon
    int echelle_pm = 1000;        // 1000 : zone de référence de 212 pixels de haut ; rayons et épaisseurs en dépendent
    int h_soleil =
        70; // hauteur de la parabole du soleil à son sommet, pixels (et celle de l'aire de la lumière au grand soleil)
    int epaisseur_courbe_16 = 54;                  // épaisseur de la courbe du soleil, seizièmes de pixel (3,4 px)
    int centre_nappe[NB_ETAGES] = {38, 80, 124};   // ordonnée du centre de chaque nappe (haut, moyen, bas), pixels
    int epaisseur_nappe[NB_ETAGES] = {26, 38, 50}; // épaisseur d'une nappe à pleine couverture, pixels
    // Les frises (ADR-0039) ; les valeurs par défaut sont celles de la page « 72 heures ».
    const Axe *axe = nullptr; // nul : les `nb` heures du ciel s'étalent linéairement sur `largeur`
    int colonne_0 = 0; // la colonne de l'axe posée dans la colonne 0 du tampon (une fenêtre, une tranche de la bande)
    int tramage_x = 0; // décalage du motif de tramage (colonne de l'axe + tramage_x, ligne + tramage_y)
    int tramage_y = 0;
    bool soleil = true; // la courbe du soleil et la lumière prévue dessous
    int lissage_nappes =
        1; // nappes en moyenne glissante sur autant d'heures (impair ; la frise des jours : 3, esquisse « lisse »)
    bool nappes_de_nuit =
        false; // les nappes passent du blanc à `Palette::nappe_nuit` la nuit (les frises ; la page « 72 heures » : non)
    int etoiles_par_heure = 3;  // 1 à 4
    int lueur_h10 = 34;         // demi-largeur de la lueur de l'aube et du crépuscule, en dixièmes d'heure de l'axe
    int lueur_min = 0;          // sa demi-largeur minimale, pixels
    int lueur_hauteur_pm = 500; // sa demi-hauteur, en millièmes de sa demi-largeur
    // La Lune (13/12/2026, comme la carte Vigie de Home Assistant) : son trajet, le clair de lune dessous, son disque au sommet.
    bool lune = true;
    int rayon_lune_10 =
        70; // rayon du disque, dixièmes de pixel de la zone de référence (la carte : 7 dans les heures, 5,5 dans les jours)
    int epaisseur_lune_16 = 22; // épaisseur de l'arc, seizièmes de pixel (la carte : 1,6 x 0,85)
    // La hauteur RÉELLE du soleil et de la Lune (15/12/2026, la carte : vigie-api#297 et #299, ADR-0044). Nul : l'ancien dessin (la
    // parabole du soleil, deux demi-paraboles pour la Lune), celui de la page « 72 heures ». Posé (`Hauteurs::posee`) : la hauteur de
    // l'arc est l'élévation sur `Hauteurs::ref_dix`, les `h_soleil` pixels étant la hauteur du jour le plus haut de l'année.
    const ciel_hauteurs::Hauteurs *hauteurs = nullptr;
    bool references =
        false; // les deux jours de référence en pointillé derrière chaque arc (21 juin or, 21 décembre bleu)
    bool graduations = false; // un trait à 30° et à 60° sur toute la bande (les chiffres sont écrits par la frise)
};

// Le travail d'une colonne : 5 x TRAME_H_MAX octets.
struct Travail {
    std::uint8_t cr[TRAME_H_MAX] = {};
    std::uint8_t cv[TRAME_H_MAX] = {};
    std::uint8_t cb[TRAME_H_MAX] = {};
    std::uint8_t a_ombre[TRAME_H_MAX] = {}; // les deux voiles verticaux du ciel, par ligne, 0..256
    std::uint8_t a_voile[TRAME_H_MAX] = {};
};

// Ce qu'un dessin ajoute dans une colonne (`Supplement`) : rien. `x` : la colonne de l'axe ; `t_s` : l'instant de son centre ;
// `h_ciel` : les lignes du ciel ; `h_tout` : le tampon entier ; les canaux 0..255 de chaque ligne. `sous_courbe` peint entre la
// lumière du soleil et sa courbe (la pluie au pied du ciel : la courbe reste lisible par-dessus) ; `demi_colonne_s`, une demi-colonne
// en secondes.
struct SansSupplement {
    constexpr void sous_courbe(int, std::int64_t, std::int64_t, std::uint8_t *, std::uint8_t *, std::uint8_t *, int,
                               int) const noexcept {}
    constexpr void avant_nappes(int, std::int64_t, std::uint8_t *, std::uint8_t *, std::uint8_t *, int,
                                int) const noexcept {}
    constexpr void apres(int, std::int64_t, std::uint8_t *, std::uint8_t *, std::uint8_t *, int, int) const noexcept {}
};

namespace detail {

constexpr std::uint32_t racine_entiere(std::uint32_t v) noexcept {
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

constexpr int melange(int a, int b, int t256) noexcept { return a + (b - a) * t256 / 256; }
constexpr int canal(std::uint32_t rgb, int k) noexcept { return static_cast<int>((rgb >> (16 - 8 * k)) & 255U); }

// Une couleur de travail : trois canaux 0..255.
struct Rvb {
    int r = 0, v = 0, b = 0;
};
constexpr Rvb rvb(std::uint32_t h) noexcept { return {canal(h, 0), canal(h, 1), canal(h, 2)}; }
constexpr Rvb entre(const Rvb &a, const Rvb &b, int t256) noexcept {
    return {melange(a.r, b.r, t256), melange(a.v, b.v, t256), melange(a.b, b.b, t256)};
}
constexpr void poser(std::uint8_t *cr, std::uint8_t *cv, std::uint8_t *cb, int y, const Rvb &c, int alpha256) noexcept {
    if (alpha256 <= 0) {
        return;
    }
    if (alpha256 > 256) {
        alpha256 = 256;
    }
    cr[y] = static_cast<std::uint8_t>(melange(cr[y], c.r, alpha256));
    cv[y] = static_cast<std::uint8_t>(melange(cv[y], c.v, alpha256));
    cb[y] = static_cast<std::uint8_t>(melange(cb[y], c.b, alpha256));
}

// Pourcentage de la couleur « soleil » : (part de soleil) ^ 0,6, qui donne un or franc dès que le soleil passe à moitié.
inline constexpr int PUISSANCE_06[17] = {0,   49,  74,  94,  111, 127, 142, 156, 169,
                                         181, 193, 204, 215, 226, 236, 246, 256};
constexpr int puissance_06(int pm) noexcept { // pm 0..1000 -> 0..256
    const int v = pm < 0 ? 0 : (pm > 1000 ? 1000 : pm);
    const int pos = v * 16; // seizièmes de 1000
    const int i = pos / 1000;
    const int f = pos % 1000;
    const int a = PUISSANCE_06[i];
    const int b = PUISSANCE_06[i < 16 ? i + 1 : 16];
    return a + (b - a) * f / 1000;
}

// Le bruit des étoiles : un entier sans état tiré de la clé (même heure = mêmes étoiles, que la fenêtre glisse ou non).
constexpr std::uint32_t hachage(std::uint32_t k) noexcept {
    k ^= k >> 16;
    k *= 0x7FEB352DU;
    k ^= k >> 15;
    k *= 0x846CA68BU;
    k ^= k >> 16;
    return k;
}

// Position entre les centres de deux heures voisines : indices et poids (0..256, adouci : le bord d'une nappe n'a pas d'angle).
struct Entre {
    int i0 = 0, i1 = 0, f = 0;
};
template <int NH, int NJ> constexpr Entre entre_heures(const CielDe<NH, NJ> &c, std::int64_t t_s) noexcept {
    const std::int64_t u = t_s - c.debut_s - 1800; // depuis le centre de l'heure 0
    if (u <= 0) {
        return {0, 0, 0};
    }
    const std::int64_t i0 = u / 3600;
    if (i0 >= c.nb - 1) {
        return {c.nb - 1, c.nb - 1, 0};
    }
    const int f = static_cast<int>(u % 3600 * 256 / 3600);
    return {static_cast<int>(i0), static_cast<int>(i0) + 1, f * f * (768 - 2 * f) / 65536};
}

constexpr int interpoler(int a, int b, int f256) noexcept { return a + (b - a) * f256 / 256; }

// La part de soleil à `t_s` pour l'aire de la lumière (0..1000 ‰), de l'une à l'autre entre les centres des heures ; -1 : inconnue. Seules
// les heures dont la LUMIÈRE est connue comptent (ADR-0040) : la part que le composeur déduit des nuages quand elle manque colore la courbe
// du soleil, elle ne devient jamais une aire. Une heure connue à côté d'une inconnue tient sa moitié de l'intervalle.
template <int NH, int NJ> constexpr int part_lumiere_pm(const CielDe<NH, NJ> &c, std::int64_t t_s) noexcept {
    const Entre e = entre_heures(c, t_s);
    const bool a = c.h[e.i0].lumiere_wm2 >= 0;
    const bool b = c.h[e.i1].lumiere_wm2 >= 0;
    int v = -1;
    if (a && b) {
        v = interpoler(c.h[e.i0].soleil_pm, c.h[e.i1].soleil_pm, e.f);
    } else if (a && e.f < 128) {
        v = c.h[e.i0].soleil_pm;
    } else if (b && e.f >= 128) {
        v = c.h[e.i1].soleil_pm;
    }
    return v < 0 ? -1 : borner(v, 0, 1000);
}

// Part de crépuscule à `t_s` (0 : nuit, 1000 : plein jour) : la montée dure 1 h 24 autour du lever et du coucher.
template <int NH, int NJ> constexpr int crepuscule_pm(const CielDe<NH, NJ> &c, std::int64_t t_s) noexcept {
    int meilleur = 0;
    for (int i = 0; i < c.nb_jours; ++i) {
        const soleil::LeverCoucher &s = c.jours[i].soleil;
        const std::int64_t fin_jour =
            i + 1 < c.nb_jours ? c.jours[i + 1].debut_s : c.debut_s + static_cast<std::int64_t>(c.nb) * 3600;
        if (s.situation == soleil::Situation::JourPolaire && t_s >= c.jours[i].debut_s && t_s < fin_jour) {
            return 1000;
        }
        if (s.situation != soleil::Situation::Normal) {
            continue;
        }
        if (t_s > s.lever_s - 2520 && t_s < s.coucher_s + 2520) {
            const std::int64_t d = (t_s - s.lever_s < s.coucher_s - t_s ? t_s - s.lever_s : s.coucher_s - t_s) + 2520;
            const int v = static_cast<int>(d * 1000 / 5040);
            meilleur = v > meilleur ? v : meilleur;
        }
    }
    return meilleur > 1000 ? 1000 : meilleur;
}

// Vrai s'il fait nuit noire à `t_s` : ni jour ni crépuscule (une marge de 24 minutes autour du lever et du coucher).
template <int NH, int NJ> constexpr bool nuit_noire(const CielDe<NH, NJ> &c, std::int64_t t_s) noexcept {
    for (int i = 0; i < c.nb_jours; ++i) {
        const soleil::LeverCoucher &s = c.jours[i].soleil;
        if (s.situation == soleil::Situation::Normal && t_s > s.lever_s - 1440 && t_s < s.coucher_s + 1440) {
            return false;
        }
    }
    return true;
}

// La couverture qui voile les étoiles et pâlit la lueur : max(moyens, bas), ou la couche unique (couverture totale) quand la fenêtre n'a
// aucun étage ; 0..1000 ; inconnu : 0. La couche et un étage ne sont jamais connus dans la même fenêtre : un seul des deux compte.
constexpr int couverture_basse_pm(const HeureCiel &h) noexcept {
    const int m = h.nuage[MOYEN] > 0 ? h.nuage[MOYEN] : 0;
    const int b = h.nuage[BAS] > 0 ? h.nuage[BAS] : 0;
    const int t = h.couche > 0 ? h.couche : 0;
    const int mb = m > b ? m : b;
    return (mb > t ? mb : t) * 10;
}

// Couverture de la nappe `k`, 0..1000 ‰ (inconnu : 0) : celle de son étage ; la rangée du MILIEU porte aussi la couche unique, la
// couverture totale d'une source sans étages (ADR-0033, point 12) : ni « haut » ni « bas », on ne sait pas à quelle hauteur.
constexpr int nappe_pm(const HeureCiel &h, int k) noexcept {
    const int v = h.nuage[k] > 0 ? h.nuage[k] : 0;
    const int t = k == MOYEN && h.couche > 0 ? h.couche : 0;
    return (v > t ? v : t) * 10;
}

// La nappe `k` de l'heure `i`, en moyenne sur les `lissage` heures qui l'entourent (1 : l'heure seule).
template <int NH, int NJ> constexpr int nappe_lissee_pm(const CielDe<NH, NJ> &c, int i, int k, int lissage) noexcept {
    if (lissage <= 1) {
        return nappe_pm(c.h[i], k);
    }
    int somme = 0;
    int n = 0;
    for (int j = i - lissage / 2; j <= i + lissage / 2; ++j) {
        if (j >= 0 && j < c.nb) {
            somme += nappe_pm(c.h[j], k);
            ++n;
        }
    }
    return n > 0 ? somme / n : 0;
}

constexpr int absolu(int v) noexcept { return v < 0 ? -v : v; }
constexpr int borne(int v, int bas, int haut) noexcept { return v < bas ? bas : (v > haut ? haut : v); }

// Distance exacte, arrondie au 256e de pixel. Une approximation à 3 % près laisse des facettes visibles sur la lueur du soleil (20 pixels de
// rayon). Chaque écart est borné à 32 000 (125 pixels) : la somme des carrés tient dans 32 bits.
constexpr int hypot_q8(int a, int b) noexcept {
    const std::uint32_t x = static_cast<std::uint32_t>(borne(absolu(a), 0, 32000));
    const std::uint32_t y = static_cast<std::uint32_t>(borne(absolu(b), 0, 32000));
    return static_cast<int>(racine_entiere(x * x + y * y));
}

// Couverture d'un pixel dont le centre est à `distance_q8` du centre d'un disque de rayon `rayon_q8` (bord adouci sur un pixel), 0..256.
constexpr int couverture_disque(int distance_q8, int rayon_q8) noexcept {
    return borne(rayon_q8 + 128 - distance_q8, 0, 256);
}

// ---- la Lune (13/12/2026 : vigie-card.js, `moonShape`, `moonPaint`, `moonFace`) ----

// La forme de son trajet à `t`, 0..1000 ‰ : 0 au lever et au coucher, 1000 à la culmination ; deux demi-paraboles, car la culmination
// n'est pas toujours au milieu du passage. 0 hors du passage.
constexpr int forme_lune_pm(const visuel::PassageLune &l, std::int64_t t) noexcept {
    if (t <= l.lever_s || t >= l.coucher_s) {
        return 0;
    }
    const bool avant = t < l.culmination_s;
    const std::int64_t num = avant ? l.culmination_s - t : t - l.culmination_s;
    const std::int64_t den = avant ? l.culmination_s - l.lever_s : l.coucher_s - l.culmination_s;
    if (den <= 0) {
        return 0;
    }
    const std::int64_t k = num * 1000 / den; // 0..1000
    return static_cast<int>(1000 - k * k / 1000);
}

// La part de la Lune que l'on voit à `t`, 0..1000 ‰ : sa part éclairée, moins 95 % des nuages moyens et bas, et rien en plein jour
// (la carte : lit × (1 − 0,95 × cover) × (1 − dawn)).
template <int NH, int NJ>
constexpr int lune_vue_pm(const CielDe<NH, NJ> &c, const visuel::PassageLune &l, std::int64_t t) noexcept {
    const Entre e = entre_heures(c, t);
    const int couv = interpoler(couverture_basse_pm(c.h[e.i0]), couverture_basse_pm(c.h[e.i1]), e.f);
    const int nuit = 1000 - crepuscule_pm(c, t);
    return l.eclairee_pm * (1000 - 950 * couv / 1000) / 1000 * nuit / 1000;
}

// Le disque de la Lune dans sa phase, au pixel (dx, dy) de son centre (256es de pixel), rayon `r_q8` : la part éclairée tournée vers
// `limbe_deg` (degrés dans le sens des aiguilles depuis le haut, vu du lieu), le reste sombre ; `cos_a`, `sin_a` (millièmes) : le
// cosinus et le sinus de limbe − 90°. Rend la couverture de la part éclairée, 0..256, dans le repère non tourné (u, v) où la part
// éclairée est à droite : u > (1 − 2 × éclairée) × racine(r² − v²) (le terminateur est une demi-ellipse).
constexpr int part_eclairee_lune(int dx, int dy, int r_q8, int eclairee_pm, int cos_a, int sin_a) noexcept {
    const int u = (dx * cos_a + dy * sin_a) / 1000;
    const int v = (-dx * sin_a + dy * cos_a) / 1000;
    const int r2 = r_q8 * r_q8 - v * v;
    const int w = r2 > 0 ? static_cast<int>(racine_entiere(static_cast<std::uint32_t>(r2))) : 0;
    return borne(u - (1000 - 2 * eclairee_pm) * w / 1000 + 128, 0, 256);
}

// ---- l'axe d'une frise ----
constexpr int bord_axe(const Axe &a, int i) noexcept {
    return glisse::bord(glisse::Bande{a.largeur, a.n_visibles, a.n}, i);
}

// La colonne de l'axe qui contient le pixel `x` de la bande (la première ou la dernière au-delà des bouts).
constexpr int colonne_axe(const Axe &a, int x) noexcept {
    int i = a.largeur > 0 ? static_cast<int>(static_cast<std::int64_t>(x) * a.n_visibles / a.largeur) : 0;
    i = i < 0 ? 0 : (i > a.n - 1 ? a.n - 1 : i);
    while (i > 0 && x < bord_axe(a, i)) {
        --i;
    }
    while (i < a.n - 1 && x >= bord_axe(a, i + 1)) {
        ++i;
    }
    return i;
}

// La colonne de l'axe qui contient l'instant `t_s` (la première ou la dernière au-delà des bouts).
constexpr int colonne_instant(const Axe &a, std::int64_t t_s) noexcept {
    const std::int64_t duree = a.instants[a.n] - a.instants[0];
    int i = duree > 0 ? static_cast<int>((t_s - a.instants[0]) * a.n / duree) : 0;
    i = i < 0 ? 0 : (i > a.n - 1 ? a.n - 1 : i);
    while (i > 0 && t_s < a.instants[i]) {
        --i;
    }
    while (i < a.n - 1 && t_s >= a.instants[i + 1]) {
        ++i;
    }
    return i;
}

// L'instant au centre du pixel `x` de la bande ; au-delà des bouts, la première ou la dernière colonne prolongée.
constexpr std::int64_t instant_axe(const Axe &a, int x) noexcept {
    const int i = colonne_axe(a, x);
    const int x0 = bord_axe(a, i);
    const int w = bord_axe(a, i + 1) - x0;
    const std::int64_t duree = a.instants[i + 1] - a.instants[i];
    return a.instants[i] +
           duree * (2 * static_cast<std::int64_t>(x - x0) + 1) / (2 * static_cast<std::int64_t>(w > 0 ? w : 1));
}

// L'abscisse de l'instant `t_s` sur la bande, en 256es de pixel.
constexpr std::int64_t abscisse_q8_axe(const Axe &a, std::int64_t t_s) noexcept {
    const int i = colonne_instant(a, t_s);
    const int x0 = bord_axe(a, i);
    const int w = bord_axe(a, i + 1) - x0;
    const std::int64_t duree = a.instants[i + 1] - a.instants[i];
    return static_cast<std::int64_t>(x0) * 256 + (t_s - a.instants[i]) * w * 256 / (duree > 0 ? duree : 1);
}

// La largeur d'une heure autour de `t_s`, en 256es de pixel.
constexpr int heure_q8_axe(const Axe &a, std::int64_t t_s) noexcept {
    const int i = colonne_instant(a, t_s);
    const std::int64_t duree = a.instants[i + 1] - a.instants[i];
    return static_cast<int>(static_cast<std::int64_t>(bord_axe(a, i + 1) - bord_axe(a, i)) * 256 * 3600 /
                            (duree > 0 ? duree : 1));
}

constexpr std::uint16_t en_rgb565(int r, int v, int b, int x, int y) noexcept {
    static_assert(sizeof(int) >= 4, "entiers de 32 bits");
    constexpr int BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    const int s = BAYER[y & 3][x & 3]; // 0..15
    const int r5 = borne(r + (s >> 1), 0, 255) >> 3;
    const int v6 = borne(v + (s >> 2), 0, 255) >> 2;
    const int b5 = borne(b + (s >> 1), 0, 255) >> 3;
    return static_cast<std::uint16_t>((r5 << 11) | (v6 << 5) | b5);
}

} // namespace detail

// La teinte du voile de la pluie sous le nuage bas (les frises de l'accueil B, la fenêtre d'un jour) pour un créneau de pluie
// [debut_s, fin_s) : sa couleur de JOUR (`jour`) le jour, la couleur de NUIT (`nuit` : l'ombre du ciel, `Palette::ombre`) la nuit,
// mêlées par le crépuscule (`crepuscule_pm` : 1 h 24 autour du lever et du coucher) au MILIEU du créneau ; une teinte par créneau,
// l'opacité ne change pas. Jusqu'au 13/12/2026 le voile gardait sa couleur de jour à toute heure : une nuit pluvieuse était plus claire
// qu'une nuit sèche (remarqué par Axel ce jour-là sur la carte Vigie de Home Assistant, qui suit la même règle depuis vigie-api#274).
template <int NH, int NJ>
constexpr std::uint32_t teinte_voile_pluie(const CielDe<NH, NJ> &c, std::int64_t debut_s, std::int64_t fin_s,
                                           std::uint32_t jour, std::uint32_t nuit) noexcept {
    const int jour256 = detail::crepuscule_pm(c, debut_s + (fin_s - debut_s) / 2) * 256 / 1000;
    const detail::Rvb m = detail::entre(detail::rvb(nuit), detail::rvb(jour), jour256);
    return (static_cast<std::uint32_t>(m.r) << 16) | (static_cast<std::uint32_t>(m.v) << 8) |
           static_cast<std::uint32_t>(m.b);
}

// Dessine le ciel dans `px` (RGB565, `stride` pixels par ligne, `p.largeur` x `p.hauteur` pixels), le travail des colonnes dans `w`, et ce
// que `sup` ajoute dans chaque colonne. Sans effet si le ciel est vide, le tampon nul ou l'axe sans colonne.
template <int NH, int NJ, typename Supplement>
constexpr void dessiner(const CielDe<NH, NJ> &c, const Trame &p, std::uint16_t *px, int stride, const Palette &pal,
                        Travail &w, const Supplement &sup) noexcept {
    using namespace detail;
    if (c.nb <= 0 || p.largeur <= 0 || p.hauteur <= 0 || px == nullptr || stride < p.largeur) {
        return;
    }
    const Axe *axe = p.axe;
    if (axe != nullptr && (axe->instants == nullptr || axe->n <= 0 || axe->largeur <= 0 || axe->n_visibles <= 0)) {
        return;
    }
    const int W = p.largeur;
    const int Htot = p.hauteur < TRAME_H_MAX ? p.hauteur : TRAME_H_MAX; // le tampon entier
    const int H = p.hauteur_ciel > 0 && p.hauteur_ciel < Htot ? p.hauteur_ciel
                                                              : Htot; // le ciel seul : de là vient tout le dessin
    const int esc = p.echelle_pm;
    const std::int64_t duree_s = static_cast<std::int64_t>(c.nb) * 3600;
    const int etoiles = p.etoiles_par_heure < 1 ? 1 : (p.etoiles_par_heure > 4 ? 4 : p.etoiles_par_heure);

    std::uint8_t *const cr = w.cr;
    std::uint8_t *const cv = w.cv;
    std::uint8_t *const cb = w.cb;
    for (int y = 0; y < H; ++y) {
        const int f = (2 * y + 1) * 500 / H; // 0..1000 au centre de la ligne
        w.a_ombre[y] = static_cast<std::uint8_t>(f < 620 ? 400 * (620 - f) / 620 * 256 / 1000 : 0);
        w.a_voile[y] = static_cast<std::uint8_t>(f >= 620 ? 120 * (f - 620) / 380 * 256 / 1000 : 0);
    }
    const Rvb sol = rvb(pal.sol);
    const Rvb nuit = rvb(pal.nuit), gris = rvb(pal.jour_gris), bleu = rvb(pal.jour_bleu), ombre = rvb(pal.ombre),
              voile = rvb(pal.voile);
    const Rvb etoile = rvb(pal.etoile), lueur = rvb(pal.lueur), pale = rvb(pal.soleil_pale), or_ = rvb(pal.soleil_or);
    const Rvb nappe_h = rvb(pal.nappe_haut), nappe_b = rvb(pal.nappe_bas), nappe_nuit = rvb(pal.nappe_nuit);
    const Rvb lune_claire = rvb(pal.lune_claire), lune_sombre = rvb(pal.lune_sombre), lune_trait = rvb(pal.lune_trait),
              lune_halo = rvb(pal.lune_halo);
    // La Lune : la hauteur de son arc (0,8 fois celle du soleil, comme la carte), le rayon du disque et de son halo, l'épaisseur de l'arc.
    const int hm_q8 = p.h_soleil * 256 * 8 / 10;
    // La hauteur réelle (frises) : nulle tant que rien n'est posé.
    const ciel_hauteurs::Hauteurs *const hr = p.hauteurs != nullptr && p.hauteurs->posee ? p.hauteurs : nullptr;
    // Le soleil à `t` : -1 couché ; sinon 0..1000 ‰ de la bande (la parabole sans hauteur réelle, l'élévation sur l'échelle sinon).
    const auto pm_soleil = [&](std::int64_t t) {
        const int pm = hauteur_soleil_pm(c, t);
        return pm < 0 || hr == nullptr ? pm : ciel_hauteurs::soleil_pm(*hr, t);
    };
    // La Lune du passage `j` à `t`, en 256es de pixel au-dessus de l'horizon : sa hauteur réelle quand Vigie la donne au transit (même
    // échelle que le soleil, jusqu'à 1,2 fois la bande), sinon l'ancien dessin (quatre cinquièmes de la bande au sommet).
    const auto lune_vraie = [&](int j) { return hr != nullptr && j < hr->nb_lune && hr->lune_connue[j]; };
    const auto haut_lune_q8 = [&](int j, const visuel::PassageLune &l, std::int64_t t) {
        return lune_vraie(j) ? ciel_hauteurs::lune_pm(*hr, j, l, t) * p.h_soleil * 256 / 1000
                             : forme_lune_pm(l, t) * hm_q8 / 1000;
    };
    const int r_lune_q8 = p.rayon_lune_10 * 256 / 10 * esc / 1000;
    const int halo_lune_q8 = r_lune_q8 * 28 / 10;
    const int ep_lune_q8 = p.epaisseur_lune_16 * 16 * esc / 1000;
    const int px_par_heure_q8 =
        static_cast<int>(static_cast<std::int64_t>(W) * 256 / c.nb); // largeur d'une heure, 256es de pixel (sans axe)
    // L'abscisse d'un instant, en 256es de pixel de l'axe ; la largeur d'une heure autour de lui.
    const auto abscisse_q8 = [&](std::int64_t t) -> std::int64_t {
        return axe != nullptr ? abscisse_q8_axe(*axe, t) : (t - c.debut_s) * px_par_heure_q8 / 3600;
    };
    const auto heure_q8 = [&](std::int64_t t) { return axe != nullptr ? heure_q8_axe(*axe, t) : px_par_heure_q8; };

    // épaisseur maximale de chaque nappe (seizièmes de pixel) : le dégradé d'une nappe va du haut au bas de SA plus grande étendue
    int dem_max[NB_ETAGES] = {0, 0, 0};
    for (int k = 0; k < NB_ETAGES; ++k) {
        int vmax = 0;
        for (int i = 0; i < c.nb; ++i) {
            const int v = nappe_pm(c.h[i], k);
            vmax = v > vmax ? v : vmax;
        }
        dem_max[k] = (vmax > 30 ? 11 : 0) + vmax * p.epaisseur_nappe[k] * 8 / 1000;
    }

    for (int x = 0; x < W; ++x) {
        const int xa = p.colonne_0 + x; // la colonne de l'axe
        std::int64_t t_s = 0;
        std::int64_t demi_colonne_s = 0; // une demi-colonne, en secondes : la pente de la courbe du soleil
        if (axe != nullptr) {
            t_s = instant_axe(*axe, xa);
            const int i = colonne_axe(*axe, xa);
            const int wc = bord_axe(*axe, i + 1) - bord_axe(*axe, i);
            demi_colonne_s =
                (axe->instants[i + 1] - axe->instants[i]) / (2 * static_cast<std::int64_t>(wc > 0 ? wc : 1));
        } else {
            t_s = c.debut_s + (2 * static_cast<std::int64_t>(xa) + 1) * duree_s / (2 * static_cast<std::int64_t>(W));
            demi_colonne_s = duree_s / (static_cast<std::int64_t>(W) * 2);
        }
        const Entre e = entre_heures(c, t_s);

        // 1. le fond : la couleur du ciel à cette heure, et les deux voiles
        const int sun = interpoler(c.h[e.i0].soleil_pm, c.h[e.i1].soleil_pm, e.f);
        const Rvb jour = entre(gris, bleu, borne(sun, 0, 1000) * 256 / 1000);
        const int jour256 = crepuscule_pm(c, t_s) * 256 / 1000;
        const Rvb fond = entre(nuit, jour, jour256);
        for (int y = 0; y < H; ++y) {
            cr[y] = static_cast<std::uint8_t>(fond.r);
            cv[y] = static_cast<std::uint8_t>(fond.v);
            cb[y] = static_cast<std::uint8_t>(fond.b);
            poser(cr, cv, cb, y, ombre, w.a_ombre[y]);
            poser(cr, cv, cb, y, voile, w.a_voile[y]);
        }

        // 2. les étoiles des heures voisines, les nuits ; trois par heure (`etoiles_par_heure`), voilées par les nuages
        for (int i = e.i0 - 1; i <= e.i0 + 2; ++i) {
            if (i < 0 || i >= c.nb || !nuit_noire(c, c.debut_s + static_cast<std::int64_t>(i) * 3600 + 1800)) {
                continue;
            }
            const int voile_nuages = 1000 - 950 * couverture_basse_pm(c.h[i]) / 1000; // 1 - 0,95 x couverture
            if (voile_nuages < 120) {
                continue;
            }
            const std::uint32_t heure_abs = static_cast<std::uint32_t>((c.debut_s / 3600 + i) & 0xFFFFFF);
            for (int k = 0; k < etoiles; ++k) {
                const std::uint32_t cle = heure_abs * 16U + static_cast<std::uint32_t>(k) * 4U;
                const int xf = static_cast<int>(hachage(cle) & 255U);
                const int yf = static_cast<int>(hachage(cle + 1) & 255U);
                const int rf = static_cast<int>(hachage(cle + 2) & 255U);
                const int af = static_cast<int>(hachage(cle + 3) & 255U);
                const int sx_q8 =
                    axe != nullptr ? static_cast<int>(
                                         abscisse_q8(c.debut_s + static_cast<std::int64_t>(i) * 3600 + xf * 3600 / 256))
                                   : static_cast<int>((static_cast<std::int64_t>(i) * 256 + xf) * W / c.nb);
                const int dx = sx_q8 - (xa * 256 + 128);
                const int rayon_q8 = (205 + 230 * rf / 255) * esc / 1000; // 0,8 .. 1,7 px
                if (absolu(dx) > rayon_q8 + 128) {
                    continue;
                }
                const int sy_q8 = 8 * esc * 256 / 1000 + yf * (H * 256 - 44 * esc * 256 / 1000) / 255;
                const int alpha = (77 + 140 * af / 255) * voile_nuages / 1000; // (0,3 .. 0,85) x voile, sur 256
                for (int y = (sy_q8 >> 8) - 3; y <= (sy_q8 >> 8) + 3; ++y) {
                    if (y < 0 || y >= H) {
                        continue;
                    }
                    const int cov = couverture_disque(hypot_q8(dx, sy_q8 - (y * 256 + 128)), rayon_q8);
                    poser(cr, cv, cb, y, etoile, cov * alpha / 256);
                }
            }
        }

        // 3. la lueur de l'aube et du crépuscule : une demi-ellipse posée sur l'horizon
        for (int j = 0; j < c.nb_jours; ++j) {
            const soleil::LeverCoucher &s = c.jours[j].soleil;
            if (s.situation != soleil::Situation::Normal) {
                continue;
            }
            for (int ev = 0; ev < 2; ++ev) {
                const std::int64_t t_e = ev == 0 ? s.lever_s : s.coucher_s;
                const int cx_q8 = static_cast<int>(abscisse_q8(t_e));
                int rx_q8 = heure_q8(t_e) * p.lueur_h10 / 10;
                rx_q8 = rx_q8 > p.lueur_min * 256 ? rx_q8 : p.lueur_min * 256;
                const int dx = cx_q8 - (xa * 256 + 128);
                if (rx_q8 <= 0 || absolu(dx) >= rx_q8) {
                    continue;
                }
                const Entre ee = entre_heures(c, t_e);
                const int couv = couverture_basse_pm(c.h[ee.i0]);
                const int op = 51 + 154 * (1000 - couv * 8 / 10) / 1000; // 0,2 + 0,6 x (1 - 0,8 x couverture), sur 256
                const int ry_q8 = rx_q8 * p.lueur_hauteur_pm / 1000;
                for (int y = 0; y < H; ++y) {
                    const int dy = H * 256 - (y * 256 + 128); // distance à l'horizon
                    if (dy >= ry_q8) {
                        continue;
                    }
                    const int u = dx * 256 / rx_q8;
                    const int v = dy * 256 / ry_q8;
                    const int rho2 = u * u + v * v; // (distance normalisée)^2, 65536 = le bord
                    if (rho2 >= 65536) {
                        continue;
                    }
                    const int rho = static_cast<int>(racine_entiere(static_cast<std::uint32_t>(rho2))); // 0..255
                    poser(cr, cv, cb, y, lueur, (256 - rho) * 140 / 256 * op / 256); // 0,55 au centre
                }
            }
        }

        // 3 bis. la Lune (13/12/2026, comme la carte Vigie de Home Assistant, esquisse B « clair de lune ») : de son lever à son coucher,
        //    un arc un peu plus bas que celui du soleil, son sommet à la culmination, plus clair là où elle se voit ; dessous, en points
        //    d'argent, le clair de lune à attendre (sa part éclairée, moins les nuages moyens et bas, la nuit seulement). Sous la lumière
        //    du soleil et sous les nappes ; son disque est posé après les nappes (5 ter).
        const std::int64_t dt = demi_colonne_s;
        for (int j = 0; p.lune && j < c.nb_lune; ++j) {
            const visuel::PassageLune &l = c.lune[j];
            if (t_s <= l.lever_s || t_s >= l.coucher_s) {
                continue;
            }
            const int vue = lune_vue_pm(c, l, t_s);
            // le clair de lune : un motif de 4 x 4 pixels, un point plein et un à 70 %, à 90 %, accroché à l'axe (il ne glisse pas)
            const int yl_q8 = H * 256 - haut_lune_q8(j, l, t_s) * vue / 1000;
            const int mx = (xa + p.tramage_x) & 3;
            if (yl_q8 < H * 256 && (mx == 1 || mx == 3)) {
                for (int y = yl_q8 / 256; y < H; ++y) {
                    if (y < 0 || ((y + p.tramage_y) & 3) != mx) {
                        continue;
                    }
                    const int couvre = borne((y + 1) * 256 - yl_q8, 0, 256);
                    poser(cr, cv, cb, y, lune_claire, (mx == 1 ? 230 : 161) * couvre / 256);
                }
            }
            // l'arc : 40 % de sa teinte là où rien ne se voit, plein là où la Lune se voit toute
            const auto haut_q8 = [&](std::int64_t t) { return haut_lune_q8(j, l, t); };
            const int yc_q8 = H * 256 - haut_q8(t_s);
            const int pente_q8 = borne(haut_q8(t_s - dt) - haut_q8(t_s + dt), -4000, 4000);
            const int longueur_q8 =
                static_cast<int>(racine_entiere(static_cast<std::uint32_t>(65536 + pente_q8 * pente_q8)));
            const int demi_q8 = ep_lune_q8 * longueur_q8 / 256 / 2;
            const int vu = l.eclairee_pm > 10 ? borne(vue * 1000 / l.eclairee_pm, 0, 1000) : 0;
            const int op = 102 + 154 * vu / 1000;
            for (int y = (yc_q8 - demi_q8) / 256 - 1; y <= (yc_q8 + demi_q8) / 256 + 1; ++y) {
                if (y < 0 || y >= H) {
                    continue;
                }
                poser(cr, cv, cb, y, lune_trait,
                      borne(demi_q8 + 128 - absolu(y * 256 + 128 - yc_q8), 0, 256) * op / 256);
            }
        }

        // 3 ter. les deux jours de référence (15/12/2026, la carte : `refs`), en pointillé derrière l'arc : le soleil du jour le plus haut
        //    de l'année ici (or) et du plus bas (bleu), sur la même horloge, minuit à minuit ; 60 % d'opacité, un trait de 1,1 unité,
        //    2 unités de trait pour 3 de vide, accroché à la colonne de l'axe (il ne glisse pas) ; rien sous 4 ‰ de l'échelle.
        if (p.references && p.soleil && hr != nullptr) {
            const int jr = ciel_hauteurs::jour_de(*hr, t_s);
            if (jr >= 0 && hr->sommet_dix[jr] >= 0) {
                const int periode_q8 = 5 * 256 * esc / 1000 > 0 ? 5 * 256 * esc / 1000 : 1;
                const int trait_q8 = 2 * 256 * esc / 1000;
                const int pos = (xa * 256) % periode_q8;
                // la part de la colonne (256es) qui tombe dans un trait : la fin de la période et le début de la suivante
                int plein = borne(trait_q8 - pos, 0, 256);
                if (pos + 256 > periode_q8) {
                    plein += borne(pos + 256 - periode_q8, 0, trait_q8 < 256 ? trait_q8 : 256);
                }
                plein = borne(plein, 0, 256);
                for (int haut = 0; plein > 0 && haut < 2; ++haut) {
                    const auto h_q8 = [&](std::int64_t t) {
                        return ciel_hauteurs::reference_pm(*hr, jr, t, haut == 0) * p.h_soleil * 256 / 1000;
                    };
                    if (ciel_hauteurs::reference_pm(*hr, jr, t_s, haut == 0) <= 4) {
                        continue;
                    }
                    const int yr_q8 = H * 256 - h_q8(t_s);
                    const int pente_q8 = borne(h_q8(t_s - dt) - h_q8(t_s + dt), -4000, 4000);
                    const int longueur_q8 =
                        static_cast<int>(racine_entiere(static_cast<std::uint32_t>(65536 + pente_q8 * pente_q8)));
                    const int demi_q8 = 11 * 256 * esc / 10000 * longueur_q8 / 256 / 2;
                    const Rvb couleur = rvb(haut == 0 ? pal.ref_haut : pal.ref_bas);
                    for (int y = (yr_q8 - demi_q8) / 256 - 1; y <= (yr_q8 + demi_q8) / 256 + 1; ++y) {
                        if (y < 0 || y >= H) {
                            continue;
                        }
                        poser(cr, cv, cb, y, couleur,
                              borne(demi_q8 + 128 - absolu(y * 256 + 128 - yr_q8), 0, 256) * 154 / 256 * plein / 256);
                    }
                }
            }
        }

        // 4. la lumière prévue, puis la courbe du soleil (plus haute à midi, grise sous les nuages, or au grand soleil). Choix d'Axel du
        //    11/12/2026 (ADR-0040) : plus de disque de midi ni de ligne de lumière à part ; la lumière est une aire dorée SOUS la courbe, de
        //    hauteur « part de soleil x hauteur de la courbe » (pleine au grand soleil, rien par temps couvert), bordée d'un trait d'or.
        //    Entre les deux, ce que le supplément pose sous la courbe (la pluie au pied du ciel, 13/12/2026).
        const auto hauteur_q8 = [&](std::int64_t t) {
            const int pm = pm_soleil(t);
            return (pm < 0 ? 0 : pm) * p.h_soleil * 256 / 1000; // pixels au-dessus de l'horizon, 256es de pixel
        };
        if (p.soleil) {
            // le haut de l'aire à l'instant `t`, en 256es de pixel ; l'horizon (H) sans lumière connue
            const auto y_lumiere_q8 = [&](std::int64_t t) {
                const int part = part_lumiere_pm(c, t);
                return H * 256 - (part > 0 ? part : 0) * hauteur_q8(t) / 1000;
            };
            const int yl_q8 = y_lumiere_q8(t_s);
            if (yl_q8 < H * 256) {
                // l'aire : 74 % d'or au sommet de la courbe, 23 % sur l'horizon (le dégradé est celui de toute la hauteur de la courbe)
                const int h_ech = p.h_soleil > 0 ? p.h_soleil : 1;
                for (int y = yl_q8 / 256; y < H; ++y) {
                    if (y < 0) {
                        continue;
                    }
                    const int couvre = borne((y + 1) * 256 - yl_q8, 0, 256); // la part du pixel sous le haut de l'aire
                    const int g = borne((y - (H - h_ech)) * 256 / h_ech, 0, 256);
                    poser(cr, cv, cb, y, or_, (190 - 130 * g / 256) * couvre / 256);
                }
                // son trait, 1,8 pixel : sa coupe verticale mesure l'épaisseur x sqrt(1 + pente^2) ; `dt` est une demi-colonne
                const int pente_q8 = borne(y_lumiere_q8(t_s - dt) - y_lumiere_q8(t_s + dt), -4000, 4000);
                const int longueur_q8 =
                    static_cast<int>(racine_entiere(static_cast<std::uint32_t>(65536 + pente_q8 * pente_q8)));
                const int demi_q8 = 230 * esc / 1000 * longueur_q8 / 256;
                for (int y = (yl_q8 - demi_q8) / 256 - 1; y <= (yl_q8 + demi_q8) / 256 + 1; ++y) {
                    if (y < 0 || y >= H) {
                        continue;
                    }
                    poser(cr, cv, cb, y, or_, borne(demi_q8 + 128 - absolu(y * 256 + 128 - yl_q8), 0, 256));
                }
            }
        }
        sup.sous_courbe(xa, t_s, dt, cr, cv, cb, H, Htot);
        // Les graduations de la hauteur (15/12/2026, la carte : 30° et 60° quand le soleil y monte) : un trait blanc à 20 % sur toute la
        // bande, par-dessus la pluie et sous la courbe ; les chiffres sont écrits par la frise.
        if (p.graduations && p.soleil && hr != nullptr) {
            for (int deg = 30; deg <= 60; deg += 30) {
                if (deg * 10 >= hr->ref_dix - 20) {
                    continue;
                }
                const int yg_q8 = H * 256 - deg * 10 * p.h_soleil * 256 / hr->ref_dix;
                const int demi_q8 = 7 * 256 * esc / 10000 / 2 > 0 ? 7 * 256 * esc / 10000 / 2 : 1;
                for (int y = (yg_q8 - demi_q8) / 256 - 1; y <= (yg_q8 + demi_q8) / 256 + 1; ++y) {
                    if (y < 0 || y >= H) {
                        continue;
                    }
                    poser(cr, cv, cb, y, rvb(0xFFFFFF),
                          borne(demi_q8 + 128 - absolu(y * 256 + 128 - yg_q8), 0, 256) * 51 / 256);
                }
            }
        }
        if (p.soleil && pm_soleil(t_s) > 0) {
            {
                const int yc_q8 = H * 256 - hauteur_q8(t_s);
                // la courbe est une ligne épaisse : sa coupe VERTICALE mesure l'épaisseur x sqrt(1 + pente^2) ; `dt` est une demi-colonne
                const int pente_q8 = hauteur_q8(t_s - dt) - hauteur_q8(t_s + dt); // pixels par colonne, 256es
                const int longueur_q8 =
                    static_cast<int>(racine_entiere(static_cast<std::uint32_t>(65536 + pente_q8 * pente_q8)));
                const int epaisseur_q8 = p.epaisseur_courbe_16 * 16 * esc / 1000;
                const int demi_q8 = epaisseur_q8 * longueur_q8 / 256 / 2;
                const Rvb couleur = entre(pale, or_, puissance_06(sun));
                for (int y = (yc_q8 - demi_q8) / 256 - 1; y <= (yc_q8 + demi_q8) / 256 + 1; ++y) {
                    if (y < 0 || y >= H) {
                        continue;
                    }
                    poser(cr, cv, cb, y, couleur, borne(demi_q8 + 128 - absolu(y * 256 + 128 - yc_q8), 0, 256));
                }
            }
        }

        sup.avant_nappes(xa, t_s, cr, cv, cb, H, Htot);

        // 5. les trois nappes de nuages, par-dessus le soleil : l'épaisseur est la couverture (haut, moyen, bas)
        for (int k = 0; k < NB_ETAGES; ++k) {
            if (dem_max[k] <= 0) {
                continue;
            }
            const int a = nappe_lissee_pm(c, e.i0, k, p.lissage_nappes);
            const int b = nappe_lissee_pm(c, e.i1, k, p.lissage_nappes);
            const int v = interpoler(a, b, e.f); // ‰
            const int dem =
                (v > 30 ? 11 : 0) + v * p.epaisseur_nappe[k] * 8 / 1000; // demi-épaisseur, seizièmes de pixel
            if (dem <= 0) {
                continue;
            }
            const int centre16 = p.centre_nappe[k] * 16;
            const int haut16 = centre16 - dem;
            const int bas16 = centre16 + dem;
            const int debut_gradient16 = centre16 - dem_max[k];
            for (int y = haut16 / 16 - 1; y <= bas16 / 16 + 1; ++y) {
                if (y < 0 || y >= H) {
                    continue;
                }
                const int recouvre = (bas16 < y * 16 + 16 ? bas16 : y * 16 + 16) -
                                     (haut16 > y * 16 ? haut16 : y * 16); // seizièmes de pixel
                if (recouvre <= 0) {
                    continue;
                }
                const int g = borne((y * 16 + 8 - debut_gradient16) * 256 / (2 * dem_max[k]), 0, 256);
                const Rvb teinte = entre(nappe_h, nappe_b, g);
                poser(cr, cv, cb, y, p.nappes_de_nuit ? entre(nappe_nuit, teinte, jour256) : teinte,
                      recouvre * 16 * pal.opa_nappe[k] / 255);
            }
        }

        // 5 ter. le disque de la Lune au sommet de son arc, par-dessus les nappes (comme la carte) : sombre à 90 %, sa part éclairée
        //    tournée vers son limbe, un liseré clair ; autour, un halo aussi fort qu'elle se voit à la culmination.
        for (int j = 0; p.lune && j < c.nb_lune; ++j) {
            const visuel::PassageLune &l = c.lune[j];
            const int dx = xa * 256 + 128 - static_cast<int>(abscisse_q8(l.culmination_s));
            if (absolu(dx) > halo_lune_q8 + 256) {
                continue;
            }
            // Le disque exactement au sommet de son arc, à l'instant du transit (jamais au milieu du lever et du coucher : les deux
            // moitiés du passage ont des durées différentes), à toute hauteur : une Lune plus haute que le jour le plus haut du soleil
            // dépasse la bande d'un dixième au plus (vigie-api#300 : tenu dans la bande, le disque restait sous le sommet de l'arc).
            const int cy_q8 = H * 256 - haut_lune_q8(j, l, l.culmination_s);
            const int vue = lune_vue_pm(c, l, l.culmination_s);
            const int m = (static_cast<int>(l.limbe_deg) - 90) * 1000 / 360; // limbe − 90°, en millièmes de tour
            const int cos_a = visuel::detail::cos_tour_milliemes(m);
            const int sin_a = visuel::detail::cos_tour_milliemes(m - 250);
            for (int y = (cy_q8 - halo_lune_q8) / 256 - 1; y <= (cy_q8 + halo_lune_q8) / 256 + 1; ++y) {
                if (y < 0 || y >= H) {
                    continue;
                }
                const int dy = y * 256 + 128 - cy_q8;
                const int d = hypot_q8(dx, dy);
                if (vue > 20 && d < halo_lune_q8) { // le halo : 75 % au centre, 22 % aux 45 centièmes, rien au bord
                    const int s = d * 1000 / halo_lune_q8;
                    const int a = s < 450 ? 750 - 530 * s / 450 : 220 * (1000 - s) / 550;
                    poser(cr, cv, cb, y, lune_halo, a * vue / 1000 * 256 / 1000);
                }
                const int cov = couverture_disque(d, r_lune_q8);
                if (cov > 0) {
                    poser(cr, cv, cb, y, lune_sombre, cov * 230 / 256);
                    poser(cr, cv, cb, y, lune_claire,
                          cov * part_eclairee_lune(dx, dy, r_lune_q8, l.eclairee_pm, cos_a, sin_a) / 256);
                }
                poser(cr, cv, cb, y, lune_claire, borne(102 + 128 - absolu(d - r_lune_q8), 0, 256) / 2); // le liseré
            }
        }

        // 5 bis. le prolongement sous l'horizon : la teinte de la colonne (le fond du ciel, sans les voiles) qui s'estompe vers le sol
        for (int y = H; y < Htot; ++y) {
            const int a_prolongement = p.prolongement_haut_256 + (p.prolongement_bas_256 - p.prolongement_haut_256) *
                                                                     (y - H) / (Htot - H > 1 ? Htot - H - 1 : 1);
            const Rvb teinte = entre(sol, fond, borne(a_prolongement, 0, 256));
            cr[y] = static_cast<std::uint8_t>(teinte.r);
            cv[y] = static_cast<std::uint8_t>(teinte.v);
            cb[y] = static_cast<std::uint8_t>(teinte.b);
        }

        sup.apres(xa, t_s, cr, cv, cb, H, Htot);

        // 6. le tampon : RGB565 tramé
        for (int y = 0; y < Htot; ++y) {
            px[static_cast<std::size_t>(y) * static_cast<std::size_t>(stride) + static_cast<std::size_t>(x)] =
                en_rgb565(cr[y], cv[y], cb[y], xa + p.tramage_x, y + p.tramage_y);
        }
    }
}

// La page « 72 heures » : le travail des colonnes sur la pile, rien d'ajouté.
template <int NH, int NJ>
constexpr void dessiner(const CielDe<NH, NJ> &c, const Trame &p, std::uint16_t *px, int stride,
                        const Palette &pal = kPalette) noexcept {
    Travail w;
    dessiner(c, p, px, stride, pal, w, SansSupplement{});
}

} // namespace ecran::ciel72
