// Tests du noyau pur : les thèmes de l'écran principal. Ce qui compte pour lire l'écran à deux mètres est MESURÉ ici : le contraste
// (rapport de luminance WCAG 2.x) de chaque texte et de chaque icône contre ce qu'il y a derrière, pour les 28 ciels possibles
// (4 moments x 7 temps) et pour les fonds pleins. Seuils : 4,5:1 pour du texte, 3:1 pour une icône, une barre ou un gros chiffre.
//
// Ce que le test ne dit PAS : que les couleurs soient belles (le jugement se fait sur les rendus de docs/design/) ni qu'elles
// restent lisibles pour un daltonien (non mesuré).
#include <cstdint>
#include <string_view>

#include "ecran/ciel_frises.hpp"
#include "ecran/entete_soleil.hpp"
#include "ecran/visuel_themes.hpp"
#include "mini.hpp"

using namespace ecran::visuel;

namespace {

// ---- luminance relative WCAG, sans bibliothèque mathématique ----

// Racine cinquième de v (0 à 1) par la méthode de Newton ; x^2,4 = x^2 * (x^2)^(1/5).
constexpr double racine5(double v) {
    if (v <= 0.0)
        return 0.0;
    double y = 1.0;
    for (int i = 0; i < 80; ++i) {
        const double y2 = y * y;
        const double y4 = y2 * y2;
        y = y - (y4 * y - v) / (5.0 * y4);
    }
    return y;
}

constexpr double puissance_2_4(double x) { return x * x * racine5(x * x); }

struct TableLineaire {
    double v[256];
};

constexpr TableLineaire construire_table() {
    TableLineaire t{};
    for (int i = 0; i < 256; ++i) {
        const double c = i / 255.0;
        t.v[i] = c <= 0.04045 ? c / 12.92 : puissance_2_4((c + 0.055) / 1.055);
    }
    return t;
}

constexpr TableLineaire LINEAIRE = construire_table();

constexpr double luminance(std::uint32_t rgb) {
    return 0.2126 * LINEAIRE.v[(rgb >> 16) & 0xFF] + 0.7152 * LINEAIRE.v[(rgb >> 8) & 0xFF] +
           0.0722 * LINEAIRE.v[rgb & 0xFF];
}

constexpr double contraste(std::uint32_t a, std::uint32_t b) {
    const double la = luminance(a);
    const double lb = luminance(b);
    return la > lb ? (la + 0.05) / (lb + 0.05) : (lb + 0.05) / (la + 0.05);
}

constexpr double TEXTE = 4.5;
constexpr double ICONE = 3.0;

// Les arrière-plans possibles d'un thème : pour le thème à ciel, 28 x 2 (haut et bas du dégradé) ; sinon le fond plein.
// `f(couleur_derriere_les_cartes, couleur_de_la_carte_posée_dessus)` pour chacun.
template <typename F> constexpr bool pour_chaque_arriere_plan(const ThemePrincipal &t, F f) {
    if (!t.ciel_dynamique)
        return f(t.fond, carte_sur(t, t.fond));
    for (int m = 0; m < 4; ++m) {
        for (int a = 0; a < static_cast<int>(Ambiance::NOMBRE); ++a) {
            const Degrade d = ciel(static_cast<MomentJour>(m), static_cast<Ambiance>(a));
            if (!f(d.haut, carte_sur(t, d.haut)) || !f(d.bas, carte_sur(t, d.bas)))
                return false;
        }
    }
    return true;
}

constexpr int le_texte_garde_4_5_pour_1_sur_les_cartes_de_chaque_theme() {
    for (const ThemePrincipal *t : THEMES) {
        VERIFIER(pour_chaque_arriere_plan(*t, [&](std::uint32_t, std::uint32_t carte) {
            return contraste(t->texte, carte) >= TEXTE && contraste(t->texte_2, carte) >= TEXTE &&
                   contraste(t->texte_3, carte) >= TEXTE && contraste(t->avertissement, carte) >= TEXTE;
        }));
    }
    return 0;
}

constexpr int l_heure_et_la_date_posees_directement_sur_le_ciel_gardent_4_5_pour_1() {
    for (const ThemePrincipal *t : THEMES) {
        VERIFIER(pour_chaque_arriere_plan(*t, [&](std::uint32_t fond, std::uint32_t) {
            return contraste(t->texte, fond) >= TEXTE && contraste(t->texte_2, fond) >= TEXTE;
        }));
    }
    return 0;
}

constexpr int chaque_icone_garde_3_pour_1_sur_la_carte_et_sur_le_fond() {
    for (const ThemePrincipal *t : THEMES) {
        VERIFIER(pour_chaque_arriere_plan(*t, [&](std::uint32_t fond, std::uint32_t carte) {
            for (int r = 1; r < NB_ROLES; ++r) { // le rôle 0 (AUCUN) n'a pas de teinte
                if (contraste(t->role[r], carte) < ICONE || contraste(t->role[r], fond) < ICONE)
                    return false;
            }
            return true;
        }));
    }
    return 0;
}

constexpr int les_couleurs_des_grandeurs_des_barres_et_des_niveaux_gardent_3_pour_1() {
    for (const ThemePrincipal *t : THEMES) {
        VERIFIER(pour_chaque_arriere_plan(*t, [&](std::uint32_t fond, std::uint32_t carte) {
            for (int m = 0; m < NB_METRIQUES; ++m) {
                if (contraste(t->metrique[m], carte) < ICONE || contraste(t->metrique[m], fond) < ICONE)
                    return false;
            }
            for (int u = 0; u < 5; ++u) {
                if (contraste(t->niveau_uv[u], carte) < ICONE)
                    return false;
            }
            for (int i = 0; i < 5; ++i) {
                if (contraste(t->rampe.teinte[i], carte) < ICONE)
                    return false;
            }
            return contraste(t->pluie, carte) >= ICONE && contraste(t->accent, carte) >= ICONE &&
                   contraste(t->filet, carte) >= 1.2;
        }));
    }
    return 0;
}

// Le gel (vigie-api#401, la carte) : chaque degré de 0 à -30 °C s'écrit à 4,5:1 au moins sur les cartes de chaque thème ; 0 °C et
// 1 °C ont deux couleurs différentes (la cassure du gel se voit, audit des écarts du 20/12/2026, lot G). 1 °C est la rampe, tenue à
// 3:1 comme ses repères (un gros chiffre) : 3,98:1 dans le thème clair, 6,6 et plus dans les thèmes sombres.
constexpr int les_couleurs_du_gel_se_lisent_sur_chaque_theme() {
    for (const ThemePrincipal *t : THEMES) {
        VERIFIER(t->rampe.gel != nullptr);
        VERIFIER(t->rampe.gel == (t == &kThemeClair ? GEL_CLAIR : (t == &kThemeCiel ? GEL_CIEL : GEL_SOMBRE)));
        VERIFIER(couleur_temperature(0, t->rampe) != couleur_temperature(10, t->rampe));
        VERIFIER(pour_chaque_arriere_plan(*t, [&](std::uint32_t, std::uint32_t carte) {
            for (int d = -300; d <= 0; d += 10) {
                if (contraste(couleur_temperature(d, t->rampe), carte) < TEXTE)
                    return false;
            }
            return contraste(couleur_temperature(10, t->rampe), carte) >= ICONE;
        }));
    }
    return 0;
}

// La rafale forte écrite en jaune ou en orange (la carte : `gustColour`) se lit à 4,5:1 sur les cartes de chaque thème (l'indice UV,
// écrit dans la couleur de son niveau, est tenu à 3:1 avec les autres niveaux, plus haut).
constexpr int les_rafales_fortes_se_lisent_sur_chaque_theme() {
    for (const ThemePrincipal *t : THEMES) {
        VERIFIER(couleur_rafale(*t, 600, 0) != couleur_rafale(*t, 800, 0));
        VERIFIER(pour_chaque_arriere_plan(*t, [&](std::uint32_t, std::uint32_t carte) {
            return contraste(couleur_rafale(*t, 600, 0), carte) >= TEXTE &&
                   contraste(couleur_rafale(*t, 800, 0), carte) >= TEXTE;
        }));
    }
    return 0;
}

// Le vent du ciel (ciel_frises.hpp) en pastilles de verre : la rafale grise, jaune dès 60 km/h ou orange dès 80 (la carte :
// `gustAfter`, ADR-0046) dans sa petite pastille sombre posée sur le verre, à 4,5:1 au moins ; le blanc de la bande sur le verre.
// Et la pluie écrite dans la classe du radar, sur le halo des chiffres du ciel et sur le verre.
constexpr int les_chiffres_du_vent_et_de_la_pluie_se_lisent_sur_le_ciel() {
    const ecran::ciel_frises::Palette &pal = ecran::ciel_frises::kPalette;
    const std::uint32_t rafales[3] = {couleur_rafale(kThemeCiel, 500, kThemeCiel.texte_3),
                                      couleur_rafale(kThemeCiel, 600, kThemeCiel.texte_3),
                                      couleur_rafale(kThemeCiel, 800, kThemeCiel.texte_3)};
    VERIFIER(rafales[0] != rafales[1] && rafales[1] != rafales[2]);
    VERIFIER(contraste(pal.texte_vent, pal.verre_vent) >= TEXTE);
    const std::uint32_t puce =
        en_hex(melanger(depuis_hex(pal.verre_vent), depuis_hex(pal.fond_rafale), pal.opa_fond_rafale * 1000 / 255));
    for (std::uint32_t r : rafales) {
        VERIFIER(contraste(r, puce) >= TEXTE);
    }
    for (std::uint32_t c : pal.chiffre_vent) {
        VERIFIER(contraste(c, pal.verre_vent) >= TEXTE && contraste(c, puce) >= TEXTE);
    }
    for (int i = 0; i < 3; ++i) {
        const std::uint32_t puce_ardoise = en_hex(
            melanger(depuis_hex(pal.vent_force[i]), depuis_hex(pal.fond_rafale), pal.opa_fond_rafale * 1000 / 255));
        VERIFIER(contraste(pal.chiffre_vent[0], pal.vent_force[i]) >= TEXTE);
        for (std::uint32_t c : pal.chiffre_vent) {
            VERIFIER(contraste(c, puce_ardoise) >= TEXTE);
        }
    }
    for (int i = 3; i < 8; ++i) {
        const std::uint32_t puce_chaude = en_hex(
            melanger(depuis_hex(pal.vent_force[i]), depuis_hex(pal.fond_rafale), pal.opa_fond_rafale * 1000 / 255));
        VERIFIER(contraste(couleur_rafale(kThemeCiel, 600, 0), puce_chaude) >= TEXTE &&
                 contraste(couleur_rafale(kThemeCiel, 800, 0), puce_chaude) >= TEXTE);
    }
    for (std::uint32_t fv : pal.fond_vent) {
        const std::uint32_t puce_fond =
            en_hex(melanger(depuis_hex(fv), depuis_hex(pal.fond_rafale), pal.opa_fond_rafale * 1000 / 255));
        VERIFIER(contraste(kThemeCiel.texte, fv) >= TEXTE && contraste(kThemeCiel.texte_2, fv) >= TEXTE &&
                 contraste(kThemeCiel.texte, puce_fond) >= TEXTE && contraste(kThemeCiel.texte_2, puce_fond) >= TEXTE);
        for (std::uint32_t c : pal.chiffre_vent) {
            VERIFIER(contraste(c, fv) >= TEXTE && contraste(c, puce_fond) >= TEXTE);
        }
    }
    for (std::uint32_t q : pal.quantite) {
        VERIFIER(contraste(q, ecran::ciel72::kPalette.halo) >= TEXTE && contraste(q, pal.verre_vent) >= TEXTE);
    }
    return 0;
}

// Le texte des en-têtes du ciel, en blanc sur leur verre doré par le soleil (la version C des en-têtes de la carte, vigie-api#404) : à
// 4,5:1 au moins du verre sans soleil à l'or le plus doré.
constexpr int le_texte_des_en_tetes_se_lit_sur_le_verre_et_sur_l_or() {
    for (int part = 0; part <= 1000; part += 50) {
        VERIFIER(contraste(kThemeCiel.texte, ecran::entete_soleil::teinte(ecran::entete_soleil::kPalette, part)) >=
                 TEXTE);
    }
    VERIFIER(contraste(kThemeCiel.officielle[1], ecran::entete_soleil::kPalette.verre) >= TEXTE &&
             contraste(kThemeCiel.officielle[1], ecran::ciel72::kPalette.halo) >= TEXTE);
    return 0;
}

constexpr int le_texte_d_une_alerte_se_lit_sur_sa_pastille_et_la_pastille_sur_le_fond() {
    for (const ThemePrincipal *t : THEMES) {
        for (int a = 1; a < 6; ++a) {
            VERIFIER(contraste(t->texte_sur_couleur, t->alerte[a]) >= TEXTE);
        }
        VERIFIER(pour_chaque_arriere_plan(*t, [&](std::uint32_t fond, std::uint32_t carte) {
            for (int a = 1; a < 6; ++a) {
                if (contraste(t->alerte[a], fond) < ICONE || contraste(t->alerte[a], carte) < ICONE)
                    return false;
            }
            return true;
        }));
    }
    return 0;
}

constexpr int le_texte_d_une_alerte_officielle_se_lit_sur_sa_pastille_et_la_pastille_sur_le_fond() {
    const int niveaux[] = {0, 2, 3, 4}; // inconnu, jaune, orange, rouge : le vert (1) n'est jamais montré
    for (const ThemePrincipal *t : THEMES) {
        for (const int n : niveaux) {
            VERIFIER(contraste(t->texte_sur_couleur, t->officielle[n]) >= TEXTE);
        }
        VERIFIER(pour_chaque_arriere_plan(*t, [&](std::uint32_t fond, std::uint32_t carte) {
            for (const int n : niveaux) {
                if (contraste(t->officielle[n], fond) < ICONE || contraste(t->officielle[n], carte) < ICONE)
                    return false;
            }
            return true;
        }));
        // Les trois niveaux se distinguent, et « inconnu » n'emprunte la couleur d'aucun d'eux (on ne devine pas la gravité).
        VERIFIER(t->officielle[2] != t->officielle[3] && t->officielle[3] != t->officielle[4] &&
                 t->officielle[2] != t->officielle[4]);
        VERIFIER(t->officielle[0] != t->officielle[2] && t->officielle[0] != t->officielle[3] &&
                 t->officielle[0] != t->officielle[4]);
    }
    return 0;
}

constexpr int la_mesure_de_contraste_donne_les_valeurs_connues_de_la_norme() {
    // Noir sur blanc : 21:1 ; gris #767676 sur blanc : 4,54:1 (le seuil classique) ; deux couleurs identiques : 1:1.
    VERIFIER(contraste(0x000000, 0xFFFFFF) > 20.9 && contraste(0x000000, 0xFFFFFF) < 21.1);
    VERIFIER(contraste(0x767676, 0xFFFFFF) > 4.52 && contraste(0x767676, 0xFFFFFF) < 4.56);
    VERIFIER(contraste(0x123456, 0x123456) > 0.999 && contraste(0x123456, 0x123456) < 1.001);
    VERIFIER(contraste(0xFFFFFF, 0x000000) == contraste(0x000000, 0xFFFFFF)); // symétrique
    return 0;
}

constexpr int le_ciel_suit_le_moment_et_le_temps() {
    // La nuit est plus sombre que le jour, un temps couvert plus gris (moins saturé) qu'un temps clair.
    for (int a = 0; a < static_cast<int>(Ambiance::NOMBRE); ++a) {
        const Ambiance temps = static_cast<Ambiance>(a);
        VERIFIER(luminance(ciel(MomentJour::NUIT, temps).bas) < luminance(ciel(MomentJour::JOUR, temps).bas));
        VERIFIER(luminance(ciel(MomentJour::NUIT, temps).haut) < luminance(ciel(MomentJour::JOUR, temps).haut));
    }
    VERIFIER(ciel(MomentJour::JOUR, Ambiance::CLAIR).haut ==
             CIEL_BASE[2].haut); // clair : le dégradé de base, sans mélange
    VERIFIER(ciel(MomentJour::JOUR, Ambiance::ORAGE).bas != ciel(MomentJour::JOUR, Ambiance::CLAIR).bas);
    // l'orage est plus sombre que le beau temps, en plein jour
    VERIFIER(luminance(ciel(MomentJour::JOUR, Ambiance::ORAGE).bas) <
             luminance(ciel(MomentJour::JOUR, Ambiance::CLAIR).bas));
    // deux ciels différents au moins par couple moment/temps voisin : on ne répète pas le même dégradé pour deux temps
    for (int m = 0; m < 4; ++m) {
        for (int a = 1; a < static_cast<int>(Ambiance::NOMBRE); ++a) {
            const Degrade clair = ciel(static_cast<MomentJour>(m), Ambiance::CLAIR);
            const Degrade autre = ciel(static_cast<MomentJour>(m), static_cast<Ambiance>(a));
            VERIFIER(clair.haut != autre.haut || clair.bas != autre.bas);
        }
    }
    return 0;
}

constexpr int les_themes_sont_complets_et_distincts() {
    VERIFIER(NB_THEMES == static_cast<int>(sizeof(THEMES) / sizeof(THEMES[0])));
    int ciel_dyn = 0;
    for (int i = 0; i < NB_THEMES; ++i) {
        VERIFIER(THEMES[i] != nullptr && THEMES[i]->nom != nullptr && THEMES[i]->nom[0] != '\0');
        if (THEMES[i]->ciel_dynamique) {
            ++ciel_dyn;
            VERIFIER(THEMES[i]->disposition == Disposition::CIEL);
        }
        for (int j = i + 1; j < NB_THEMES; ++j) {
            VERIFIER(std::string_view(THEMES[i]->nom) != std::string_view(THEMES[j]->nom));
        }
        // chaque rôle d'icône a une teinte (non noire : une teinte 0 serait un oubli) sauf le rôle AUCUN
        for (int r = 1; r < NB_ROLES; ++r) {
            VERIFIER(THEMES[i]->role[r] != 0);
        }
        for (int a = 1; a < 6; ++a) {
            VERIFIER(THEMES[i]->alerte[a] != 0);
        }
        for (int n = 0; n < 5; ++n) {
            VERIFIER(THEMES[i]->officielle[n] != 0);
        }
        // trois niveaux de texte distincts et décroissants en contraste
        VERIFIER(THEMES[i]->texte != THEMES[i]->texte_2 && THEMES[i]->texte_2 != THEMES[i]->texte_3);
    }
    VERIFIER(ciel_dyn == 1);                               // un seul thème à ciel
    VERIFIER(THEMES[0]->disposition == Disposition::CIEL); // le thème par défaut
    return 0;
}

constexpr int les_accesseurs_par_role_lisent_le_bon_tableau() {
    VERIFIER(teinte_role(kThemeCiel, Role::pluie) == kThemeCiel.role[5]);
    VERIFIER(teinte_role(kThemeCiel, Role::soleil) == kThemeCiel.role[1]);
    VERIFIER(couleur_metrique(kThemeCiel, Metrique::VENT) == kThemeCiel.metrique[0]);
    VERIFIER(couleur_metrique(kThemeCiel, Metrique::LUNE) == kThemeCiel.metrique[6]);
    VERIFIER(couleur_uv(kThemeCiel, CategorieUv::FAIBLE) == kThemeCiel.niveau_uv[0]);
    VERIFIER(couleur_uv(kThemeCiel, CategorieUv::EXTREME) == kThemeCiel.niveau_uv[4]);
    VERIFIER(couleur_uv(kThemeCiel, CategorieUv::INCONNU) == kThemeCiel.texte_3);
    VERIFIER(couleur_alerte(kThemeCiel, Alerte::GEL) == kThemeCiel.alerte[1]);
    VERIFIER(couleur_alerte(kThemeCiel, Alerte::ORAGE) == kThemeCiel.alerte[5]);
    VERIFIER(couleur_officielle(kThemeCiel, 2) == kThemeCiel.officielle[2]);
    VERIFIER(couleur_officielle(kThemeCiel, 4) == kThemeCiel.officielle[4]);
    // La rafale : jaune dès 60 km/h écrits, orange dès 80 (la carte : `gustColour`) ; en dessous ou inconnue, la couleur donnée.
    VERIFIER(couleur_rafale(kThemeCiel, 594, 0x123456) == 0x123456 && couleur_rafale(kThemeCiel, 595, 1) == 0xFFD25C);
    VERIFIER(couleur_rafale(kThemeCiel, 794, 1) == 0xFFD25C && couleur_rafale(kThemeCiel, 795, 1) == 0xFFA24D);
    VERIFIER(couleur_rafale(kThemeCiel, 1500, 1) == 0xFFA24D && couleur_rafale(kThemeCiel, INCONNU_DIX, 7) == 7);
    VERIFIER(couleur_rafale(kThemeClair, 600, 1) == kThemeClair.officielle[2] &&
             couleur_rafale(kThemeClair, 800, 1) == kThemeClair.officielle[3]);
    VERIFIER(couleur_officielle(kThemeCiel, -1) == kThemeCiel.officielle[0]); // hors plage : le neutre
    VERIFIER(couleur_officielle(kThemeCiel, 5) == kThemeCiel.officielle[0]);
    // une carte pleine garde sa teinte, une carte transparente prend celle du fond
    VERIFIER(carte_sur(kThemeTableauSombre, 0x123456) == kThemeTableauSombre.carte);
    ThemePrincipal t = kThemeCiel;
    t.carte_opa = 0;
    VERIFIER(carte_sur(t, 0x123456) == 0x123456);
    return 0;
}

} // namespace

#define LISTE(X)                                                                                                       \
    X(le_texte_garde_4_5_pour_1_sur_les_cartes_de_chaque_theme)                                                        \
    X(l_heure_et_la_date_posees_directement_sur_le_ciel_gardent_4_5_pour_1)                                            \
    X(chaque_icone_garde_3_pour_1_sur_la_carte_et_sur_le_fond)                                                         \
    X(les_couleurs_des_grandeurs_des_barres_et_des_niveaux_gardent_3_pour_1)                                           \
    X(les_couleurs_du_gel_se_lisent_sur_chaque_theme)                                                                  \
    X(les_rafales_fortes_se_lisent_sur_chaque_theme)                                                                   \
    X(le_texte_des_en_tetes_se_lit_sur_le_verre_et_sur_l_or)                                                           \
    X(les_chiffres_du_vent_et_de_la_pluie_se_lisent_sur_le_ciel)                                                       \
    X(le_texte_d_une_alerte_se_lit_sur_sa_pastille_et_la_pastille_sur_le_fond)                                         \
    X(le_texte_d_une_alerte_officielle_se_lit_sur_sa_pastille_et_la_pastille_sur_le_fond)                              \
    X(la_mesure_de_contraste_donne_les_valeurs_connues_de_la_norme)                                                    \
    X(le_ciel_suit_le_moment_et_le_temps)                                                                              \
    X(les_themes_sont_complets_et_distincts)                                                                           \
    X(les_accesseurs_par_role_lisent_le_bon_tableau)

TESTS_A_LA_COMPILATION(LISTE)

int main() {
    static const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
