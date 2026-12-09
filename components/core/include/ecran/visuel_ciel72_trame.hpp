// Noyau pur : le CIEL de la page « 72 heures » dessiné pixel par pixel dans un tampon RGB565 (ADR-0033). Le fond du ciel (jour ou nuit
// selon la lumière), les étoiles voilées par les nuages, la lueur de l'aube et du crépuscule, la courbe du soleil et son disque de midi,
// et les trois nappes de nuages (épaisseur = couverture ; une seule, celle du milieu, pour la couverture totale d'une source sans étages)
// dont les bords suivent la couverture heure après heure : tout ce que LVGL
// dessinerait en plusieurs centaines de formes se calcule ici colonne par colonne, dans l'ordre où on les empile, puis la page pose le
// résultat d'un seul coup (une image). Entiers seulement, aucune allocation, évaluable à la compilation (test_visuel_ciel72.cpp) ;
// C++17 standard, aucun include ESP-IDF ni LVGL. L'écran dessine le reste (pluie, textes, courbes) par-dessus, avec LVGL.
//
// Le tampon est le ciel, du haut de la zone à l'horizon (`Trame::hauteur_ciel`), puis, s'il est plus haut, un PROLONGEMENT sous l'horizon :
// la teinte jour ou nuit de chaque colonne continue derrière les rangées du bas (températures, lumière, pluie, vent), en s'estompant vers la
// couleur du sol (`prolongement_haut_256` à l'horizon, `prolongement_bas_256` au bas du tampon). Les rangées du ciel ne dépendent pas du
// prolongement. Format RGB565 (5-6-5) avec un tramage ordonné 4 x 4 : sans lui, le dégradé du ciel de nuit (de 0x131D36 à 0x060A18) se
// lirait en bandes. Les quantités du dessin de référence (rayons, épaisseurs) sont celles d'une zone de 212 pixels de haut ;
// `Trame::echelle_pm` les met à l'échelle de l'écran.
#pragma once

#include <cstdint>

#include "ecran/visuel_ciel72.hpp"

namespace ecran::ciel72 {

inline constexpr int TRAME_H_MAX = 768; // hauteur maximale du tampon (au-delà, le bas n'est pas dessiné)

// Choix d'Axel (09/12/2026) : la teinte jour ou nuit des colonnes descend jusqu'en bas de la page, derrière les rangées du bas (températures,
// lumière, pluie, vent), en s'estompant. Part de la teinte, sur 256, à l'horizon puis au bas du tampon. 60/256 au plus à l'horizon : au-delà,
// le rouge d'une forte chaleur passe sous 4,5:1 sur le bleu du jour (test_visuel_ciel72.cpp).
inline constexpr int PROLONGEMENT_HAUT_256 = 60;
inline constexpr int PROLONGEMENT_BAS_256 = 31;

struct Trame {
    int largeur = 0;      // pixels du tampon
    int hauteur = 0;      // pixels du tampon : le ciel, puis le prolongement sous l'horizon
    int hauteur_ciel = 0; // pixels du ciel, de haut en bas jusqu'à l'horizon ; 0 (ou `hauteur`) : pas de prolongement
    int prolongement_haut_256 =
        0; // part de la teinte de la colonne à l'horizon (0 : le sol nu, 256 : la teinte entière)
    int prolongement_bas_256 = 0; // la même, au bas du tampon
    int echelle_pm = 1000;        // 1000 : zone de référence de 212 pixels de haut ; rayons et épaisseurs en dépendent
    int h_soleil = 70;            // hauteur de la parabole du soleil à son sommet, pixels
    int rayon_disque = 10;        // rayon du disque du soleil à midi, pixels
    int epaisseur_courbe_16 = 54; // épaisseur de la courbe du soleil, seizièmes de pixel (3,4 px)
    int centre_nappe[NB_ETAGES] = {38, 80, 124};   // ordonnée du centre de chaque nappe (haut, moyen, bas), pixels
    int epaisseur_nappe[NB_ETAGES] = {26, 38, 50}; // épaisseur d'une nappe à pleine couverture, pixels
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
constexpr Entre entre_heures(const Ciel &c, std::int64_t t_s) noexcept {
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

// Part de crépuscule à `t_s` (0 : nuit, 1000 : plein jour) : la montée dure 1 h 24 autour du lever et du coucher.
constexpr int crepuscule_pm(const Ciel &c, std::int64_t t_s) noexcept {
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
constexpr bool nuit_noire(const Ciel &c, std::int64_t t_s) noexcept {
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

// Dessine le ciel dans `px` (RGB565, `stride` pixels par ligne, `p.largeur` x `p.hauteur` pixels). Sans effet si le ciel est vide ou le
// tampon nul.
constexpr void dessiner(const Ciel &c, const Trame &p, std::uint16_t *px, int stride,
                        const Palette &pal = kPalette) noexcept {
    using namespace detail;
    if (c.nb <= 0 || p.largeur <= 0 || p.hauteur <= 0 || px == nullptr || stride < p.largeur) {
        return;
    }
    const int W = p.largeur;
    const int Htot = p.hauteur < TRAME_H_MAX ? p.hauteur : TRAME_H_MAX; // le tampon entier
    const int H = p.hauteur_ciel > 0 && p.hauteur_ciel < Htot ? p.hauteur_ciel
                                                              : Htot; // le ciel seul : de là vient tout le dessin
    const int esc = p.echelle_pm;
    const std::int64_t duree_s = static_cast<std::int64_t>(c.nb) * 3600;

    std::uint8_t cr[TRAME_H_MAX] = {};
    std::uint8_t cv[TRAME_H_MAX] = {};
    std::uint8_t cb[TRAME_H_MAX] = {};
    std::uint8_t a_ombre[TRAME_H_MAX] = {}; // les deux voiles verticaux du ciel, par ligne, 0..256
    std::uint8_t a_voile[TRAME_H_MAX] = {};
    for (int y = 0; y < H; ++y) {
        const int f = (2 * y + 1) * 500 / H; // 0..1000 au centre de la ligne
        a_ombre[y] = static_cast<std::uint8_t>(f < 620 ? 400 * (620 - f) / 620 * 256 / 1000 : 0);
        a_voile[y] = static_cast<std::uint8_t>(f >= 620 ? 120 * (f - 620) / 380 * 256 / 1000 : 0);
    }
    const Rvb sol = rvb(pal.sol);
    const Rvb nuit = rvb(pal.nuit), gris = rvb(pal.jour_gris), bleu = rvb(pal.jour_bleu), ombre = rvb(pal.ombre),
              voile = rvb(pal.voile);
    const Rvb etoile = rvb(pal.etoile), lueur = rvb(pal.lueur), pale = rvb(pal.soleil_pale), or_ = rvb(pal.soleil_or);
    const Rvb nappe_h = rvb(pal.nappe_haut), nappe_b = rvb(pal.nappe_bas);
    const int px_par_heure_q8 =
        static_cast<int>(static_cast<std::int64_t>(W) * 256 / c.nb); // largeur d'une heure, 256es de pixel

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
        const std::int64_t t_s =
            c.debut_s + (2 * static_cast<std::int64_t>(x) + 1) * duree_s / (2 * static_cast<std::int64_t>(W));
        const Entre e = entre_heures(c, t_s);

        // 1. le fond : la couleur du ciel à cette heure, et les deux voiles
        const int sun = interpoler(c.h[e.i0].soleil_pm, c.h[e.i1].soleil_pm, e.f);
        const Rvb jour = entre(gris, bleu, borne(sun, 0, 1000) * 256 / 1000);
        const Rvb fond = entre(nuit, jour, crepuscule_pm(c, t_s) * 256 / 1000);
        for (int y = 0; y < H; ++y) {
            cr[y] = static_cast<std::uint8_t>(fond.r);
            cv[y] = static_cast<std::uint8_t>(fond.v);
            cb[y] = static_cast<std::uint8_t>(fond.b);
            poser(cr, cv, cb, y, ombre, a_ombre[y]);
            poser(cr, cv, cb, y, voile, a_voile[y]);
        }

        // 2. les étoiles des heures voisines, les nuits ; trois par heure, voilées par les nuages
        for (int i = e.i0 - 1; i <= e.i0 + 2; ++i) {
            if (i < 0 || i >= c.nb || !nuit_noire(c, c.debut_s + static_cast<std::int64_t>(i) * 3600 + 1800)) {
                continue;
            }
            const int voile_nuages = 1000 - 950 * couverture_basse_pm(c.h[i]) / 1000; // 1 - 0,95 x couverture
            if (voile_nuages < 120) {
                continue;
            }
            const std::uint32_t heure_abs = static_cast<std::uint32_t>((c.debut_s / 3600 + i) & 0xFFFFFF);
            for (int k = 0; k < 3; ++k) {
                const std::uint32_t cle = heure_abs * 16U + static_cast<std::uint32_t>(k) * 4U;
                const int xf = static_cast<int>(hachage(cle) & 255U);
                const int yf = static_cast<int>(hachage(cle + 1) & 255U);
                const int rf = static_cast<int>(hachage(cle + 2) & 255U);
                const int af = static_cast<int>(hachage(cle + 3) & 255U);
                const int sx_q8 = static_cast<int>((static_cast<std::int64_t>(i) * 256 + xf) * W / c.nb);
                const int dx = sx_q8 - (x * 256 + 128);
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
                const int cx_q8 = static_cast<int>((t_e - c.debut_s) * px_par_heure_q8 / 3600);
                const int rx_q8 = px_par_heure_q8 * 34 / 10; // 3,4 heures de large
                const int dx = cx_q8 - (x * 256 + 128);
                if (rx_q8 <= 0 || absolu(dx) >= rx_q8) {
                    continue;
                }
                const Entre ee = entre_heures(c, t_e);
                const int couv = couverture_basse_pm(c.h[ee.i0]);
                const int op = 51 + 154 * (1000 - couv * 8 / 10) / 1000; // 0,2 + 0,6 x (1 - 0,8 x couverture), sur 256
                const int ry_q8 = rx_q8 / 2;
                for (int y = 0; y < H; ++y) {
                    const int dy = H * 256 - (y * 256 + 128); // distance à l'horizon
                    if (dy >= ry_q8) {
                        continue;
                    }
                    const int u = dx * 256 / rx_q8;
                    const int w = dy * 256 / ry_q8;
                    const int rho2 = u * u + w * w; // (distance normalisée)^2, 65536 = le bord
                    if (rho2 >= 65536) {
                        continue;
                    }
                    const int rho = static_cast<int>(racine_entiere(static_cast<std::uint32_t>(rho2))); // 0..255
                    poser(cr, cv, cb, y, lueur, (256 - rho) * 140 / 256 * op / 256); // 0,55 au centre
                }
            }
        }

        // 4. la courbe du soleil : plus haute à midi, grise sous les nuages, or au grand soleil
        {
            const std::int64_t dt = duree_s / (static_cast<std::int64_t>(W) * 2);
            const auto hauteur_q8 = [&](std::int64_t t) {
                const int pm = hauteur_soleil_pm(c, t);
                return (pm < 0 ? 0 : pm) * p.h_soleil * 256 / 1000; // pixels au-dessus de l'horizon, 256es de pixel
            };
            if (hauteur_soleil_pm(c, t_s) > 0) {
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

        // 5. le disque du soleil à midi solaire de chaque jour : pâle sous les nuages, or et lumineux au grand soleil
        for (int j = 0; j < c.nb_jours; ++j) {
            const soleil::LeverCoucher &s = c.jours[j].soleil;
            if (s.situation != soleil::Situation::Normal || s.coucher_s <= s.lever_s) {
                continue;
            }
            const std::int64_t midi = s.lever_s + (s.coucher_s - s.lever_s) / 2;
            if (midi < c.debut_s || midi > c.debut_s + duree_s) {
                continue;
            }
            const int cx_q8 = static_cast<int>((midi - c.debut_s) * px_par_heure_q8 / 3600);
            const int cy_q8 = (H - p.h_soleil) * 256;
            const int r_q8 = p.rayon_disque * 256;
            const int dx = cx_q8 - (x * 256 + 128);
            if (absolu(dx) > r_q8 * 19 / 10 + 256) {
                continue;
            }
            const Entre em = entre_heures(c, midi);
            const int sf = interpoler(c.h[em.i0].soleil_pm, c.h[em.i1].soleil_pm, em.f);
            const Rvb couleur = entre(pale, or_, puissance_06(sf));
            const int alpha_halo = 26 + 87 * borne(sf, 0, 1000) / 1000; // 0,1 + 0,34 x part de soleil, sur 256
            for (int y = cy_q8 / 256 - p.rayon_disque * 2 - 2; y <= cy_q8 / 256 + p.rayon_disque * 2 + 2; ++y) {
                if (y < 0 || y >= H) {
                    continue;
                }
                const int d = hypot_q8(dx, cy_q8 - (y * 256 + 128));
                poser(cr, cv, cb, y, or_, couverture_disque(d, r_q8 * 19 / 10) * alpha_halo / 256);
                poser(cr, cv, cb, y, couleur, couverture_disque(d, r_q8));
            }
        }

        // 6. les trois nappes de nuages, par-dessus le soleil : l'épaisseur est la couverture (haut, moyen, bas)
        for (int k = 0; k < NB_ETAGES; ++k) {
            if (dem_max[k] <= 0) {
                continue;
            }
            const int a = nappe_pm(c.h[e.i0], k);
            const int b = nappe_pm(c.h[e.i1], k);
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
                poser(cr, cv, cb, y, entre(nappe_h, nappe_b, g), recouvre * 16 * pal.opa_nappe[k] / 255);
            }
        }

        // 6 bis. le prolongement sous l'horizon : la teinte de la colonne (le fond du ciel, sans les voiles) qui s'estompe vers le sol
        for (int y = H; y < Htot; ++y) {
            const int a_prolongement = p.prolongement_haut_256 + (p.prolongement_bas_256 - p.prolongement_haut_256) *
                                                                     (y - H) / (Htot - H > 1 ? Htot - H - 1 : 1);
            const Rvb teinte = entre(sol, fond, borne(a_prolongement, 0, 256));
            cr[y] = static_cast<std::uint8_t>(teinte.r);
            cv[y] = static_cast<std::uint8_t>(teinte.v);
            cb[y] = static_cast<std::uint8_t>(teinte.b);
        }

        // 7. le tampon : RGB565 tramé
        for (int y = 0; y < Htot; ++y) {
            px[static_cast<std::size_t>(y) * static_cast<std::size_t>(stride) + static_cast<std::size_t>(x)] =
                en_rgb565(cr[y], cv[y], cb[y], x, y);
        }
    }
}

} // namespace ecran::ciel72
