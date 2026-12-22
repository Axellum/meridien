// Les formes du dessous du nuage : voir ui_sous_nuage.h. Les formes sont celles des esquisses du 10/12/2026 (ciel_frises.js :
// goutteS, flocon, eclair, semis), posées avec les primitives de ui_meteo_dessin.h (aucun objet LVGL). Les couleurs sont des rôles
// du thème (sous_nuage::couleurs).
#include "ui_sous_nuage.h"

#include <algorithm>

#include "ecran/ciel_frises.hpp"

namespace ecran::sous_nuage_ui {

namespace dz = ecran::dessin;
namespace sn = ecran::sous_nuage;

namespace {

// Dixièmes d'unité d'esquisse -> pixels, arrondi à l'entier le plus proche (symétrique autour de zéro).
int px(int dixiemes, int k_pm) {
    const int v = dixiemes * k_pm;
    return (v >= 0 ? v + 5000 : v - 5000) / 10000;
}

int au_moins_1(int v) { return v < 1 ? 1 : v; }

} // namespace

// La goutte : une pointe en haut (-4,2 unités) et un ventre rond (centre 1,4, rayon 2,6). La pointe est un triangle qui rejoint la
// ligne du centre du ventre ; le ventre est un disque.
void goutte(const dz::Pinceau &pc, int cx, int cy, int k_pm) {
    const sn::Couleurs c = sn::couleurs(*pc.theme);
    const int r = au_moins_1(px(26, k_pm));
    const int yc = cy + px(14, k_pm);
    dz::triangle(pc, cx, cy + px(-42, k_pm), cx - r, yc, cx + r, yc, c.goutte);
    dz::disque(pc, cx, yc, r, c.goutte);
}

// La bruine : un petit point rond.
void point(const dz::Pinceau &pc, int cx, int cy, int k_pm) {
    const sn::Couleurs c = sn::couleurs(*pc.theme);
    dz::disque(pc, cx, cy, au_moins_1(px(15, k_pm)), c.bruine);
}

// Le flocon : trois traits qui se croisent à 60° (rayon 3,4 unités, épaisseur 1,5).
void flocon(const dz::Pinceau &pc, int cx, int cy, int k_pm) {
    const sn::Couleurs c = sn::couleurs(*pc.theme);
    const int r = au_moins_1(px(34, k_pm));
    const int rx = r * 866 / 1000; // cos 30°
    const int ry = r / 2;          // sin 30°
    const int e = au_moins_1(px(15, k_pm));
    dz::trait(pc, cx, cy - r, cx, cy + r, e, c.flocon);
    dz::trait(pc, cx - rx, cy - ry, cx + rx, cy + ry, e, c.flocon);
    dz::trait(pc, cx - rx, cy + ry, cx + rx, cy - ry, e, c.flocon);
}

// Le grain de grêle : un petit disque clair bordé.
void grain(const dz::Pinceau &pc, int cx, int cy, int k_pm) {
    const sn::Couleurs c = sn::couleurs(*pc.theme);
    const int r = au_moins_1(px(20, k_pm));
    dz::disque(pc, cx, cy, r + 1, c.grain_bord);
    dz::disque(pc, cx, cy, r, c.grain);
}

// L'éclair : sept points (sn::ECLAIR_X / ECLAIR_Y), remplis par cinq triangles, cernés d'un trait d'un pixel. La couleur de son niveau
// d'orage (sn::teintes_eclair : pâle, jaune, orange).
void eclair(const dz::Pinceau &pc, int cx, int cy, int k_pm, int niveau) {
    const sn::TeintesEclair c = sn::teintes_eclair(*pc.theme, niveau);
    int x[7];
    int y[7];
    for (int i = 0; i < 7; ++i) {
        x[i] = cx + px(sn::ECLAIR_X[i], k_pm);
        y[i] = cy + px(sn::ECLAIR_Y[i], k_pm);
    }
    for (int i = 0; i < 7; ++i)
        dz::trait(pc, x[i], y[i], x[(i + 1) % 7], y[(i + 1) % 7], 1, c.bord);
    for (const auto &t : sn::ECLAIR_TRIANGLES)
        dz::triangle(pc, x[t[0]], y[t[0]], x[t[1]], y[t[1]], x[t[2]], y[t[2]], c.fond);
}

namespace {

// Les gouttes graduées de la pluie et la bruine en points fins (13/12/2026, la carte Vigie de Home Assistant, vigie-api#276) : une
// goutte, sa pointe en haut (1,75 rayon au-dessus du point posé) et son ventre rond (centré 0,55 rayon dessous), à la couleur de la
// pluie (éclaircie de 12 % sous 16 mm/h), un liseré sombre à 45 % et un reflet blanc à 60 % ; la bruine, des points pâles à 85 %.
void gouttes_graduees(const dz::Pinceau &pc, const sn::Signe &signe, int x, int y, int w, int h, int k_pm,
                      std::uint32_t graine) {
    const ciel_frises::Palette &pal = ciel_frises::kPalette;
    const bool bruine = signe.precip == sn::Precip::Bruine;
    const int niveau = bruine ? 0 : signe.goutte;
    std::uint32_t teinte = pal.bruine;
    if (!bruine) {
        const std::uint32_t pluie = pal.pluie_ciel[signe.palier < visuel::NB_PALIERS_RADAR ? signe.palier : 0];
        teinte = niveau < 4 ? visuel::en_hex(visuel::melanger(visuel::depuis_hex(pluie),
                                                              visuel::depuis_hex(pal.goutte_reflet), 120))
                            : pluie;
    }
    const int k_g = k_pm * 150 / 100;
    sn::pour_chaque_goutte(niveau, w, h, k_g, graine, [&](int gx, int gy, int r10) {
        const int cx = x + (gx + 5) / 10;
        const int cy = y + (gy + 5) / 10;
        const int frac = h > 0 ? std::max(0, std::min(1000, gy * 100 / h)) : 0;
        const int opa = 255 - frac * 185 / 1000;
        if (bruine) {
            const int dy = std::max(5, px(60, k_pm));
            const int dx = std::max(1, dy / 3);
            const int ep = std::max(2, px(16, k_pm));
            dz::trait(pc, cx + dx / 2, cy - dy / 2, cx - dx / 2, cy + dy / 2, ep, teinte,
                      static_cast<std::uint8_t>(opa * 225 / 255));
            return;
        }
        const int r = std::max(1, (r10 + 5) / 10);
        const int yc = y + (gy + r10 * 55 / 100 + 5) / 10;    // le ventre
        const int haut = y + (gy - r10 * 195 / 100 + 5) / 10; // la pointe
        const int rb = std::max(1, (r10 + 7 + 5) / 10);       // le liseré : 0,7 pixel de plus
        const auto opa_bord = static_cast<std::uint8_t>(opa * 155 / 255);
        const auto opa_corps = static_cast<std::uint8_t>(opa);
        const auto opa_reflet = static_cast<std::uint8_t>(opa * 175 / 255);
        dz::triangle(pc, cx, haut - 1, cx - rb, yc, cx + rb, yc, pal.goutte_bord, opa_bord);
        dz::disque(pc, cx, yc, rb, pal.goutte_bord, opa_bord);
        dz::triangle(pc, cx, haut, cx - r, yc, cx + r, yc, teinte, opa_corps);
        dz::disque(pc, cx, yc, r, teinte, opa_corps);
        if (r10 >= 20) { // le reflet : une petite ellipse claire à gauche du ventre
            const int rx = std::max(1, (r10 * 24 / 100 + 5) / 10);
            const int ry = std::max(1, (r10 * 42 / 100 + 5) / 10);
            const int ex = cx - (r10 * 38 / 100 + 5) / 10;
            const int ey = yc - (r10 * 15 / 100 + 5) / 10;
            dz::rect(pc, ex - rx, ey - ry, 2 * rx, 2 * ry, LV_RADIUS_CIRCLE, pal.goutte_reflet, opa_reflet);
        }
    });
}

} // namespace

void dessiner(const dz::Pinceau &pc, const sn::Signe &signe, int x, int y, int w, int h, int k_pm,
              std::uint32_t graine) {
    if (signe.vide() || w <= 0 || h <= 0 || dz::hors_zone(pc, x, y, x + w - 1, y + h - 1, 0))
        return;
    const sn::Couleurs c = sn::couleurs(*pc.theme);
    if (signe.brouillard > 0) {
        // un voile gris translucide et des traits pointillés, plus serrés quand la visibilité est très réduite
        dz::rect(pc, x, y, w, h, 3, c.brume, signe.brouillard >= 2 ? 70 : 44);
        const int e = au_moins_1(px(15, k_pm));
        sn::pour_chaque_tiret(w, h, k_pm, signe.brouillard, [&](int x1, int x2, int ty) {
            dz::trait(pc, x + x1, y + ty, x + x2, y + ty, e, c.brume_trait, signe.brouillard >= 2 ? 235 : 190);
        });
    }
    if ((signe.precip == sn::Precip::Pluie && signe.goutte > 0) || signe.precip == sn::Precip::Bruine) {
        gouttes_graduees(pc, signe, x, y, w, h, k_pm, graine);
    } else if (signe.precip != sn::Precip::Rien) {
        sn::pour_chaque_symbole(signe.precip, signe.intensite, w, h, k_pm, graine, [&](sn::Forme f, int sx, int sy) {
            switch (f) {
            case sn::Forme::Goutte:
                goutte(pc, x + sx, y + sy, k_pm);
                break;
            case sn::Forme::Point:
                point(pc, x + sx, y + sy, k_pm);
                break;
            case sn::Forme::Flocon:
                flocon(pc, x + sx, y + sy, k_pm);
                break;
            case sn::Forme::Grain:
                grain(pc, x + sx, y + sy, k_pm);
                break;
            }
        });
    }
    if (signe.orage)
        eclair(pc, x + w / 2, y + h / 2, sn::echelle_eclair_pm(h, k_pm), signe.niveau_orage);
}

} // namespace ecran::sous_nuage_ui
