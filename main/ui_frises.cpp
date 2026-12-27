// Briques des frises (voir ui_frises.h). Positions et tailles : l'esquisse validée (brouillons/meridien-refonte/frises.js), en
// unités de la 7B mises à l'échelle par `k_pm`.
#include "ui_frises.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "ecran/entete_soleil.hpp"
#include "ecran/i18n.hpp"
#include "ecran/vigie_textes.hpp"
#include "ecran/visuel_ciel72.hpp"
#include "ecran/visuel_dates.hpp"
#include "ecran/visuel_textes.hpp"
#include "src/draw/sw/lv_draw_sw_grad.h" // lv_draw_sw_grad_color_calculate : les couleurs mêmes du remplissage (voile_entre)
#include "ui_meteo_icones.h"
#include "ui_sous_nuage.h"

namespace ecran::frises_ui {

namespace {

constexpr int INCONNUE = INT_MIN;

// Texte posé par sa LIGNE DE BASE (comme l'esquisse), centré sur `cx` dans une boîte de `w` pixels, ou aligné à gauche en `x`.
void texte_base(const dz::Pinceau &pc, const dz::Police &p, const char *s, int x, int base, int w,
                lv_text_align_t align, std::uint32_t rgb) {
    dz::texte(pc, p, s, x, base - (dz::hauteur_ligne(p) - p.f->base_line), w, align, rgb);
}

void texte_centre(const dz::Pinceau &pc, const dz::Police &p, const char *s, int cx, int base, int w,
                  std::uint32_t rgb) {
    texte_base(pc, p, s, cx - w / 2, base, w, LV_TEXT_ALIGN_CENTER, rgb);
}

int arrondi(float v) { return static_cast<int>(std::lround(v)); }

} // namespace

// ---- formes ------------------------------------------------------------------------------------------------------------------

void rect(Formes &fs, float x, float y, float w, float h, float rayon, std::uint32_t rgb, std::uint8_t opa) {
    if (w <= 0 || h <= 0 || opa == 0) {
        return;
    }
    Forme f;
    f.type = Forme::RECT;
    f.x0 = x;
    f.y0 = y;
    f.x1 = x + w;
    f.y1 = y + h;
    f.rayon = std::min(rayon, std::min(w, h) / 2);
    f.rgb = rgb;
    f.a_haut = f.a_milieu = f.a_bas = opa;
    fs.ajouter(f);
}

void cadre(Formes &fs, float x, float y, float w, float h, float rayon, float epaisseur, std::uint32_t rgb,
           std::uint8_t opa) {
    if (w <= 0 || h <= 0 || opa == 0 || epaisseur <= 0) {
        return;
    }
    Forme f;
    f.type = Forme::CADRE;
    f.x0 = x;
    f.y0 = y;
    f.x1 = x + w;
    f.y1 = y + h;
    f.rayon = std::min(rayon, std::min(w, h) / 2);
    f.epaisseur = epaisseur;
    f.rgb = rgb;
    f.a_haut = f.a_milieu = f.a_bas = opa;
    fs.ajouter(f);
}

void disque(Formes &fs, float cx, float cy, float r, std::uint32_t rgb, std::uint8_t opa) {
    if (r <= 0 || opa == 0) {
        return;
    }
    Forme f;
    f.type = Forme::DISQUE;
    f.x0 = cx - r;
    f.y0 = cy - r;
    f.x1 = cx + r;
    f.y1 = cy + r;
    f.rayon = r;
    f.rgb = rgb;
    f.a_haut = f.a_milieu = f.a_bas = opa;
    fs.ajouter(f);
}

void lueur(Formes &fs, float x, float y, float w, float h, float rayon, const visuel::Lueur &l) {
    if (w <= 0 || h <= 0) {
        return;
    }
    Forme f;
    f.type = Forme::RECT;
    f.x0 = x;
    f.y0 = y;
    f.x1 = x + w;
    f.y1 = y + h;
    f.rayon = std::min(rayon, std::min(w, h) / 2);
    f.rgb = l.teinte;
    f.a_haut = l.opa_haut;
    f.a_milieu = l.opa_milieu;
    f.a_bas = l.opa_bas;
    f.milieu = static_cast<float>(visuel::LUEUR_MILIEU_PM) / 1000.0F;
    fs.ajouter(f);
}

void lune(Formes &fs, float cx, float cy, float r, int eclairement_pm, bool croissante, std::uint32_t claire,
          std::uint32_t ombre) {
    if (r <= 0) {
        return;
    }
    Forme f;
    f.type = Forme::LUNE;
    f.x0 = cx - r;
    f.y0 = cy - r;
    f.x1 = cx + r;
    f.y1 = cy + r;
    f.rayon = r;
    f.rgb = claire;
    f.rgb_ombre = ombre;
    f.eclairement_pm = eclairement_pm;
    f.croissante = croissante;
    fs.ajouter(f);
}

namespace {
const lv_draw_buf_t *s_images[IMAGES_MAX] = {};
} // namespace

void poser_image(int emplacement, const lv_draw_buf_t *image) {
    if (emplacement >= 0 && emplacement < IMAGES_MAX) {
        s_images[emplacement] = image;
    }
}

void image(Formes &fs, int emplacement, float x, float y, float w, float h, std::uint32_t cle) {
    if (w <= 0 || h <= 0 || emplacement < 0 || emplacement >= IMAGES_MAX) {
        return;
    }
    Forme f;
    f.type = Forme::IMAGE;
    f.x0 = x;
    f.y0 = y;
    f.x1 = x + w;
    f.y1 = y + h;
    f.eclairement_pm = emplacement;
    f.rgb_ombre = cle;
    fs.ajouter(f);
}

void batons(Formes &fs, float x, float w, float base, float zone, const int *cent_mm_h, int n, float ecart, int k_pm,
            const visuel::ThemePrincipal &t, bool filet) {
    if (n <= 0 || w <= 0) {
        return;
    }
    if (filet) {
        rect(fs, x, base, w, std::max(1.0F, uf(1.3F, k_pm)), uf(0.6F, k_pm), t.creux, 255);
    }
    const float cw = w / static_cast<float>(n);
    const float large = cw - ecart;
    for (int i = 0; i < n; ++i) {
        const int h = visuel::hauteur_pluie_px(cent_mm_h[i], arrondi(zone));
        if (h <= 0) {
            continue;
        }
        rect(fs, x + i * cw + ecart / 2, base - h + uf(0.6F, k_pm), large, static_cast<float>(h),
             large > uf(5, k_pm) ? uf(2, k_pm) : uf(0.8F, k_pm), visuel::couleur_pluie(t, cent_mm_h[i]), 255);
    }
}

void traits_nuages(Formes &fs, float cx, float w, float haut, const int *pct, float epaisseur, float pas,
                   std::uint32_t rgb) {
    for (int r = 0; r < 3; ++r) {
        const auto a = static_cast<std::uint8_t>(visuel::opacite_nuage(pct[r]));
        if (a == 0) {
            continue; // étage inconnu : pas de trait
        }
        rect(fs, cx - w / 2, haut + r * pas, std::max(1.0F, w), epaisseur, epaisseur / 2, rgb, a);
    }
}

void ligne_lumiere(Formes &fs, const float *x, const int *wm2, int n, int sommet, float y0, float hauteur, float pas,
                   float r, const visuel::ThemePrincipal &t) {
    if (sommet <= 0) {
        return; // pas d'échelle : pas de ligne
    }
    for (int i = 0; i + 1 < n; ++i) {
        if (wm2[i] < 0 || wm2[i + 1] < 0) {
            continue; // une heure inconnue coupe la ligne
        }
        const float ya = y0 + hauteur - hauteur * static_cast<float>(visuel::part_lumiere_pm(wm2[i], sommet)) / 1000.0F;
        const float yb =
            y0 + hauteur - hauteur * static_cast<float>(visuel::part_lumiere_pm(wm2[i + 1], sommet)) / 1000.0F;
        const float dx = x[i + 1] - x[i];
        const float dy = yb - ya;
        const int pts = std::max(1, arrondi(std::sqrt(dx * dx + dy * dy) / pas));
        const bool dernier = i + 2 == n || wm2[i + 2] < 0;
        for (int k = 0; k < pts + (dernier ? 1 : 0); ++k) {
            const float f = static_cast<float>(k) / static_cast<float>(pts);
            const int v = wm2[i] + arrondi(static_cast<float>(wm2[i + 1] - wm2[i]) * f);
            disque(fs, x[i] + dx * f, ya + dy * f, r, visuel::couleur_lumiere(t, visuel::part_lumiere_pm(v, sommet)),
                   255);
        }
    }
}

namespace {

// Un rectangle arrondi dont l'opacité suit un dégradé vertical de `a0` (fraction `f0`, 0 à 255) à `a1` (fraction `f1`), coupé à
// [y_debut, y_fin) : la coupe passe par la zone de découpe de la couche, que LVGL lit à la création de la tâche.
void morceau_degrade(const dz::Pinceau &pc, int x, int y, int w, int h, int rayon, std::uint32_t rgb, std::uint8_t a0,
                     std::uint8_t f0, std::uint8_t a1, std::uint8_t f1, int y_debut, int y_fin) {
    lv_layer_t *couche = pc.couche;
    const lv_area_t avant = couche->_clip_area;
    // lv_coord_t est int32_t, un `long` sur la RISC-V : tout en int32_t pour std::max et std::min.
    const lv_area_t coupe = {std::max<std::int32_t>(x, avant.x1), std::max<std::int32_t>(y_debut, avant.y1),
                             std::min<std::int32_t>(x + w - 1, avant.x2), std::min<std::int32_t>(y_fin - 1, avant.y2)};
    if (coupe.x1 > coupe.x2 || coupe.y1 > coupe.y2) {
        return;
    }
    couche->_clip_area = coupe;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = rayon;
    d.bg_opa = LV_OPA_COVER;
    d.bg_grad.dir = LV_GRAD_DIR_VER;
    d.bg_grad.stops_count = 2;
    d.bg_grad.stops[0].color = dz::couleur(rgb);
    d.bg_grad.stops[0].opa = a0;
    d.bg_grad.stops[0].frac = f0;
    d.bg_grad.stops[1].color = dz::couleur(rgb);
    d.bg_grad.stops[1].opa = a1;
    d.bg_grad.stops[1].frac = f1;
    const lv_area_t zone = {x, y, x + w - 1, y + h - 1};
    lv_draw_rect(couche, &d, &zone);
    couche->_clip_area = avant;
}

} // namespace

void lune_directe(const dz::Pinceau &pc, int cx, int cy, int r, int eclairement_pm, bool a_droite, std::uint32_t claire,
                  std::uint32_t ombre) {
    if (r <= 0) {
        return;
    }
    dz::disque(pc, cx, cy, r, ombre);
    const float f = static_cast<float>(std::max(0, std::min(1000, eclairement_pm))) / 1000.0F;
    const float rf = static_cast<float>(r);
    for (int y = cy - r; y < cy + r; ++y) {
        const float dy = static_cast<float>(y) + 0.5F - static_cast<float>(cy);
        if (std::fabs(dy) >= rf) {
            continue;
        }
        const float demi = std::sqrt(rf * rf - dy * dy);
        const float limbe = 1.0F - 2.0F * f; // le terminateur : +1 rien d'éclairé, -1 tout
        float a = 0, b = 0;
        if (a_droite) {
            a = static_cast<float>(cx) + limbe * demi;
            b = static_cast<float>(cx) + demi;
        } else {
            a = static_cast<float>(cx) - demi;
            b = static_cast<float>(cx) - limbe * demi;
        }
        if (b - a <= 0.05F) {
            continue;
        }
        const int ia = static_cast<int>(std::ceil(a));
        const int ib = static_cast<int>(std::floor(b));
        if (ib > ia) {
            dz::rect(pc, ia, y, ib - ia, 1, 0, claire);
        }
        // Les deux pixels coupés : une opacité à leur part couverte.
        const float ga = static_cast<float>(ia) - a;
        if (ga > 0.02F) {
            dz::rect(pc, ia - 1, y, 1, 1, 0, claire, static_cast<std::uint8_t>(std::min(255.0F, ga * 255.0F)));
        }
        const float gb = b - static_cast<float>(ib);
        if (gb > 0.02F && ib >= ia) {
            dz::rect(pc, ib, y, 1, 1, 0, claire, static_cast<std::uint8_t>(std::min(255.0F, gb * 255.0F)));
        }
    }
}

void dessiner_formes(const dz::Pinceau &pc, const Forme *f, int n) {
    const lv_area_t &clip = pc.couche->_clip_area;
    for (int i = 0; i < n; ++i) {
        const Forme &e = f[i];
        const int x = arrondi(e.x0);
        const int y = arrondi(e.y0);
        const int w = std::max(1, arrondi(e.x1) - x);
        const int h = std::max(1, arrondi(e.y1) - y);
        const int r = arrondi(e.rayon);
        int bx1 = x, by1 = y, bx2 = x + w - 1, by2 = y + h - 1;
        if (e.type == Forme::DISQUE || e.type == Forme::LUNE) {
            // Dessinés autour de leur centre arrondi (dz::disque : [c - r, c + r - 1]) : un pixel peut dépasser des bornes arrondies.
            // Sans lui, une zone coupée là (une tranche de bande du calque, ADR-0035) perdrait le bord du point.
            const int cx = arrondi((e.x0 + e.x1) / 2);
            const int cy = arrondi((e.y0 + e.y1) / 2);
            const int rr = std::max(1, r);
            bx1 = std::min(bx1, cx - rr);
            by1 = std::min(by1, cy - rr);
            bx2 = std::max(bx2, cx + rr - 1);
            by2 = std::max(by2, cy + rr - 1);
        }
        if (bx1 > clip.x2 || by1 > clip.y2 || bx2 < clip.x1 || by2 < clip.y1) {
            continue; // hors de la zone repeinte
        }
        switch (e.type) {
        case Forme::RECT:
            if (e.a_haut == e.a_bas && e.a_haut == e.a_milieu) {
                dz::rect(pc, x, y, w, h, r, e.rgb, e.a_haut);
            } else {
                const int y_milieu = y + arrondi(static_cast<float>(h) * e.milieu);
                const auto frac = static_cast<std::uint8_t>(std::lround(e.milieu * 255.0F));
                morceau_degrade(pc, x, y, w, h, r, e.rgb, e.a_haut, 0, e.a_milieu, frac, y, y_milieu);
                morceau_degrade(pc, x, y, w, h, r, e.rgb, e.a_milieu, frac, e.a_bas, 255, y_milieu, y + h);
            }
            break;
        case Forme::CADRE:
            dz::rect_bord(pc, x, y, w, h, r, e.rgb, 0, e.rgb, e.a_haut, std::max(1, arrondi(e.epaisseur)));
            break;
        case Forme::DISQUE:
            // Un point de lumière ou un petit disque : centré au pixel près, sans arrondi du rayon vers zéro.
            dz::disque(pc, arrondi((e.x0 + e.x1) / 2), arrondi((e.y0 + e.y1) / 2), std::max(1, r), e.rgb, e.a_haut);
            break;
        case Forme::LUNE:
            lune_directe(pc, arrondi((e.x0 + e.x1) / 2), arrondi((e.y0 + e.y1) / 2), r, e.eclairement_pm, e.croissante,
                         e.rgb, e.rgb_ombre);
            break;
        case Forme::IMAGE: {
            const lv_draw_buf_t *im = s_images[e.eclairement_pm];
            if (im == nullptr || static_cast<int>(im->header.w) != w || static_cast<int>(im->header.h) != h) {
                break; // pas d'image, ou une image d'une autre disposition : rien plutôt qu'un dessin décalé
            }
            lv_draw_image_dsc_t d;
            lv_draw_image_dsc_init(&d);
            d.src = im;
            const lv_area_t zone = {x, y, x + w - 1, y + h - 1};
            lv_draw_image(pc.couche, &d, &zone);
            break;
        }
        }
    }
}

// ---- petits dessins directs ------------------------------------------------------------------------------------------------

void fleche_vent(const dz::Pinceau &pc, int cx, int cy, int taille, int angle_deg, std::uint32_t rgb) {
    const double a = angle_deg * 3.14159265358979 / 180.0;
    const double s = std::sin(a);
    const double co = std::cos(a);
    const double k = taille / 2.0;
    const auto pt = [&](double x, double y) {
        return lv_point_t{cx + static_cast<int>(std::lround((x * co - y * s) * k)),
                          cy + static_cast<int>(std::lround((x * s + y * co) * k))};
    };
    // L'esquisse : M0,-7 L5.2,6.2 L0,3.2 L-5.2,6.2 Z (boîte de 14).
    const lv_point_t pointe = pt(0.0, -1.0);
    const lv_point_t aile_d = pt(0.74, 0.89);
    const lv_point_t creux = pt(0.0, 0.46);
    const lv_point_t aile_g = pt(-0.74, 0.89);
    dz::triangle(pc, pointe.x, pointe.y, aile_d.x, aile_d.y, creux.x, creux.y, rgb);
    dz::triangle(pc, pointe.x, pointe.y, creux.x, creux.y, aile_g.x, aile_g.y, rgb);
}

void petite_fleche(const dz::Pinceau &pc, int cx, int cy, int angle_deg, int taille, int epaisseur, std::uint32_t rgb) {
    const double a = angle_deg * 3.14159265358979 / 180.0;
    const double s = std::sin(a);
    const double co = std::cos(a);
    const double k = taille / 12.0; // l'esquisse : tige de y = 6 à -5, pointe de ±4,5 à -6,5 (boîte de 12)
    const auto pt = [&](double x, double y) {
        return lv_point_t{cx + static_cast<int>(std::lround((x * co - y * s) * k)),
                          cy + static_cast<int>(std::lround((x * s + y * co) * k))};
    };
    const lv_point_t bas = pt(0, 6);
    const lv_point_t haut = pt(0, -5.5);
    const lv_point_t g = pt(-4.5, -1.5);
    const lv_point_t sommet = pt(0, -6.5);
    const lv_point_t d = pt(4.5, -1.5);
    dz::trait(pc, bas.x, bas.y, haut.x, haut.y, epaisseur, rgb);
    dz::trait(pc, g.x, g.y, sommet.x, sommet.y, epaisseur, rgb);
    dz::trait(pc, sommet.x, sommet.y, d.x, d.y, epaisseur, rgb);
}

void petit_soleil(const dz::Pinceau &pc, int cx, int cy, int r, std::uint32_t rgb) {
    const int coeur = std::max(2, r * 45 / 100);
    dz::disque(pc, cx, cy, coeur, rgb);
    const int ep = std::max(1, r / 6);
    for (int i = 0; i < 8; ++i) {
        const double a = i * 3.14159265358979 / 4.0;
        const int x1 = cx + static_cast<int>(std::lround(std::cos(a) * (coeur + ep + 1)));
        const int y1 = cy + static_cast<int>(std::lround(std::sin(a) * (coeur + ep + 1)));
        const int x2 = cx + static_cast<int>(std::lround(std::cos(a) * r));
        const int y2 = cy + static_cast<int>(std::lround(std::sin(a) * r));
        dz::trait(pc, x1, y1, x2, y2, ep, rgb);
    }
}

void vent_en_bande(const dz::Pinceau &pc, int x, int w, int base, const VentCase &v, int k_pm,
                   const visuel::ThemePrincipal &t, const PaletteFrises &p, const PolicesFrise &f) {
    const ciel_frises::Palette &pal = ciel_frises::kPalette;
    const int marge = u(v.pastille ? 4 : 3, k_pm);
    const int x0 = x + marge;
    const int wb = w - 2 * marge;
    if (wb <= 0) {
        return;
    }
    const int hb = u(19, k_pm);
    if (v.pastille) {
        dz::rect(pc, x0, base - u(14, k_pm), wb, hb, hb / 2, pal.verre_vent);
    } else {
        dz::rect(pc, x0, base - u(14, k_pm), wb, hb, u(6, k_pm),
                 ciel_frises::teinte_vent(pal, v.vent_dix_kmh, v.rafales_dix_kmh));
    }
    if (!visuel::connu(v.vent_dix_kmh) || v.vent_dix_kmh < 0) {
        return; // la bande seule : la case garde sa place
    }
    char val[12];
    char raf[24] = {};
    std::snprintf(val, sizeof val, "%d", visuel::arrondi_dix(v.vent_dix_kmh));
    if (ciel_frises::rafale_a_dire(v.vent_dix_kmh, v.rafales_dix_kmh)) {
        if (v.maintenant) {
            std::snprintf(raf, sizeof raf, visuel::texte_c("raf. %d"), visuel::arrondi_dix(v.rafales_dix_kmh));
        } else { // « 51 [66] » : la rafale seule dans sa petite pastille, sans tiret (ADR-0045 ; la carte : `.gch`)
            std::snprintf(raf, sizeof raf, "%d", visuel::arrondi_dix(v.rafales_dix_kmh));
        }
    }
    const char *kmh = "km/h";
    const bool fleche = v.direction_deg >= 0 && v.direction_deg <= 360;
    const int wf = fleche ? u(12, k_pm) : 0;
    const int esp = u(3, k_pm);
    const int w_val = dz::largeur_texte(*f.petit, val);
    const bool puce = raf[0] != '\0' && !v.maintenant; // la rafale en pastille (hors de la case de maintenant)
    const int bord_puce = puce ? u(3, k_pm) : 0;       // le texte dans sa pastille, de chaque côté
    const int w_raf_texte = raf[0] != '\0' ? dz::largeur_texte(*f.unite, raf) : 0;
    const int w_raf = w_raf_texte > 0 ? w_raf_texte + 2 * bord_puce : 0;
    const int esp_raf = esp;
    int w_kmh = v.unite ? dz::largeur_texte(*f.unite, kmh) : 0;
    const auto total = [&] {
        return (wf > 0 ? wf + esp : 0) + w_val + (w_kmh > 0 ? esp + w_kmh : 0) + (w_raf > 0 ? esp_raf + w_raf : 0);
    };
    if (total() > wb - u(8, k_pm)) {
        w_kmh = 0; // l'unité s'efface d'abord
    }
    // Une seule échelle du vent (ADR-0050) : en bande, la force est dans le fond et tout s'écrit en blanc dessus ; sur le verre neutre des
    // pastilles, elle est dans les chiffres, le vent et la rafale chacun à son palier. Ce verre est sombre dans tous les thèmes, comme le
    // ciel : ses chiffres prennent toujours les teintes du thème du ciel.
    const visuel::ThemePrincipal &ciel = visuel::kThemeCiel;
    const std::uint32_t c_val = v.pastille ? visuel::couleur_vent(ciel, v.vent_dix_kmh, ciel.texte_2) : pal.texte_vent;
    const std::uint32_t c_fleche =
        v.pastille ? visuel::couleur_vent(ciel, v.vent_dix_kmh, ciel.texte_3) : pal.texte_vent;
    const std::uint32_t c_raf =
        v.pastille ? visuel::couleur_vent(ciel, v.rafales_dix_kmh, ciel.texte_3) : pal.texte_vent;
    (void)t; // ni le thème ni la palette : le ciel et son verre sont les mêmes dans tous les thèmes
    (void)p;
    int xx = x0 + (wb - total()) / 2;
    if (fleche) {
        fleche_vent(pc, xx + wf / 2, base - u(5, k_pm), wf, visuel::angle_fleche_vent(v.direction_deg), c_fleche);
        xx += wf + esp;
    }
    texte_base(pc, *f.petit, val, xx, base, w_val + u(4, k_pm), LV_TEXT_ALIGN_LEFT, c_val);
    xx += w_val;
    if (w_kmh > 0) {
        xx += esp;
        texte_base(pc, *f.unite, kmh, xx, base, w_kmh + u(4, k_pm), LV_TEXT_ALIGN_LEFT, c_fleche);
        xx += w_kmh;
    }
    if (w_raf > 0) {
        xx += esp_raf;
        if (puce) { // la pastille : 14 unités de haut, au milieu de la bande (de base - 14 à base + 5)
            dz::rect(pc, xx, base - u(11, k_pm), w_raf, u(14, k_pm), u(5, k_pm), pal.fond_rafale, pal.opa_fond_rafale);
            texte_base(pc, *f.unite, raf, xx + bord_puce, base, w_raf_texte + u(4, k_pm), LV_TEXT_ALIGN_LEFT, c_raf);
        } else {
            texte_base(pc, *f.unite, raf, xx, base, w_raf_texte + u(4, k_pm), LV_TEXT_ALIGN_LEFT, c_raf);
        }
    }
}

namespace {

// Les traits d'une courbe, posés de son premier point ; seuls ceux qui touchent [x_debut, x_fin] sont dessinés (les mêmes traits
// quelles que soient les bornes : la suite des traits part toujours du premier point).
template <typename C>
void tracer(const dz::Pinceau &pc, const C &c, std::uint32_t rgb, int epaisseur, int pas, int ancre, int x_debut,
            int x_fin) {
    if (c.n < 2 || pas <= 0) {
        return;
    }
    for (int xa = c.p[0].x; xa < c.p[c.n - 1].x && xa <= x_fin;) {
        // Le trait suivant finit `pas` plus loin ; sur une grille, au prochain point de la grille (le premier trait est plus court).
        const int suivant = ancre == SANS_ANCRE || xa < ancre ? xa + pas : ancre + ((xa - ancre) / pas + 1) * pas;
        const int xb = std::min(c.p[c.n - 1].x, suivant);
        if (xb >= x_debut) {
            dz::trait(pc, xa, c.y_en(xa), xb, c.y_en(xb), epaisseur, rgb);
        }
        xa = xb;
    }
}

// Courbe colorée segment par segment selon la rampe température de la carte Vigie / Home Assistant.
template <typename C>
void tracer_temp(const dz::Pinceau &pc, const C &c, const visuel::Rampe &rampe, int tmin_dix, int amp_dix, int y_haut,
                 int y_bas, int epaisseur, int pas, int ancre, int x_debut, int x_fin) {
    if (c.n < 2 || pas <= 0) {
        return;
    }
    if (visuel::rampe_de_theme_sombre(
            rampe)) { // un liseré d'un pixel : le blanc et le jaune se lisent sur un ciel clair
        tracer(pc, c, ciel72::kPalette.halo, epaisseur + 2, pas, ancre, x_debut, x_fin);
    }
    const int dy = std::max(1, y_bas - y_haut);
    for (int xa = c.p[0].x; xa < c.p[c.n - 1].x && xa <= x_fin;) {
        const int suivant = ancre == SANS_ANCRE || xa < ancre ? xa + pas : ancre + ((xa - ancre) / pas + 1) * pas;
        const int xb = std::min(c.p[c.n - 1].x, suivant);
        if (xb >= x_debut) {
            const int ya = c.y_en(xa);
            const int yb = c.y_en(xb);
            const int ym = (ya + yb) / 2;
            const int temp_dix = tmin_dix + amp_dix - (ym - y_haut) * amp_dix / dy;
            dz::trait(pc, xa, ya, xb, yb, epaisseur, visuel::couleur_temperature(temp_dix, rampe, true));
        }
        xa = xb;
    }
}

} // namespace

void trace_courbe(const dz::Pinceau &pc, const accueil::CourbeMonotone &c, std::uint32_t rgb, int epaisseur, int pas,
                  int ancre) {
    tracer(pc, c, rgb, epaisseur, pas, ancre, INT_MIN, INT_MAX);
}

void trace_courbe(const dz::Pinceau &pc, const courbe_jours::Courbe &c, std::uint32_t rgb, int epaisseur, int pas,
                  int ancre, int x_debut, int x_fin) {
    tracer(pc, c, rgb, epaisseur, pas, ancre, x_debut, x_fin);
}

void point_cercle(const dz::Pinceau &pc, int cx, int cy, int r, int epaisseur, std::uint32_t fond, std::uint32_t bord) {
    dz::disque(pc, cx, cy, r, bord);
    dz::disque(pc, cx, cy, std::max(1, r - epaisseur), fond);
}

// ---- frise des heures ------------------------------------------------------------------------------------------------------

namespace {

// Les bords des colonnes d'une fenêtre : ceux de la bande (glisse::bord, le même arrondi que la frise immobile), décalés.
template <std::size_t N> void poser_bords(int (&bord)[N], const Boite &b, int n, const Fenetre &f) {
    const glisse::Bande bande = {b.w, std::max(1, f.n_visibles), f.premiere + n};
    for (int i = 0; i <= n && i < static_cast<int>(N); ++i) {
        bord[i] = b.x - f.decalage + glisse::bord(bande, f.premiere + i);
    }
}

} // namespace

GeoHeures geometrie_heures(const Boite &b, const ColonneHeure *c, int n, const RangsHeures &r, int k_pm) {
    Fenetre f;
    f.n_visibles = std::max(1, std::min(n, frises::COLONNES_HEURES_MAX));
    for (int i = 0; i < n && i < frises::COLONNES_HEURES_MAX; ++i) {
        if (visuel::connu(c[i].temp_dix)) {
            f.echelle.bas = f.echelle.connue ? std::min<int>(f.echelle.bas, c[i].temp_dix) : c[i].temp_dix;
            f.echelle.haut = f.echelle.connue ? std::max<int>(f.echelle.haut, c[i].temp_dix) : c[i].temp_dix;
            f.echelle.connue = true;
        }
    }
    return geometrie_heures(b, c, n, r, k_pm, f);
}

GeoHeures geometrie_heures(const Boite &b, const ColonneHeure *c, int n, const RangsHeures &r, int k_pm,
                           const Fenetre &f) {
    GeoHeures g;
    g.b = b;
    g.n = std::max(0, std::min(n, frises::COLONNES_HEURES_MAX));
    poser_bords(g.bord, b, g.n, f);
    const int tmin = f.echelle.bas;
    const int amp = std::max(40, f.echelle.haut - f.echelle.bas); // au moins 4 degrés : une journée plate reste plate
    const float haut = static_cast<float>(b.y) + uf(r.t_haut, k_pm);
    const float bas = static_cast<float>(b.y) + uf(r.t_bas, k_pm);
    g.tmin_dix = tmin;
    g.amp_dix = amp;
    g.y_haut = arrondi(haut);
    g.y_bas = arrondi(bas);
    accueil::Pt pts[frises::COLONNES_HEURES_MAX + 2];
    int k = 0;
    g.y_avant = INCONNUE;
    if (visuel::connu(f.avant_temp_dix) && f.echelle.connue) {
        g.y_avant = arrondi(bas - static_cast<float>(f.avant_temp_dix - tmin) / static_cast<float>(amp) * (bas - haut));
        pts[k++] = {f.avant_x[0], g.y_avant};
        pts[k++] = {f.avant_x[1], g.y_avant};
    }
    for (int i = 0; i < g.n; ++i) {
        if (!visuel::connu(c[i].temp_dix) || !f.echelle.connue) {
            g.y_temp[i] = INCONNUE;
            continue;
        }
        g.y_temp[i] = arrondi(bas - static_cast<float>(c[i].temp_dix - tmin) / static_cast<float>(amp) * (bas - haut));
        if (k < accueil::COURBE_MAX) {
            pts[k++] = {(g.bord[i] + g.bord[i + 1]) / 2, g.y_temp[i]};
        }
    }
    g.courbe = accueil::courbe_monotone(pts, k);
    // La ligne du gel : les températures des colonnes et celle de « maintenant » (à gauche de la frise) passent sous 0 et au-dessus.
    int temps[frises::COLONNES_HEURES_MAX + 1];
    int nt = 0;
    for (int i = 0; i < g.n; ++i) {
        temps[nt++] = c[i].temp_dix;
    }
    temps[nt++] = f.avant_temp_dix;
    g.gel = f.echelle.connue && visuel::traverse_zero(temps, nt);
    g.y_zero = f.echelle.connue ? arrondi(bas - static_cast<float>(0 - tmin) / static_cast<float>(amp) * (bas - haut))
                                : INCONNUE;
    g.etiquette_zero = true;
    return g;
}

namespace {

// Une boîte où la ligne du gel s'interrompt : sous un chiffre (la carte : 2 px de chaque côté, sinon ses tirets traversaient « -4° »
// à 1,6:1).
struct TrouLigne {
    int x0, x1, y0, y1;
};

// La ligne du gel de `x_debut` à `x_fin` à l'ordonnée `y` : des tirets de 5 unités tous les 9 (la carte : `stroke-dasharray="5 4"`,
// 1,3 d'épaisseur), de la couleur de 0 °C, « 0° » au-dessus de son bout gauche si `etiquette`.
void ligne_gel(const dz::Pinceau &pc, int x_debut, int x_fin, int y, int k_pm, const visuel::ThemePrincipal &t,
               const PolicesFrise &f, const TrouLigne *trous, int n_trous, bool etiquette) {
    const std::uint32_t col = visuel::couleur_temperature(0, t.rampe);
    const int plein = std::max(3, u(5, k_pm));
    const int vide = std::max(2, u(4, k_pm));
    const int ep = std::max(1, u(1.3F, k_pm));
    const int marge = std::max(1, u(2, k_pm));
    for (int x = x_debut; x < x_fin; x += plein + vide) {
        const int xa = x;
        const int xb = std::min(x + plein, x_fin);
        bool cache = false;
        for (int k = 0; k < n_trous && !cache; ++k) {
            cache =
                y >= trous[k].y0 - 1 && y <= trous[k].y1 + 1 && xb >= trous[k].x0 - marge && xa <= trous[k].x1 + marge;
        }
        if (!cache) {
            dz::trait(pc, xa, y, xb, y, ep, col);
        }
    }
    if (etiquette) {
        texte_base(pc, *f.unite, "0\xC2\xB0", x_debut + u(3, k_pm), y - u(3, k_pm), u(40, k_pm), LV_TEXT_ALIGN_LEFT,
                   col);
    }
}

// Le texte de la température d'une colonne des heures : « -3° », ou au dixième (« 14,4° », la case « maintenant »).
void texte_temperature(char *s, std::size_t n, int temp_dix, bool au_dixieme) {
    if (au_dixieme) {
        const int a = temp_dix < 0 ? -temp_dix : temp_dix;
        std::snprintf(s, n, "%s%d%c%d\xC2\xB0", temp_dix < 0 ? "-" : "", a / 10,
                      i18n::langue_courante() == i18n::Langue::En ? '.' : ',', a % 10);
    } else {
        std::snprintf(s, n, "%d\xC2\xB0", visuel::arrondi_dix(temp_dix));
    }
}

} // namespace

void dessiner_heures(const dz::Pinceau &pc, const GeoHeures &g, const ColonneHeure *c, const bool *nouveau_jour,
                     const char (*etiquette)[16], const RangsHeures &r, int k_pm, const visuel::ThemePrincipal &t,
                     const PaletteFrises &p, const PolicesFrise &f, Parties parties, VentMaintenant vent_maintenant,
                     bool au_dixieme) {
    const int y = g.b.y;
    const bool echelle = parties != Parties::SansEchelle; // la courbe et les températures
    const bool reste = parties != Parties::Echelle;       // icônes, vent, heures
    char s[24];
    bool afficher[frises::COLONNES_HEURES_MAX] = {};
    if (echelle) {
        int dernier_deg = visuel::INCONNU_DIX;
        for (int i = 0; i < g.n; ++i) {
            if (g.y_temp[i] == INCONNUE) {
                continue;
            }
            const int deg = visuel::arrondi_dix(c[i].temp_dix);
            if (dernier_deg == visuel::INCONNU_DIX || deg != dernier_deg) {
                afficher[i] = true;
                dernier_deg = deg;
            }
        }
        tracer_temp(pc, g.courbe, t.rampe, g.tmin_dix, g.amp_dix, g.y_haut, g.y_bas, std::max(2, u(3.2F, k_pm)),
                    std::max(3, u(6, k_pm)), g.ancre, INT_MIN, INT_MAX);
        if (g.gel && g.y_zero != INCONNUE) {
            TrouLigne trous[frises::COLONNES_HEURES_MAX];
            int nt = 0;
            for (int i = 0; i < g.n; ++i) {
                if (!afficher[i]) {
                    continue;
                }
                texte_temperature(s, sizeof s, c[i].temp_dix, au_dixieme);
                const int w = dz::largeur_texte(*f.temp, s);
                const int base = g.y_temp[i] - u(9, k_pm);
                const int cx = (g.bord[i] + g.bord[i + 1]) / 2;
                trous[nt++] = {cx - w / 2, cx + w / 2, base - dz::hauteur_ligne(*f.temp) + u(4, k_pm),
                               base + u(2, k_pm)};
            }
            ligne_gel(pc, g.bord[0], g.bord[g.n], g.y_zero, k_pm, t, f, trous, nt, g.etiquette_zero);
        }
    }
    for (int i = 0; i < g.n; ++i) {
        const int cw = g.bord[i + 1] - g.bord[i];
        const int cx = (g.bord[i] + g.bord[i + 1]) / 2;
        if (reste && visuel::connu(c[i].code)) {
            const int cote = u(r.ico_s, k_pm);
            icones::meteo(pc.couche, visuel::icone_pour_code(c[i].code, c[i].jour), cote, cx - cote / 2,
                          y + u(r.ico, k_pm) - cote / 2, t);
        }
        if (echelle && afficher[i]) {
            texte_temperature(s, sizeof s, c[i].temp_dix, au_dixieme); // au dixième : la case « maintenant » (la carte)
            texte_halo(pc, *f.temp, s, cx - (cw + u(8, k_pm)) / 2, g.y_temp[i] - u(9, k_pm), cw + u(8, k_pm),
                       LV_TEXT_ALIGN_CENTER, visuel::couleur_temperature(c[i].temp_dix, t.rampe, au_dixieme),
                       std::max(1, u(1.2F, k_pm)));
        }
        if (!reste) {
            continue;
        }
        if (vent_maintenant != VentMaintenant::Texte) {
            VentCase v;
            v.vent_dix_kmh = c[i].vent_dix_kmh;
            v.rafales_dix_kmh = c[i].rafales_dix_kmh;
            v.direction_deg = c[i].direction_deg;
            v.unite = true;
            v.maintenant = true;
            v.pastille = vent_maintenant == VentMaintenant::Pastille;
            vent_en_bande(pc, g.bord[i], cw, y + u(r.vent, k_pm), v, k_pm, t, p, f);
        } else if (visuel::connu(c[i].vent_dix_kmh) && c[i].vent_dix_kmh >= 0) {
            const std::uint32_t teinte = visuel::couleur_vent(t, c[i].vent_dix_kmh, t.texte_2);
            std::snprintf(s, sizeof s, "%d", visuel::arrondi_dix(c[i].vent_dix_kmh));
            const int base = y + u(r.vent, k_pm);
            const int w_val = dz::largeur_texte(*f.petit, s);
            const int fleche = u(13, k_pm);
            // La flèche et la valeur, centrées ensemble dans la colonne.
            const int total = fleche + u(3, k_pm) + w_val;
            const int x0 = cx - total / 2;
            if (c[i].direction_deg >= 0 && c[i].direction_deg <= 360) {
                fleche_vent(pc, x0 + fleche / 2, base - u(5, k_pm), fleche,
                            visuel::angle_fleche_vent(c[i].direction_deg), teinte);
            }
            texte_base(pc, *f.petit, s, x0 + fleche + u(3, k_pm), base, w_val + u(4, k_pm), LV_TEXT_ALIGN_LEFT, teinte);
        }
        texte_centre(pc, *f.petit, etiquette[i], cx, y + u(r.heure, k_pm), cw + u(8, k_pm),
                     nouveau_jour[i] ? p.accent : t.texte_2);
    }
}

// ---- frise des jours -------------------------------------------------------------------------------------------------------

bool premier_est_aujourdhui(const ColonneJour *c, int n, std::int64_t maintenant_s, const heure::Fuseau &fuseau) {
    return n > 0 && maintenant_s > 0 &&
           heure::numero_jour_local(c[0].date_s, fuseau) == heure::numero_jour_local(maintenant_s, fuseau);
}

void nommer_jours(const ColonneJour *c, int n, bool premier_aujourdhui, const heure::Fuseau &fuseau, char (*nom)[16]) {
    for (int i = 0; i < n; ++i) {
        if (i == 0 && premier_aujourdhui) {
            std::snprintf(nom[i], sizeof nom[i], "%s", visuel::texte_c("Auj."));
            continue;
        }
        const heure::HeureLocale h = heure::en_heure_locale(c[i].date_s + 12 * 3600, fuseau);
        char court[12] = {};
        visuel::jour_court(i18n::langue_courante(), h.jour_semaine, court, sizeof court);
        if (court[0] >= 'a' && court[0] <= 'z') { // ASCII seulement : « jeu » -> « Jeu » ; « Çar » l'est déjà
            court[0] = static_cast<char>(court[0] - 'a' + 'A');
        }
        std::snprintf(nom[i], sizeof nom[i], "%s %d", court, h.jour);
    }
}

GeoJours geometrie_jours(const Boite &b, const ColonneJour *c, int n, const RangsJours &r, int k_pm,
                         const courbe_jours::Serie *serie, TraceJours *trace) {
    Fenetre f;
    f.n_visibles = std::max(1, std::min(n, frises::COLONNES_JOURS_MAX));
    for (int i = 0; i < n && i < frises::COLONNES_JOURS_MAX; ++i) {
        const courbe_jours::Echelle x = serie != nullptr ? courbe_jours::echelle_de_colonne(*serie, c[i], i)
                                                         : courbe_jours::Echelle{c[i].min_dix, c[i].max_dix};
        for (const int v : {x.hi_dix, x.lo_dix}) {
            if (visuel::connu(v)) {
                f.echelle.bas = f.echelle.connue ? std::min(f.echelle.bas, v) : v;
                f.echelle.haut = f.echelle.connue ? std::max(f.echelle.haut, v) : v;
                f.echelle.connue = true;
            }
        }
    }
    return geometrie_jours(b, c, n, r, k_pm, f, serie, trace);
}

GeoJours geometrie_jours(const Boite &b, const ColonneJour *c, int n, const RangsJours &r, int k_pm, const Fenetre &f,
                         const courbe_jours::Serie *serie, TraceJours *trace) {
    GeoJours g;
    g.b = b;
    g.n = std::max(0, std::min(n, frises::COLONNES_JOURS_MAX));
    poser_bords(g.bord, b, g.n, f);
    g.premiere = f.premiere;
    g.etiquettes_x_min = b.x;
    g.etiquettes_x_max = b.x + b.w;
    const int hi = f.echelle.haut;
    const int lo = f.echelle.bas;
    const float haut = static_cast<float>(b.y) + uf(r.t_haut, k_pm);
    const float bas = static_cast<float>(b.y + b.h) - uf(r.t_bas_depuis_bas, k_pm);
    // La courbe unique (ADR-0036) : sur toute la série, aux bords de la bande, décalés comme la fenêtre. Les jours qu'elle traverse
    // n'ont ni maximale ni minimale ; les suivants gardent les leurs, et leurs deux courbes.
    if (serie != nullptr && serie->n_heures >= 2 && serie->n_colonnes > 0) {
        g.serie = serie;
        if (trace != nullptr && f.echelle.connue) {
            int bords[frises::COLONNES_JOURS_MAX + 1];
            const glisse::Bande bande = {b.w, std::max(1, f.n_visibles), serie->n_colonnes};
            for (int j = 0; j <= serie->n_colonnes; ++j) {
                bords[j] = b.x - f.decalage + glisse::bord(bande, j);
            }
            trace->cadre = courbe_jours::Cadre{courbe_jours::Echelle{lo, hi}, arrondi(haut), arrondi(bas)};
            courbe_jours::construire_courbe(serie->heures, serie->n_heures, trace->cadre, serie->debut, bords,
                                            serie->n_colonnes, trace->points, trace->courbe);
            g.trace = trace;
        }
    }
    const int amp = std::max(60, hi - lo); // au moins 6 degrés
    g.tmin_dix = lo;
    g.amp_dix = amp;
    g.y_haut = arrondi(haut);
    g.y_bas = arrondi(bas);
    accueil::Pt ph[frises::COLONNES_JOURS_MAX];
    accueil::Pt pb[frises::COLONNES_JOURS_MAX];
    int nh = 0;
    int nb = 0;
    for (int i = 0; i < g.n; ++i) {
        const int cx = (g.bord[i] + g.bord[i + 1]) / 2;
        const auto y_de = [&](int t) {
            return arrondi(haut + static_cast<float>(hi - t) / static_cast<float>(amp) * (bas - haut));
        };
        const bool sur_courbe = g.serie != nullptr && courbe_jours::sur_la_courbe(*g.serie, g.premiere + i);
        g.y_max[i] = !sur_courbe && visuel::connu(c[i].max_dix) && f.echelle.connue ? y_de(c[i].max_dix) : INCONNUE;
        g.y_min[i] = !sur_courbe && visuel::connu(c[i].min_dix) && f.echelle.connue ? y_de(c[i].min_dix) : INCONNUE;
        if (g.y_max[i] != INCONNUE) {
            ph[nh++] = {cx, g.y_max[i]};
        }
        if (g.y_min[i] != INCONNUE) {
            pb[nb++] = {cx, g.y_min[i]};
        }
    }
    g.haut = accueil::courbe_monotone(ph, nh);
    g.bas = accueil::courbe_monotone(pb, nb);
    return g;
}

void formes_jours(Formes &fs, const GeoJours &g, const ColonneJour *c, bool premier_aujourdhui, const RangsJours &r,
                  int k_pm, int sommet_lumiere, const visuel::ThemePrincipal &t, const PaletteFrises &p,
                  int marge_nuit) {
    const float y = static_cast<float>(g.b.y);
    const float h = static_cast<float>(g.b.h);
    for (int i = 0; i < g.n; ++i) {
        const float x = static_cast<float>(g.bord[i]);
        const float cw = static_cast<float>(g.bord[i + 1] - g.bord[i]);
        lueur(fs, x + uf(2, k_pm), y, cw - uf(4, k_pm), h, uf(10, k_pm), visuel::lueur(t, true, c[i].soleil_pm, 1250));
        // Les nuits (la courbe unique, ADR-0036) : une bande sombre du coucher au lever derrière la courbe, coupée au bord de la
        // colonne (chaque colonne ne dépend que d'elle-même : la bande du calque se dessine par tranches).
        const int jb = g.premiere + i;
        if (g.serie != nullptr && jb >= 0 && jb < g.serie->n_colonnes) {
            const std::int64_t debuts[2] = {g.serie->debut[jb], g.serie->debut[jb + 1]};
            const int bords[2] = {g.bord[i], g.bord[i + 1]};
            const float y_nuit = y + uf(r.t_haut - 34, k_pm);
            const float h_nuit = h - uf(r.t_bas_depuis_bas - 30, k_pm) - uf(r.t_haut - 34, k_pm);
            for (int k = 0; k < g.serie->n_nuits[jb] && k < 2; ++k) {
                const courbe_jours::Intervalle &nt = g.serie->nuit[jb][k];
                const int xa = std::max(courbe_jours::abscisse(nt.debut_s, debuts, bords, 1), bords[0] + marge_nuit);
                const int xb = std::min(courbe_jours::abscisse(nt.fin_s, debuts, bords, 1), bords[1] - marge_nuit);
                if (xb <= xa) {
                    continue;
                }
                rect(fs, static_cast<float>(xa), y_nuit, static_cast<float>(xb - xa), h_nuit, 0, p.nuit.rgb,
                     p.nuit.opa);
            }
        }
        if (i == 0 && premier_aujourdhui) {
            cadre(fs, x + uf(2, k_pm), y, cw - uf(4, k_pm), h, uf(10, k_pm), std::max(1.0F, uf(2, k_pm)), p.accent,
                  255);
        }
        // Les nuages par tranches de 3 h.
        if (c[i].nuages_connus) {
            const float sw = (cw - uf(20, k_pm)) / frises::SEGMENTS_NUAGES_JOUR;
            for (int s = 0; s < frises::SEGMENTS_NUAGES_JOUR; ++s) {
                traits_nuages(fs, x + uf(10, k_pm) + sw * (s + 0.5F), sw - uf(2, k_pm), y + uf(r.nua, k_pm),
                              c[i].nuages_pct[s], uf(3.4F, k_pm), uf(5.2F, k_pm), p.trait_nuage);
            }
        }
        // La lumière de 5 h à 21 h.
        if (c[i].lumiere_connue) {
            float xl[frises::HEURES_LUMIERE];
            for (int k = 0; k < frises::HEURES_LUMIERE; ++k) {
                xl[k] = x + uf(8, k_pm) + (cw - uf(16, k_pm)) * (k + 0.5F) / frises::HEURES_LUMIERE;
            }
            ligne_lumiere(fs, xl, c[i].lumiere_wm2, frises::HEURES_LUMIERE, sommet_lumiere,
                          y + h - uf(r.lum_depuis_bas, k_pm), uf(r.lum_h, k_pm), uf(4.5F, k_pm),
                          std::max(1.0F, uf(1.15F, k_pm)), t);
        }
        // La pluie heure par heure (deux heures par bâtonnet si la colonne est étroite).
        if (c[i].pluie_horaire) {
            const int par = cw * 1000.0F / static_cast<float>(k_pm) < 80 ? 2 : 1;
            int v[24];
            int nv = 0;
            for (int k = 0; k < 24; k += par) {
                int m = visuel::INCONNU_DIX;
                for (int j = k; j < k + par && j < 24; ++j) {
                    if (visuel::connu(c[i].pluie_cent_mm_h[j])) {
                        m = std::max(m, c[i].pluie_cent_mm_h[j]);
                    }
                }
                v[nv++] = m;
            }
            batons(fs, x + uf(10, k_pm), cw - uf(20, k_pm), y + h - uf(r.pl_base_depuis_bas, k_pm), uf(r.pl_zone, k_pm),
                   v, nv, uf(1, k_pm), k_pm, t);
        }
    }
}

namespace {

// Les sommets et les creux de la courbe unique (la planche) : un point cerclé à l'heure même, la température au-dessus d'un sommet
// (police des maximales, base 12 unités plus haut), au-dessous d'un creux (police des minimales, base 25 unités plus bas), dans sa
// couleur. `g.par_jour` (le ciel de l'accueil B, ADR-0041) : le plus haut et le plus bas de chaque jour à la place, chaque étiquette
// ramenée dans la colonne de son jour. Seuls les points dans la frise (entre `etiquettes_x_min` et `etiquettes_x_max`) ont une
// étiquette : en glissant, une étiquette part avec son point. Elles sont rangées dans l'ordre (courbe_jours::ranger_etiquettes) :
// ramenées dans la frise, une étiquette qui en chevaucherait une autre n'est pas posée, ni son point.
void etiquettes_courbe(const dz::Pinceau &pc, const GeoJours &g, int k_pm, const visuel::ThemePrincipal &t,
                       const PaletteFrises &p, const PolicesFrise &f) {
    const courbe_jours::Serie &s = *g.serie;
    TraceJours &tr = *g.trace;
    const courbe_jours::Tournant *liste = g.par_jour ? s.par_jour : s.tournant;
    const int n = std::min(g.par_jour ? s.n_par_jour : s.n_tournants, courbe_jours::TOURNANTS_MAX);
    int y_gel = 0; // les basses en travers de la ligne du gel passent dessous
    const bool gel = courbe_jours::ordonnee_du_gel(s.heures, s.n_heures, tr.points, g.etiquettes_x_min,
                                                   g.etiquettes_x_max, tr.cadre, y_gel);
    int m = 0;
    for (int k = 0; k < n; ++k) {
        const courbe_jours::Tournant &to = liste[k];
        const accueil::Pt &pt = tr.points[to.indice];
        if (pt.x < g.etiquettes_x_min || pt.x > g.etiquettes_x_max) {
            continue; // son point est hors de la frise
        }
        const dz::Police &pol = to.sommet ? *f.max : *f.min;
        std::snprintf(tr.texte[m], sizeof tr.texte[m], "%d\xC2\xB0", visuel::arrondi_dix(s.heures[to.indice].temp_dix));
        const int l = dz::largeur_texte(pol, tr.texte[m]);
        const int hl = dz::hauteur_ligne(pol);
        const int base = to.sommet ? pt.y - u(12, k_pm) : pt.y + u(25, k_pm);
        int x = pt.x - l / 2;
        const int jc = to.colonne - g.premiere; // la colonne de son jour, dans cette géométrie
        if (g.par_jour && jc >= 0 && jc < g.n) {
            x = std::max(g.bord[jc] + u(2, k_pm), std::min(x, g.bord[jc + 1] - u(2, k_pm) - l));
        }
        tr.etiquette[m] = courbe_jours::Boite{x, base - hl, l, hl};
        if (gel && !to.sommet) {
            tr.etiquette[m].y =
                courbe_jours::haut_de_basse(tr.etiquette[m], s.heures[to.indice].temp_dix, y_gel, u(4, k_pm));
        }
        tr.rang[m] = k;
        ++m;
    }
    courbe_jours::ranger_etiquettes(tr.etiquette, tr.gardee, m, g.etiquettes_x_min, g.etiquettes_x_max);
    const int rp = std::max(2, u(4.2F, k_pm));
    const int ep = std::max(1, u(2.2F, k_pm));
    for (int i = 0; i < m; ++i) {
        if (!tr.gardee[i]) {
            continue;
        }
        const courbe_jours::Tournant &to = liste[tr.rang[i]];
        const accueil::Pt &pt = tr.points[to.indice];
        const courbe_jours::Boite &e = tr.etiquette[i];
        const std::uint32_t col = visuel::couleur_temperature(s.heures[to.indice].temp_dix, t.rampe);
        point_cercle(pc, pt.x, pt.y, rp, ep, p.fond_point, col);
        texte_halo(pc, to.sommet ? *f.max : *f.min, tr.texte[i], e.x - u(4, k_pm), e.y + e.h, e.l + u(8, k_pm),
                   LV_TEXT_ALIGN_CENTER, col, std::max(1, u(1.2F, k_pm)));
    }
}

// La ligne du gel sur la courbe unique des jours : les heures de la courbe dans la frise passent sous 0 et au-dessus. Son ordonnée
// est celle de 0 °C à l'échelle de la courbe (courbe_jours::ordonnee_du_gel). Elle s'interrompt sous les étiquettes posées.
// Seules les heures entre `etiquettes_x_min` et `etiquettes_x_max` décident, comme pour les étiquettes : un jour de gel voisin, hors
// de l'écran, dessiné d'avance dès que le doigt se pose, ferait apparaître la ligne et descendre les basses.
void ligne_gel_jours(const dz::Pinceau &pc, const GeoJours &g, int k_pm, const visuel::ThemePrincipal &t,
                     const PolicesFrise &f) {
    const courbe_jours::Serie &se = *g.serie;
    const TraceJours &tr = *g.trace;
    int y0 = 0;
    if (!courbe_jours::ordonnee_du_gel(se.heures, se.n_heures, tr.points, g.etiquettes_x_min, g.etiquettes_x_max,
                                       tr.cadre, y0)) {
        return;
    }
    TrouLigne trous[courbe_jours::TOURNANTS_MAX];
    int n = 0;
    for (int m = 0; m < courbe_jours::TOURNANTS_MAX; ++m) {
        if (tr.gardee[m]) {
            const courbe_jours::Boite &e = tr.etiquette[m];
            trous[n++] = {e.x, e.x + e.l, e.y + u(4, k_pm), e.y + e.h};
        }
    }
    ligne_gel(pc, g.bord[0], g.bord[g.n], y0, k_pm, t, f, trous, n, true);
}

} // namespace

namespace {

// Le cumul de pluie d'un jour, centré sur `cx` : « 0,5 mm », « 3 mm », « sec » (rien de connu : rien). `rgb_mm` : la couleur des
// millimètres (0 : celle de la pluie du thème).
void cumul_jour(const dz::Pinceau &pc, const ColonneJour &c, int cx, int base, int cw, const visuel::ThemePrincipal &t,
                const PolicesFrise &f, std::uint32_t rgb_mm = 0) {
    char s[24];
    const frises::Cumul cumul = frises::cumul_du_jour(c.pluie_dix_mm);
    if (cumul == frises::Cumul::Inconnu) {
        return;
    }
    if (cumul == frises::Cumul::Millimetres) {
        frises::ecrire_cumul(s, sizeof s, c.pluie_dix_mm, i18n::langue_courante() == i18n::Langue::En ? '.' : ',');
    } else {
        std::snprintf(s, sizeof s, "%s", visuel::texte_c("sec"));
    }
    texte_centre(pc, *f.petit, s, cx, base, cw,
                 cumul == frises::Cumul::Millimetres ? (rgb_mm != 0 ? rgb_mm : t.pluie) : t.texte_3);
}

// Le vent d'un jour, centré sur `cx` : flèche, valeur, unité.
void vent_jour(const dz::Pinceau &pc, const ColonneJour &c, int cx, int base, int k_pm, const visuel::ThemePrincipal &t,
               const PolicesFrise &f) {
    if (!visuel::connu(c.vent_dix_kmh) || c.vent_dix_kmh < 0) {
        return;
    }
    char s[24];
    std::snprintf(s, sizeof s, "%d", visuel::arrondi_dix(c.vent_dix_kmh));
    const char *unite = "km/h";
    const int fleche = c.direction_deg >= 0 && c.direction_deg <= 360 ? u(13, k_pm) : 0;
    const int w_val = dz::largeur_texte(*f.petit, s);
    const int w_unite = dz::largeur_texte(*f.unite, unite);
    const int esp = u(3, k_pm);
    const int total = (fleche > 0 ? fleche + esp + u(2, k_pm) : 0) + w_val + esp + w_unite;
    int x = cx - total / 2;
    const std::uint32_t teinte = visuel::couleur_vent(t, c.vent_dix_kmh, t.texte_2);
    if (fleche > 0) {
        fleche_vent(pc, x + fleche / 2, base - u(5, k_pm), fleche, visuel::angle_fleche_vent(c.direction_deg), teinte);
        x += fleche + esp + u(2, k_pm);
    }
    texte_base(pc, *f.petit, s, x, base, w_val + u(4, k_pm), LV_TEXT_ALIGN_LEFT, teinte);
    texte_base(pc, *f.unite, unite, x + w_val + esp, base, w_unite + u(4, k_pm), LV_TEXT_ALIGN_LEFT, t.texte_2);
}

} // namespace

void dessiner_jours(const dz::Pinceau &pc, const GeoJours &g, const ColonneJour *c, bool premier_aujourdhui,
                    const char (*nom)[16], const RangsJours &r, int k_pm, const visuel::ThemePrincipal &t,
                    const PaletteFrises &p, const PolicesFrise &f, Parties parties, const bool *dimanche) {
    const int y = g.b.y;
    const int h = g.b.h;
    const bool echelle = parties != Parties::SansEchelle; // les courbes, les points et les températures
    const bool reste = parties != Parties::Echelle;       // nom, icône, soleil, cumul, vent
    if (echelle && a_courbe_unique(g)) {
        // Courbe colorée selon la rampe température HA/Vigie (au lieu d'une couleur plate).
        const auto &cad = g.trace->cadre;
        const int amp_c = std::max(courbe_jours::AMPLITUDE_MIN_DIX, cad.echelle.hi_dix - cad.echelle.lo_dix);
        const int lo_c = cad.echelle.hi_dix - amp_c;
        tracer_temp(pc, g.trace->courbe, t.rampe, lo_c, amp_c, cad.haut, cad.bas, std::max(2, u(3.4F, k_pm)),
                    std::max(3, u(8, k_pm)), g.ancre, g.bord[0], g.bord[g.n]);
        etiquettes_courbe(pc, g, k_pm, t, p, f);
        ligne_gel_jours(pc, g, k_pm, t, f);
    }
    if (echelle) { // les deux courbes : sans courbe unique, ou sur les jours qu'elle ne traverse pas
        tracer_temp(pc, g.haut, t.rampe, g.tmin_dix, g.amp_dix, g.y_haut, g.y_bas, std::max(2, u(3.2F, k_pm)),
                    std::max(3, u(8, k_pm)), g.ancre, INT_MIN, INT_MAX);
        tracer_temp(pc, g.bas, t.rampe, g.tmin_dix, g.amp_dix, g.y_haut, g.y_bas, std::max(2, u(3.0F, k_pm)),
                    std::max(3, u(8, k_pm)), g.ancre, INT_MIN, INT_MAX);
    }
    char s[24];
    const int halo_t = std::max(1, u(1.2F, k_pm));
    for (int i = 0; i < g.n; ++i) {
        const int cw = g.bord[i + 1] - g.bord[i];
        const int cx = (g.bord[i] + g.bord[i + 1]) / 2;
        const bool auj = i == 0 && premier_aujourdhui;
        const bool dim = dimanche != nullptr && dimanche[i];
        if (reste) {
            texte_centre(pc, *f.nom, nom[i], cx, y + u(r.nom, k_pm), cw,
                         auj ? p.accent : (dim ? t.officielle[1] : t.texte));
        }
        if (reste && visuel::connu(c[i].code)) {
            const int cote = u(r.ico_s, k_pm);
            icones::meteo(pc.couche, visuel::icone_pour_code(c[i].code, true), cote, cx - cote / 2,
                          y + u(r.ico, k_pm) - cote / 2, t);
        }
        const int rp = std::max(2, u(4.5F, k_pm));
        const int ep = std::max(1, u(2.4F, k_pm));
        if (echelle && g.y_max[i] != INCONNUE) {
            const std::uint32_t col = visuel::couleur_temperature(c[i].max_dix, t.rampe);
            point_cercle(pc, cx, g.y_max[i], rp, ep, p.fond_point, col);
            std::snprintf(s, sizeof s, "%d\xC2\xB0", visuel::arrondi_dix(c[i].max_dix));
            texte_halo(pc, *f.max, s, cx - cw / 2, g.y_max[i] - u(11, k_pm), cw, LV_TEXT_ALIGN_CENTER, col, halo_t);
        }
        if (echelle && g.y_min[i] != INCONNUE) {
            const std::uint32_t col = visuel::couleur_temperature(c[i].min_dix, t.rampe);
            point_cercle(pc, cx, g.y_min[i], rp, ep, p.fond_point, col);
            std::snprintf(s, sizeof s, "%d\xC2\xB0", visuel::arrondi_dix(c[i].min_dix));
            texte_halo(pc, *f.min, s, cx - cw / 2, g.y_min[i] + u(25, k_pm), cw, LV_TEXT_ALIGN_CENTER, col, halo_t);
        }
        if (!reste) {
            continue;
        }
        // Les heures de soleil, sous la ligne de la lumière.
        if (c[i].ensoleillement_min >= 0) {
            const int dix = (c[i].ensoleillement_min + 3) / 6; // heures × 10
            std::snprintf(s, sizeof s, "%d%c%d h", dix / 10, i18n::langue_courante() == i18n::Langue::En ? '.' : ',',
                          dix % 10);
            const int base = y + h - u(r.lum_depuis_bas, k_pm) + u(r.lum_h, k_pm) + u(16, k_pm);
            const int w_txt = dz::largeur_texte(*f.soleil, s);
            const int soleil = u(6.5F, k_pm);
            const int total = 2 * soleil + u(5, k_pm) + w_txt;
            const int x0 = cx - total / 2;
            petit_soleil(pc, x0 + soleil, base - u(5, k_pm), soleil, t.lueur_soleil);
            texte_base(pc, *f.soleil, s, x0 + 2 * soleil + u(5, k_pm), base, w_txt + u(4, k_pm), LV_TEXT_ALIGN_LEFT,
                       t.lueur_soleil);
        }
        cumul_jour(pc, c[i], cx, y + h - u(r.bas1_depuis_bas, k_pm), cw, t, f);
        vent_jour(pc, c[i], cx, y + h - u(r.bas2_depuis_bas, k_pm), k_pm, t, f);
    }
}

// ---- en-tête des pages pleines -------------------------------------------------------------------------------------------------

void dessiner_entete_page(const dz::Pinceau &pc, const EnTetePage &e, const char *titre, const char *lieu,
                          std::int64_t maintenant_s, const heure::Fuseau &fuseau, const char *avertissement,
                          const char *avertissement_court) {
    const auto X = [&](float v) { return static_cast<int>(std::lround(v * e.sx)); };
    const auto U = [&](float v) { return static_cast<int>(std::lround(v * e.u)); };
    const int yc = static_cast<int>(std::lround(26.0F * e.sy));
    constexpr int boite = 720; // large : un texte de l'en-tête ne passe jamais à la ligne
    const auto ligne = [&](const dz::Police &p, const char *s, int x, lv_text_align_t a, std::uint32_t rgb) {
        const int bx = a == LV_TEXT_ALIGN_LEFT ? x : (a == LV_TEXT_ALIGN_CENTER ? x - boite / 2 : x - boite);
        dz::texte(pc, p, s, bx, yc - dz::hauteur_ligne(p) / 2, boite, a, rgb);
    };
    // le chevron, en deux traits, puis « Accueil »
    const int cx = X(24);
    const int h = U(8);
    dz::trait(pc, cx + h / 2, yc - h, cx - h / 2, yc, U(2.4F), e.accent);
    dz::trait(pc, cx - h / 2, yc, cx + h / 2, yc + h, U(2.4F), e.accent);
    ligne(*e.texte, visuel::texte_c("Accueil"), X(40), LV_TEXT_ALIGN_LEFT, e.accent);
    ligne(*e.titre, titre, X(512), LV_TEXT_ALIGN_CENTER, e.couleur_titre);
    char droite[96];
    if (maintenant_s > 0) {
        char hhmm[8] = {};
        heure::formater_hhmm(heure::en_heure_locale(maintenant_s, fuseau), hhmm, sizeof hhmm);
        std::snprintf(droite, sizeof droite, "%s \xC2\xB7 %s", lieu != nullptr ? lieu : "", hhmm);
    } else {
        std::snprintf(droite, sizeof droite, "%s", lieu != nullptr ? lieu : "");
    }
    ligne(*e.texte, droite, X(1006), LV_TEXT_ALIGN_RIGHT, e.couleur_lieu);
    if (avertissement != nullptr && avertissement[0] != '\0') {
        const int x = X(1006) - dz::largeur_texte(*e.texte, droite);
        const int dispo = x - (X(512) + dz::largeur_texte(*e.titre, titre) / 2) - X(8);
        char avant[96];
        std::snprintf(avant, sizeof avant, "%s \xC2\xB7 ", avertissement);
        if (avertissement_court != nullptr && dz::largeur_texte(*e.texte, avant) > dispo) {
            std::snprintf(avant, sizeof avant, "%s \xC2\xB7 ", avertissement_court);
        }
        ligne(*e.texte, avant, x, LV_TEXT_ALIGN_RIGHT, e.couleur_avertissement);
    }
}

// ---- voile entre deux courbes ---------------------------------------------------------------------------------------------------

namespace {

int s_images_voile = 0; // images de voile allouées et pas encore rendues (images_voile)

// Une bande verticale d'un voile : sa place et son dégradé (couleur et opacité en haut et en bas).
struct BandeVoile {
    int x = 0, y = 0, w = 0, h = 0;
    std::uint32_t c_haut = 0, c_bas = 0;
    std::uint8_t a_haut = 0, a_bas = 0;
};

// Les bandes du voile entre deux courbes (`haut` au-dessus de `bas`), de `x_debut` à `x_fin`, de `pas` pixels chacune ; chaque bout
// reprend le dégradé global : le même résultat qu'un seul dégradé sous toute la courbe, sans polygone.
template <typename H, typename F>
void bandes_du_voile(const H &haut, const accueil::CourbeMonotone &bas, int x_debut, int x_fin, int pas,
                     const DegradeGlobal &d, F &&f) {
    for (int x = x_debut; x < x_fin; x += pas) {
        BandeVoile b;
        b.x = x;
        b.w = std::min(pas, x_fin - x);
        const int xm = x + b.w / 2;
        const int y_haut = haut.y_en(xm);
        const int y_bas = bas.y_en(xm);
        if (y_bas <= y_haut) {
            continue;
        }
        b.y = y_haut;
        b.h = y_bas - y_haut;
        d.en(y_haut, &b.c_haut, &b.a_haut);
        d.en(y_bas, &b.c_bas, &b.a_bas);
        f(b);
    }
}

// Cuit les bandes du voile dans l'image de `v` (boîte x1, y1, w, h ; A8 si `une_teinte`, sinon RGB565A8), réutilisée si sa taille et
// son format conviennent. Faux si l'image ne peut pas être allouée.
template <typename Parcours>
bool cuire_voile(VoileCuit &v, int x1, int y1, int w, int h, bool une_teinte, Parcours &&parcourir) {
    const lv_color_format_t cf = une_teinte ? LV_COLOR_FORMAT_A8 : LV_COLOR_FORMAT_RGB565A8;
    if (v.image != nullptr && (static_cast<int>(v.image->header.w) != w || static_cast<int>(v.image->header.h) != h ||
                               v.image->header.cf != cf)) {
        lv_draw_buf_destroy(v.image);
        --s_images_voile;
        v.image = nullptr;
    }
    if (v.image == nullptr) {
        v.image = lv_draw_buf_create(static_cast<std::uint32_t>(w), static_cast<std::uint32_t>(h), cf, LV_STRIDE_AUTO);
        if (v.image == nullptr) {
            return false;
        }
        ++s_images_voile;
    }
    std::memset(v.image->data, 0, v.image->data_size); // masque nul : hors des bandes, l'image ne touche à rien
    const std::uint32_t stride = v.image->header.stride;
    std::uint8_t *couleurs = v.image->data;
    // RGB565A8 : les pixels RGB565, puis le masque A8 dont chaque ligne fait la moitié du pas des pixels (lv_draw_sw_img.c).
    std::uint8_t *masque = une_teinte ? couleurs : couleurs + static_cast<std::size_t>(stride) * h;
    const std::uint32_t pas_masque = une_teinte ? stride : stride / 2;
    parcourir([&](const BandeVoile &b) {
        const lv_grad_dsc_t grad = dz::degrade_v(b.c_haut, b.a_haut, b.c_bas, b.a_bas);
        for (int r = 0; r < b.h; ++r) {
            lv_color_t c;
            lv_opa_t a;
            lv_draw_sw_grad_color_calculate(&grad, b.h, r, &c, &a); // la ligne r d'un rectangle de b.h lignes
            if (a <= LV_OPA_MIN) {
                continue; // le remplissage saute une ligne aussi transparente (lv_draw_sw_blend)
            }
            const int y = b.y - y1 + r;
            std::memset(masque + static_cast<std::size_t>(y) * pas_masque + (b.x - x1), a,
                        static_cast<std::size_t>(b.w));
            if (!une_teinte) {
                const std::uint16_t c16 = lv_color_to_u16(c);
                auto *ligne =
                    reinterpret_cast<std::uint16_t *>(couleurs + static_cast<std::size_t>(y) * stride) + (b.x - x1);
                for (int i = 0; i < b.w; ++i) {
                    ligne[i] = c16;
                }
            }
        }
    });
    return true;
}
} // namespace

// Le voile entre deux courbes : sous la courbe des heures, entre les températures maximales et minimales des jours de l'accueil
// et de la page « 14 jours ».
//
// Dessinée telle quelle, chaque bande est un rectangle à dégradé vertical que LVGL remplit LIGNE PAR LIGNE : ≈ 144 bandes × 28 lignes
// ≈ 4 000 mélanges par bande d'écran repeinte, ≈ 13 900 des ≈ 15 900 mélanges d'un repeint de l'accueil (profil du 08/11/2026 sur le
// Tab5). Le voile est donc CUIT une fois dans une image (PSRAM), refaite seulement quand ce qu'il montre change (son empreinte :
// données, disposition, thème, taille), puis posé d'un seul `lv_draw_image` par bande d'écran. Au pixel près le même dessin :
// chaque pixel de l'image porte la couleur et l'opacité que le remplissage aurait données à sa ligne (lv_draw_sw_grad_color_calculate,
// la fonction même du remplissage, sur la même hauteur) ; LVGL fond une image RGB565 + masque, ou A8 + couleur, avec le même
// `lv_color_16_16_mix` qu'un remplissage translucide (lv_draw_sw_blend_to_rgb565.c), et une ligne qu'il aurait sautée (opacité
// ≤ LV_OPA_MIN) a un masque nul. A8 quand le voile n'a qu'une couleur (les heures : un tiers de la mémoire), RGB565A8 sinon (les
// jours : deux couleurs). Si l'image ne peut pas être allouée, le voile est dessiné en bandes comme avant.
namespace {

template <typename H>
void voile_sous(const dz::Pinceau &pc, const H &haut, const accueil::CourbeMonotone &bas, int x_debut, int x_fin,
                int pas, const DegradeGlobal &d, VoileCuit &v) {
    const auto parcourir = [&](auto &&f) { bandes_du_voile(haut, bas, x_debut, x_fin, pas, d, f); };
    Empreinte e;
    int x1 = 0, y1 = 0, x2 = -1, y2 = -1;
    bool une_teinte = true;
    std::uint32_t teinte = 0;
    parcourir([&](const BandeVoile &b) {
        if (x2 < x1) { // la première bande
            x1 = b.x;
            y1 = b.y;
            x2 = b.x + b.w - 1;
            y2 = b.y + b.h - 1;
            teinte = b.c_haut;
        }
        x1 = std::min(x1, b.x);
        y1 = std::min(y1, b.y);
        x2 = std::max(x2, b.x + b.w - 1);
        y2 = std::max(y2, b.y + b.h - 1);
        une_teinte = une_teinte && b.c_haut == teinte && b.c_bas == teinte;
        e.u(static_cast<std::uint32_t>(b.x));
        e.u(static_cast<std::uint32_t>(b.y));
        e.u(static_cast<std::uint32_t>(b.w));
        e.u(static_cast<std::uint32_t>(b.h));
        e.u(b.c_haut);
        e.u(b.c_bas);
        e.u(static_cast<std::uint32_t>(b.a_haut) | (static_cast<std::uint32_t>(b.a_bas) << 8));
    });
    if (x2 < x1) {
        return; // aucune bande
    }
    const int w = x2 - x1 + 1;
    const int h = y2 - y1 + 1;
    if (v.image == nullptr || e.h != v.cle) {
        v.cle = 0;
        if (!cuire_voile(v, x1, y1, w, h, une_teinte, parcourir)) {
            parcourir([&](const BandeVoile &b) {
                dz::rect_degrade_v(pc, b.x, b.y, b.w, b.h, b.c_haut, b.a_haut, b.c_bas, b.a_bas);
            });
            return;
        }
        v.cle = e.h;
        v.x = x1;
        v.y = y1;
        v.teinte = teinte;
    }
    if (dz::hors_zone(pc, x1, y1, x2, y2)) {
        return;
    }
    lv_draw_image_dsc_t dsc;
    lv_draw_image_dsc_init(&dsc);
    dsc.src = v.image;
    if (v.image->header.cf == LV_COLOR_FORMAT_A8) {
        dsc.recolor = dz::couleur(v.teinte);
        dsc.recolor_opa = LV_OPA_COVER;
    }
    const lv_area_t zone = {x1, y1, x2, y2};
    lv_draw_image(pc.couche, &dsc, &zone);
}

} // namespace

void voile_entre(const dz::Pinceau &pc, const accueil::CourbeMonotone &haut, const accueil::CourbeMonotone &bas,
                 int x_debut, int x_fin, int pas, const DegradeGlobal &d, VoileCuit &v) {
    voile_sous(pc, haut, bas, x_debut, x_fin, pas, d, v);
}

void voile_entre(const dz::Pinceau &pc, const courbe_jours::Courbe &haut, const accueil::CourbeMonotone &bas,
                 int x_debut, int x_fin, int pas, const DegradeGlobal &d, VoileCuit &v) {
    voile_sous(pc, haut, bas, x_debut, x_fin, pas, d, v);
}

void voile_courbe_jours(const dz::Pinceau &pc, const GeoJours &g, const RangsJours &r, int k_pm,
                        const visuel::ThemePrincipal &t, int x_debut, int x_fin, int pas, VoileCuit &v) {
    if (!a_courbe_unique(g)) {
        return;
    }
    const courbe_jours::Courbe &c = g.trace->courbe;
    if (pas <= 0) {
        return;
    }
    // Les bandes sont sur une grille qui part du premier point de la courbe : les mêmes quelles que soient les bornes (une tranche
    // de la bande du calque, la frise au repos ou en mouvement) ; la première commence au plus `pas` - 1 pixels avant `x_debut`.
    const int p0 = c.p[0].x;
    const int debut = x_debut <= p0 ? p0 : p0 + (x_debut - p0) / pas * pas;
    const int fin = std::min(x_fin, c.p[c.n - 1].x);
    if (fin <= debut) {
        return;
    }
    const int y_haut = g.b.y + u(r.t_haut, k_pm);
    const int y_sol = g.b.y + g.b.h - u(r.t_bas_depuis_bas, k_pm) + u(26, k_pm);
    const accueil::Pt sol[2] = {{debut, y_sol}, {fin, y_sol}};
    const accueil::CourbeMonotone bas = accueil::courbe_monotone(sol, 2);
    const auto &ec = g.trace->cadre.echelle;
    const DegradeGlobal d = {visuel::couleur_temperature(ec.hi_dix, t.rampe),
                             visuel::couleur_temperature(ec.lo_dix, t.rampe),
                             66,
                             0,
                             y_haut,
                             y_sol}; // 26 % puis rien
    voile_entre(pc, c, bas, debut, fin, pas, d, v);
}

void rendre_voile(VoileCuit &v) {
    if (v.image != nullptr) {
        lv_draw_buf_destroy(v.image);
        --s_images_voile;
    }
    v = VoileCuit{};
}

int images_voile() { return s_images_voile; }

// ---- frises au ciel dessiné (ADR-0039) ---------------------------------------------------------------------------------------

namespace {

// L'abscisse (pixels de l'écran) de l'instant `t` sur les `n` colonnes posées aux bords `bord`, de début `inst[i]` : la même règle que
// la trame du ciel (ciel72::detail::abscisse_q8_axe), une droite par colonne. Bornée aux colonnes posées.
float abscisse(const int *bord, const std::int64_t *inst, int n, std::int64_t t) {
    if (n <= 0 || t <= inst[0]) {
        return static_cast<float>(bord[0]);
    }
    if (t >= inst[n]) {
        return static_cast<float>(bord[n]);
    }
    int i = 0;
    while (i < n - 1 && t >= inst[i + 1]) {
        ++i;
    }
    const float part =
        static_cast<float>(t - inst[i]) / static_cast<float>(std::max<std::int64_t>(1, inst[i + 1] - inst[i]));
    return static_cast<float>(bord[i]) + static_cast<float>(bord[i + 1] - bord[i]) * part;
}

// Les colonnes posées sont-elles sur l'axe ?
bool sur_l_axe(const AxeCiel &a, int premiere, int n) {
    return a.instants != nullptr && a.f != nullptr && n > 0 && premiere >= 0 && premiere + n <= a.n_total;
}

// Les barres de pluie, une par bloc de la source (l'heure ; au-delà de 72 h, 3 h puis 6 h : jamais plus fin que la source), posées sur
// l'horizon `y_hor`, hautes de 2,5 unités à `barre` (l'intensité, sur l'échelle logarithmique du radar). Les colonnes du ciel
// (ciel_choix::Pluie::Colonnes, 13/12/2026) : aux bleus du ciel (ciel_frises::Palette::pluie_ciel), à 85 %.
void barres_pluie(Formes &fs, const int *bord, const std::int64_t *inst, int n, const ciel_frises::Frises &f,
                  float y_hor, float barre, int k_pm, const std::uint32_t *teintes, std::uint8_t opa) {
    for (int b = 0; b < f.nb_blocs; ++b) {
        const ciel_frises::Bloc &bl = f.blocs[b];
        if (bl.fin_s <= inst[0] || bl.debut_s >= inst[n] || bl.cent_mm_h < 10) {
            continue; // hors des colonnes posées, ou moins de 0,1 mm/h
        }
        const float xa = abscisse(bord, inst, n, bl.debut_s);
        const float xb = abscisse(bord, inst, n, bl.fin_s);
        if (xb - xa < 1.0F) {
            continue;
        }
        const float k = static_cast<float>(ciel_frises::intensite_pm(bl.cent_mm_h)) / 1000.0F;
        const float hb = std::max(uf(2.5F, k_pm), k * barre);
        const float ecart = std::min(uf(1.6F, k_pm), (xb - xa) * 0.2F);
        rect(fs, xa + ecart / 2, y_hor - hb, xb - xa - ecart, hb, uf(xb - xa > uf(6, k_pm) ? 1.6F : 0.6F, k_pm),
             teintes[visuel::indice_radar(bl.cent_mm_h)], opa);
    }
}

// Le ruban de pluie sous le ciel (ciel_choix::Pluie::Ruban, 13/12/2026, la carte : `rainRibbon`) : chaque bloc de pluie à son bleu,
// une bande de 7 unités posée sous l'horizon.
void ruban_pluie(Formes &fs, const int *bord, const std::int64_t *inst, int n, const ciel_frises::Frises &f, float y,
                 int k_pm) {
    for (int b = 0; b < f.nb_blocs; ++b) {
        const ciel_frises::Bloc &bl = f.blocs[b];
        if (bl.fin_s <= inst[0] || bl.debut_s >= inst[n] || !visuel::pluie_visible(bl.cent_mm_h)) {
            continue;
        }
        const float xa = abscisse(bord, inst, n, bl.debut_s);
        const float xb = abscisse(bord, inst, n, bl.fin_s);
        if (xb - xa > 0.2F) {
            rect(fs, xa, y, xb - xa + 0.4F, uf(7, k_pm), 0,
                 ciel_frises::kPalette.pluie_ciel[visuel::indice_radar(bl.cent_mm_h)], 255);
        }
    }
}

// La pluie d'une frise posée en formes, selon le choix : rien pour le voile (il est dans l'image du ciel), le ruban ou les colonnes.
void pluie_en_formes(Formes &fs, const int *bord, const std::int64_t *inst, int n, const AxeCiel &a, float y_hor,
                     float barre, int k_pm) {
    switch (a.pluie) {
    case ciel_choix::Pluie::Voile:
        break;
    case ciel_choix::Pluie::Ruban:
        ruban_pluie(fs, bord, inst, n, *a.f, y_hor + uf(6, k_pm), k_pm); // sous la barre des tranches (la carte)
        break;
    case ciel_choix::Pluie::Colonnes:
        barres_pluie(fs, bord, inst, n, *a.f, y_hor, barre * 0.9F, k_pm, ciel_frises::kPalette.pluie_ciel, 217);
        break;
    }
}

// Le lever et le coucher de la Lune (13/12/2026, la carte) : un point clair cerné de l'ombre du ciel, posé sur l'horizon.
void points_lune(Formes &fs, const int *bord, const std::int64_t *inst, int n, const ciel_frises::Frises &f,
                 float y_hor, int k_pm) {
    for (int j = 0; j < f.ciel.nb_lune; ++j) {
        const visuel::PassageLune &l = f.ciel.lune[j];
        for (const std::int64_t te : {l.lever_s, l.coucher_s}) {
            if (te >= inst[0] && te < inst[n]) {
                const float x = abscisse(bord, inst, n, te);
                disque(fs, x, y_hor, uf(2.9F, k_pm), ciel72::kPalette.halo, 255);
                disque(fs, x, y_hor, uf(1.9F, k_pm), ciel72::kPalette.lune_claire, 255);
            }
        }
    }
}

// Un pointillé vertical de `plein` + `vide` pixels, de `y0` à `y1`.
void pointille_v(Formes &fs, float x, float y0, float y1, float epaisseur, float plein, float vide, std::uint32_t rgb,
                 std::uint8_t opa) {
    for (float y = y0; y < y1; y += plein + vide) {
        rect(fs, x - epaisseur / 2, y, epaisseur, std::min(plein, y1 - y), 0, rgb, opa);
    }
}

// Où poser ce qui tombe sous le nuage dans une frise, en pixels de l'écran.
struct ZonesSignes {
    int haut = 0, bas = 0;               // ce qui tombe
    int eclair_haut = 0, eclair_bas = 0; // l'éclair
    int horizon = 0, brume = 0;          // le brouillard : une bande de `brume` pixels posée sur l'horizon
    int pas_s = 3600;                    // le pas de lecture des signes (ciel_frises::pour_chaque_suite)
};

// Les zones d'une frise au ciel dessiné (RangsCielHeures ou RangsCielJours) dont le haut est en `y`.
template <class Rangs> ZonesSignes zones_signes(const Rangs &r, int y, int k_pm) {
    ZonesSignes z;
    z.haut = y + u(r.signes, k_pm);
    z.bas = y + u(r.signes_bas, k_pm);
    // L'éclair d'un orage dans le nuage, autour du milieu entre la nappe moyenne et la basse (13/12/2026, la carte Vigie de Home
    // Assistant : « the lightning in the clouds », vigie-api#287) ; sa zone garde sa hauteur.
    const float centre_eclair = (r.nappe_centre[1] + r.nappe_centre[2]) / 2 + 1;
    const float demi_eclair = (r.eclair_bas - r.eclair) / 2;
    z.eclair_haut = y + u(centre_eclair - demi_eclair, k_pm);
    z.eclair_bas = y + u(centre_eclair + demi_eclair, k_pm);
    z.horizon = y + u(r.horizon, k_pm);
    z.brume = u(r.brume, k_pm);
    z.pas_s = r.pas_signes_s;
    return z;
}

// Ce qui tombe sous le nuage (ADR-0037), colonne par colonne : pour chacune des trois parts (le brouillard, ce qui tombe, l'éclair),
// les suites de pas voisins au même signe (ciel_frises::pour_chaque_suite, au pas de la frise), dessinées par la brique commune
// (ui_sous_nuage). La graine est l'instant où la suite commence : une colonne se repeint à l'identique, dans la frise comme dans les
// tranches de sa bande. Rien avant `depuis_s` (le passé du jour). `un_eclair_par_colonne` (la frise des jours) : un seul éclair par
// colonne, à son heure la plus forte (ciel_frises::eclair_de_colonne ; la carte Vigie de Home Assistant, vigie-api#401), à 9 unités
// au moins de ses bords.
void signes_sous_nuage(const dz::Pinceau &pc, const int *bord, const std::int64_t *inst, int n,
                       const ciel_frises::Frises &f, std::int64_t depuis_s, const ZonesSignes &z, int k_pm,
                       bool un_eclair_par_colonne) {
    for (int i = 0; i < n; ++i) {
        const std::int64_t t0 = inst[i];
        const std::int64_t t1 = inst[i + 1];
        const int x0 = bord[i];
        const int w = bord[i + 1] - bord[i];
        if (t1 <= t0 || w <= 0 || t1 <= depuis_s) {
            continue;
        }
        const auto x_de = [&](std::int64_t t) { return x0 + static_cast<int>((t - t0) * w / (t1 - t0)); };
        // Les colonnes du radar se lisent par 5 minutes (la pluie tranche par tranche, 13/12/2026, la carte : vigie-api#286).
        const int pas = z.pas_s <= ciel_frises::PAS_QUART_S && t0 < f.radar_fin_s && t1 > f.radar_debut_s
                            ? ciel_frises::PAS_RADAR_S
                            : z.pas_s;
        // Une suite de gouttes trop étroite pour sa première goutte est élargie autour de son milieu, dans sa colonne (la carte).
        const int bord_g = x0 + u(3, k_pm);
        const int bord_d = x0 + w - u(3, k_pm);
        const auto suites = [&](auto part, int y0, int y1, bool elargir) {
            ciel_frises::pour_chaque_suite(
                f, t0, t1, pas, depuis_s, part, [&](std::int64_t a, std::int64_t b, const sous_nuage::Signe &s) {
                    int xa = x_de(a);
                    int xb = x_de(b);
                    const int k_goutte = k_pm * 150 / 100;
                    const int besoin =
                        !elargir                                 ? 0
                        : s.precip == sous_nuage::Precip::Pluie  ? sous_nuage::largeur_min_goutte_px(s.goutte, k_goutte)
                        : s.precip == sous_nuage::Precip::Bruine ? sous_nuage::largeur_min_goutte_px(0, k_goutte)
                                                                 : 0;
                    if (xb - xa < besoin) {
                        xa = std::max(bord_g, std::min((xa + xb) / 2 - besoin / 2, bord_d - besoin));
                        xb = xa + besoin;
                    }
                    sous_nuage_ui::dessiner(pc, s, xa, y0, xb - xa, y1 - y0, k_pm, static_cast<std::uint32_t>(a / 60));
                });
        };
        suites(ciel_frises::le_brouillard, z.horizon - z.brume, z.horizon, false);
        suites(ciel_frises::ce_qui_tombe, z.haut, z.bas, true);
        if (!un_eclair_par_colonne) {
            suites(ciel_frises::l_orage, z.eclair_haut, z.eclair_bas, false);
            continue;
        }
        const ciel_frises::EclairColonne e = ciel_frises::eclair_de_colonne(f, t0, t1, depuis_s);
        if (e.niveau > 0) {
            const int marge = u(9, k_pm);
            const int cx = std::max(x0 + marge, std::min(x_de(e.instant_s), x0 + w - marge));
            const int h = z.eclair_bas - z.eclair_haut;
            sous_nuage_ui::eclair(pc, cx, z.eclair_haut + h / 2, sous_nuage::echelle_eclair_pm(h, k_pm), e.niveau);
        }
    }
}

// La barre des tranches au pied du ciel des heures (13/12/2026, la carte Vigie de Home Assistant : vigie-api#286 et #288) : un segment
// par tranche de pluie (5 minutes du radar, quart d'heure d'AROME-PI, heure), de la couleur de sa pluie quand elle pleut, blanc à 12 %
// quand elle est sèche ; 1 pixel entre deux, un segment de moins de 1,5 pixel omis, chacun dans sa colonne. Rien avant `depuis_s`.
void barre_tranches(Formes &fs, const int *bord, const std::int64_t *inst, int n, const ciel_frises::Frises &f,
                    std::int64_t depuis_s, float y_hor, int k_pm) {
    for (int i = 0; i < n; ++i) {
        const float lo = static_cast<float>(bord[i]) + uf(2, k_pm);
        const float hi = static_cast<float>(bord[i + 1]) - uf(2, k_pm);
        ciel_frises::pour_chaque_tranche(
            f, inst[i], inst[i + 1], depuis_s, [&](std::int64_t a, std::int64_t b, int cent, bool mouille) {
                const float xa = std::max(lo, std::min(hi, abscisse(bord, inst, n, a)));
                const float xb = std::max(lo, std::min(hi, abscisse(bord, inst, n, b)));
                if (xb - xa < 1.5F) {
                    return;
                }
                rect(fs, xa + 0.5F, y_hor + uf(1, k_pm), xb - xa - 1.0F, uf(3, k_pm), uf(1, k_pm),
                     mouille ? ciel_frises::kPalette.pluie_ciel[visuel::indice_radar(cent)] : ciel72::kPalette.blanc,
                     mouille ? 242 : 31);
            });
    }
}

// La pluie de chaque case des heures, écrite au pied de son ciel : la somme de ses tranches qui pleuvent, dès 0,05 mm (« 0,6 mm »,
// « 12 mm »), sauf la case du moment (celle qui contient `maintenant_s`), qui dit la sienne dans ses détails (13/12/2026, la carte :
// vigie-api#286 et #288).
void quantites_heures(const dz::Pinceau &pc, const int *bord, const std::int64_t *inst, int n,
                      const ciel_frises::Frises &f, std::int64_t maintenant_s, int base, int k_pm,
                      const dz::Police &police) {
    const char sep = i18n::langue_courante() == i18n::Langue::En ? '.' : ',';
    char s[24];
    for (int i = 0; i < n; ++i) {
        if (inst[i + 1] <= maintenant_s || (inst[i] <= maintenant_s && maintenant_s < inst[i + 1])) {
            continue; // le passé, la case du moment
        }
        const int m = ciel_frises::quantite_milli_mm(f, inst[i], inst[i + 1]);
        if (m < ciel_frises::QUANTITE_ECRITE_MILLI) {
            continue;
        }
        const int dix = (m + 50) / 100;
        if (dix < 100) {
            std::snprintf(s, sizeof s, "%d%c%d mm", dix / 10, sep, dix % 10);
        } else {
            std::snprintf(s, sizeof s, "%d mm", (m + 500) / 1000);
        }
        const int cw = bord[i + 1] - bord[i];
        // Dans la classe du radar de son intensité (la carte : `stripTone`, ADR-0046).
        texte_halo(
            pc, police, s, bord[i], base, cw, LV_TEXT_ALIGN_CENTER,
            ciel_frises::teinte_quantite(ciel_frises::kPalette, m * 3600 / static_cast<int>(inst[i + 1] - inst[i])),
            std::max(1, u(1.2F, k_pm)));
    }
}

} // namespace

void texte_halo(const dz::Pinceau &pc, const dz::Police &p, const char *s, int x, int base, int w,
                lv_text_align_t align, std::uint32_t rgb, int ep) {
    if (s == nullptr || s[0] == '\0') {
        return;
    }
    const int y = base - (dz::hauteur_ligne(p) - p.f->base_line);
    for (const int dx : {-ep, ep}) {
        for (const int dy : {-ep, ep}) {
            dz::texte(pc, p, s, x + dx, y + dy, w, align, ciel72::kPalette.halo, 230);
        }
    }
    dz::texte(pc, p, s, x, y, w, align, rgb);
}

void verre_des_cases(Formes &fs, const int *bord, int n, float y, float h, float marge, float rayon,
                     const frises::Teinte &verre) {
    for (int i = 0; i < n; ++i) {
        const float x = static_cast<float>(bord[i]) + marge;
        const float w = static_cast<float>(bord[i + 1] - bord[i]) - 2 * marge;
        if (w > 0 && h > 0) {
            rect(fs, x, y, w, h, rayon, verre.rgb, verre.opa);
        }
    }
}

void entetes_des_cases(Formes &fs, const int *bord, int n, float y, float h, float marge, float rayon,
                       const int *soleil_pm) {
    for (int i = 0; i < n; ++i) {
        const float x = static_cast<float>(bord[i]) + marge;
        const float w = static_cast<float>(bord[i + 1] - bord[i]) - 2 * marge;
        if (w > 0 && h > 0) {
            rect(fs, x, y, w, h, rayon,
                 entete_soleil::teinte(entete_soleil::kPalette, soleil_pm != nullptr ? soleil_pm[i] : 0), 255);
        }
    }
}

void badge_alerte_frise(const dz::Pinceau &pc, int x, int y, int w, int h, int rayon, int bordure, std::uint32_t fond,
                        std::uint32_t encre, vigie::Phenomene phenomene) {
    dz::rect(pc, x - bordure, y - bordure, w + 2 * bordure, h + 2 * bordure, rayon + bordure, 0x0B1426);
    dz::rect(pc, x, y, w, h, rayon, fond);
    const int cote_min = std::min(w, h);
    const int ico = std::max(20, cote_min - std::max(2, (cote_min + 8) / 14));
    icones::piece(pc.couche, visuel::piece_pour_phenomene(phenomene), ico, x + (w - ico) / 2, y + (h - ico) / 2, encre);
}

namespace {

struct GeoRubans {
    float h_piste;
    float gap;
    float bas_rubans;
};

GeoRubans geo_rubans_alertes(std::uint8_t nb_pistes, float ciel_u) {
    if (nb_pistes <= 1) {
        return {8.0F, 0.0F, ciel_u + 9.0F};
    }
    if (nb_pistes == 2) {
        return {5.5F, 2.0F, ciel_u + 14.0F};
    }
    return {4.5F, 1.5F, ciel_u + 17.5F};
}

vigie::Phenomene phenomene_cle(vigie::Phenomene p) {
    return p == vigie::Phenomene::Inconnu ? vigie::Phenomene::Autre : p;
}

} // namespace

// Rubans continus empilés par pistes (jusqu'à 3 pistes en cas de chevauchement) + cadres Orange/Rouge sur les cases touchées (ADR-0049).
void formes_alertes_frise(Formes &fs, const int *bord, const std::int64_t *inst, int n, const AxeCiel &a, float y,
                          float h, float ciel_u, float marge_u, float rayon_u, int k_pm,
                          const visuel::ThemePrincipal &t) {
    if (a.alertes == nullptr || a.alertes->nombre == 0 || n <= 0) {
        return;
    }
    const vigie::AlertesFrises &af = *a.alertes;
    const vigie::PistesAlertes pistes = vigie::pistes_alertes(af, inst[0], inst[n]);
    if (pistes.nb_pistes == 0) {
        return;
    }
    const float marge = uf(marge_u, k_pm);
    const GeoRubans gr = geo_rubans_alertes(pistes.nb_pistes, ciel_u);
    const float h_ruban = uf(gr.h_piste, k_pm);
    const float r_ruban = h_ruban * 0.5F;
    const float pas_piste = uf(gr.h_piste + gr.gap, k_pm);
    // Dessiner de la moins grave à la plus grave pour que la plus grave l'emporte si 4+ alertes partagent la piste 2.
    for (int i = static_cast<int>(af.nombre) - 1; i >= 0; --i) {
        if (!pistes.visible[i]) {
            continue;
        }
        const vigie::RubanAlerte &al = af.alertes[i];
        const std::int64_t d = al.debut_s > 0 ? al.debut_s : inst[0];
        const std::int64_t f = al.fin_s > 0 ? al.fin_s : inst[n];
        const float xa = abscisse(bord, inst, n, d) + marge;
        const float xb = abscisse(bord, inst, n, f) - marge;
        if (xb - xa < uf(4.0F, k_pm)) {
            continue;
        }
        const float y_ruban = y + uf(ciel_u + 1.0F, k_pm) + static_cast<float>(pistes.piste[i]) * pas_piste;
        rect(fs, xa, y_ruban, xb - xa, h_ruban, r_ruban, visuel::couleur_officielle(t, static_cast<int>(al.niveau)),
             255);
    }
    // Cadre coloré autour de chaque case touchée par une vigilance Orange ou Rouge.
    const float ep = std::max(1.5F, uf(2.5F, k_pm));
    const float rayon = uf(rayon_u, k_pm);
    for (int i = 0; i < n; ++i) {
        const vigie::Niveau niv = vigie::niveau_max_sur(af, inst[i], inst[i + 1]);
        if (niv < vigie::Niveau::Orange) {
            continue;
        }
        const float x = static_cast<float>(bord[i]) + marge;
        const float cw = static_cast<float>(bord[i + 1] - bord[i]) - 2 * marge;
        if (cw > 0 && h > 0) {
            cadre(fs, x, y, cw, h, rayon, ep, visuel::couleur_officielle(t, static_cast<int>(niv)), 235);
        }
    }
}

// Badges icônes de vigilances officielles Vigie placés côte à côte sous les rubans empilés (sans masquer les alertes simultanées).
namespace {

// Les badges d'alerte posés sur une frise : le rang de leur alerte et leur place, [x0, x1).
struct BadgesPoses {
    int n = 0;
    int idx[vigie::ALERTES_MAX] = {};
    int x0[vigie::ALERTES_MAX] = {};
    int x1[vigie::ALERTES_MAX] = {};
    int y = 0, h = 0;
};

BadgesPoses placer_badges(const int *bord, const std::int64_t *inst, int n, const AxeCiel &a, int y, float ciel_u,
                          int k_pm) {
    BadgesPoses poses;
    if (a.alertes == nullptr || a.alertes->nombre == 0 || n <= 0) {
        return poses;
    }
    const vigie::AlertesFrises &af = *a.alertes;
    const vigie::PistesAlertes pistes = vigie::pistes_alertes(af, inst[0], inst[n]);
    if (pistes.nb_pistes == 0) {
        return poses;
    }
    const GeoRubans gr = geo_rubans_alertes(pistes.nb_pistes, ciel_u);
    poses.y = y + u(gr.bas_rubans + 2.5F, k_pm);
    poses.h = std::max(28, u(30.0F, k_pm));
    const int w_badge = std::max(30, u(32.0F, k_pm));
    const int marge = u(4.0F, k_pm);
    const int gap = std::max(3, u(4.0F, k_pm));

    struct Candidat {
        int idx;
        std::int64_t d_c;
        std::int64_t f_c;
        int xa;
        vigie::Niveau niveau;
        vigie::Phenomene cle;
    };
    Candidat retenus[vigie::ALERTES_MAX];
    int nb_ret = 0;
    // 1) Parcours du plus grave au moins grave : ignorer un doublon de même phénomène qui chevauche une alerte plus grave.
    for (int i = 0; i < static_cast<int>(af.nombre) && i < static_cast<int>(vigie::ALERTES_MAX); ++i) {
        if (!pistes.visible[i]) {
            continue;
        }
        const vigie::RubanAlerte &al = af.alertes[i];
        const std::int64_t d = al.debut_s > 0 ? al.debut_s : inst[0];
        const std::int64_t fin = al.fin_s > 0 ? al.fin_s : inst[n];
        const int xa = static_cast<int>(abscisse(bord, inst, n, d)) + marge;
        const int xb = static_cast<int>(abscisse(bord, inst, n, fin)) - marge;
        if (xb - xa < u(6.0F, k_pm)) {
            continue;
        }
        const std::int64_t d_c = std::max(d, inst[0]);
        const std::int64_t f_c = std::min(fin, inst[n]);
        const vigie::Phenomene cle = phenomene_cle(al.phenomene);
        bool doublon = false;
        for (int j = 0; j < nb_ret; ++j) {
            if (retenus[j].cle == cle && d_c < retenus[j].f_c && f_c > retenus[j].d_c) {
                doublon = true;
                break;
            }
        }
        if (doublon) {
            continue;
        }
        retenus[nb_ret++] = {i, d_c, f_c, xa, al.niveau, cle};
    }
    // 2) Tri chronologique (d_c croissant, niveau décroissant, indice croissant).
    for (int i = 1; i < nb_ret; ++i) {
        const Candidat cur = retenus[i];
        int j = i - 1;
        while (j >= 0) {
            const Candidat &prev = retenus[j];
            const bool apres = cur.d_c < prev.d_c || (cur.d_c == prev.d_c && cur.niveau > prev.niveau) ||
                               (cur.d_c == prev.d_c && cur.niveau == prev.niveau && cur.idx < prev.idx);
            if (!apres) {
                break;
            }
            retenus[j + 1] = prev;
            --j;
        }
        retenus[j + 1] = cur;
    }
    // 3) Placement côte à côte sans abandonner les alertes simultanées tant qu'il reste de la place à droite.
    const int x_limite = bord[n] - marge;
    for (int i = 0; i < nb_ret; ++i) {
        int bx = retenus[i].xa;
        bool deplace = true;
        while (deplace) {
            deplace = false;
            for (int j = 0; j < poses.n; ++j) {
                if (bx < poses.x1[j] + gap && bx + w_badge > poses.x0[j] - gap) {
                    bx = poses.x1[j] + gap;
                    deplace = true;
                }
            }
        }
        if (bx + w_badge > x_limite) {
            continue;
        }
        poses.idx[poses.n] = retenus[i].idx;
        poses.x0[poses.n] = bx;
        poses.x1[poses.n] = bx + w_badge;
        ++poses.n;
    }
    return poses;
}

} // namespace

void badges_alertes_frise(const dz::Pinceau &pc, const int *bord, const std::int64_t *inst, int n, const AxeCiel &a,
                          int y, float ciel_u, int k_pm, const visuel::ThemePrincipal &t, const PaletteFrises &p,
                          const PolicesFrise &) {
    const BadgesPoses poses = placer_badges(bord, inst, n, a, y, ciel_u, k_pm);
    for (int i = 0; i < poses.n; ++i) {
        const vigie::RubanAlerte &al = a.alertes->alertes[poses.idx[i]];
        badge_alerte_frise(pc, poses.x0[i], poses.y, poses.x1[i] - poses.x0[i], poses.h, u(8.0F, k_pm),
                           std::max(1, u(1.5F, k_pm)), visuel::couleur_officielle(t, static_cast<int>(al.niveau)),
                           p.pilule_texte, al.phenomene);
    }
}

void formes_ciel_heures(Formes &fs, const GeoHeures &g, int premiere, const AxeCiel &a, const bool *nouveau_jour,
                        const int *soleil_pm, bool verre, const RangsCielHeures &r, int k_pm,
                        const visuel::ThemePrincipal &t, const PaletteFrises &p) {
    const float y = static_cast<float>(g.b.y);
    const float h = static_cast<float>(g.b.h);
    const float marge = uf(r.marge, k_pm);
    if (verre) {
        verre_des_cases(fs, g.bord, g.n, y + uf(r.ciel, k_pm), h - uf(r.ciel, k_pm), marge, uf(r.rayon, k_pm),
                        p.verre_frise);
    }
    // Les en-têtes, dorés par le soleil de leur heure (la carte : `headGlass(hourSun(...))`).
    entetes_des_cases(fs, g.bord, g.n, y, uf(r.entete, k_pm), marge, uf(r.rayon_entete, k_pm), soleil_pm);
    // Un nouveau jour : un pointillé blanc (35 %) entre les deux cases, 3 unités sur 3 (la carte : `stroke-dasharray="3 3"`).
    for (int i = 1; i < g.n; ++i) {
        if (nouveau_jour[i]) {
            pointille_v(fs, static_cast<float>(g.bord[i]), y + uf(r.ciel + 4, k_pm), y + h - uf(4, k_pm),
                        std::max(1.0F, uf(1, k_pm)), uf(3, k_pm), uf(3, k_pm), ciel72::kPalette.blanc, 89);
        }
    }
    if (!sur_l_axe(a, premiere, g.n)) {
        return;
    }
    const std::int64_t *inst = a.instants + premiere;
    const float y_hor = y + uf(r.horizon, k_pm);
    const ciel_frises::Frises &f = *a.f;
    pluie_en_formes(fs, g.bord, inst, g.n, a, y_hor, uf(r.barre, k_pm), k_pm);
    // La barre des tranches de la pluie, sous l'horizon (13/12/2026, la carte) : elle remplace les repères des quarts d'heure.
    barre_tranches(fs, g.bord, inst, g.n, f, a.maintenant_s, y_hor, k_pm);
    // Le lever et le coucher : un point d'or posé sur l'horizon.
    for (int j = 0; j < f.ciel.nb_jours; ++j) {
        const soleil::LeverCoucher &sc = f.ciel.jours[j].soleil;
        if (sc.situation != soleil::Situation::Normal) {
            continue;
        }
        for (const std::int64_t te : {sc.lever_s, sc.coucher_s}) {
            if (te >= inst[0] && te < inst[g.n]) {
                disque(fs, abscisse(g.bord, inst, g.n, te), y_hor, uf(4, k_pm), ciel72::kPalette.soleil_or, 255);
            }
        }
    }
    points_lune(fs, g.bord, inst, g.n, f, y_hor, k_pm);
    formes_alertes_frise(fs, g.bord, inst, g.n, a, y, h, r.ciel, r.marge, r.rayon, k_pm, t);
}

void signes_des_heures(const dz::Pinceau &pc, const GeoHeures &g, int premiere, const AxeCiel &a,
                       const RangsCielHeures &r, int k_pm) {
    if (sur_l_axe(a, premiere, g.n)) {
        signes_sous_nuage(pc, g.bord, a.instants + premiere, g.n, *a.f, a.signes_depuis_s, zones_signes(r, g.b.y, k_pm),
                          k_pm, false);
    }
}

namespace {

// Dans l'en-tête : l'heure ; au premier pas d'un jour, son nom ; en blanc sur le verre comme sur l'or (dimanche en vert avec halo).
void entete_heure(const dz::Pinceau &pc, int cx, int w, int base, bool nouveau_jour, const char *etiquette,
                  const char *nom_jour, bool dimanche, int k_pm, const visuel::ThemePrincipal &t,
                  const PolicesFrise &f) {
    const bool nom = nouveau_jour && nom_jour[0] != '\0';
    if (nom && dimanche) {
        texte_halo(pc, *f.petit, nom_jour, cx - w / 2, base, w, LV_TEXT_ALIGN_CENTER, t.officielle[1],
                   std::max(1, u(1.2F, k_pm)));
    } else {
        texte_centre(pc, *f.petit, nom ? nom_jour : etiquette, cx, base, w, t.texte);
    }
}

// Le nom d'un jour dans son en-tête (le dimanche en vert avec halo). Un jour d'orage : un petit éclair après son nom, de la couleur
// de son plus fort niveau (la carte : `boltInline`), le tout centré ; s'il ne tient pas, le nom seul.
void entete_jour(const dz::Pinceau &pc, int cx, int w, int base, const char *nom, bool dimanche, int orage, int k_pm,
                 const visuel::ThemePrincipal &t, const PolicesFrise &f) {
    const std::uint32_t col = dimanche ? t.officielle[1] : t.texte;
    const int w_nom = dz::largeur_texte(*f.petit, nom);
    const int w_eclair = u(8, k_pm);
    const int suite = u(4, k_pm) + w_eclair;
    const bool eclair = orage > 0 && w_nom + suite <= w;
    const int x = eclair ? cx - (w_nom + suite) / 2 : cx - w / 2;
    const int large = eclair ? w_nom + u(4, k_pm) : w;
    const lv_text_align_t cote = eclair ? LV_TEXT_ALIGN_LEFT : LV_TEXT_ALIGN_CENTER;
    if (dimanche) {
        texte_halo(pc, *f.petit, nom, x, base, large, cote, col, std::max(1, u(1.2F, k_pm)));
    } else {
        texte_base(pc, *f.petit, nom, x, base, large, cote, col);
    }
    if (eclair) {
        const int k_eclair = sous_nuage::echelle_eclair_pm(u(13, k_pm), k_pm); // 13 unités de haut, comme la carte
        sous_nuage_ui::eclair(pc, x + w_nom + u(4, k_pm) + w_eclair / 2, base - u(5, k_pm), k_eclair, orage);
    }
}

// Le plus fort niveau d'orage de la colonne `i` d'une frise (0 : aucun, ou inconnu).
int orage_de_colonne(const AxeCiel &a, int premiere, int n, int i) {
    if (!sur_l_axe(a, premiere, n)) {
        return 0;
    }
    return ciel_frises::eclair_de_colonne(*a.f, a.instants[premiere + i], a.instants[premiere + i + 1],
                                          a.signes_depuis_s)
        .niveau;
}

} // namespace

void dessiner_ciel_heures(const dz::Pinceau &pc, const GeoHeures &g, int premiere, const AxeCiel &a,
                          const ColonneHeure *c, const bool *nouveau_jour, const char (*etiquette)[16],
                          const char (*nom_jour)[16], const RangsCielHeures &r, int k_pm,
                          const visuel::ThemePrincipal &t, const PaletteFrises &p, const PolicesFrise &f,
                          const bool *dimanche) {
    const int y = g.b.y;
    for (int i = 0; i < g.n; ++i) {
        const int cw = g.bord[i + 1] - g.bord[i];
        const int cx = (g.bord[i] + g.bord[i + 1]) / 2;
        // Le vent : en bande teintée par sa force ou en pastille de verre (13/12/2026, la carte Vigie de Home Assistant).
        VentCase v;
        v.vent_dix_kmh = c[i].vent_dix_kmh;
        v.rafales_dix_kmh = c[i].rafales_dix_kmh;
        v.direction_deg = c[i].direction_deg;
        v.pastille = a.vent == ciel_choix::Vent::Pastilles;
        const int marge = u(r.marge, k_pm);
        vent_en_bande(pc, g.bord[i] + marge, cw - 2 * marge, y + u(r.vent, k_pm), v, k_pm, t, p, f);
        entete_heure(pc, cx, cw - 2 * marge, y + u(r.heure, k_pm), nouveau_jour[i], etiquette[i], nom_jour[i],
                     dimanche != nullptr && dimanche[i], k_pm, t, f);
    }
    // Le lever et le coucher du soleil et de la Lune : leur point seul, sans leur heure, pour une frise moins chargée (Axel, le
    // 13/12/2026, sur la carte Vigie de Home Assistant, vigie-api#285 ; ADR-0041). Les points sont dans `formes_ciel_heures`.
    // Les degrés de la hauteur réelle (21°, 28°) et les mm de pluie sont masqués pour privilégier la lisibilité à distance.
    if (sur_l_axe(a, premiere, g.n)) {
        badges_alertes_frise(pc, g.bord, a.instants + premiere, g.n, a, y, r.ciel, k_pm, t, p, f);
    }
}

void signes_du_ciel_heures(const dz::Pinceau &pc, int x0, int x1, int y, const AxeCiel &a, const RangsCielHeures &r,
                           int k_pm) {
    if (!sur_l_axe(a, 0, 1) || x1 <= x0) {
        return;
    }
    const int bord[2] = {x0, x1};
    signes_sous_nuage(pc, bord, a.instants, 1, *a.f, a.signes_depuis_s, zones_signes(r, y, k_pm), k_pm, false);
}

void degres_du_ciel_heures(const dz::Pinceau &pc, const GeoHeures &g, int premiere, const AxeCiel &a,
                           const RangsCielHeures &r, int k_pm, const PolicesFrise &f, bool echelle) {
    if (!sur_l_axe(a, premiere, g.n) || g.n <= 0 || !a.f->hauteurs.posee) {
        return;
    }
    const ciel_hauteurs::Hauteurs &h = a.f->hauteurs;
    const std::int64_t *inst = a.instants + premiere;
    const int y_hor = g.b.y + u(r.horizon, k_pm);
    const int bande = u(r.soleil_h, k_pm);
    const int halo = std::max(1, u(1.4F, k_pm));
    const int x_gauche = g.bord[0];
    const int x_droite = g.bord[g.n];
    char s[16];
    // Les graduations : 30° et 60° quand le soleil y monte (la trame trace les traits), leurs chiffres au bord gauche de la case.
    if (echelle) {
        for (int deg = 30; deg <= 60; deg += 30) {
            if (deg * 10 >= h.ref_dix - 20) {
                continue;
            }
            const int y = y_hor - deg * 10 * bande / h.ref_dix;
            std::snprintf(s, sizeof s, "%d\xC2\xB0", deg);
            texte_halo(pc, *f.unite, s, x_gauche + u(5, k_pm), y - u(2, k_pm), u(40, k_pm), LV_TEXT_ALIGN_LEFT,
                       0xC8D0E0, halo);
        }
    }
    // La hauteur maximale de chaque jour, au sommet de son arc : dedans (12 unités plus bas) quand l'arc est haut, sinon au-dessus.
    for (int j = 0; j < h.nb_jours; ++j) {
        const std::int64_t t = h.midi_solaire_s[j];
        if (h.sommet_dix[j] < 0 || t < inst[0] || t >= inst[g.n]) {
            continue;
        }
        const int pm = ciel_hauteurs::soleil_pm(h, t);
        const int x = static_cast<int>(abscisse(g.bord, inst, g.n, t));
        if (pm <= 30 || x <= x_gauche + u(10, k_pm) || x >= x_droite - u(10, k_pm)) {
            continue;
        }
        const int y_arc = y_hor - pm * bande / 1000;
        std::snprintf(s, sizeof s, "%d\xC2\xB0", (h.sommet_dix[j] + 5) / 10);
        const int largeur = u(40, k_pm);
        texte_halo(pc, *f.unite, s, x - largeur / 2, pm > 620 ? y_arc + u(12, k_pm) : y_arc - u(3, k_pm), largeur,
                   LV_TEXT_ALIGN_CENTER, 0xFFFFFF, halo);
    }
    // La Lune : sa hauteur à la culmination, à droite de son disque (la carte : seulement dans les heures).
    const int rayon = u(7, k_pm); // le rayon du disque dans les heures (Trame::rayon_lune_10 : 70 dixièmes d'unité)
    for (int i = 0; i < h.nb_lune && i < a.f->ciel.nb_lune; ++i) {
        const visuel::PassageLune &l = a.f->ciel.lune[i];
        if (!h.lune_connue[i] || l.culmination_s < inst[0] || l.culmination_s >= inst[g.n]) {
            continue;
        }
        const int x = static_cast<int>(abscisse(g.bord, inst, g.n, l.culmination_s));
        const int haut = ciel_hauteurs::lune_pm(h, i, l, l.culmination_s) * bande /
                         1000; // le disque est sur son arc, même plus haut que la bande
        std::snprintf(s, sizeof s, "%d\xC2\xB0", (l.hauteur_dix_deg + 5) / 10);
        texte_halo(pc, *f.unite, s, x + rayon + u(3, k_pm), y_hor - haut + u(3.2F, k_pm), u(40, k_pm),
                   LV_TEXT_ALIGN_LEFT, ciel72::kPalette.lune_trait, halo);
    }
}

void formes_ciel_jours(Formes &fs, const GeoJours &g, int premiere, const AxeCiel &a, const int *soleil_pm, bool verre,
                       const RangsCielJours &r, int k_pm, const visuel::ThemePrincipal &t, const PaletteFrises &p) {
    const float y = static_cast<float>(g.b.y);
    const float h = static_cast<float>(g.b.h);
    const float marge = uf(r.marge, k_pm);
    if (verre) {
        verre_des_cases(fs, g.bord, g.n, y + uf(r.ciel, k_pm), h - uf(r.ciel, k_pm), marge, uf(r.rayon, k_pm),
                        p.verre_frise);
    }
    // Les en-têtes, dorés par les heures de soleil de leur jour (la carte : `headGlass(sunshine / daylight)`) : elles ne sont plus
    // écrites, la couleur les dit.
    entetes_des_cases(fs, g.bord, g.n, y, uf(r.entete, k_pm), marge, uf(r.rayon_entete, k_pm), soleil_pm);
    if (sur_l_axe(a, premiere, g.n)) {
        pluie_en_formes(fs, g.bord, a.instants + premiere, g.n, a, y + uf(r.horizon, k_pm), uf(r.barre, k_pm), k_pm);
        points_lune(fs, g.bord, a.instants + premiere, g.n, *a.f, y + uf(r.horizon, k_pm), k_pm);
        formes_alertes_frise(fs, g.bord, a.instants + premiere, g.n, a, y, h, r.ciel, r.marge, r.rayon, k_pm, t);
    }
}

void signes_des_jours(const dz::Pinceau &pc, const GeoJours &g, int premiere, const AxeCiel &a, const RangsCielJours &r,
                      int k_pm) {
    if (sur_l_axe(a, premiere, g.n)) {
        signes_sous_nuage(pc, g.bord, a.instants + premiere, g.n, *a.f, a.signes_depuis_s, zones_signes(r, g.b.y, k_pm),
                          k_pm, true);
    }
}

void dessiner_ciel_jours(const dz::Pinceau &pc, const GeoJours &g, int premiere, const AxeCiel &a, const ColonneJour *c,
                         const char (*nom)[16], const RangsCielJours &r, int k_pm, const visuel::ThemePrincipal &t,
                         const PaletteFrises &p, const PolicesFrise &f, const bool *dimanche) {
    const int y = g.b.y;
    const int h = g.b.h;
    const int marge = u(r.marge, k_pm);
    for (int i = 0; i < g.n; ++i) {
        const int cw = g.bord[i + 1] - g.bord[i];
        const int cx = (g.bord[i] + g.bord[i + 1]) / 2;
        entete_jour(pc, cx, cw - 2 * marge, y + u(r.nom, k_pm), nom[i], dimanche != nullptr && dimanche[i],
                    orage_de_colonne(a, premiere, g.n, i), k_pm, t, f);
        // Cumuls de pluie en mm retirés (représentés graphiquement par la vague de pluie).
        VentCase v;
        v.vent_dix_kmh = c[i].vent_dix_kmh;
        v.rafales_dix_kmh = c[i].rafales_dix_kmh;
        v.direction_deg = c[i].direction_deg;
        v.unite = true;
        v.pastille = a.vent == ciel_choix::Vent::Pastilles;
        vent_en_bande(pc, g.bord[i] + marge, cw - 2 * marge, y + h - u(r.vent_depuis_bas, k_pm), v, k_pm, t, p, f);
    }
    if (sur_l_axe(a, premiere, g.n)) {
        badges_alertes_frise(pc, g.bord, a.instants + premiere, g.n, a, y, r.ciel, k_pm, t, p, f);
    }
}

// ---- les styles « Nuages » et « Classique » (ADR-0054) ------------------------------------------------------------------------------

namespace {

// Un signe (une goutte, ou un petit soleil) puis son texte, centrés ensemble sur `cx`.
enum class Signe : std::uint8_t { Goutte, Soleil };
void signe_et_texte(const dz::Pinceau &pc, Signe signe, const dz::Police &f, const char *s, int cx, int base, int k_pm,
                    std::uint32_t rgb) {
    const int cote = signe == Signe::Soleil ? u(15, k_pm) : u(12, k_pm);
    const int w = dz::largeur_texte(f, s);
    const int x = cx - (cote + u(4, k_pm) + w) / 2;
    const int cy = base - u(5, k_pm);
    if (signe == Signe::Soleil) {
        petit_soleil(pc, x + cote / 2, cy, cote / 2, rgb);
    } else { // un disque sous une pointe
        const int r = u(5.5F, k_pm);
        const int cx_g = x + cote / 2;
        const int cy_g = cy + u(2, k_pm);
        dz::disque(pc, cx_g, cy_g, r, rgb);
        dz::triangle(pc, cx_g, cy_g - u(10, k_pm), cx_g + r, cy_g - r / 4, cx_g - r, cy_g - r / 4, rgb);
    }
    texte_base(pc, f, s, x + cote + u(4, k_pm), base, w + u(4, k_pm), LV_TEXT_ALIGN_LEFT, rgb);
}

char separateur_decimal() { return i18n::langue_courante() == i18n::Langue::En ? '.' : ','; }

// L'icône météo d'une colonne, centrée ; sous un badge d'alerte, poussée à sa droite tant qu'elle tient dans la colonne.
void icone_de_colonne(const dz::Pinceau &pc, int code, bool jour, int x0, int x1, int cy, int cote,
                      const BadgesPoses &badges, int k_pm, const visuel::ThemePrincipal &t) {
    if (!visuel::connu(code)) {
        return;
    }
    int x = (x0 + x1 - cote) / 2;
    const int gap = u(2, k_pm);
    if (cy - cote / 2 < badges.y + badges.h) {
        for (int i = 0; i < badges.n; ++i) { // rangés de gauche à droite
            if (x < badges.x1[i] + gap && x + cote > badges.x0[i] - gap) {
                x = std::min(badges.x1[i] + gap, x1 - gap - cote);
            }
        }
    }
    icones::meteo(pc.couche, visuel::icone_pour_code(code, jour), cote, x, cy - cote / 2, t);
}

template <class Colonne>
void vent_de_colonne(const dz::Pinceau &pc, const Colonne &c, int x0, int x1, int base, bool unite, const AxeCiel &a,
                     int k_pm, const visuel::ThemePrincipal &t, const PaletteFrises &p, const PolicesFrise &f) {
    VentCase v;
    v.vent_dix_kmh = c.vent_dix_kmh;
    v.rafales_dix_kmh = c.rafales_dix_kmh;
    v.direction_deg = c.direction_deg;
    v.unite = unite;
    v.pastille = a.vent == ciel_choix::Vent::Pastilles;
    vent_en_bande(pc, x0, x1 - x0, base, v, k_pm, t, p, f);
}

} // namespace

void formes_style_heures(Formes &fs, ciel_choix::Style style, const GeoHeures &g, int premiere, const AxeCiel &a,
                         const ColonneHeure *c, const bool *nouveau_jour, const int *soleil_pm, int sommet_lumiere,
                         int k_pm, const visuel::ThemePrincipal &t, const PaletteFrises &p) {
    const RangsCielHeures rc = RANGS_CIEL_HEURES;
    const RangsHeures &r = RANGS_HEURES_NUAGES;
    const float y = static_cast<float>(g.b.y);
    const float h = static_cast<float>(g.b.h);
    const float marge = uf(rc.marge, k_pm);
    const float rayon = uf(rc.rayon, k_pm);
    const float y_case = y + uf(rc.ciel, k_pm);
    const float h_case = h - uf(rc.ciel, k_pm);
    verre_des_cases(fs, g.bord, g.n, y_case, h_case, marge, rayon, p.verre_frise);
    float xl[frises::COLONNES_HEURES_MAX];
    int wl[frises::COLONNES_HEURES_MAX];
    for (int i = 0; i < g.n; ++i) {
        const float x = static_cast<float>(g.bord[i]) + marge;
        const float w = static_cast<float>(g.bord[i + 1] - g.bord[i]) - 2 * marge;
        if (style == ciel_choix::Style::Classique) { // une tuile unie, plus sombre la nuit
            rect(fs, x, y_case, w, h_case, rayon, c[i].jour ? t.texte : ciel72::kPalette.halo, c[i].jour ? 15 : 80);
            continue;
        }
        lueur(fs, x, y_case, w, h_case, rayon, visuel::lueur(t, c[i].jour, c[i].soleil_pm));
        const float wt = w - uf(10, k_pm);
        const float cx = x + w / 2;
        // Sans étage connu (AROME Outre-mer) : la couverture totale, un seul trait sur la rangée du milieu.
        const int seule[3] = {visuel::INCONNU, c[i].couverture_pct, visuel::INCONNU};
        traits_nuages(fs, cx, wt, y + uf(r.nua, k_pm), c[i].couverture_pct >= 0 ? seule : c[i].nuages_pct,
                      uf(r.nua_ep, k_pm), uf(r.nua_pas, k_pm), p.trait_nuage);
        const float wb = std::min(wt, uf(42, k_pm));
        batons(fs, cx - wb / 2, wb, y + uf(r.pl_base, k_pm), uf(r.pl_zone, k_pm), &c[i].pluie_cent_mm_h, 1, 0, k_pm, t,
               false);
        xl[i] = static_cast<float>(g.bord[i] + g.bord[i + 1]) / 2;
        wl[i] = c[i].lumiere_wm2;
    }
    entetes_des_cases(fs, g.bord, g.n, y, uf(rc.entete, k_pm), marge, uf(rc.rayon_entete, k_pm), soleil_pm);
    for (int i = 1; i < g.n; ++i) { // un nouveau jour, comme sous le ciel dessiné
        if (nouveau_jour[i]) {
            pointille_v(fs, static_cast<float>(g.bord[i]), y + uf(rc.ciel + 4, k_pm), y + h - uf(4, k_pm),
                        std::max(1.0F, uf(1, k_pm)), uf(3, k_pm), uf(3, k_pm), ciel72::kPalette.blanc, 89);
        }
    }
    if (style == ciel_choix::Style::Nuages) {
        ligne_lumiere(fs, xl, wl, g.n, sommet_lumiere, y + uf(r.lum_y, k_pm), uf(r.lum_h, k_pm), uf(5, k_pm),
                      std::max(1.0F, uf(1.25F, k_pm)), t);
    }
    if (sur_l_axe(a, premiere, g.n)) {
        formes_alertes_frise(fs, g.bord, a.instants + premiere, g.n, a, y, h, rc.ciel, rc.marge, rc.rayon, k_pm, t);
    }
}

void dessiner_style_heures(const dz::Pinceau &pc, ciel_choix::Style style, const GeoHeures &g, int premiere,
                           const AxeCiel &a, const ColonneHeure *c, const bool *nouveau_jour,
                           const char (*etiquette)[16], const char (*nom_jour)[16], int k_pm,
                           const visuel::ThemePrincipal &t, const PaletteFrises &p, const PolicesFrise &f,
                           const bool *dimanche) {
    const RangsCielHeures rc = RANGS_CIEL_HEURES;
    const RangsHeures &r = RANGS_HEURES_NUAGES;
    const RangsClassique &rk = RANGS_CLASSIQUE_HEURES;
    const bool classique = style == ciel_choix::Style::Classique;
    const bool axe = sur_l_axe(a, premiere, g.n);
    const int y = g.b.y;
    const int marge = u(rc.marge, k_pm);
    const BadgesPoses badges =
        axe ? placer_badges(g.bord, a.instants + premiere, g.n, a, y, rc.ciel, k_pm) : BadgesPoses{};
    char s[24];
    for (int i = 0; i < g.n; ++i) {
        const int x0 = g.bord[i] + marge;
        const int x1 = g.bord[i + 1] - marge;
        const int cx = (g.bord[i] + g.bord[i + 1]) / 2;
        icone_de_colonne(pc, c[i].code, c[i].jour, x0, x1, y + u(classique ? rk.ico : r.ico, k_pm),
                         u(classique ? rk.ico_s : r.ico_s, k_pm), badges, k_pm, t);
        // Une heure d'orage : un petit éclair en haut à droite de sa case (l'appli).
        const int orage = orage_de_colonne(a, premiere, g.n, i);
        if (orage > 0) {
            sous_nuage_ui::eclair(pc, x1 - u(9, k_pm), y + u(rc.ciel + (classique ? 20 : 17), k_pm),
                                  sous_nuage::echelle_eclair_pm(u(15, k_pm), k_pm), orage);
        }
        if (classique && visuel::connu(c[i].temp_dix)) {
            texte_temperature(s, sizeof s, c[i].temp_dix, false);
            texte_centre(pc, *f.temp, s, cx, y + u(rk.temp, k_pm), x1 - x0,
                         visuel::couleur_temperature(c[i].temp_dix, t.rampe));
        }
        const int dix = frises::pluie_a_ecrire_dix(c[i].pluie_cent_mm_h);
        if (dix > 0) {
            std::snprintf(s, sizeof s, "%d%c%d mm", dix / 10, separateur_decimal(), dix % 10);
            if (dz::largeur_texte(*f.petit, s) + u(18, k_pm) >
                x1 - x0) { // l'unité s'efface d'abord, comme pour le vent
                std::snprintf(s, sizeof s, "%d%c%d", dix / 10, separateur_decimal(), dix % 10);
            }
            if (classique) {
                signe_et_texte(pc, Signe::Goutte, *f.petit, s, cx, y + u(rk.pluie, k_pm), k_pm, t.pluie);
            } else {
                const int baton = visuel::hauteur_pluie_px(c[i].pluie_cent_mm_h, u(r.pl_zone, k_pm));
                texte_centre(pc, *f.unite, s, cx, y + u(r.pl_base - 4, k_pm) - baton, x1 - x0, t.pluie);
            }
        }
        if (!classique && frises::ecrit_sa_lumiere(c - premiere, nouveau_jour - premiere, a.n_total, premiere + i)) {
            std::snprintf(s, sizeof s, "%d W/m\xC2\xB2", c[i].lumiere_wm2);
            texte_centre(pc, *f.unite, s, cx, y + u(r.lum_y + r.lum_h + 4, k_pm), x1 - x0, t.lueur_soleil);
        }
        vent_de_colonne(pc, c[i], x0, x1, y + u(rc.vent, k_pm), false, a, k_pm, t, p, f);
        entete_heure(pc, cx, x1 - x0, y + u(rc.heure, k_pm), nouveau_jour[i], etiquette[i], nom_jour[i],
                     dimanche != nullptr && dimanche[i], k_pm, t, f);
    }
    if (axe) {
        badges_alertes_frise(pc, g.bord, a.instants + premiere, g.n, a, y, rc.ciel, k_pm, t, p, f);
    }
}

void formes_style_jours(Formes &fs, ciel_choix::Style style, const GeoJours &g, int premiere, const AxeCiel &a,
                        const ColonneJour *c, const int *soleil_pm, int sommet_lumiere, int k_pm,
                        const visuel::ThemePrincipal &t, const PaletteFrises &p) {
    const RangsCielJours rc = RANGS_CIEL_JOURS;
    const float y = static_cast<float>(g.b.y);
    const float h = static_cast<float>(g.b.h);
    const float marge = uf(rc.marge, k_pm);
    const float y_case = y + uf(rc.ciel, k_pm);
    const float h_case = h - uf(rc.ciel, k_pm);
    verre_des_cases(fs, g.bord, g.n, y_case, h_case, marge, uf(rc.rayon, k_pm), p.verre_frise);
    if (style == ciel_choix::Style::Nuages) {
        formes_jours(fs, g, c, false, RANGS_JOURS_NUAGES, k_pm, sommet_lumiere, t, p,
                     u(rc.marge, k_pm)); // celles de la page « 14 jours »
    } else {
        verre_des_cases(fs, g.bord, g.n, y_case, h_case, marge, uf(rc.rayon, k_pm), {t.texte, 15});
    }
    entetes_des_cases(fs, g.bord, g.n, y, uf(rc.entete, k_pm), marge, uf(rc.rayon_entete, k_pm), soleil_pm);
    if (sur_l_axe(a, premiere, g.n)) {
        formes_alertes_frise(fs, g.bord, a.instants + premiere, g.n, a, y, h, rc.ciel, rc.marge, rc.rayon, k_pm, t);
    }
}

void dessiner_style_jours(const dz::Pinceau &pc, ciel_choix::Style style, const GeoJours &g, int premiere,
                          const AxeCiel &a, const ColonneJour *c, const char (*nom)[16], int k_pm,
                          const visuel::ThemePrincipal &t, const PaletteFrises &p, const PolicesFrise &f,
                          const bool *dimanche) {
    const RangsCielJours rc = RANGS_CIEL_JOURS;
    const RangsJours &r = RANGS_JOURS_NUAGES;
    const RangsClassique &rk = RANGS_CLASSIQUE_JOURS;
    const bool classique = style == ciel_choix::Style::Classique;
    const bool axe = sur_l_axe(a, premiere, g.n);
    const int y = g.b.y;
    const int bas = g.b.y + g.b.h;
    const int marge = u(rc.marge, k_pm);
    const BadgesPoses badges =
        axe ? placer_badges(g.bord, a.instants + premiere, g.n, a, y, rc.ciel, k_pm) : BadgesPoses{};
    // « Classique » : ses rangs sont donnés pour une frise haute de 252 unités ; plus haute, ils s'écartent d'autant.
    const auto rang = [&](float unites) {
        return y + static_cast<int>(static_cast<float>(g.b.h) * unites / HAUTEUR_CLASSIQUE_JOURS + 0.5F);
    };
    const int base_pluie = classique ? rang(rk.pluie) : bas - u(r.bas1_depuis_bas, k_pm);
    const int base_soleil = classique ? rang(rk.soleil) : bas - u(r.lum_depuis_bas - r.lum_h - 16, k_pm);
    char s[24];
    for (int i = 0; i < g.n; ++i) {
        const int x0 = g.bord[i] + marge;
        const int x1 = g.bord[i + 1] - marge;
        const int cx = (g.bord[i] + g.bord[i + 1]) / 2;
        entete_jour(pc, cx, x1 - x0, y + u(rc.nom, k_pm), nom[i], dimanche != nullptr && dimanche[i],
                    orage_de_colonne(a, premiere, g.n, i), k_pm, t, f);
        icone_de_colonne(pc, c[i].code, true, x0, x1, classique ? rang(rk.ico) : y + u(r.ico, k_pm),
                         u(classique ? rk.ico_s : r.ico_s, k_pm), badges, k_pm, t);
        if (classique) { // la plus haute puis la plus basse, sur une ligne
            char haut[16] = {};
            char bas_t[16] = {};
            if (visuel::connu(c[i].max_dix)) {
                texte_temperature(haut, sizeof haut, c[i].max_dix, false);
            }
            if (visuel::connu(c[i].min_dix)) {
                texte_temperature(bas_t, sizeof bas_t, c[i].min_dix, false);
            }
            const int wh = dz::largeur_texte(*f.max, haut);
            const int wb = dz::largeur_texte(*f.min, bas_t);
            const int esp = haut[0] != '\0' && bas_t[0] != '\0' ? u(8, k_pm) : 0;
            const int x = cx - (wh + esp + wb) / 2;
            if (wh > 0) {
                texte_base(pc, *f.max, haut, x, rang(rk.temp), wh + u(4, k_pm), LV_TEXT_ALIGN_LEFT,
                           visuel::couleur_temperature(c[i].max_dix, t.rampe));
            }
            if (wb > 0) {
                texte_base(pc, *f.min, bas_t, x + wh + esp, rang(rk.temp), wb + u(4, k_pm), LV_TEXT_ALIGN_LEFT,
                           visuel::couleur_temperature(c[i].min_dix, t.rampe));
            }
        }
        if (c[i].ensoleillement_min >= 0) {
            const int dix = (c[i].ensoleillement_min + 3) / 6; // heures × 10
            std::snprintf(s, sizeof s, "%d%c%d h", dix / 10, separateur_decimal(), dix % 10);
            signe_et_texte(pc, Signe::Soleil, *f.soleil, s, cx, base_soleil, k_pm, t.lueur_soleil);
        }
        if (frises::cumul_du_jour(c[i].pluie_dix_mm) == frises::Cumul::Millimetres) {
            frises::ecrire_cumul(s, sizeof s, c[i].pluie_dix_mm, separateur_decimal());
            signe_et_texte(pc, Signe::Goutte, *f.petit, s, cx, base_pluie, k_pm, t.pluie);
        } else {
            cumul_jour(pc, c[i], cx, base_pluie, x1 - x0, t, f); // « sec », ou rien si le cumul est inconnu
        }
        vent_de_colonne(pc, c[i], x0, x1, bas - u(rc.vent_depuis_bas, k_pm), true, a, k_pm, t, p, f);
    }
    if (axe) {
        badges_alertes_frise(pc, g.bord, a.instants + premiere, g.n, a, y, rc.ciel, k_pm, t, p, f);
    }
}

} // namespace ecran::frises_ui
