// Tests des cartes du mode automatique de l'accueil : accueil_cartes.hpp (ADR-0023) — la carte pluie, le bandeau d'alerte agrandi, et les
// rectangles de chaque composition de l'écran.
//
// Aucune donnée réelle : les cumuls horaires sont écrits à la main, les rectangles attendus sont calculés ici à partir des tailles de
// l'écran de référence (1280 x 720 du Tab5, 1280 x 750 de la 7B de 1024 x 600, 720 x 1280 en portrait), pas relus dans le code.
// Les instants sont ceux du dimanche 8 novembre 2026 à Paris (valeurs d'exemple). Chaque test est évalué à la compilation ET à l'exécution.
#include <cstddef>
#include <cstdint>
#include <initializer_list>

#include "ecran/accueil_cartes.hpp"
#include "mini.hpp"

using namespace ecran::accueil;

namespace {

constexpr bool egal(const Rect &a, const Rect &b) { return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h; }
constexpr bool vide(const Rect &r) { return r.w <= 0 || r.h <= 0; }
constexpr bool dedans(const Rect &r, int w, int h) { return r.x >= 0 && r.y >= 0 && r.x + r.w <= w && r.y + r.h <= h; }
constexpr bool se_chevauchent(const Rect &a, const Rect &b) {
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

struct Ecran {
    int w;
    int h;
    bool portrait;
};
constexpr Ecran ECRANS[] = {{1280, 720, false}, {1280, 750, false}, {720, 1280, true}};

// ---- les constantes ---------------------------------------------------------------------------------------------------------------

constexpr int les_constantes_des_cartes() {
    VERIFIER(ECART_CARTES == 16);
    VERIFIER(BANDE_JOURS_H == 92);
    VERIFIER(TUILE_PLUIE_W == 360);
    VERIFIER(TUILE_PLUIE_H == 88);
    VERIFIER(ALERTE_H_MIN == 150);
    return 0;
}

// ---- la composition -----------------------------------------------------------------------------------------------------------------

constexpr int l_alerte_passe_avant_la_pluie_dans_la_composition() {
    Presentation p;
    VERIFIER(composition_de(p) == Composition::Normale);
    p.carte_pluie = true;
    VERIFIER(composition_de(p) == Composition::CartePluie);
    p.bandeau_agrandi = true; // les deux : l'alerte garde sa place, la pluie est dite par la tuile
    VERIFIER(composition_de(p) == Composition::AlerteAgrandie);
    p.carte_pluie = false;
    VERIFIER(composition_de(p) == Composition::AlerteAgrandie);
    // Épinglé : pas de carte pluie, l'alerte agrandie reste (ADR-0015).
    Presentation e;
    e.epingle = true;
    VERIFIER(composition_de(e) == Composition::Normale);
    e.bandeau_agrandi = true;
    VERIFIER(composition_de(e) == Composition::AlerteAgrandie);
    return 0;
}

// ---- les rectangles ------------------------------------------------------------------------------------------------------------------

constexpr int la_composition_normale_est_l_accueil_d_avant_pixel_pour_pixel() {
    for (const Ecran &e : ECRANS) {
        const Zones z = disposer(e.w, e.h, e.portrait);
        const ZonesAuto a = disposer_auto(e.w, e.h, e.portrait, Composition::Normale, true, true);
        VERIFIER(egal(a.bandeau, z.bandeau) && egal(a.bas, z.jours));
        VERIFIER(vide(a.alerte) && vide(a.tuile));
        VERIFIER(!a.bas_en_bande && !a.bas_en_carte_pluie);
    }
    return 0;
}

constexpr int la_carte_pluie_sans_alerte_monte_prendre_la_place_du_bandeau() {
    for (const Ecran &e : ECRANS) {
        const Zones z = disposer(e.w, e.h, e.portrait);
        const ZonesAuto a = disposer_auto(e.w, e.h, e.portrait, Composition::CartePluie, false, false);
        VERIFIER(a.bas_en_carte_pluie && !a.bas_en_bande);
        VERIFIER(a.bas.x == z.bandeau.x && a.bas.y == z.bandeau.y && a.bas.w == z.bandeau.w);
        VERIFIER(a.bas.y + a.bas.h ==
                 z.jours.y + z.jours.h); // elle va jusqu'en bas de l'écran, comme la carte des jours
        VERIFIER(vide(a.bandeau) && vide(a.alerte) && vide(a.tuile));
        VERIFIER(dedans(a.bas, e.w, e.h));
    }
    return 0;
}

constexpr int la_carte_pluie_avec_alerte_garde_le_bandeau_et_prend_la_place_des_jours() {
    for (const Ecran &e : ECRANS) {
        const Zones z = disposer(e.w, e.h, e.portrait);
        const ZonesAuto a = disposer_auto(e.w, e.h, e.portrait, Composition::CartePluie, true, false);
        VERIFIER(egal(a.bandeau, z.bandeau) && egal(a.alerte, z.bandeau));
        VERIFIER(egal(a.bas, z.jours));
        VERIFIER(a.bas_en_carte_pluie && !a.bas_en_bande);
    }
    return 0;
}

constexpr int la_composition_d_alerte_tient_la_bande_des_jours_au_bas_de_l_ecran_tab5() {
    // 1280 x 720 : les jours finissent à 688 (720 - 32). La bande : 596 à 688. La carte d'alerte et la tuile : de 346 à 580.
    const ZonesAuto a = disposer_auto(1280, 720, false, Composition::AlerteAgrandie, true, true);
    VERIFIER(egal(a.bas, Rect{32, 596, 1216, 92}));
    VERIFIER(egal(a.bandeau, Rect{32, 346, 1216, 234}));
    VERIFIER(egal(a.alerte, Rect{32, 346, 840, 234}));
    VERIFIER(egal(a.tuile, Rect{888, 346, 360, 234}));
    VERIFIER(a.bas_en_bande && !a.bas_en_carte_pluie);
    return 0;
}

constexpr int la_composition_d_alerte_donne_les_30_pixels_de_la_7b_a_la_carte_d_alerte() {
    // 1280 x 750 (la 7B) : les jours finissent à 718 ; la bande reste de 92 px, la carte d'alerte gagne les 30 px.
    const ZonesAuto a = disposer_auto(1280, 750, false, Composition::AlerteAgrandie, true, true);
    VERIFIER(egal(a.bas, Rect{32, 626, 1216, 92}));
    VERIFIER(egal(a.alerte, Rect{32, 346, 840, 264}));
    VERIFIER(egal(a.tuile, Rect{888, 346, 360, 264}));
    return 0;
}

constexpr int la_composition_d_alerte_en_portrait_met_la_tuile_sous_la_carte() {
    // 720 x 1280 : les jours finissent à 1252 ; la bande : 1160 à 1252 ; la zone : 664 à 1144 (480 px) ; la tuile en prend 88 + 16.
    const ZonesAuto a = disposer_auto(720, 1280, true, Composition::AlerteAgrandie, true, true);
    VERIFIER(egal(a.bas, Rect{28, 1160, 664, 92}));
    VERIFIER(egal(a.alerte, Rect{28, 664, 664, 376}));
    VERIFIER(egal(a.tuile, Rect{28, 1056, 664, 88}));
    VERIFIER(a.bas_en_bande);
    return 0;
}

constexpr int sans_rien_a_dire_de_la_pluie_la_carte_d_alerte_prend_toute_la_largeur() {
    const ZonesAuto h = disposer_auto(1280, 720, false, Composition::AlerteAgrandie, true, false);
    VERIFIER(egal(h.alerte, Rect{32, 346, 1216, 234}) && vide(h.tuile));
    const ZonesAuto v = disposer_auto(720, 1280, true, Composition::AlerteAgrandie, true, false);
    VERIFIER(egal(v.alerte, Rect{28, 664, 664, 480}) && vide(v.tuile));
    return 0;
}

constexpr int les_rectangles_d_alerte_ne_se_chevauchent_pas_et_tiennent_dans_l_ecran() {
    for (const Ecran &e : ECRANS) {
        const Zones z = disposer(e.w, e.h, e.portrait);
        for (const bool tuile : {false, true}) {
            const ZonesAuto a = disposer_auto(e.w, e.h, e.portrait, Composition::AlerteAgrandie, true, tuile);
            VERIFIER(dedans(a.alerte, e.w, e.h) && dedans(a.bas, e.w, e.h));
            VERIFIER(a.alerte.h >= ALERTE_H_MIN);
            VERIFIER(a.alerte.y ==
                     z.bandeau.y); // la carte d'alerte part du haut de la zone du bandeau : rien au-dessus ne bouge
            VERIFIER(!se_chevauchent(a.alerte, a.bas));
            VERIFIER(a.bas.h == BANDE_JOURS_H);
            VERIFIER(a.bas.y + a.bas.h == z.jours.y + z.jours.h);
            if (tuile) {
                VERIFIER(dedans(a.tuile, e.w, e.h));
                VERIFIER(!se_chevauchent(a.alerte, a.tuile) && !se_chevauchent(a.tuile, a.bas));
                // L'écart de 16 px entre la carte, la tuile et la bande, sur l'axe où elles se suivent.
                if (!e.portrait) {
                    VERIFIER(a.tuile.x - (a.alerte.x + a.alerte.w) == ECART_CARTES);
                    VERIFIER(a.tuile.x + a.tuile.w ==
                             z.bandeau.x + z.bandeau.w); // la tuile finit au bord droit de la zone
                    VERIFIER(a.tuile.w == TUILE_PLUIE_W && a.tuile.h == a.alerte.h);
                } else {
                    VERIFIER(a.tuile.y - (a.alerte.y + a.alerte.h) == ECART_CARTES);
                    VERIFIER(a.tuile.h == TUILE_PLUIE_H && a.tuile.w == a.alerte.w);
                    VERIFIER(a.bas.y - (a.tuile.y + a.tuile.h) == ECART_CARTES);
                }
            } else {
                VERIFIER(vide(a.tuile));
                VERIFIER(a.bas.y - (a.alerte.y + a.alerte.h) == ECART_CARTES);
            }
        }
    }
    return 0;
}

#define LISTE(X)                                                                                                       \
    X(les_constantes_des_cartes)                                                                                       \
    X(l_alerte_passe_avant_la_pluie_dans_la_composition)                                                               \
    X(la_composition_normale_est_l_accueil_d_avant_pixel_pour_pixel)                                                   \
    X(la_carte_pluie_sans_alerte_monte_prendre_la_place_du_bandeau)                                                    \
    X(la_carte_pluie_avec_alerte_garde_le_bandeau_et_prend_la_place_des_jours)                                         \
    X(la_composition_d_alerte_tient_la_bande_des_jours_au_bas_de_l_ecran_tab5)                                         \
    X(la_composition_d_alerte_donne_les_30_pixels_de_la_7b_a_la_carte_d_alerte)                                        \
    X(la_composition_d_alerte_en_portrait_met_la_tuile_sous_la_carte)                                                  \
    X(sans_rien_a_dire_de_la_pluie_la_carte_d_alerte_prend_toute_la_largeur)                                           \
    X(les_rectangles_d_alerte_ne_se_chevauchent_pas_et_tiennent_dans_l_ecran)
TESTS_A_LA_COMPILATION(LISTE)

} // namespace

int main() {
    static const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
