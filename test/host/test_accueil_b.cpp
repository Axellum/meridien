// Tests de la mise en page de l'accueil B : accueil_b.hpp (ADR-0032) — l'esquisse validée en unités de la 7B, mise à l'échelle aux
// quatre tailles (1024 x 600, 1280 x 720, 720 x 1280, 600 x 1024), les rangées des pastilles (une, puis deux quand une ne suffit
// pas : qui va sur laquelle, ce qui est coupé), les colonnes des heures.
//
// Les valeurs attendues à la 7B sont celles de l'esquisse (brouillons/meridien-refonte/esquisses.js, esquisseB et esquisseBPortrait),
// relues à la main. Chaque test est évalué à la compilation ET à l'exécution.
#include <initializer_list>

#include "ecran/accueil_b.hpp"
#include "mini.hpp"

using namespace ecran::accueil_b;

namespace {

constexpr bool egal(const Rect &a, int x, int y, int w, int h) { return a.x == x && a.y == y && a.w == w && a.h == h; }

constexpr bool dans_l_ecran(const Rect &r, int largeur, int hauteur) {
    return r.w > 0 && r.h > 0 && r.x >= 0 && r.y >= 0 && r.x + r.w <= largeur && r.y + r.h <= hauteur;
}

// ---- la 7B : l'esquisse telle quelle --------------------------------------------------------------------------------------------

constexpr int a_la_7b_c_est_l_esquisse() {
    const Disposition d = disposer(1024, 600, false);
    VERIFIER(!d.portrait);
    VERIFIER(d.k_pm == 1000);
    VERIFIER(egal(d.carte, 12, 12, 300, 196));
    VERIFIER(egal(d.tuiles[T_VENT], 12, 216, 146, 80));
    VERIFIER(egal(d.tuiles[T_PRESSION], 166, 216, 146, 80));
    VERIFIER(egal(d.tuiles[T_HUMIDITE], 12, 304, 146, 80));
    VERIFIER(egal(d.tuiles[T_NUAGES], 166, 304, 146, 80));
    VERIFIER(egal(d.bloc_tuiles, 12, 216, 300, 168));
    VERIFIER(egal(d.soleil, 12, 392, 300, 196));
    // Les frises en cases (choix d'Axel du 13/12/2026, « A · 6 h, 5 jours », ADR-0042) : huit colonnes de 86 unités, dont deux pour la
    // case « maintenant » et six heures ; la légende de la pluie, puis les jours, à peu près aussi hauts que les heures.
    VERIFIER(egal(d.heures, 324, 12, 688, 276));
    VERIFIER(egal(d.colonne, 324, 12, 172, 276));
    VERIFIER(egal(d.frise, 496, 12, 516, 276));
    VERIFIER(d.n_heures == 6);
    VERIFIER(egal(d.legende, 324, 296, 688, 18));
    VERIFIER(egal(d.jours, 324, 314, 688, 274));
    VERIFIER(d.n_jours == 5);
    VERIFIER(d.pastilles.w == 0 && d.pastilles.h == 0); // rien à dire : pas de rangée
    return 0;
}

constexpr int la_rangee_des_pastilles_prend_sa_place_sur_le_soleil() {
    const Disposition sans = disposer(1024, 600, false);
    const Disposition avec = disposer(1024, 600, true);
    VERIFIER(egal(avec.carte, 12, 12, 300, 230));
    VERIFIER(egal(avec.pastilles, 22, 210, 280, 26));
    VERIFIER(egal(avec.tuiles[T_VENT], 12, 250, 146, 80));
    VERIFIER(egal(avec.tuiles[T_NUAGES], 166, 338, 146, 80));
    VERIFIER(egal(avec.soleil, 12, 426, 300, 162));
    // Les frises ne bougent pas.
    VERIFIER(egal(avec.heures, sans.heures.x, sans.heures.y, sans.heures.w, sans.heures.h));
    VERIFIER(egal(avec.jours, sans.jours.x, sans.jours.y, sans.jours.w, sans.jours.h));
    VERIFIER(avec.n_heures == sans.n_heures);
    VERIFIER(avec.rangees == 1 && egal(avec.rangee[0], 22, 210, 280, 26));
    return 0;
}

// Choix d'Axel du 09/12/2026 : quand les pastilles ne tiennent pas sur une ligne, elles passent sur une deuxième rangée, 32 unités
// plus bas ; la carte du moment grandit d'autant, la carte du soleil rétrécit d'autant, les frises ne bougent pas.
constexpr int la_deuxieme_rangee_prend_sa_place_sur_le_soleil() {
    const Disposition une = disposer(1024, 600, 1);
    const Disposition deux = disposer(1024, 600, 2);
    VERIFIER(deux.rangees == 2);
    VERIFIER(egal(deux.carte, 12, 12, 300, 262));
    VERIFIER(egal(deux.rangee[0], 22, 210, 280, 26)); // la première ne bouge pas
    VERIFIER(egal(deux.rangee[1], 22, 242, 280, 26)); // la deuxième, 6 unités dessous
    VERIFIER(egal(deux.pastilles, 22, 210, 280, 58));
    VERIFIER(egal(deux.tuiles[T_VENT], 12, 282, 146, 80));
    VERIFIER(egal(deux.tuiles[T_NUAGES], 166, 370, 146, 80));
    VERIFIER(egal(deux.soleil, 12, 458, 300, 130));
    VERIFIER(deux.soleil.h == une.soleil.h - PAS_RANGEE);
    VERIFIER(egal(deux.heures, une.heures.x, une.heures.y, une.heures.w, une.heures.h));
    VERIFIER(egal(deux.jours, une.jours.x, une.jours.y, une.jours.w, une.jours.h));
    VERIFIER(deux.decalage == 0); // en paysage l'heure et la météo ne bougent pas
    // Plus de deux rangées : deux.
    VERIFIER(disposer(1024, 600, 3).rangees == 2 && disposer(1024, 600, -1).rangees == 0);
    return 0;
}

// ---- les autres tailles : l'échelle, et la place en plus aux frises ------------------------------------------------------------

constexpr int le_tab5_est_l_esquisse_a_l_echelle() {
    const Disposition d = disposer(1280, 720, false);
    VERIFIER(d.k_pm == 1200); // min(1280 / 1024, 720 / 600)
    VERIFIER(egal(d.carte, 14, 14, 360, 236));
    VERIFIER(d.heures.x + d.heures.w == 1280 - 14); // la marge de droite est de 12 unités
    VERIFIER(d.jours.y + d.jours.h == 720 - 14);
    VERIFIER(d.n_heures == 7); // une colonne de plus qu'à la 7B : la place en plus va à la frise
    VERIFIER(px(52, d.k_pm) == 62);
    return 0;
}

constexpr int les_deux_portraits() {
    const Disposition grand = disposer(720, 1280, false);
    VERIFIER(grand.portrait);
    VERIFIER(grand.k_pm == 1200); // min(720 / 600, 1280 / 1024)
    VERIFIER(egal(grand.carte, 14, 14, 692, 168));
    VERIFIER(grand.n_heures == 5);
    VERIFIER(grand.jours.y + grand.jours.h == 1280 - 14);
    const Disposition petit = disposer(600, 1024, false);
    VERIFIER(petit.k_pm == 1000);
    VERIFIER(egal(petit.carte, 12, 12, 576, 140));
    VERIFIER(egal(petit.pastilles, 48, 20, 530, 26)); // la ligne du lieu
    VERIFIER(egal(petit.tuiles[T_VENT], 12, 160, 284, 72));
    VERIFIER(egal(petit.tuiles[T_PRESSION], 304, 160, 284, 72));
    VERIFIER(egal(petit.tuiles[T_NUAGES], 304, 240, 284, 72));
    VERIFIER(egal(petit.soleil, 12, 320, 576, 110));
    VERIFIER(egal(petit.heures, 12, 438, 576, 276));
    VERIFIER(
        egal(petit.colonne, 12, 438, 165, 276)); // sept colonnes de 82 unités : deux pour « maintenant », cinq heures
    VERIFIER(egal(petit.frise, 177, 438, 411, 276));
    VERIFIER(petit.n_heures == 5);
    VERIFIER(egal(petit.legende, 12, 722, 576, 18));
    VERIFIER(egal(petit.jours, 12, 740, 576, 272));
    // En portrait la rangée des pastilles ne change rien (elles sont sur la ligne du lieu).
    const Disposition avec = disposer(600, 1024, true);
    VERIFIER(egal(avec.soleil, 12, 320, 576, 110));
    VERIFIER(egal(avec.carte, 12, 12, 576, 140));
    // 720 x 1280 est plus haut que 600 x 1024 à l'échelle : les jours prennent la hauteur en plus (en unités).
    VERIFIER(grand.jours.h * 1000 / grand.k_pm > petit.jours.h);
    return 0;
}

// En portrait la deuxième rangée est sous la ligne du lieu : l'heure et la météo descendent de 32 unités, et tout ce qui suit ; les
// sept jours rétrécissent d'autant.
constexpr int la_deuxieme_rangee_du_portrait_est_sous_le_lieu() {
    const Disposition une = disposer(600, 1024, 1);
    const Disposition deux = disposer(600, 1024, 2);
    VERIFIER(egal(deux.rangee[0], 48, 20, 530, 26)); // la ligne du lieu
    VERIFIER(egal(deux.rangee[1], 48, 52, 530, 26));
    VERIFIER(egal(deux.carte, 12, 12, 576, 172));
    VERIFIER(deux.decalage == 32 && une.decalage == 0);
    VERIFIER(egal(deux.tuiles[T_VENT], 12, 192, 284, 72));
    VERIFIER(egal(deux.soleil, 12, 352, 576, 110));
    VERIFIER(egal(deux.heures, 12, 470, 576, 276));
    VERIFIER(egal(deux.frise, 177, 470, 411, 276));
    VERIFIER(egal(deux.legende, 12, 754, 576, 18));
    VERIFIER(egal(deux.jours, 12, 772, 576, 240));
    VERIFIER(deux.jours.h == une.jours.h - PAS_RANGEE);
    // Au Tab5 en portrait, à l'échelle.
    const Disposition grand = disposer(720, 1280, 2);
    VERIFIER(grand.decalage == px(PAS_RANGEE, grand.k_pm));
    return 0;
}

constexpr int rien_ne_se_recouvre_et_tout_tient_dans_l_ecran() {
    constexpr int tailles[4][2] = {{1024, 600}, {1280, 720}, {720, 1280}, {600, 1024}};
    for (const auto &t : tailles) {
        for (const int n : {0, 1, 2}) {
            const Disposition d = disposer(t[0], t[1], n);
            const Rect cartes[] = {d.carte,
                                   d.tuiles[T_VENT],
                                   d.tuiles[T_PRESSION],
                                   d.tuiles[T_HUMIDITE],
                                   d.tuiles[T_NUAGES],
                                   d.soleil,
                                   d.heures,
                                   d.legende,
                                   d.jours};
            for (int i = 0; i < 9; ++i) {
                VERIFIER(dans_l_ecran(cartes[i], t[0], t[1]));
                for (int j = i + 1; j < 9; ++j) {
                    VERIFIER(!se_touchent(cartes[i], cartes[j]));
                }
            }
            VERIFIER(contient(d.heures, d.colonne));
            VERIFIER(contient(d.heures, d.frise));
            VERIFIER(!se_touchent(d.colonne, d.frise));
            // La case « maintenant » touche la frise, sans trou : la courbe des températures passe de l'une à l'autre. Elle a la
            // largeur de COLONNES_MAINTENANT heures de la frise (au pixel près de chacune).
            VERIFIER(d.colonne.x + d.colonne.w == d.frise.x && d.colonne.y == d.frise.y && d.colonne.h == d.frise.h);
            const int ecart = d.colonne.w * d.n_heures - d.frise.w * COLONNES_MAINTENANT;
            VERIFIER(ecart <= d.n_heures + COLONNES_MAINTENANT && -ecart <= d.n_heures + COLONNES_MAINTENANT);
            // Les heures ont leur hauteur ; la légende est entre elles et les jours, qu'elle touche.
            VERIFIER(d.heures.h * 1000 / d.k_pm >= HAUTEUR_HEURES - 1 && d.heures.h * 1000 / d.k_pm <= HAUTEUR_HEURES);
            VERIFIER(d.legende.y > d.heures.y + d.heures.h && d.legende.y + d.legende.h == d.jours.y);
            VERIFIER(d.legende.x == d.heures.x && d.legende.w == d.heures.w && d.jours.w == d.heures.w);
            VERIFIER(contient(d.bloc_tuiles, d.tuiles[T_VENT]) && contient(d.bloc_tuiles, d.tuiles[T_NUAGES]));
            if (d.pastilles.w > 0) {
                VERIFIER(contient(d.carte, d.pastilles));
            }
            VERIFIER(d.rangees == n);
            for (int r = 0; r < n; ++r) {
                VERIFIER(contient(d.pastilles, d.rangee[r]));
                // Une rangée sous la météo (paysage) ou dans la ligne du lieu et celle d'en dessous (portrait), jamais sur l'heure.
                const int haut_corps = d.carte.y + px(d.portrait ? 36 : 196, d.k_pm) + d.decalage;
                VERIFIER(d.portrait ? d.rangee[r].y + d.rangee[r].h <= haut_corps : d.rangee[r].y >= haut_corps);
            }
            VERIFIER(n < 2 || !se_touchent(d.rangee[0], d.rangee[1]));
            // Une colonne d'heure garde au moins 46 unités (la valeur du vent et l'heure y tiennent).
            VERIFIER(d.frise.w * 1000 / d.k_pm / d.n_heures >= 46);
        }
    }
    return 0;
}

// ---- le rangement des pastilles (accueil_b::ranger) ----------------------------------------------------------------------------
//
// Largeurs mesurées sur le banc à la 7B (pixels = unités), police `petit` et marges comprises : mode « Auto · Météo » 106,
// « Auto en pause » 90, « Record de chaleur battu » 178, « Données de 09:47 · périmées » 217 (« Données périmées » 144),
// « Exemple » 76. Une rangée de paysage fait 280 ; écart 6 ; plancher d'une pastille coupée 44 (deux lettres et « … »).

constexpr int PAYSAGE[MAX_RANGEES] = {280, 280};
constexpr int ECART = 6;
constexpr int PLANCHER = 44;

constexpr Mesures mesures(int mode, int pause, int normale, int perimee, int courte, int exemple) {
    Mesures m;
    m.w[P_MODE] = mode;
    m.w[P_PAUSE] = pause;
    m.w[P_NORMALE] = normale;
    m.w[P_PERIMEE] = perimee;
    m.perimee_courte = courte;
    m.w[P_EXEMPLE] = exemple;
    return m;
}

constexpr int rien_a_dire_aucune_rangee() {
    const Rangement r = ranger(Mesures{}, PAYSAGE, ECART, PLANCHER, 2);
    VERIFIER(r.rangees == 0);
    return 0;
}

constexpr int ce_qui_tient_reste_sur_une_ligne() {
    // Le cas courant : « Auto · Météo » et « +1,0° sur la normale ».
    const Rangement r = ranger(mesures(106, 0, 150, 0, 0, 0), PAYSAGE, ECART, PLANCHER, 2);
    VERIFIER(r.rangees == 1);
    VERIFIER(r.rangee[P_MODE] == 0 && r.rangee[P_NORMALE] == 0);
    VERIFIER(r.w[P_MODE] == 106 && r.w[P_NORMALE] == 150 && r.coupe == 0 && r.deborde == 0);
    // La forme courte des données périmées évite la deuxième rangée : une ligne, rien de coupé.
    const Rangement c = ranger(mesures(106, 0, 0, 217, 144, 0), PAYSAGE, ECART, PLANCHER, 2);
    VERIFIER(c.rangees == 1 && c.courte && c.w[P_PERIMEE] == 144 && c.coupe == 0);
    return 0;
}

constexpr int ce_qui_ne_tient_pas_passe_a_la_ligne() {
    // « Auto · Météo » et « Record de chaleur battu » : 290 pour 280. Deux rangées plutôt qu'une coupée.
    const Rangement r = ranger(mesures(106, 0, 178, 0, 0, 0), PAYSAGE, ECART, PLANCHER, 2);
    VERIFIER(r.rangees == 2);
    VERIFIER(r.rangee[P_MODE] == 0 && r.rangee[P_NORMALE] == 1);
    VERIFIER(r.w[P_MODE] == 106 && r.w[P_NORMALE] == 178 && r.coupe == 0);
    // « Exemple » reste en haut à droite : une seule pastille descend.
    const Rangement e = ranger(mesures(106, 0, 178, 0, 0, 76), PAYSAGE, ECART, PLANCHER, 2);
    VERIFIER(e.rangees == 2 && e.rangee[P_NORMALE] == 1 && e.rangee[P_EXEMPLE] == 0 && e.coupe == 0);
    // À place égale, c'est la dernière qui descend : le mode et la normale en haut, « Exemple » dessous.
    constexpr int etroit[MAX_RANGEES] = {220, 220};
    const Rangement d = ranger(mesures(100, 0, 100, 0, 0, 100), etroit, ECART, PLANCHER, 2);
    VERIFIER(d.rangees == 2 && d.rangee[P_NORMALE] == 0 && d.rangee[P_EXEMPLE] == 1);
    // Une seule pastille descend quand c'est possible, même si en descendre deux, plus loin dans l'ordre, suffirait aussi.
    const Rangement u = ranger(mesures(100, 0, 150, 80, 0, 80), PAYSAGE, ECART, PLANCHER, 2);
    VERIFIER(u.rangees == 2 && u.rangee[P_NORMALE] == 1 && u.rangee[P_PERIMEE] == 0 && u.rangee[P_EXEMPLE] == 0);
    return 0;
}

constexpr int le_pire_cas_sur_deux_rangees() {
    // Le pire cas en français (mode en pause, record, « Exemple », données périmées) : 618 pixels pour deux rangées de 280. En haut le
    // mode, « Auto en pause » et « Exemple » ; dessous la normale et « Données périmées ». Il reste 52 pixels à couper : 4 au mode,
    // 48 à la normale (deux rangées ne suffisent pas ; le dire plutôt que réduire la police).
    const Rangement r = ranger(mesures(106, 90, 178, 217, 144, 76), PAYSAGE, ECART, PLANCHER, 2);
    VERIFIER(r.rangees == 2);
    VERIFIER(r.rangee[P_MODE] == 0 && r.rangee[P_PAUSE] == 0 && r.rangee[P_EXEMPLE] == 0);
    VERIFIER(r.rangee[P_NORMALE] == 1 && r.rangee[P_PERIMEE] == 1);
    VERIFIER(r.courte);
    VERIFIER(r.w[P_MODE] == 102 && r.w[P_PAUSE] == 90 && r.w[P_EXEMPLE] == 76);
    VERIFIER(r.w[P_NORMALE] == 130 && r.w[P_PERIMEE] == 144);
    VERIFIER(r.coupe == 52 && r.deborde == 0);
    // En allemand : 12 pixels coupés à la normale. En italien : rien.
    const Rangement de = ranger(mesures(108, 85, 172, 194, 114, 74), PAYSAGE, ECART, PLANCHER, 2);
    VERIFIER(de.rangees == 2 && de.courte && de.coupe == 12 && de.w[P_MODE] == 108 && de.w[P_NORMALE] == 160);
    const Rangement it = ranger(mesures(106, 85, 158, 184, 95, 77), PAYSAGE, ECART, PLANCHER, 2);
    VERIFIER(it.rangees == 2 && it.coupe == 0);
    // En portrait la deuxième rangée est plus large que la première (la ville précède la première) : tout tient, forme longue.
    constexpr int portrait[MAX_RANGEES] = {382, 530};
    const Rangement p = ranger(mesures(106, 90, 178, 217, 144, 76), portrait, ECART, PLANCHER, 2);
    VERIFIER(p.rangees == 2 && !p.courte && p.coupe == 0 && p.deborde == 0);
    VERIFIER(p.rangee[P_EXEMPLE] == 0 && p.rangee[P_NORMALE] == 1 && p.rangee[P_PERIMEE] == 1);
    return 0;
}

constexpr int une_seule_rangee_coupe_comme_avant() {
    // Sur une rangée (la mise en page n'en a qu'une) : forme courte, puis le mode et la normale jusqu'au plancher, puis les données
    // périmées ; « Auto en pause » et « Exemple » ne sont jamais coupés ; il déborde encore 42 pixels.
    const Rangement r = ranger(mesures(106, 90, 178, 217, 144, 76), PAYSAGE, ECART, PLANCHER, 1);
    VERIFIER(r.rangees == 1 && r.courte);
    VERIFIER(r.w[P_MODE] == PLANCHER && r.w[P_NORMALE] == PLANCHER && r.w[P_PERIMEE] == PLANCHER);
    VERIFIER(r.w[P_PAUSE] == 90 && r.w[P_EXEMPLE] == 76);
    VERIFIER(r.deborde == 42);
    return 0;
}

constexpr int les_colonnes_se_touchent_sans_trou() {
    const int x = 490, w = 518, n = 10;
    VERIFIER(bord_colonne(x, w, n, 0) == x);
    VERIFIER(bord_colonne(x, w, n, n) == x + w);
    for (int i = 0; i < n; ++i) {
        const int l = bord_colonne(x, w, n, i + 1) - bord_colonne(x, w, n, i);
        VERIFIER(l == 51 || l == 52);
    }
    VERIFIER(bord_colonne(x, w, 0, 3) == x);
    return 0;
}

constexpr int les_entrees_invalides_ne_donnent_rien() {
    const Disposition d = disposer(0, 600, true);
    VERIFIER(d.n_heures == 0);
    VERIFIER(d.carte.w == 0);
    const Disposition e = disposer(1024, -1, false);
    VERIFIER(e.n_heures == 0);
    VERIFIER(e.carte.w == 0 && e.jours.w == 0 && e.k_pm == Disposition{}.k_pm);
    return 0;
}

#define LISTE(X)                                                                                                       \
    X(a_la_7b_c_est_l_esquisse)                                                                                        \
    X(la_rangee_des_pastilles_prend_sa_place_sur_le_soleil)                                                            \
    X(la_deuxieme_rangee_prend_sa_place_sur_le_soleil)                                                                 \
    X(le_tab5_est_l_esquisse_a_l_echelle)                                                                              \
    X(les_deux_portraits)                                                                                              \
    X(la_deuxieme_rangee_du_portrait_est_sous_le_lieu)                                                                 \
    X(rien_ne_se_recouvre_et_tout_tient_dans_l_ecran)                                                                  \
    X(rien_a_dire_aucune_rangee)                                                                                       \
    X(ce_qui_tient_reste_sur_une_ligne)                                                                                \
    X(ce_qui_ne_tient_pas_passe_a_la_ligne)                                                                            \
    X(le_pire_cas_sur_deux_rangees)                                                                                    \
    X(une_seule_rangee_coupe_comme_avant)                                                                              \
    X(les_colonnes_se_touchent_sans_trou)                                                                              \
    X(les_entrees_invalides_ne_donnent_rien)

TESTS_A_LA_COMPILATION(LISTE)

} // namespace

int main() {
    static const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
