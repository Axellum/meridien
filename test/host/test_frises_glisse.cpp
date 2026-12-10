// Tests du glissé des frises de l'accueil B : frises_glisse.hpp (ADR-0035) — la bande qui prolonge la frise immobile, les butées,
// l'alignement au lâcher sur la colonne la plus proche, les colonnes visibles, le geste (glissé horizontal sur une frise, ou rien ;
// appui court), le retour seul après 30 s, l'ancre quand de nouvelles données arrivent, l'échelle des températures en mouvement.
//
// Les nombres sont ceux de la 7B (frise des heures : 518 px pour 10 colonnes, celle d'avant la colonne « maintenant » de 128 unités,
// gardée pour ses calculs faits à la main ; jours : 688 px pour 7 ; accueil_b.hpp), calculés à la main. Chaque test est évalué à la
// compilation ET à l'exécution.
#include <cstdint>

#include "ecran/accueil_b.hpp"
#include "ecran/frises_glisse.hpp"
#include "mini.hpp"

using namespace ecran::glisse;

namespace {

constexpr int INCONNU = -9999;

constexpr Bande HEURES_7B = {518, 10, 72};
constexpr Bande JOURS_7B = {688, 7, 14};

// ---- la bande ----------------------------------------------------------------------------------------------------------------------

constexpr int la_bande_prolonge_la_frise_immobile() {
    // Les colonnes de la fenêtre à « maintenant » sont exactement celles de la frise immobile.
    for (const Bande &b : {HEURES_7B, JOURS_7B}) {
        for (int i = 0; i <= b.n_visibles; ++i) {
            VERIFIER(bord(b, i) == ecran::accueil_b::bord_colonne(0, b.largeur, b.n_visibles, i));
        }
        // Toute fenêtre alignée fait exactement la largeur de la frise : pas de colonne coupée au bord droit au repos.
        for (int k = 0; k + b.n_visibles <= b.n_total; ++k) {
            VERIFIER(bord(b, k + b.n_visibles) - bord(b, k) == b.largeur);
        }
    }
    VERIFIER(bord(HEURES_7B, 1) == 52); // 51,8 arrondi
    VERIFIER(bord(HEURES_7B, 2) == 104);
    VERIFIER(bord(HEURES_7B, 3) == 155); // 155,4
    VERIFIER(bord(JOURS_7B, 1) == 98);   // 98,3
    return 0;
}

constexpr int les_butees() {
    VERIFIER(colonne_max(HEURES_7B) == 62);
    VERIFIER(decalage_max(HEURES_7B) == bord(HEURES_7B, 62));
    VERIFIER(decalage_max(HEURES_7B) == 3212); // 518 × 62 / 10 = 3211,6
    VERIFIER(borner(HEURES_7B, -40) == 0);
    VERIFIER(borner(HEURES_7B, 100000) == 3212);
    VERIFIER(borner(HEURES_7B, 777) == 777);
    VERIFIER(defile(HEURES_7B));
    VERIFIER(colonne_max(JOURS_7B) == 7 && decalage_max(JOURS_7B) == 688);
    // Une source qui ne donne pas plus de colonnes que la fenêtre (le repli : 7 jours) ne défile pas.
    constexpr Bande juste = {688, 7, 7};
    constexpr Bande courte = {688, 7, 5};
    VERIFIER(!defile(juste) && decalage_max(juste) == 0 && borner(juste, 50) == 0);
    VERIFIER(!defile(courte) && decalage_max(courte) == 0);
    return 0;
}

// ---- l'alignement --------------------------------------------------------------------------------------------------------------

constexpr int l_alignement_va_a_la_colonne_la_plus_proche() {
    VERIFIER(colonne_alignee(HEURES_7B, 0) == 0);
    VERIFIER(colonne_alignee(HEURES_7B, 25) == 0); // 25 de 0, 27 de 52
    VERIFIER(colonne_alignee(HEURES_7B, 26) == 1); // à mi-chemin : la suivante
    VERIFIER(colonne_alignee(HEURES_7B, 30) == 1);
    VERIFIER(colonne_alignee(HEURES_7B, 52) == 1);
    VERIFIER(colonne_alignee(HEURES_7B, 129) == 2); // 104 + 25
    VERIFIER(colonne_alignee(HEURES_7B, 130) == 3); // 155 - 25
    VERIFIER(aligner(HEURES_7B, 130) == 155);
    VERIFIER(aligner(HEURES_7B, 30) == 52);
    // Les butées : jamais au-delà de la dernière fenêtre, ni avant « maintenant ».
    VERIFIER(colonne_alignee(HEURES_7B, 100000) == 62 && aligner(HEURES_7B, 100000) == 3212);
    VERIFIER(colonne_alignee(HEURES_7B, -300) == 0 && aligner(HEURES_7B, -300) == 0);
    VERIFIER(aligner(HEURES_7B, 3200) == 3212); // 3160 + 52 : la dernière
    VERIFIER(aligner(JOURS_7B, 343) == 295);    // 48 de 295, 50 de 393
    VERIFIER(aligner(JOURS_7B, 344) == 393);    // à mi-chemin (49 et 49) : la suivante
    // Aligné, le décalage ne bouge plus.
    for (int k = 0; k <= colonne_max(HEURES_7B); ++k) {
        VERIFIER(aligner(HEURES_7B, bord(HEURES_7B, k)) == bord(HEURES_7B, k));
    }
    return 0;
}

constexpr int colonne_gauche_et_part_du_chemin() {
    VERIFIER(colonne_gauche(HEURES_7B, 0) == 0 && fraction_pm(HEURES_7B, 0) == 0);
    VERIFIER(colonne_gauche(HEURES_7B, 51) == 0);
    VERIFIER(fraction_pm(HEURES_7B, 51) == 980); // 51 / 52
    VERIFIER(colonne_gauche(HEURES_7B, 52) == 1 && fraction_pm(HEURES_7B, 52) == 0);
    VERIFIER(colonne_gauche(HEURES_7B, 78) == 1 && fraction_pm(HEURES_7B, 78) == 500);
    // À la butée de droite : la dernière fenêtre, sans fraction.
    VERIFIER(colonne_gauche(HEURES_7B, 3212) == 62 && fraction_pm(HEURES_7B, 3212) == 0);
    VERIFIER(colonne_gauche(HEURES_7B, 9999) == 62 && fraction_pm(HEURES_7B, 9999) == 0);
    VERIFIER(colonne_gauche(HEURES_7B, -5) == 0 && fraction_pm(HEURES_7B, -5) == 0);
    return 0;
}

constexpr int les_colonnes_visibles() {
    Plage p = visibles(HEURES_7B, 0);
    VERIFIER(p.premiere == 0 && p.derniere == 9); // au repos : exactement la fenêtre
    p = visibles(HEURES_7B, 1);
    VERIFIER(p.premiere == 0 && p.derniere == 10); // un pixel de la onzième
    p = visibles(HEURES_7B, 51);
    VERIFIER(p.premiere == 0 && p.derniere == 10);
    p = visibles(HEURES_7B, 52);
    VERIFIER(p.premiere == 1 && p.derniere == 10);
    for (int k = 0; k <= colonne_max(HEURES_7B); ++k) {
        p = visibles(HEURES_7B, bord(HEURES_7B, k));
        VERIFIER(p.premiere == k && p.derniere == k + 9);
    }
    p = visibles(HEURES_7B, 100000);
    VERIFIER(p.premiere == 62 && p.derniere == 71);
    p = visibles(JOURS_7B, 98);
    VERIFIER(p.premiere == 1 && p.derniere == 7);
    p = visibles(JOURS_7B, 99);
    VERIFIER(p.premiere == 1 && p.derniere == 8);
    // Moins de colonnes que la fenêtre : toutes, sans en inventer.
    p = visibles(Bande{688, 7, 5}, 0);
    VERIFIER(p.premiere == 0 && p.derniere == 4);
    return 0;
}

// ---- le geste ------------------------------------------------------------------------------------------------------------------

constexpr int seuil_7b() { return 19; } // roue::glissement à la 7B : 24 × 0,8

constexpr int un_glisse_horizontal_fait_defiler_la_frise() {
    Doigt d = poser(Frise::Heures, 600, 100);
    VERIFIER(d.geste == Geste::Indecis && appui_court(d));
    d = bouger(d, 610, 102, seuil_7b(), 0, true); // 10 px : dans le seuil
    VERIFIER(d.geste == Geste::Indecis && appui_court(d));
    d = bouger(d, 580, 104, seuil_7b(), 104, true); // 20 px à gauche : un glissé, pris là
    VERIFIER(d.geste == Geste::Glisse && !appui_court(d));
    VERIFIER(d.x_prise == 580 && d.decalage0 == 104);
    // La frise suit le doigt depuis l'endroit où le glissé est reconnu : elle ne saute pas du seuil.
    VERIFIER(suivre(HEURES_7B, d, 580) == 104);
    VERIFIER(suivre(HEURES_7B, d, 560) == 124); // le doigt va à gauche : les heures suivantes arrivent
    VERIFIER(suivre(HEURES_7B, d, 600) == 84);
    // Les butées.
    VERIFIER(suivre(HEURES_7B, d, 900) == 0);
    VERIFIER(suivre(HEURES_7B, d, -5000) == 3212);
    // Une fois décidé, le geste ne change plus, même si le doigt part ensuite à la verticale.
    d = bouger(d, 560, 300, seuil_7b(), 124, true);
    VERIFIER(d.geste == Geste::Glisse && d.x_prise == 580 && d.decalage0 == 104);
    return 0;
}

constexpr int un_glisse_vertical_ou_ailleurs_ne_fait_rien() {
    Doigt v = bouger(poser(Frise::Jours, 500, 300), 505, 330, seuil_7b(), 0, true);
    VERIFIER(v.geste == Geste::Autre && !appui_court(v));
    // En diagonale exacte : pas assez horizontal.
    Doigt diag = bouger(poser(Frise::Jours, 500, 300), 480, 320, seuil_7b(), 0, true);
    VERIFIER(diag.geste == Geste::Autre);
    // Hors des frises (une tuile, la carte du moment) : un glissé ne fait rien de neuf.
    Doigt ailleurs = bouger(poser(Frise::Aucune, 100, 100), 50, 100, seuil_7b(), 0, true);
    VERIFIER(ailleurs.geste == Geste::Autre && !appui_court(ailleurs));
    // Une frise qui ne défile pas (toutes ses colonnes tiennent) : rien non plus.
    Doigt fixe = bouger(poser(Frise::Jours, 500, 300), 450, 300, seuil_7b(), 0, false);
    VERIFIER(fixe.geste == Geste::Autre);
    // Sans doigt, bouger ne fait rien.
    VERIFIER(bouger(Doigt{}, 0, 0, seuil_7b(), 0, true).geste == Geste::Rien);
    return 0;
}

constexpr int un_appui_court_reste_un_appui_court() {
    // Le doigt tremble dans le seuil (19 px à vol d'oiseau, 19² = 361) : c'est encore un appui court, qui ouvre la page.
    Doigt d = poser(Frise::Jours, 500, 300);
    d = bouger(d, 512, 314, seuil_7b(), 0, true); // 144 + 196 = 340
    VERIFIER(appui_court(d));
    d = bouger(d, 500 - 19, 300, seuil_7b(), 0, true); // 361 : pile au seuil
    VERIFIER(appui_court(d));
    // Un doigt qui a glissé puis est revenu à son point de départ n'ouvre rien.
    Doigt r = bouger(poser(Frise::Jours, 500, 300), 470, 300, seuil_7b(), 0, true);
    r = bouger(r, 500, 300, seuil_7b(), 30, true);
    VERIFIER(!appui_court(r));
    return 0;
}

// ---- le retour seul ------------------------------------------------------------------------------------------------------------

constexpr int le_retour_seul_apres_trente_secondes() {
    VERIFIER(RETOUR_MS == 30000);
    VERIFIER(doit_revenir(52, false, 130000, 100000));
    VERIFIER(!doit_revenir(52, false, 129999, 100000));
    VERIFIER(!doit_revenir(52, true, 200000, 100000)); // le doigt est dessus
    VERIFIER(!doit_revenir(0, false, 200000, 100000)); // déjà à « maintenant »
    // Le compteur de LVGL reboucle (49 jours) : la différence reste juste.
    constexpr std::uint32_t avant = 0xFFFFF000U;
    VERIFIER(doit_revenir(52, false, avant + 30000U, avant));
    VERIFIER(!doit_revenir(52, false, avant + 29999U, avant));
    return 0;
}

// ---- l'ancre ---------------------------------------------------------------------------------------------------------------------

constexpr std::int64_t T0 = 1796000400; // une heure ronde

struct Instants {
    std::int64_t v[72] = {};
};

constexpr Instants heures_depuis(int premiere, int n) {
    Instants r;
    for (int i = 0; i < n && i < 72; ++i) {
        r.v[i] = T0 + static_cast<std::int64_t>(premiere + i) * 3600;
    }
    return r;
}

constexpr int la_frise_deplacee_garde_sa_colonne() {
    const Instants avant = heures_depuis(0, 72);
    // Déplacée : 10 px dans la sixième heure.
    const int d = bord(HEURES_7B, 5) + 10;
    const Ancre a = ancre(HEURES_7B, d, avant.v, 72);
    VERIFIER(a.posee && a.instant == T0 + 5 * 3600 && a.reste == 10);
    // Une heure plus tard, la frise repart de l'heure suivante : la même heure est maintenant la cinquième colonne.
    const Instants apres = heures_depuis(1, 71);
    const Bande b2 = {518, 10, 71};
    VERIFIER(reancrer(b2, a, apres.v, 71) == bord(b2, 4) + 10);
    // Les mêmes colonnes : le même décalage.
    VERIFIER(reancrer(HEURES_7B, a, avant.v, 72) == d);
    return 0;
}

constexpr int sans_sa_colonne_la_frise_revient_a_maintenant() {
    const Instants avant = heures_depuis(0, 72);
    const Ancre a = ancre(HEURES_7B, bord(HEURES_7B, 2), avant.v, 72);
    VERIFIER(a.posee && a.instant == T0 + 2 * 3600 && a.reste == 0);
    // Trois heures plus tard : cette heure est passée.
    const Instants apres = heures_depuis(3, 69);
    VERIFIER(reancrer(Bande{518, 10, 69}, a, apres.v, 69) == 0);
    // À « maintenant », la frise y reste : elle suit l'heure, pas une colonne.
    const Ancre zero = ancre(HEURES_7B, 0, avant.v, 72);
    VERIFIER(!zero.posee);
    VERIFIER(reancrer(Bande{518, 10, 71}, zero, heures_depuis(1, 71).v, 71) == 0);
    return 0;
}

constexpr int l_ancre_reste_entre_les_butees() {
    // Déplacée tout au bout (les dix dernières heures), puis la source ne donne plus que 24 heures.
    const Instants avant = heures_depuis(0, 72);
    const Ancre a = ancre(HEURES_7B, bord(HEURES_7B, 20), avant.v, 72);
    VERIFIER(a.posee && a.instant == T0 + 20 * 3600);
    const Bande courte = {518, 10, 24};
    VERIFIER(reancrer(courte, a, heures_depuis(0, 24).v, 24) ==
             decalage_max(courte)); // l'heure 20 est là, mais trop loin
    VERIFIER(decalage_max(courte) == bord(courte, 14));
    return 0;
}

// ---- l'échelle des températures ----------------------------------------------------------------------------------------------------

struct Serie {
    int v[14] = {};
};

constexpr Serie serie(std::initializer_list<int> l) {
    Serie s;
    int i = 0;
    for (const int x : l) {
        s.v[i++] = x;
    }
    return s;
}

constexpr int au_repos_l_echelle_est_celle_de_la_fenetre() {
    // Quatorze jours : maximales et minimales (dixièmes de degré).
    constexpr Serie max = serie({120, 140, 160, 130, 110, 90, 100, 200, 210, 180, 150, 140, 130, 120});
    constexpr Serie min = serie({60, 70, 80, 70, 50, 30, 40, 120, 130, 110, 90, 80, 70, 60});
    Etendue e = echelle(JOURS_7B, 0, max.v, min.v, INCONNU);
    VERIFIER(e.connue && e.bas == 30 && e.haut == 160); // les sept premiers jours, les deux séries
    e = echelle(JOURS_7B, bord(JOURS_7B, 1), max.v, min.v, INCONNU);
    VERIFIER(e.bas == 30 && e.haut == 200); // jours 1 à 7
    e = echelle(JOURS_7B, decalage_max(JOURS_7B), max.v, min.v, INCONNU);
    VERIFIER(e.bas == 60 && e.haut == 210); // jours 7 à 13
    VERIFIER(etendue(max.v, min.v, 14, 7, 7, INCONNU).bas == 60);
    return 0;
}

constexpr int en_mouvement_l_echelle_passe_d_une_fenetre_a_l_autre() {
    constexpr Serie t = serie({100, 120, 140, 130, 110, 90, 80, 70, 60, 50, 300, 40, 40, 40});
    constexpr Bande b = {500, 10, 14};
    // Fenêtre 0 : colonnes 0 à 9 → 50..140 ; fenêtre 1 : colonnes 1 à 10 → 50..300.
    const Etendue e0 = echelle(b, 0, t.v, nullptr, INCONNU);
    VERIFIER(e0.bas == 50 && e0.haut == 140);
    const Etendue mi = echelle(b, 25, t.v, nullptr, INCONNU); // la moitié du chemin
    VERIFIER(mi.bas == 50 && mi.haut == 220);
    const Etendue quart = echelle(b, 12, t.v, nullptr, INCONNU); // 240 ‰
    VERIFIER(quart.haut == 140 + (300 - 140) * 240 / 1000);
    const Etendue e1 = echelle(b, 50, t.v, nullptr, INCONNU);
    VERIFIER(e1.bas == 50 && e1.haut == 300);
    // L'échelle ne saute pas : d'un pixel au suivant, elle bouge de peu.
    for (int d = 0; d < 50; ++d) {
        const Etendue a = echelle(b, d, t.v, nullptr, INCONNU);
        const Etendue c = echelle(b, d + 1, t.v, nullptr, INCONNU);
        VERIFIER(c.haut - a.haut >= 0 && c.haut - a.haut <= 4);
    }
    return 0;
}

constexpr int les_valeurs_inconnues_ne_comptent_pas() {
    constexpr Serie t =
        serie({INCONNU, 120, INCONNU, 80, INCONNU, INCONNU, INCONNU, INCONNU, INCONNU, INCONNU, 10, 0, 0, 0});
    constexpr Bande b = {500, 10, 14};
    Etendue e = echelle(b, 0, t.v, nullptr, INCONNU);
    VERIFIER(e.connue && e.bas == 80 && e.haut == 120);
    // Une fenêtre sans aucune valeur connue : l'échelle de l'autre, sans inventer de zéro.
    constexpr Serie vide = serie({INCONNU, INCONNU, INCONNU, INCONNU, INCONNU, INCONNU, INCONNU, INCONNU, INCONNU,
                                  INCONNU, INCONNU, 50, 60, 70});
    VERIFIER(!etendue(vide.v, nullptr, 14, 0, 10, INCONNU).connue);
    e = echelle(Bande{500, 10, 14}, 75, vide.v, nullptr, INCONNU); // entre les fenêtres 1 (rien) et 2 (50)
    VERIFIER(e.connue && e.bas == 50 && e.haut == 50);
    return 0;
}

constexpr int meler_arrondit_au_plus_proche() {
    const Etendue a = {true, -15, 100};
    const Etendue b = {true, -20, 201};
    Etendue m = meler(a, b, 500);
    VERIFIER(m.connue && m.bas == -18 && m.haut == 151); // -17,5 et 150,5 : au plus loin de zéro
    m = meler(a, b, 0);
    VERIFIER(m.bas == -15 && m.haut == 100);
    m = meler(a, b, 1000);
    VERIFIER(m.bas == -20 && m.haut == 201);
    VERIFIER(meler(Etendue{}, b, 300).haut == 201);
    VERIFIER(meler(a, Etendue{}, 300).haut == 100);
    VERIFIER(!meler(Etendue{}, Etendue{}, 300).connue);
    return 0;
}

// ---- le jour sous le doigt ------------------------------------------------------------------------------------------------------

// La frise des jours de l'accueil B à partir du 10/12/2026 : cinq jours visibles sur 688 px, quatorze dans la bande (ADR-0039).
constexpr int colonne_sous_suit_les_bords() {
    constexpr Bande b = {688, 5, 14};
    VERIFIER(bord(b, 1) == 138 && bord(b, 4) == 550 && bord(b, 14) == 1926);
    VERIFIER(colonne_sous(b, 0, 0) == 0);
    VERIFIER(colonne_sous(b, 0, 137) == 0);
    VERIFIER(colonne_sous(b, 0, 138) == 1); // le bord gauche d'une colonne est à elle
    VERIFIER(colonne_sous(b, 0, 549) == 3 && colonne_sous(b, 0, 550) == 4);
    VERIFIER(colonne_sous(b, 0, 687) == 4);
    // Hors de la frise : rien.
    VERIFIER(colonne_sous(b, 0, 688) == -1 && colonne_sous(b, 0, -1) == -1);
    // Glissée : le rang dans la bande, pas dans la fenêtre.
    VERIFIER(colonne_sous(b, 138, 0) == 1);
    VERIFIER(colonne_sous(b, 100, 37) == 0 && colonne_sous(b, 100, 38) == 1);
    // Au-delà de la butée, le décalage est celui de la butée : la dernière colonne au bord droit.
    VERIFIER(decalage_max(b) == 1238);
    VERIFIER(colonne_sous(b, 99999, 687) == 13 && colonne_sous(b, 99999, 0) == 9);
    // Une source qui donne moins de jours que la fenêtre : rien après le dernier.
    constexpr Bande courte = {688, 5, 3};
    VERIFIER(colonne_sous(courte, 0, 412) == 2 && colonne_sous(courte, 0, 413) == -1);
    VERIFIER(colonne_sous(Bande{}, 0, 10) == -1);
    // Le même rang que les colonnes visibles, pixel par pixel, à tout décalage.
    for (int d = 0; d <= decalage_max(b); d += 37) {
        const Plage v = visibles(b, d);
        VERIFIER(colonne_sous(b, d, 0) == v.premiere && colonne_sous(b, d, b.largeur - 1) == v.derniere);
    }
    return 0;
}

// ---- les entrées invalides -----------------------------------------------------------------------------------------------------

constexpr int les_entrees_invalides_ne_donnent_rien() {
    constexpr Bande nulle = {};
    VERIFIER(!valide(nulle) && bord(nulle, 3) == 0 && decalage_max(nulle) == 0 && !defile(nulle));
    VERIFIER(colonne_alignee(nulle, 40) == 0 && fraction_pm(nulle, 40) == 0);
    const Plage p = visibles(nulle, 0);
    VERIFIER(p.derniere < p.premiere);
    VERIFIER(!valide(Bande{-5, 10, 72}) && decalage_max(Bande{-5, 10, 72}) == 0);
    VERIFIER(!ancre(HEURES_7B, 104, nullptr, 0).posee);
    VERIFIER(reancrer(HEURES_7B, Ancre{true, T0, 0}, nullptr, 0) == 0);
    VERIFIER(!echelle(HEURES_7B, 0, nullptr, nullptr, INCONNU).connue);
    return 0;
}

#define LISTE(X)                                                                                                       \
    X(la_bande_prolonge_la_frise_immobile)                                                                             \
    X(les_butees)                                                                                                      \
    X(l_alignement_va_a_la_colonne_la_plus_proche)                                                                     \
    X(colonne_gauche_et_part_du_chemin)                                                                                \
    X(les_colonnes_visibles)                                                                                           \
    X(un_glisse_horizontal_fait_defiler_la_frise)                                                                      \
    X(un_glisse_vertical_ou_ailleurs_ne_fait_rien)                                                                     \
    X(un_appui_court_reste_un_appui_court)                                                                             \
    X(le_retour_seul_apres_trente_secondes)                                                                            \
    X(la_frise_deplacee_garde_sa_colonne)                                                                              \
    X(sans_sa_colonne_la_frise_revient_a_maintenant)                                                                   \
    X(l_ancre_reste_entre_les_butees)                                                                                  \
    X(au_repos_l_echelle_est_celle_de_la_fenetre)                                                                      \
    X(en_mouvement_l_echelle_passe_d_une_fenetre_a_l_autre)                                                            \
    X(les_valeurs_inconnues_ne_comptent_pas)                                                                           \
    X(meler_arrondit_au_plus_proche)                                                                                   \
    X(colonne_sous_suit_les_bords)                                                                                     \
    X(les_entrees_invalides_ne_donnent_rien)

TESTS_A_LA_COMPILATION(LISTE)

} // namespace

int main() {
    static const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
