// Écran principal, accueil : briques de dessin (texte par ligne de base, verre, courbes) et voiles cuits sous les courbes.
#include "ui_principal_interne.h"

namespace ecran {
namespace principal {

// ---- l'accueil (thèmes « ciel », « tableau sombre », « clair ») -------------------------------------------------------------
//
// La composition de l'esquisse retenue : à gauche le lieu, l'heure, la date et la météo du moment ; à droite la courbe des 12 prochaines
// heures ; au milieu le bandeau (la pluie à gauche, l'alerte à droite) ; en bas les cinq jours avec leur vent et leur pluie. Les
// positions sont celles de l'esquisse, en pixels de RÉFÉRENCE (1280 x 720) : `px()` les met à l'échelle de l'écran. Rien n'est animé.
// Une valeur de la météo périmée est dessinée avec le thème grisé (theme_meteo) ; l'heure, la date et le lieu ne le sont pas.

// Le thème des valeurs de la météo : grisé quand elle est périmée (une valeur périmée n'est plus une mesure).
const ThemePrincipal &theme_meteo() { return g.e.meteo.perimee ? g.theme_gris : *g.theme; }

bool en_francais() { return i18n::langue_courante() == i18n::Langue::Fr; }

// Texte posé par sa LIGNE DE BASE, comme dans l'esquisse (les polices n'ont pas toutes le même vide sous la ligne de base).
void texte_base(const dz::Pinceau &pc, const Police &p, const char *s, int x, int base, int w, lv_text_align_t align,
                std::uint32_t rgb) {
    dz::texte(pc, p, s, x, base - (dz::hauteur_ligne(p) - p.f->base_line), w, align, rgb);
}

// Le verre d'une carte : la teinte du thème et un filet clair à peine visible.
void carte_de_verre(const Ctx &c, int rayon) {
    const ThemePrincipal &t = *g.theme;
    for (int i = 0; i < g.nb_verre; ++i) { // déjà dans l'image du ciel, au pixel près
        const Rect &v = g.verre[i];
        if (v.x == c.x && v.y == c.y && v.w == c.w && v.h == c.h && rayon == px(28)) {
            return;
        }
    }
    if (t.carte_opa > 0) {
        dz::rect_bord(c.pc, c.x, c.y, c.w, c.h, rayon, t.carte, t.carte_opa, t.texte, 20, px(2));
    }
}

// Un point de la courbe : un halo de la teinte de la carte, puis un point de la couleur du texte.
void point_de_courbe(const dz::Pinceau &pc, const ThemePrincipal &t, int x, int y, int rayon_halo, int rayon) {
    dz::disque(pc, x, y, rayon_halo, t.carte);
    dz::disque(pc, x, y, rayon, t.texte);
}

// Le tracé d'une courbe monotone en petits traits arrondis, chacun de la couleur de la température qu'il traverse (mélange entre les
// teintes de ses deux points).
void tracer_courbe(const dz::Pinceau &pc, const accueil::CourbeMonotone &courbe, const std::uint32_t *teintes,
                   int epaisseur, int pas) {
    for (int i = 0; i + 1 < courbe.n; ++i) {
        const int x0 = courbe.p[i].x;
        const int x1 = courbe.p[i + 1].x;
        const Rgb a = depuis_hex(teintes[i]);
        const Rgb b = depuis_hex(teintes[i + 1]);
        for (int xa = x0; xa < x1;) {
            const int xb = std::min(x1, xa + pas);
            const int milieu_pm = x1 > x0 ? ((xa + xb) / 2 - x0) * 1000 / (x1 - x0) : 0;
            dz::trait(pc, xa, courbe.y_en(xa), xb, courbe.y_en(xb), epaisseur, en_hex(melanger(a, b, milieu_pm)));
            xa = xb;
        }
    }
}

// Le voile entre deux courbes (voile_entre) est dans ui_frises.cpp : la page « 14 jours » s'en sert aussi.

} // namespace principal
} // namespace ecran
