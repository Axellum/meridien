// Tests de la courbe unique des températures sur les jours : courbe_jours.hpp (choix d'Axel du 10/12/2026, solution 1, dessin A).
//
// Les sommets et les creux de la vraie prévision de Paris (Vigie, lue le 10/12/2026 à 10 h 49 pour la planche
// brouillons/meridien-refonte/une-courbe/) sont ceux que la fonction `tournants` de la planche (courbe.js) trouve, exécutée par Node
// sur les mêmes valeurs : en degrés (seuil 1,5) comme en dixièmes (seuil 15), elle donne les mêmes dix points. Les autres valeurs
// sont écrites à la main, les résultats attendus calculés à la main. Chaque test est évalué à la compilation ET à l'exécution.
#include <cstdint>

#include "ecran/courbe_jours.hpp"
#include "mini.hpp"

using namespace ecran::courbe_jours;
using ecran::accueil::CourbeMonotone;
using ecran::accueil::Pt;
using ecran::visuel::Previsions;
namespace soleil = ecran::soleil;

namespace {

// 10 décembre 2026, minuit à Paris (UTC+1).
constexpr std::int64_t MINUIT = 1'796'857'200;
constexpr std::int64_t H(int h, int m = 0) { return MINUIT + h * HEURE_S + m * 60; }
constexpr int X = INCONNU_DIX;

template <int N> constexpr int remplir(Heure (&h)[N], const int (&v)[N]) {
    for (int i = 0; i < N; ++i)
        h[i] = Heure{H(i), v[i]};
    return N;
}

// ---- les heures de la série ------------------------------------------------------------------------------------------------

constexpr int les_heures_viennent_de_la_serie() {
    Previsions p;
    p.serie_debut_s = H(10);
    p.nb_serie = 6;
    const int v[6] = {112, X, 115, 118, X, 119};
    for (int i = 0; i < 6; ++i)
        p.serie_temp_dix[i] = static_cast<std::int16_t>(v[i]);
    p.serie_temp_dix[6] = 50; // au-delà de la série : jamais lue
    Heure h[8] = {};
    // de l'heure en cours (10 h 49) à 16 h : les heures connues seulement, à leur instant
    int n = heures_connues(p, H(10, 49), H(16), h, 8);
    VERIFIER(n == 4);
    VERIFIER(h[0].instant_s == H(10) && h[0].temp_dix == 112);
    VERIFIER(h[1].instant_s == H(12) && h[1].temp_dix == 115);
    VERIFIER(h[2].instant_s == H(13) && h[3].instant_s == H(15) && h[3].temp_dix == 119);
    // à 11 h pile l'heure de 10 h est finie ; la fenêtre s'arrête avant 13 h ; au-delà de la série, rien
    n = heures_connues(p, H(11), H(13), h, 8);
    VERIFIER(n == 1 && h[0].instant_s == H(12));
    VERIFIER(heures_connues(p, H(10), H(40), h, 8) == 4);
    // la place manque : les premières
    VERIFIER(heures_connues(p, H(10), H(16), h, 2) == 2 && h[1].temp_dix == 115);
    VERIFIER(heures_connues(p, H(10), H(16), nullptr, 8) == 0 && heures_connues(p, H(10), H(16), h, 0) == 0);
    // sans série (une Vigie d'avant le 10/12/2026)
    Previsions vide;
    VERIFIER(heures_connues(vide, H(10), H(16), h, 8) == 0);
    return 0;
}

constexpr int la_courbe_unique_tolere_trois_heures_inconnues() {
    Heure h[12] = {};
    int n = 0;
    for (int t = 10; t < 22; ++t)
        h[n++] = Heure{H(t), 100};
    VERIFIER(heures_reliees(h, n, H(10, 49)) == 12);
    // le début : 3 heures inconnues (10, 11 et 12 h) passent, 4 non
    VERIFIER(heures_reliees(h + 3, n - 3, H(10, 49)) == 9);
    VERIFIER(heures_reliees(h + 4, n - 4, H(10, 49)) == 0);
    // un trou : 13, 14 et 15 h inconnues, la courbe passe ; 12 à 15 h, elle s'arrête à 11 h
    Heure a[12] = {};
    Heure b[12] = {};
    int na = 0;
    int nb = 0;
    for (int t = 10; t < 22; ++t) {
        if (t < 13 || t > 15)
            a[na++] = Heure{H(t), 100};
        if (t < 12 || t > 15)
            b[nb++] = Heure{H(t), 100};
    }
    VERIFIER(heures_reliees(a, na, H(10, 49)) == na);
    VERIFIER(heures_reliees(b, nb, H(10, 49)) == 2);
    // une seule heure avant le trou, moins de deux heures : rien
    const Heure c[3] = {Heure{H(10), 100}, Heure{H(15), 100}, Heure{H(16), 100}};
    VERIFIER(heures_reliees(c, 3, H(10, 49)) == 0);
    VERIFIER(heures_reliees(h, 1, H(10, 49)) == 0 && heures_reliees(nullptr, 0, H(10)) == 0);
    // la fin d'une colonne (minuits à 0, 24 et 48 h) : la dernière heure à 21 ou 20 h, la colonne est traversée (3 heures
    // manquent au plus) ; à 19 h, non
    const std::int64_t debut[3] = {H(0), H(24), H(48)};
    VERIFIER(colonnes_traversees(h, n, debut, 2) == 1);
    VERIFIER(colonnes_traversees(h, n - 1, debut, 2) == 1);
    VERIFIER(colonnes_traversees(h, n - 2, debut, 2) == 0);
    VERIFIER(colonnes_traversees(h, 1, debut, 2) == 0 && colonnes_traversees(nullptr, 0, debut, 2) == 0);
    // deux jours entiers, mais une seule colonne
    Heure l[40] = {};
    for (int t = 0; t < 40; ++t)
        l[t] = Heure{H(10 + t), 100};
    VERIFIER(colonnes_traversees(l, 40, debut, 2) == 2);
    VERIFIER(colonnes_traversees(l, 40, debut, 1) == 1);
    return 0;
}

// ---- les sommets et les creux ----------------------------------------------------------------------------------------------

template <int N, int M>
constexpr bool memes_tournants(const int (&v)[N], const Tournant (&attendu)[M], int n_max = TOURNANTS_MAX) {
    Heure h[N] = {};
    remplir(h, v);
    Tournant t[TOURNANTS_MAX] = {};
    const int n = tournants(h, N, SEUIL_TOURNANT_DIX, t, n_max);
    if (n != M)
        return false;
    for (int i = 0; i < M; ++i)
        if (t[i].indice != attendu[i].indice || t[i].sommet != attendu[i].sommet)
            return false;
    return true;
}

constexpr int un_extreme_n_est_dit_que_si_la_courbe_s_en_eloigne() {
    // monte à 12 °C, redescend à 9 °C, remonte à 11,2 °C sans redescendre de 1,5 °C : le dernier sommet n'est pas confirmé
    const int v[9] = {100, 110, 120, 105, 90, 95, 112, 111, 100};
    VERIFIER(memes_tournants(v, {Tournant{2, true}, Tournant{4, false}}));
    // le premier point n'est jamais étiqueté, même quand il est l'extrême
    const int premier[4] = {200, 180, 150, 170};
    VERIFIER(memes_tournants(premier, {Tournant{2, false}}));
    // à égalité, le premier atteint
    const int egal[4] = {100, 120, 120, 100};
    VERIFIER(memes_tournants(egal, {Tournant{1, true}}));
    // le seuil : 1,4 °C ne suffit pas, 1,5 °C oui
    const int presque[3] = {100, 114, 100};
    Heure h[3] = {};
    remplir(h, presque);
    Tournant t[4] = {};
    VERIFIER(tournants(h, 3, SEUIL_TOURNANT_DIX, t, 4) == 0);
    const int juste[3] = {100, 115, 100};
    VERIFIER(memes_tournants(juste, {Tournant{1, true}}));
    // en dents de scie : tous, puis seulement les premiers quand la place manque
    const int scie[7] = {0, 20, 0, 20, 0, 20, 0};
    VERIFIER(memes_tournants(
        scie, {Tournant{1, true}, Tournant{2, false}, Tournant{3, true}, Tournant{4, false}, Tournant{5, true}}));
    VERIFIER(memes_tournants(scie, {Tournant{1, true}, Tournant{2, false}, Tournant{3, true}}, 3));
    VERIFIER(tournants(nullptr, 7, SEUIL_TOURNANT_DIX, t, 4) == 0 && tournants(h, 1, SEUIL_TOURNANT_DIX, t, 4) == 0);
    return 0;
}

// Paris, vue le 10/12/2026 à 10 h 49 : de 10 h à +80 h heure par heure, puis toutes les 3 heures (la planche).
constexpr int PARIS_HEURE[104] = {
    10,  11,  12,  13,  14,  15,  16,  17,  18,  19,  20,  21,  22,  23,  24,  25,  26,  27,  28,  29,  30,
    31,  32,  33,  34,  35,  36,  37,  38,  39,  40,  41,  42,  43,  44,  45,  46,  47,  48,  49,  50,  51,
    52,  53,  54,  55,  56,  57,  58,  59,  60,  61,  62,  63,  64,  65,  66,  67,  68,  69,  70,  71,  72,
    73,  74,  75,  76,  77,  78,  79,  80,  82,  85,  88,  91,  94,  97,  100, 103, 106, 109, 112, 115, 118,
    121, 124, 127, 130, 133, 136, 139, 142, 145, 148, 151, 154, 157, 160, 163, 166, 169, 172, 175, 178};
constexpr int PARIS_TEMP[104] = {
    112, 114, 115, 118, 114, 115, 119, 120, 119, 114, 110, 109, 107, 104, 101, 98, 96, 97,  94,  93, 90,
    91,  93,  91,  89,  96,  96,  94,  96,  97,  96,  92,  86,  81,  76,  69,  65, 58, 54,  48,  43, 38,
    36,  27,  21,  17,  9,   11,  18,  30,  41,  51,  57,  56,  54,  55,  56,  58, 60, 62,  67,  70, 74,
    83,  94,  101, 105, 103, 103, 103, 103, 102, 115, 118, 102, 87,  76,  72,  81, 90, 112, 115, 98, 92,
    102, 101, 100, 104, 114, 113, 100, 99,  95,  87,  81,  89,  97,  87,  76,  75, 78, 83,  88,  95};

constexpr int paris(Heure (&h)[104]) {
    for (int i = 0; i < 104; ++i)
        h[i] = Heure{H(PARIS_HEURE[i]), PARIS_TEMP[i]};
    return 104;
}

constexpr int les_sommets_et_les_creux_de_paris_sont_ceux_de_la_planche() {
    Heure h[104] = {};
    paris(h);
    Tournant t[TOURNANTS_MAX] = {};
    const int n = tournants(h, 104, SEUIL_TOURNANT_DIX, t, TOURNANTS_MAX);
    // Node, courbe.js : [7, 12, sommet] [46, 0.9, creux] [73, 11.8, sommet] [77, 7.2, creux] [81, 11.5, sommet] [83, 9.2, creux]
    // [88, 11.4, sommet] [94, 8.1, creux] [96, 9.7, sommet] [99, 7.5, creux]
    const Tournant attendu[10] = {{7, true},   {46, false}, {73, true},  {77, false}, {81, true},
                                  {83, false}, {88, true},  {94, false}, {96, true},  {99, false}};
    VERIFIER(n == 10);
    for (int i = 0; i < 10; ++i)
        VERIFIER(t[i].indice == attendu[i].indice && t[i].sommet == attendu[i].sommet);
    VERIFIER(h[t[0].indice].temp_dix == 120 && h[t[1].indice].temp_dix == 9); // 12 °C jeudi à 17 h, 0,9 °C samedi à 8 h
    VERIFIER(h[t[0].indice].instant_s == H(17) && h[t[1].indice].instant_s == H(24 + 32));
    // la série relie ses 104 heures (les pas de 3 heures passent) et traverse les sept jours de la frise, pas un huitième
    VERIFIER(heures_reliees(h, 104, H(10, 49)) == 104);
    const std::int64_t debut[9] = {H(0), H(24), H(48), H(72), H(96), H(120), H(144), H(168), H(192)};
    VERIFIER(colonnes_traversees(h, 104, debut, 8) == 7);
    return 0;
}

// ---- l'échelle et les abscisses --------------------------------------------------------------------------------------------

constexpr int le_maximum_est_en_haut_et_l_amplitude_au_moins_six_degres() {
    Heure h[3] = {Heure{H(0), 112}, Heure{H(1), 90}, Heure{H(2), 130}};
    const Echelle e = echelle_de(h, 3);
    VERIFIER(e.lo_dix == 90 && e.hi_dix == 130);
    // 4 °C d'écart : l'échelle garde 6 °C depuis le maximum (130 en haut, 70 en bas)
    VERIFIER(ordonnee(e, 130, 100, 200) == 100);
    VERIFIER(ordonnee(e, 90, 100, 200) == 167); // 100 + 40 × 100 / 60 = 166,7
    VERIFIER(ordonnee(e, 70, 100, 200) == 200 && ordonnee(e, 0, 100, 200) == 200 && ordonnee(e, 140, 100, 200) == 100);
    // 10 °C d'écart : toute la hauteur
    const Echelle f{0, 100};
    VERIFIER(ordonnee(f, 50, 100, 200) == 150 && ordonnee(f, 0, 100, 200) == 200 && ordonnee(f, 100, 100, 200) == 100);
    VERIFIER(ordonnee(f, -5, 100, 200) == 200);
    Heure paris_h[104] = {};
    paris(paris_h);
    const Echelle p = echelle_de(paris_h, 104);
    VERIFIER(p.lo_dix == 9 && p.hi_dix == 120);
    return 0;
}

constexpr int l_heure_est_placee_dans_sa_colonne_meme_un_jour_de_23_heures() {
    // trois jours, le deuxième de 23 heures (passage à l'heure d'été), trois colonnes de 100 pixels
    const std::int64_t debuts[4] = {H(0), H(24), H(47), H(71)};
    const int bords[4] = {0, 100, 200, 300};
    VERIFIER(abscisse(H(0), debuts, bords, 3) == 0);
    VERIFIER(abscisse(H(12), debuts, bords, 3) == 50);
    VERIFIER(abscisse(H(17), debuts, bords, 3) == 71); // 17 / 24 × 100 = 70,8
    VERIFIER(abscisse(H(24), debuts, bords, 3) == 100);
    VERIFIER(abscisse(H(35, 30), debuts, bords, 3) == 150); // 11 h 30 sur 23 heures
    VERIFIER(abscisse(H(47), debuts, bords, 3) == 200);
    VERIFIER(abscisse(H(70), debuts, bords, 3) == 296); // 23 / 24 × 100 = 95,8
    VERIFIER(abscisse(H(71), debuts, bords, 3) == 300 && abscisse(H(90), debuts, bords, 3) == 300);
    VERIFIER(abscisse(H(-5), debuts, bords, 3) == 0);
    VERIFIER(abscisse(H(5), debuts, bords, 0) == 0 && abscisse(H(5), nullptr, bords, 3) == 0);
    return 0;
}

// ---- la courbe -------------------------------------------------------------------------------------------------------------

// Une courbe d'une heure par point est celle des frises (16 points au plus) quand elle a aussi peu de points.
constexpr int la_courbe_longue_est_la_courbe_des_frises() {
    const int y[12] = {100, 110, 120, 130, 140, 140, 130, 120, 120, 110, 100, 100};
    Pt p[12] = {};
    for (int i = 0; i < 12; ++i)
        p[i] = Pt{24 + 47 * i, y[i]};
    const CourbeMonotone courte = ecran::accueil::courbe_monotone(p, 12);
    Courbe longue;
    ecran::accueil::construire_courbe(longue, p, 12);
    VERIFIER(longue.n == 12);
    for (int x = 0; x <= 24 + 47 * 11 + 10; ++x)
        VERIFIER(longue.y_en(x) == courte.y_en(x));
    for (int i = 0; i < 12; ++i)
        VERIFIER(longue.t[i] == courte.t[i]);
    return 0;
}

// La ligne du gel est à 0 °C sur l'échelle de la courbe, au pixel près (la revue de Fable de #91). Sur 3,1 puis 2,9 °C, les points
// sont à 4 pixels l'un de l'autre, arrondis : prolonger leur droite, comme l'écran avant le 21/12/2026, posait la ligne à 162 au
// lieu de 156, 6 pixels trop bas.
constexpr int la_ligne_du_gel_est_a_zero_degre_sur_l_echelle_de_la_courbe() {
    const Echelle e{-80, 31};
    const Cadre cadre{e, 100, 300};
    Heure h[6] = {};
    const int t[6] = {31, 29, 10, -10, -50, -80};
    remplir(h, t);
    Pt p[6] = {};
    for (int i = 0; i < 6; ++i)
        p[i] = Pt{10 * i, ordonnee(e, h[i].temp_dix, 100, 300)};
    VERIFIER(p[0].y == 100 && p[1].y == 104);
    int y = -1;
    VERIFIER(ordonnee_du_gel(h, 6, p, 0, 240, cadre, y) && y == 156 && y == ordonnee(e, 0, 100, 300));
    // Seulement si la frise passe sous 0 et au-dessus : les heures hors de la frise ne comptent pas, ni les inconnues.
    y = -1;
    VERIFIER(!ordonnee_du_gel(h, 6, p, 0, 25, cadre, y) && y == -1); // 3,1, 2,9 et 1 °C : tout au-dessus
    VERIFIER(!ordonnee_du_gel(h, 6, p, 35, 240, cadre, y));          // -5 et -8 °C : tout dessous
    const int touche[6] = {31, 0, 10, 0, X, X};                      // touche 0 sans passer dessous
    remplir(h, touche);
    VERIFIER(!ordonnee_du_gel(h, 6, p, 0, 240, cadre, y));
    const int remonte[6] = {-31, 0, -10, X, X, X}; // remonte à 0 sans passer dessus
    remplir(h, remonte);
    VERIFIER(!ordonnee_du_gel(h, 6, p, 0, 240, cadre, y));
    const int inconnues[6] = {31, X, X, X, X, -10};
    remplir(h, inconnues);
    VERIFIER(ordonnee_du_gel(h, 6, p, 0, 240, cadre, y) && y == 156);
    VERIFIER(!ordonnee_du_gel(h, 5, p, 0, 240, cadre, y)); // `n` borne la lecture
    // Au-delà de POINTS_MAX heures, seules les POINTS_MAX premières comptent (la place des tableaux de l'appelant).
    Heure longue[POINTS_MAX + 1] = {};
    Pt pl[POINTS_MAX + 1] = {};
    for (int i = 0; i <= POINTS_MAX; ++i)
        longue[i] = Heure{H(i), i < POINTS_MAX ? 31 : -10};
    VERIFIER(!ordonnee_du_gel(longue, POINTS_MAX + 1, pl, 0, 240, cadre, y));
    return 0;
}

// La courbe et la ligne du gel reçoivent le même cadre : la ligne coupe la courbe là où elle vaut 0 °C. L'écran leur passe un
// seul `Cadre` (TraceJours::cadre) : il ne peut pas leur donner des bords différents, ni inverser le haut et le bas de l'une.
constexpr int la_ligne_du_gel_coupe_la_courbe_a_zero_degre() {
    Heure h[5] = {};
    const int t[5] = {40, 15, 0, -25, -60};
    remplir(h, t);
    const std::int64_t debuts[2] = {H(0), H(24)};
    const int bords[2] = {10, 250};
    const Cadre cadre{echelle_de(h, 5), 120, 260};
    Pt points[POINTS_MAX] = {};
    Courbe c;
    VERIFIER(construire_courbe(h, 5, cadre, debuts, bords, 1, points, c) == 5);
    VERIFIER(points[0].y == 120 && points[4].y == 260); // 4 °C en haut, -6 °C en bas
    int y = -1;
    VERIFIER(ordonnee_du_gel(h, 5, points, 10, 250, cadre, y) && y == points[2].y && y == 176);
    return 0;
}

// Les sept jours de Paris sur une frise de 7 colonnes de 98 pixels : la courbe passe par chaque heure et ne dépasse jamais l'intervalle
// de deux heures voisines (ni bosse ni creux inventés entre deux heures), dans la hauteur donnée.
constexpr int la_courbe_de_paris_passe_par_chaque_heure_sans_bosse() {
    Heure h[104] = {};
    paris(h);
    std::int64_t debuts[8] = {};
    int bords[8] = {};
    for (int j = 0; j <= 7; ++j) {
        debuts[j] = H(24 * j);
        bords[j] = 6 + 98 * j;
    }
    // les heures de la frise, comme heures_connues les donne : jusqu'à mercredi 22 h (la suivante, jeudi 1 h, est après la frise)
    constexpr int DANS_LA_FRISE = 100;
    VERIFIER(h[DANS_LA_FRISE - 1].instant_s < H(24 * 7) && h[DANS_LA_FRISE].instant_s >= H(24 * 7));
    const Echelle e = echelle_de(h, DANS_LA_FRISE);
    Pt points[POINTS_MAX] = {};
    Courbe c;
    const int n = construire_courbe(h, DANS_LA_FRISE, Cadre{e, 156, 218}, debuts, bords, 7, points, c);
    VERIFIER(n == DANS_LA_FRISE && c.n == DANS_LA_FRISE);
    VERIFIER(points[0].x == 6 + 41 && points[0].y == 160); // 10 h : 98 × 10 / 24 = 40,8 ; 11,2 °C : 8 × 62 / 111 = 4,5
    VERIFIER(points[7].y == 156 && points[46].y == 218);   // le sommet en haut, le creux en bas
    for (int i = 0; i < n; ++i) {
        VERIFIER(c.y_en(points[i].x) == points[i].y);
        if (i + 1 < n) {
            VERIFIER(points[i + 1].x > points[i].x);
            const int lo = points[i].y < points[i + 1].y ? points[i].y : points[i + 1].y;
            const int hi = points[i].y < points[i + 1].y ? points[i + 1].y : points[i].y;
            for (int x = points[i].x; x <= points[i + 1].x; ++x)
                VERIFIER(c.y_en(x) >= lo && c.y_en(x) <= hi);
        }
    }
    return 0;
}

// ---- les nuits -------------------------------------------------------------------------------------------------------------

constexpr int la_nuit_va_du_coucher_au_lever() {
    Intervalle n[2] = {};
    soleil::LeverCoucher lc;
    lc.lever_s = H(8, 37);
    lc.coucher_s = H(16, 53);
    VERIFIER(nuits_du_jour(H(0), H(24), lc, n) == 2);
    VERIFIER(n[0].debut_s == H(0) && n[0].fin_s == H(8, 37) && n[1].debut_s == H(16, 53) && n[1].fin_s == H(24));
    // le lever avant le début du jour local ou le coucher après sa fin : un seul morceau, coupé au jour
    lc.lever_s = H(-1);
    VERIFIER(nuits_du_jour(H(0), H(24), lc, n) == 1 && n[0].debut_s == H(16, 53));
    lc.lever_s = H(8, 37);
    lc.coucher_s = H(25);
    VERIFIER(nuits_du_jour(H(0), H(24), lc, n) == 1 && n[0].debut_s == H(0) && n[0].fin_s == H(8, 37));
    // nuit polaire : tout le jour ; jour polaire : rien
    soleil::LeverCoucher polaire;
    polaire.situation = soleil::Situation::NuitPolaire;
    VERIFIER(nuits_du_jour(H(0), H(24), polaire, n) == 1 && n[0].debut_s == H(0) && n[0].fin_s == H(24));
    polaire.situation = soleil::Situation::JourPolaire;
    VERIFIER(nuits_du_jour(H(0), H(24), polaire, n) == 0);
    VERIFIER(nuits_du_jour(H(0), H(0), lc, n) == 0 && nuits_du_jour(H(0), H(24), lc, nullptr) == 0);
    // le vrai soleil de Paris ce jour-là : lever vers 8 h 37, coucher vers 16 h 53 (heure de Paris)
    const soleil::LeverCoucher vrai = soleil::lever_coucher_e5(H(0), 4'885'660, 235'220);
    VERIFIER(vrai.situation == soleil::Situation::Normal);
    VERIFIER(nuits_du_jour(H(0), H(24), vrai, n) == 2);
    VERIFIER(n[0].fin_s > H(8, 30) && n[0].fin_s < H(8, 45) && n[1].debut_s > H(16, 45) && n[1].debut_s < H(17));
    return 0;
}

// ---- les étiquettes --------------------------------------------------------------------------------------------------------

constexpr int une_basse_en_travers_de_la_ligne_du_gel_passe_dessous() {
    // la ligne à 100, le chiffre de y + 4 à y + 20
    VERIFIER(haut_de_basse(Boite{0, 90, 32, 20}, 30, 100, 4) == 102);
    VERIFIER(haut_de_basse(Boite{0, 79, 32, 20}, 30, 100, 4) == 102); // la touche par le bas
    VERIFIER(haut_de_basse(Boite{0, 97, 32, 20}, 0, 100, 4) == 102);  // la touche par le haut
    VERIFIER(haut_de_basse(Boite{0, 78, 32, 20}, 60, 100, 4) == 78);  // au-dessus : reste sous son point
    VERIFIER(haut_de_basse(Boite{0, 98, 32, 20}, 0, 100, 4) == 98);   // déjà dessous
    VERIFIER(haut_de_basse(Boite{0, 90, 32, 20}, -10, 100, 4) == 90); // le gel ne bouge pas
    return 0;
}

constexpr int une_etiquette_reste_dans_la_frise_et_ne_chevauche_aucune_autre() {
    Boite b[5] = {Boite{-5, 0, 32, 20}, Boite{20, 0, 32, 20}, Boite{40, 0, 32, 20}, Boite{20, 40, 32, 20},
                  Boite{290, 0, 32, 20}};
    bool garde[5] = {};
    VERIFIER(ranger_etiquettes(b, garde, 5, 0, 300) == 4);
    VERIFIER(b[0].x == 0 && garde[0]);        // ramenée au bord gauche
    VERIFIER(!garde[1]);                      // chevauche la première
    VERIFIER(garde[2] && b[2].x == 40);       // chevauche seulement celle qui a été retirée
    VERIFIER(garde[3]);                       // au-dessous : ne chevauche rien
    VERIFIER(garde[4] && b[4].x == 300 - 32); // ramenée au bord droit
    VERIFIER(se_chevauchent(Boite{0, 0, 10, 10}, Boite{9, 9, 10, 10}));
    VERIFIER(!se_chevauchent(Boite{0, 0, 10, 10}, Boite{10, 0, 10, 10})); // bord contre bord
    return 0;
}

// ---- la série d'une frise --------------------------------------------------------------------------------------------------

// La prévision de Paris rangée comme Vigie la donne : une série d'une valeur par heure à partir de 10 h (les heures 3 h en 3 h
// au-delà de +72 h y laissent deux heures inconnues), et huit jours de minuit à minuit.
constexpr void previsions_de_paris(Previsions &p) {
    p.serie_debut_s = H(10);
    p.nb_serie = 169; // de 10 h le 10/12 à 178 h
    for (int k = 0; k < p.nb_serie; ++k)
        p.serie_temp_dix[k] = static_cast<std::int16_t>(X);
    for (int i = 0; i < 104; ++i)
        p.serie_temp_dix[PARIS_HEURE[i] - 10] = static_cast<std::int16_t>(PARIS_TEMP[i]);
    p.nb_jours = 8;
    for (int d = 0; d < 8; ++d)
        p.jours[d].date_s = H(24 * d);
}

constexpr int la_serie_d_une_frise_part_de_maintenant_et_finit_au_jour_suivant() {
    Previsions p;
    previsions_de_paris(p);
    ecran::frises::ColonneJour c[3];
    for (int j = 0; j < 3; ++j)
        c[j].date_s = H(24 * j);
    Serie s;
    preparer(s, &p, c, 3, H(10, 49), false, 0, 0);
    VERIFIER(s.n_colonnes == 3 && s.debut[0] == H(0) && s.debut[1] == H(24) && s.debut[2] == H(48));
    VERIFIER(s.debut[3] == H(72)); // le minuit du jour suivant
    // de l'heure en cours (10 h) à 71 h : 62 heures, toutes connues ; les trois colonnes sont traversées
    VERIFIER(s.n_heures == 62 && s.n_courbe == 3);
    VERIFIER(s.heures[0].instant_s == H(10) && s.heures[0].temp_dix == 112);
    VERIFIER(s.heures[61].instant_s == H(71) && s.heures[61].temp_dix == 70);
    // le sommet de 17 h (12 °C) et le creux de 56 h (0,9 °C) ; la montée de la fin n'est pas encore confirmée
    VERIFIER(s.n_tournants == 2);
    VERIFIER(s.tournant[0].indice == 7 && s.tournant[0].sommet && s.tournant[1].indice == 46 && !s.tournant[1].sommet);
    // sans lieu, aucune nuit
    VERIFIER(s.n_nuits[0] == 0 && s.n_nuits[1] == 0 && s.n_nuits[2] == 0);
    // le jour suivant de 23 heures (le changement d'heure) : la dernière colonne finit à son minuit, pas 24 h plus loin
    p.jours[3].date_s = H(71);
    preparer(s, &p, c, 3, H(10, 49), false, 0, 0);
    VERIFIER(s.debut[3] == H(71) && s.n_heures == 61);
    // sans jour suivant : 24 heures après le début de la dernière
    p.nb_jours = 3;
    preparer(s, &p, c, 3, H(10, 49), false, 0, 0);
    VERIFIER(s.debut[3] == H(72) && s.n_heures == 62);
    // la série finit à 59 h, au milieu de la troisième colonne : la courbe s'arrête à la fin de la deuxième (10 à 47 h)
    p.nb_jours = 8;
    p.nb_serie = 50;
    preparer(s, &p, c, 3, H(10, 49), false, 0, 0);
    VERIFIER(s.n_courbe == 2 && s.n_heures == 38 && s.heures[37].instant_s == H(47));
    p.nb_serie = 169;
    // sans heure sûre, la courbe partirait de minuit : la série commence 10 heures plus tard, pas de courbe unique
    preparer(s, &p, c, 3, 0, false, 0, 0);
    VERIFIER(s.n_colonnes == 3 && s.n_heures == 0 && s.n_courbe == 0 && s.n_tournants == 0);
    // sans prévisions ni colonnes : rien
    preparer(s, nullptr, c, 3, H(10, 49), false, 0, 0);
    VERIFIER(s.n_colonnes == 0 && s.n_heures == 0);
    preparer(s, &p, c, 0, H(10, 49), false, 0, 0);
    VERIFIER(s.n_colonnes == 0 && s.n_heures == 0);
    return 0;
}

constexpr int une_serie_trouee_s_arrete_au_dernier_jour_entier() {
    Previsions p;
    previsions_de_paris(p);
    for (int t = 30; t < 34; ++t)
        p.serie_temp_dix[t - 10] = static_cast<std::int16_t>(X); // demain, de 6 à 9 h : 4 heures inconnues de suite
    ecran::frises::ColonneJour c[3];
    for (int j = 0; j < 3; ++j) {
        c[j].date_s = H(24 * j);
        c[j].min_dix = 30 + j;
        c[j].max_dix = 90 + j;
    }
    Serie s;
    preparer(s, &p, c, 3, H(10, 49), true, 4'885'660, 235'220);
    // la courbe traverse aujourd'hui (10 à 23 h) ; demain et après-demain gardent leurs maximales et leurs minimales
    VERIFIER(s.n_colonnes == 3 && s.n_courbe == 1 && s.n_heures == 14 && s.heures[13].instant_s == H(23));
    // le sommet de 17 h (12 °C), que la descente du soir confirme ; rien après 23 h
    VERIFIER(s.n_tournants == 1 && s.tournant[0].indice == 7 && s.tournant[0].sommet);
    VERIFIER(s.n_nuits[0] == 2 && s.n_nuits[1] == 0 && s.n_nuits[2] == 0); // ni nuits sans la courbe
    VERIFIER(sur_la_courbe(s, 0) && !sur_la_courbe(s, 1) && !sur_la_courbe(s, 2));
    Echelle e = echelle_de_colonne(s, c[0], 0);
    VERIFIER(e.lo_dix == 104 && e.hi_dix == 120);
    e = echelle_de_colonne(s, c[1], 1);
    VERIFIER(e.lo_dix == 31 && e.hi_dix == 91);
    // 3 heures seulement : la courbe passe et traverse les trois jours
    p.serie_temp_dix[30 - 10] = 93;
    preparer(s, &p, c, 3, H(10, 49), true, 4'885'660, 235'220);
    VERIFIER(s.n_courbe == 3 && s.n_heures == 59 && s.n_nuits[1] == 2 && s.n_nuits[2] == 2);
    // le trou revient (une nouvelle réponse) : les nuits posées avant ne restent pas
    p.serie_temp_dix[30 - 10] = static_cast<std::int16_t>(X);
    preparer(s, &p, c, 3, H(10, 49), true, 4'885'660, 235'220);
    VERIFIER(s.n_courbe == 1 && s.n_nuits[0] == 2 && s.n_nuits[1] == 0 && s.n_nuits[2] == 0);
    // le trou avant la fin d'aujourd'hui (16 à 19 h) : aucune colonne traversée, la frise d'avant, au pixel
    for (int t = 16; t < 20; ++t)
        p.serie_temp_dix[t - 10] = static_cast<std::int16_t>(X);
    preparer(s, &p, c, 3, H(10, 49), true, 4'885'660, 235'220);
    VERIFIER(s.n_courbe == 0 && s.n_heures == 0 && s.n_tournants == 0);
    VERIFIER(s.n_nuits[0] == 0 && s.n_nuits[1] == 0 && s.n_nuits[2] == 0);
    VERIFIER(!sur_la_courbe(s, 0));
    e = echelle_de_colonne(s, c[0], 0);
    VERIFIER(e.lo_dix == 30 && e.hi_dix == 90);
    return 0;
}

constexpr int les_nuits_de_chaque_colonne_sont_celles_du_lieu() {
    Previsions p;
    previsions_de_paris(p);
    ecran::frises::ColonneJour c[3];
    for (int j = 0; j < 3; ++j)
        c[j].date_s = H(24 * j);
    Serie s;
    preparer(s, &p, c, 3, H(10, 49), true, 4'885'660, 235'220);
    for (int j = 0; j < 3; ++j) {
        // avant le lever (vers 8 h 37) et après le coucher (vers 16 h 53), coupées au jour de la colonne
        VERIFIER(s.n_nuits[j] == 2);
        VERIFIER(s.nuit[j][0].debut_s == H(24 * j) && s.nuit[j][1].fin_s == H(24 * j + 24));
        VERIFIER(s.nuit[j][0].fin_s > H(24 * j + 8, 30) && s.nuit[j][0].fin_s < H(24 * j + 8, 45));
        VERIFIER(s.nuit[j][1].debut_s > H(24 * j + 16, 45) && s.nuit[j][1].debut_s < H(24 * j + 17));
        // le soleil de CE jour, pas celui du premier
        const soleil::LeverCoucher lc = soleil::lever_coucher_e5(H(24 * j), 4'885'660, 235'220);
        VERIFIER(s.nuit[j][0].fin_s == lc.lever_s && s.nuit[j][1].debut_s == lc.coucher_s);
    }
    VERIFIER(s.nuit[1][0].fin_s != s.nuit[0][0].fin_s + 24 * HEURE_S ||
             s.nuit[2][0].fin_s != s.nuit[1][0].fin_s + 24 * HEURE_S);
    return 0;
}

constexpr int les_extremes_d_une_colonne_sont_ceux_de_ses_heures() {
    Previsions p;
    previsions_de_paris(p);
    ecran::frises::ColonneJour c[3];
    for (int j = 0; j < 3; ++j)
        c[j].date_s = H(24 * j);
    Serie s;
    preparer(s, &p, c, 3, H(10, 49), false, 0, 0);
    // aujourd'hui, de 10 h à 23 h ; demain ; après-demain
    Echelle e = extremes_de_colonne(s, 0);
    VERIFIER(e.lo_dix == 104 && e.hi_dix == 120);
    e = extremes_de_colonne(s, 1);
    VERIFIER(e.lo_dix == 58 && e.hi_dix == 101);
    e = extremes_de_colonne(s, 2);
    VERIFIER(e.lo_dix == 9 && e.hi_dix == 70);
    // hors des colonnes, ou sans courbe unique : inconnus
    e = extremes_de_colonne(s, 3);
    VERIFIER(e.lo_dix == X && e.hi_dix == X);
    e = extremes_de_colonne(s, -1);
    VERIFIER(e.lo_dix == X && e.hi_dix == X);
    preparer(s, &p, c, 3, 0, false, 0, 0);
    e = extremes_de_colonne(s, 0);
    VERIFIER(e.lo_dix == X && e.hi_dix == X);
    // à 22 h, une série qui commence à minuit : la courbe traverse aujourd'hui sans y passer, il garde sa maximale et sa minimale
    Previsions q;
    q.serie_debut_s = H(24);
    q.nb_serie = 30;
    for (int k = 0; k < q.nb_serie; ++k)
        q.serie_temp_dix[k] = 50;
    q.nb_jours = 3;
    for (int d = 0; d < 3; ++d)
        q.jours[d].date_s = H(24 * d);
    ecran::frises::ColonneJour d[2];
    d[0].date_s = H(0);
    d[0].min_dix = 30;
    d[0].max_dix = 80;
    d[1].date_s = H(24);
    preparer(s, &q, d, 2, H(22), false, 0, 0);
    VERIFIER(s.n_courbe == 2 && s.n_heures == 24);
    VERIFIER(!sur_la_courbe(s, 0) && sur_la_courbe(s, 1));
    e = echelle_de_colonne(s, d[0], 0);
    VERIFIER(e.lo_dix == 30 && e.hi_dix == 80);
    e = echelle_de_colonne(s, d[1], 1);
    VERIFIER(e.lo_dix == 50 && e.hi_dix == 50);
    return 0;
}

// Le plus haut et le plus bas de chaque jour (ADR-0041 ; la carte Vigie de Home Assistant, vigie-api#285) : deux étiquettes par
// colonne, à la première heure qui atteint l'extrême, le plus haut d'abord, chacune avec sa colonne.
constexpr int le_plus_haut_et_le_plus_bas_de_chaque_jour() {
    Previsions p;
    previsions_de_paris(p);
    ecran::frises::ColonneJour c[3];
    for (int j = 0; j < 3; ++j)
        c[j].date_s = H(24 * j);
    Serie s;
    preparer(s, &p, c, 3, H(10, 49), false, 0, 0);
    VERIFIER(s.n_par_jour == 6);
    const int haut[3] = {120, 101, 70};
    const int bas[3] = {104, 58, 9};
    for (int j = 0; j < 3; ++j) {
        const Tournant &a = s.par_jour[2 * j];
        const Tournant &b = s.par_jour[2 * j + 1];
        VERIFIER(a.sommet && !b.sommet && a.colonne == j && b.colonne == j);
        VERIFIER(s.heures[a.indice].temp_dix == haut[j] && s.heures[b.indice].temp_dix == bas[j]);
        for (const Tournant *t : {&a, &b}) {
            VERIFIER(s.heures[t->indice].instant_s >= s.debut[j] && s.heures[t->indice].instant_s < s.debut[j + 1]);
            for (int i = 0; i < t->indice; ++i) // la première heure qui l'atteint
                VERIFIER(s.heures[i].instant_s < s.debut[j] || s.heures[i].temp_dix != s.heures[t->indice].temp_dix);
        }
    }
    VERIFIER(s.par_jour[0].indice == 7 && s.par_jour[5].indice == 46); // 12 °C à 17 h, 0,9 °C à 56 h
    // les points tournants gardent leur rôle (la page « 14 jours ») : sans colonne
    VERIFIER(s.n_tournants == 2 && s.tournant[0].colonne == -1);
    // Une colonne plate : une seule étiquette ; une colonne sans heure : aucune ; à égalité, la première heure ; `n_max` borne.
    Serie m;
    m.n_colonnes = 3;
    m.n_courbe = 3;
    m.debut[0] = 0;
    m.debut[1] = 86400;
    m.debut[2] = 172800;
    m.debut[3] = 259200;
    m.n_heures = 5;
    m.heures[0] = Heure{0, 50};
    m.heures[1] = Heure{3600, 50};
    m.heures[2] = Heure{172800, 30};
    m.heures[3] = Heure{176400, 80};
    m.heures[4] = Heure{180000, 80};
    Tournant t[8] = {};
    VERIFIER(extremes_par_jour(m, t, 8) == 3);
    VERIFIER(t[0].indice == 0 && t[0].sommet && t[0].colonne == 0);
    VERIFIER(t[1].indice == 3 && t[1].sommet && t[1].colonne == 2);
    VERIFIER(t[2].indice == 2 && !t[2].sommet && t[2].colonne == 2);
    VERIFIER(extremes_par_jour(m, t, 2) == 2 && extremes_par_jour(m, nullptr, 8) == 0);
    m.n_courbe = 1; // seulement les colonnes que la courbe traverse
    VERIFIER(extremes_par_jour(m, t, 8) == 1);
    // sans courbe unique : aucune
    preparer(s, &p, c, 3, 0, false, 0, 0);
    VERIFIER(s.n_par_jour == 0);
    return 0;
}

// Une basse par nuit et une haute par jour, aux heures que Vigie donne (27/12/2026) : elles remplacent les extrêmes de chaque jour et
// les points tournants, dans l'ordre des heures.
constexpr int une_basse_par_nuit_et_une_haute_par_jour() {
    Previsions p;
    previsions_de_paris(p);
    ecran::frises::ColonneJour c[3];
    for (int j = 0; j < 3; ++j)
        c[j].date_s = H(24 * j);
    p.jours[0].jour_haute_s = H(15);
    p.jours[1].nuit_basse_s = H(23); // la nuit d'aujourd'hui à demain : une basse avant minuit
    p.jours[1].jour_haute_s = H(38);
    p.jours[2].nuit_basse_s = H(54);
    p.jours[2].jour_haute_s = H(62);
    Serie s;
    preparer(s, &p, c, 3, H(10, 49), false, 0, 0);
    VERIFIER(s.n_par_jour == 5 && s.n_tournants == 5);
    const std::int64_t heure[5] = {H(15), H(23), H(38), H(54), H(62)};
    const int colonne[5] = {0, 0, 1, 2, 2}; // 23 h est dans la colonne d'aujourd'hui
    for (int i = 0; i < 5; ++i) {
        VERIFIER(s.heures[s.par_jour[i].indice].instant_s == heure[i] && s.par_jour[i].colonne == colonne[i]);
        VERIFIER(s.par_jour[i].sommet == (i % 2 == 0) && s.tournant[i].indice == s.par_jour[i].indice);
    }
    // la frise commence demain : la basse de 23 h n'y est pas, celle d'avant midi la remplace ; `n_max` borne
    ecran::frises::ColonneJour demain[2] = {c[1], c[2]};
    preparer(s, &p, demain, 2, H(10, 49), false, 0, 0);
    VERIFIER(s.n_par_jour == 4 && !s.par_jour[0].sommet && s.par_jour[0].colonne == 0);
    VERIFIER(s.heures[s.par_jour[0].indice].instant_s >= H(24) && s.heures[s.par_jour[0].indice].instant_s <= H(35));
    VERIFIER(s.heures[s.par_jour[1].indice].instant_s == H(38) && s.par_jour[1].sommet);
    Tournant t[2] = {};
    VERIFIER(extremes_dits(s, p, H(10, 49), t, 1) == 1);
    // un jour à venir sans ses heures (une heure inconnue) a quand même ses deux températures ; pas ce qui reste d'aujourd'hui
    p.jours[0].jour_haute_s = p.jours[1].nuit_basse_s = p.jours[1].jour_haute_s = 0;
    preparer(s, &p, c, 3, H(10, 49), false, 0, 0);
    VERIFIER(s.n_par_jour == 4 && s.par_jour[0].colonne == 1 && !s.par_jour[0].sommet && s.par_jour[1].sommet);
    // une même heure, basse de la nuit et haute du jour : une fois, la haute ; jamais la température du moment
    p.jours[1].nuit_basse_s = p.jours[1].jour_haute_s = H(33);
    p.jours[0].jour_haute_s = H(10);
    preparer(s, &p, c, 3, H(10, 49), false, 0, 0);
    VERIFIER(s.n_par_jour == 3 && s.par_jour[0].sommet && s.heures[s.par_jour[0].indice].instant_s == H(33));
    // à 23 h 10, la basse de la nuit est l'heure en cours : pas d'autre basse à sa place demain matin
    p.jours[0].jour_haute_s = 0;
    p.jours[1].nuit_basse_s = H(23);
    p.jours[1].jour_haute_s = H(38);
    preparer(s, &p, c, 3, H(23, 10), false, 0, 0);
    VERIFIER(s.n_par_jour >= 1 && s.par_jour[0].sommet && s.heures[s.par_jour[0].indice].instant_s == H(38));
    // une Vigie qui n'en donne aucune garde les extrêmes de chaque jour (-1)
    for (int d = 0; d < p.nb_jours; ++d)
        p.jours[d].nuit_basse_s = p.jours[d].jour_haute_s = 0;
    VERIFIER(extremes_dits(s, p, H(10, 49), t, 2) == -1);
    return 0;
}

#define LISTE(X)                                                                                                       \
    X(les_heures_viennent_de_la_serie)                                                                                 \
    X(la_courbe_unique_tolere_trois_heures_inconnues)                                                                  \
    X(un_extreme_n_est_dit_que_si_la_courbe_s_en_eloigne)                                                              \
    X(les_sommets_et_les_creux_de_paris_sont_ceux_de_la_planche)                                                       \
    X(le_maximum_est_en_haut_et_l_amplitude_au_moins_six_degres)                                                       \
    X(l_heure_est_placee_dans_sa_colonne_meme_un_jour_de_23_heures)                                                    \
    X(la_courbe_longue_est_la_courbe_des_frises)                                                                       \
    X(la_ligne_du_gel_est_a_zero_degre_sur_l_echelle_de_la_courbe)                                                     \
    X(la_ligne_du_gel_coupe_la_courbe_a_zero_degre)                                                                    \
    X(la_courbe_de_paris_passe_par_chaque_heure_sans_bosse)                                                            \
    X(la_nuit_va_du_coucher_au_lever)                                                                                  \
    X(une_basse_en_travers_de_la_ligne_du_gel_passe_dessous)                                                           \
    X(une_etiquette_reste_dans_la_frise_et_ne_chevauche_aucune_autre)                                                  \
    X(la_serie_d_une_frise_part_de_maintenant_et_finit_au_jour_suivant)                                                \
    X(une_serie_trouee_s_arrete_au_dernier_jour_entier)                                                                \
    X(les_nuits_de_chaque_colonne_sont_celles_du_lieu)                                                                 \
    X(une_basse_par_nuit_et_une_haute_par_jour)                                                                        \
    X(les_extremes_d_une_colonne_sont_ceux_de_ses_heures)                                                              \
    X(le_plus_haut_et_le_plus_bas_de_chaque_jour)

TESTS_A_LA_COMPILATION(LISTE)

} // namespace

int main() {
    static const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
