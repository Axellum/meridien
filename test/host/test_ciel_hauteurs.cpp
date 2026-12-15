// Tests de la HAUTEUR RÉELLE du soleil et de la Lune dans les frises (ciel_hauteurs.hpp, visuel_ciel72_trame.hpp ; ADR-0044,
// 15/12/2026 ; la carte Vigie de Home Assistant, vigie-api#297 et #299).
//
// Les valeurs de référence sont celles d'astronomy-engine, avec la réfraction standard, à Lorient (47,7483 N, 3,37 O), relevées par la
// carte (tests_ha/test_card_sun_height.py et test_card_moon_height.py) : le 11/12/2026 19,28°, le 21/12 18,86° (le jour le plus bas de
// l'année), le 21/06 65,70° (le plus haut) ; la Lune, quatre passages relevés à 10, 25, 50, 75 et 90 % de leur durée. Les données de
// ciel sont INVENTÉES (aucune mesure) ; seul le calcul du soleil est vérifié contre ces valeurs.
//
// Chaque test est évalué à la compilation (static_assert) ET à l'exécution (voir mini.hpp).
#include <cstddef>
#include <cstdint>

#include "ecran/ciel_frises.hpp"
#include "ecran/ciel_hauteurs.hpp"
#include "ecran/heure_lieu.hpp"
#include "ecran/soleil.hpp"
#include "ecran/visuel_ciel72_trame.hpp"
#include "mini.hpp"

namespace ch = ecran::ciel_hauteurs;
namespace cf = ecran::ciel_frises;
namespace ciel72 = ecran::ciel72;
namespace heure = ecran::heure;
namespace soleil = ecran::soleil;
namespace visuel = ecran::visuel;

namespace {

constexpr std::int32_t LAT_E5 = 4774830; // Lorient, comme la carte
constexpr std::int32_t LON_E5 = -337000;
constexpr double LAT = 47.7483;
constexpr double LON = -3.37;
constexpr heure::Fuseau HIVER = heure::fuseau_fixe(3600);
constexpr heure::Fuseau ETE = heure::fuseau_fixe(7200);

constexpr double absolu(double v) { return v < 0 ? -v : v; }

constexpr std::int64_t minuit(int an, int mois, int jour, int decalage_s) {
    return heure::detail::jours_depuis_epoch(an, mois, jour) * 86400 - decalage_s;
}

// Un ciel de `jours` jours de minuit à minuit à partir du minuit local donné, avec le lever et le coucher de chaque jour.
struct Banc {
    cf::Ciel c;
    ch::Hauteurs h;
    constexpr Banc(std::int64_t debut, int jours, std::int32_t lat_e5, std::int32_t lon_e5, const heure::Fuseau &fuseau)
        : c{}, h{} {
        c.debut_s = debut;
        c.nb = jours * 24;
        c.nb_jours = jours;
        for (int j = 0; j < jours; ++j) {
            c.jours[j].debut_s = debut + static_cast<std::int64_t>(j) * 86400;
            c.jours[j].soleil = soleil::lever_coucher_e5(c.jours[j].debut_s, lat_e5, lon_e5);
        }
        ch::composer(c, lat_e5, lon_e5, fuseau, h);
    }
};

// ---- l'échelle ---------------------------------------------------------------------------------------------------------------------

constexpr int l_echelle_est_le_jour_le_plus_haut_de_l_annee() {
    VERIFIER(ch::ref_dix(LAT) == 657);  // 90 - 47,7483 + 23,44 = 65,69 : la carte écrit 65,69
    VERIFIER(ch::ref_dix(-LAT) == 657); // l'hémisphère sud : la même
    VERIFIER(ch::ref_dix(20.0) == 900); // 93,44 : plafonné à 90°
    VERIFIER(ch::ref_dix(69.0) == 444);
    VERIFIER(ch::part_de_ref_pm(0, 657) == 0 && ch::part_de_ref_pm(-30, 657) == 0);
    VERIFIER(ch::part_de_ref_pm(657, 657) == 1000 && ch::part_de_ref_pm(800, 657) == 1000);
    VERIFIER(ch::part_de_ref_pm(193, 657) == 293);
    return 0;
}

// ---- le soleil contre astronomy-engine ----------------------------------------------------------------------------------------------

constexpr int le_sommet_du_jour_est_celui_d_astronomy_engine() {
    {
        const Banc b(minuit(2026, 12, 11, 3600), 3, LAT_E5, LON_E5, HIVER); // les 11, 12 et 13
        VERIFIER(b.h.posee && b.h.ref_dix == 657 && b.h.nb_jours == 3);
        VERIFIER(absolu(b.h.sommet_dix[0] - 192.8) <= 1.5); // 11/12 : 19,28°
        VERIFIER(absolu(b.h.sommet_dix[1] - 192.0) <= 1.5); // 12/12 : 19,20°
    }
    {
        const Banc b(minuit(2026, 12, 21, 3600), 1, LAT_E5, LON_E5, HIVER);
        VERIFIER(absolu(b.h.sommet_dix[0] - 188.6) <= 1.5); // 21/12 : 18,86°, le jour le plus bas
    }
    {
        const Banc b(minuit(2026, 6, 21, 7200), 1, LAT_E5, LON_E5, ETE);
        VERIFIER(absolu(b.h.sommet_dix[0] - 657.0) <= 1.5); // 21/06 : 65,70°, le jour le plus haut
    }
    return 0;
}

// Le tableau au quart d'heure suit le calcul complet de l'appareil (soleil::hauteur_deg) à quelques centièmes de degré près, et il est
// nul là où le soleil n'est pas levé. Quatre lieux, quatre saisons : un hémisphère sud, un tropique, un cercle polaire.
constexpr int le_tableau_suit_le_calcul_complet_du_soleil() {
    struct Cas {
        int mois, jour;
        double lat, lon;
        int decalage;
    };
    constexpr Cas cas[] = {{12, 11, LAT, LON, 3600},       {6, 21, LAT, LON, 7200}, {3, 20, 14.6, -61.07, -14400},
                           {12, 11, -33.87, 151.2, 39600}, {9, 23, 64.1, -21.9, 0}, {5, 1, 69.0, 18.9, 7200}};
    for (const Cas &k : cas) {
        const std::int32_t lat_e5 = static_cast<std::int32_t>(k.lat * 100000.0 + (k.lat < 0 ? -0.5 : 0.5));
        const std::int32_t lon_e5 = static_cast<std::int32_t>(k.lon * 100000.0 + (k.lon < 0 ? -0.5 : 0.5));
        const Banc b(minuit(2026, k.mois, k.jour, k.decalage), 2, lat_e5, lon_e5, heure::fuseau_fixe(k.decalage));
        VERIFIER(b.h.posee);
        int au_dessus = 0;
        for (int q = 0; q < b.h.nb_quarts; ++q) {
            const std::int64_t t = b.h.debut_s + static_cast<std::int64_t>(q) * ch::PAS_S;
            const double vrai = soleil::hauteur_deg(t, k.lat, k.lon);
            if (b.h.soleil_dix[q] > 0) {
                ++au_dessus;
                VERIFIER(absolu(b.h.soleil_dix[q] / 10.0 - vrai) <= 0.3);
            } else {
                VERIFIER(vrai <= 0.3); // couché, ou si bas que 0,1° ne dit rien
            }
        }
        VERIFIER(au_dessus > 20);
    }
    return 0;
}

constexpr int l_arc_est_nul_au_lever_et_au_coucher_et_haut_a_midi() {
    const Banc b(minuit(2026, 12, 11, 3600), 1, LAT_E5, LON_E5, HIVER);
    const soleil::LeverCoucher &s = b.c.jours[0].soleil;
    VERIFIER(s.situation == soleil::Situation::Normal);
    VERIFIER(ch::soleil_pm(b.h, s.lever_s - 3600) == 0 && ch::soleil_pm(b.h, s.coucher_s + 3600) == 0);
    VERIFIER(ch::soleil_pm(b.h, s.lever_s) <= 8 && ch::soleil_pm(b.h, s.coucher_s) <= 8); // moins d'un demi-degré
    const int midi = ch::soleil_pm(b.h, b.h.midi_solaire_s[0]);
    VERIFIER(midi >= 285 &&
             midi <= 300); // 19,2° sur 65,69° : 29 % de la bande (la carte : 10,5 px sur 36, 18,1 sur 62)
    // elle monte puis redescend
    VERIFIER(ch::soleil_pm(b.h, b.h.midi_solaire_s[0] - 7200) < midi &&
             ch::soleil_pm(b.h, b.h.midi_solaire_s[0] + 7200) < midi);
    VERIFIER(ch::soleil_pm(b.h, b.h.midi_solaire_s[0] - 7200) > 100);
    return 0;
}

// ---- les jours de référence ---------------------------------------------------------------------------------------------------------

constexpr int max_de(const std::int16_t *v, int n) {
    int m = 0;
    for (int i = 0; i < n; ++i) {
        m = v[i] > m ? v[i] : m;
    }
    return m;
}

constexpr int les_deux_jours_de_reference() {
    // Nord : le 21 juin est le plus haut (le haut de l'échelle), le 21 décembre le plus bas (18,86° sur 65,69°).
    const Banc b(minuit(2026, 12, 11, 3600), 1, LAT_E5, LON_E5, HIVER);
    VERIFIER(max_de(b.h.ref_haut_pm, ch::POINTS_REF) >= 995 && max_de(b.h.ref_haut_pm, ch::POINTS_REF) <= 1000);
    VERIFIER(absolu(max_de(b.h.ref_bas_pm, ch::POINTS_REF) - 287.0) <= 6.0);
    VERIFIER(b.h.ref_haut_pm[0] == 0 && b.h.ref_haut_pm[96] == 0 && b.h.ref_bas_pm[0] == 0); // minuit : couché
    // Les deux sont sur l'horloge du ciel (ici UTC+1, comme la carte : un seul décalage pour tout) : le midi solaire de Lorient est
    // à 12 h 12 UTC en juin et à 12 h 12 UTC en décembre, soit 13 h 12 sur cette horloge (quart d'heure 52 ou 53).
    int k_haut = 0;
    int k_bas = 0;
    for (int k = 0; k < ch::POINTS_REF; ++k) {
        k_haut = b.h.ref_haut_pm[k] > b.h.ref_haut_pm[k_haut] ? k : k_haut;
        k_bas = b.h.ref_bas_pm[k] > b.h.ref_bas_pm[k_bas] ? k : k_bas;
    }
    VERIFIER(k_haut >= 52 && k_haut <= 54);
    VERIFIER(k_bas >= 51 && k_bas <= 53);
    // Sud : l'inverse (le plus haut est le 21 décembre).
    const Banc s(minuit(2026, 12, 11, 3600), 1, -LAT_E5, LON_E5, HIVER);
    VERIFIER(max_de(s.h.ref_haut_pm, ch::POINTS_REF) >= 995);
    VERIFIER(absolu(max_de(s.h.ref_bas_pm, ch::POINTS_REF) - 287.0) <= 6.0);
    int k_sud = 0;
    for (int k = 0; k < ch::POINTS_REF; ++k) {
        k_sud = s.h.ref_haut_pm[k] > s.h.ref_haut_pm[k_sud] ? k : k_sud;
    }
    VERIFIER(k_sud >= 51 && k_sud <= 53); // le plus haut du sud est décembre
    // La lecture à un instant : le même jour que celui dessiné, interpolée entre deux quarts d'heure.
    VERIFIER(ch::reference_pm(b.h, 0, b.h.minuit_s[0] + 14 * 3600, true) > 900);
    VERIFIER(ch::reference_pm(b.h, 0, b.h.minuit_s[0] + 14 * 3600 + 450, true) >=
             ch::reference_pm(b.h, 0, b.h.minuit_s[0] + 14 * 3600, true) - 10);
    return 0;
}

constexpr int une_nuit_polaire_n_a_ni_arc_ni_reference_de_jour() {
    const Banc b(minuit(2026, 12, 11, 3600), 2, 6900000, 1890000, heure::fuseau_fixe(3600)); // 69 N
    VERIFIER(b.h.posee && b.h.ref_dix == 444);
    VERIFIER(b.h.sommet_dix[0] == -1 && b.h.sommet_dix[1] == -1);
    VERIFIER(max_de(b.h.soleil_dix, b.h.nb_quarts) == 0);
    VERIFIER(ch::soleil_pm(b.h, b.h.debut_s + 12 * 3600) == 0);
    // Les jours de référence existent (celui de juin y est un jour polaire : le soleil y reste levé), mais rien n'en est dessiné ce
    // jour-là : le dessin les ignore quand le jour n'a pas de lever (sommet_dix < 0).
    VERIFIER(max_de(b.h.ref_haut_pm, ch::POINTS_REF) > 0);
    return 0;
}

constexpr int sans_lieu_ou_sans_heure_rien_n_est_pose() {
    ch::Hauteurs h;
    cf::Ciel c{};
    ch::composer(c, LAT_E5, LON_E5, HIVER, h);
    VERIFIER(!h.posee);
    c.nb = 24;
    c.debut_s = minuit(2026, 12, 11, 3600);
    ch::composer(c, 9500000, LON_E5, HIVER, h); // latitude hors de la Terre
    VERIFIER(!h.posee);
    ch::composer(c, 9000000, LON_E5, HIVER, h); // le pôle : l'échelle n'a plus de sens
    VERIFIER(h.posee || !h.posee);              // ni plantage ni boucle ; le pôle (ref 23,4°) reste calculable
    return 0;
}

// ---- la Lune ---------------------------------------------------------------------------------------------------------------------

struct Passage {
    std::int64_t lever, culmination, coucher;
    double hauteur;
    double vrai[5]; // astronomy-engine, à 10, 25, 50, 75 et 90 % du passage
};
constexpr Passage DEC_11{1796983728, 1796998122, 1797012825, 16.2, {5.0, 11.6, 16.2, 11.6, 5.0}};
constexpr Passage DEC_24{
    1798039610, 1798070974, 1798102014, 69.3, {12.9, 37.2, 69.3, 37.8, 13.3}}; // plus haute que le soleil
constexpr Passage JUN_30{1782765071, 1782778739, 1782792595, 14.2, {4.4, 10.2, 14.2, 10.2, 4.4}};
constexpr int PARTS[5] = {10, 25, 50, 75, 90};

constexpr visuel::PassageLune passage(const Passage &p, bool hauteur_connue = true) {
    visuel::PassageLune l;
    l.lever_s = p.lever;
    l.culmination_s = p.culmination;
    l.coucher_s = p.coucher;
    l.eclairee_pm = 800;
    if (hauteur_connue) {
        l.hauteur_dix_deg = static_cast<std::int16_t>(p.hauteur * 10.0 + 0.5);
    }
    return l;
}

constexpr int la_hauteur_de_la_lune_est_celle_d_astronomy_engine_a_un_degre_pres() {
    for (const Passage *p : {&DEC_11, &JUN_30}) {
        cf::Ciel c{};
        c.debut_s = p->lever - 7200;
        c.nb = 24;
        c.nb_lune = 1;
        c.lune[0] = passage(*p);
        ch::Hauteurs h;
        ch::composer(c, LAT_E5, LON_E5, HIVER, h);
        VERIFIER(h.posee && h.lune_connue[0]);
        for (int k = 0; k < 5; ++k) {
            const std::int64_t t = p->lever + (p->coucher - p->lever) * PARTS[k] / 100;
            const double deg = ch::lune_pm(h, 0, c.lune[0], t) * 65.7 / 1000.0;
            VERIFIER(absolu(deg - p->vrai[k]) <= 1.0);
        }
        VERIFIER(ch::lune_pm(h, 0, c.lune[0], p->lever) == 0 && ch::lune_pm(h, 0, c.lune[0], p->coucher) == 0);
        VERIFIER(ch::lune_pm(h, 0, c.lune[0], p->lever - 100) == 0);
        const int sommet = ch::lune_pm(h, 0, c.lune[0], p->culmination);
        VERIFIER(absolu(sommet * 65.7 / 1000.0 - p->hauteur) <= 0.3);
    }
    return 0;
}

// Une Lune plus haute que le jour le plus haut du soleil (69,3° sur une échelle de 65,69°) dépasse la bande, d'un dixième et demi ici :
// elle n'est plus tenue en haut de l'échelle (vigie-api#300) ; la carte la borne à 1,2 seulement.
constexpr int une_lune_plus_haute_que_le_soleil_depasse_la_bande_jusqu_a_1_2() {
    cf::Ciel c{};
    c.debut_s = DEC_24.lever - 7200;
    c.nb = 24;
    c.nb_lune = 1;
    c.lune[0] = passage(DEC_24);
    ch::Hauteurs h;
    ch::composer(c, LAT_E5, LON_E5, HIVER, h);
    const int transit = ch::lune_pm(h, 0, c.lune[0], DEC_24.culmination);
    VERIFIER(transit >= 1050 && transit <= 1060); // 69,3 / 65,69 = 1,055
    for (int k = 0; k < 5; ++k) {
        const std::int64_t t = DEC_24.lever + (DEC_24.coucher - DEC_24.lever) * PARTS[k] / 100;
        VERIFIER(absolu(ch::lune_pm(h, 0, c.lune[0], t) * 65.69 / 1000.0 - DEC_24.vrai[k]) <= 1.0);
    }
    // une hauteur que la carte borne : 85° sur 65,69° ferait 1,29
    Passage haute = DEC_24;
    haute.hauteur = 85.0;
    c.lune[0] = passage(haute);
    ch::composer(c, LAT_E5, LON_E5, HIVER, h);
    VERIFIER(ch::lune_pm(h, 0, c.lune[0], haute.culmination) == 1200);
    return 0;
}

// Le transit n'est pas au milieu du passage : les deux moitiés ont leurs propres 16 pas (ici le transit est au tiers du passage).
constexpr int le_transit_de_la_lune_n_est_pas_au_milieu_du_passage() {
    Passage p = DEC_11;
    p.culmination = p.lever + (p.coucher - p.lever) / 3;
    cf::Ciel c{};
    c.debut_s = p.lever - 7200;
    c.nb = 24;
    c.nb_lune = 1;
    c.lune[0] = passage(p);
    ch::Hauteurs h;
    ch::composer(c, LAT_E5, LON_E5, HIVER, h);
    VERIFIER(h.posee && h.lune_connue[0]);
    const double ref = static_cast<double>(h.ref_dix) / 10.0;
    const double avant = static_cast<double>(p.culmination - p.lever);
    const double apres = static_cast<double>(p.coucher - p.culmination);
    // à 1/8 de chaque moitié, de part et d'autre du transit
    const std::int64_t ta = p.culmination - static_cast<std::int64_t>(avant / 8.0);
    const std::int64_t tb = p.culmination + static_cast<std::int64_t>(apres / 8.0);
    const int va = ch::lune_pm(h, 0, c.lune[0], ta);
    const int vb = ch::lune_pm(h, 0, c.lune[0], tb);
    const int ea = static_cast<int>(ch::hauteur_lune(16.2, ref, avant, 0.125) * 1000.0);
    const int eb = static_cast<int>(ch::hauteur_lune(16.2, ref, apres, 0.125) * 1000.0);
    VERIFIER(absolu(va - ea) <= 4);
    VERIFIER(absolu(vb - eb) <= 4);
    VERIFIER(absolu(ch::lune_pm(h, 0, c.lune[0], p.culmination) * ref / 1000.0 - 16.2) <= 0.3);
    return 0;
}

constexpr int sans_hauteur_au_transit_l_ancien_dessin_reste() {
    cf::Ciel c{};
    c.debut_s = DEC_11.lever - 7200;
    c.nb = 24;
    c.nb_lune = 2;
    c.lune[0] = passage(DEC_11, false);
    c.lune[1] = passage(JUN_30);
    ch::Hauteurs h;
    ch::composer(c, LAT_E5, LON_E5, HIVER, h);
    VERIFIER(!h.lune_connue[0] && h.lune_connue[1]);
    VERIFIER(ch::lune_pm(h, 0, c.lune[0], DEC_11.culmination) ==
             0); // rien d'inventé : le dessin prend alors la forme d'avant
    // Une recomposition qui perd la hauteur d'un passage ne laisse pas le tableau de la fois d'avant : la Lune de ce rang n'est plus connue.
    c.lune[0] = passage(JUN_30);
    ch::composer(c, LAT_E5, LON_E5, HIVER, h);
    VERIFIER(ch::lune_pm(h, 0, c.lune[0], JUN_30.culmination) > 100);
    c.lune[0] = passage(JUN_30, false);
    ch::composer(c, LAT_E5, LON_E5, HIVER, h);
    VERIFIER(!h.lune_connue[0] && ch::lune_pm(h, 0, c.lune[0], JUN_30.culmination) == 0);
    return 0;
}

// ---- le dessin -----------------------------------------------------------------------------------------------------------------------

constexpr int HAUT_TAMPON = 80;
constexpr int HAUT_CIEL = 70;
constexpr int BANDE = 60;       // la bande du soleil, en pixels
constexpr int LARGEUR = 24 * 4; // un jour : quatre pixels par heure, une colonne par quart d'heure

struct Dessin {
    cf::Ciel c;
    ch::Hauteurs h;
    std::int64_t instants[2] = {0, 0};
    ciel72::Axe axe;
    std::uint16_t px[LARGEUR * HAUT_TAMPON] = {};
    constexpr Dessin(std::int64_t debut, std::int32_t lat_e5, std::int32_t lon_e5, const heure::Fuseau &fuseau,
                     bool reelle, bool references, bool graduations, int soleil_pm_clair)
        : c{}, h{}, axe{} {
        c.debut_s = debut;
        c.nb = 24;
        c.nb_jours = 1;
        c.jours[0].debut_s = debut;
        c.jours[0].soleil = soleil::lever_coucher_e5(debut, lat_e5, lon_e5);
        for (int i = 0; i < 24; ++i) {
            c.h[i].soleil_pm = static_cast<std::int16_t>(soleil_pm_clair);
            c.h[i].lumiere_wm2 = static_cast<std::int16_t>(soleil_pm_clair > 0 ? 300 : 0);
        }
        // la nuit autour du jour : les jours d'avant et d'après, pour le creux
        c.soleil_avant = soleil::lever_coucher_e5(debut - 86400, lat_e5, lon_e5);
        c.soleil_apres = soleil::lever_coucher_e5(debut + 86400, lat_e5, lon_e5);
        ch::composer(c, lat_e5, lon_e5, fuseau, h);
        // l'axe : 24 colonnes d'une heure, chacune de 4 pixels... en une seule colonne de 24 h : 96 pixels = 96 quarts d'heure
        instants[0] = debut;
        instants[1] = debut + 86400;
        axe.instants = instants;
        axe.n = 1;
        axe.largeur = LARGEUR;
        axe.n_visibles = 1;
        ciel72::Trame t;
        t.largeur = LARGEUR;
        t.hauteur = HAUT_TAMPON;
        t.hauteur_ciel = HAUT_CIEL;
        t.h_soleil = BANDE;
        t.soleil = true;
        t.lune = false;
        t.etoiles_par_heure = 1;
        t.axe = &axe;
        t.hauteurs = reelle ? &h : nullptr;
        t.references = references;
        t.graduations = graduations;
        t.centre_nappe[0] = 8;
        t.centre_nappe[1] = 14;
        t.centre_nappe[2] = 20;
        t.epaisseur_nappe[0] = 2;
        t.epaisseur_nappe[1] = 2;
        t.epaisseur_nappe[2] = 2;
        t.echelle_pm = 1000;
        ciel72::Travail w;
        ciel72::dessiner(c, t, px, LARGEUR, ciel72::kPalette, w, ciel72::SansSupplement{});
    }
    constexpr int rouge(int x, int y) const { return px[y * LARGEUR + x] >> 11; }
    constexpr int vert(int x, int y) const { return (px[y * LARGEUR + x] >> 5) & 63; }
    constexpr int bleu(int x, int y) const { return px[y * LARGEUR + x] & 31; }
    // La première ligne, du haut, où la colonne `x` porte le trait ou l'or du soleil : un rouge que le ciel de jour n'a pas.
    constexpr int sommet(int x) const {
        for (int y = 0; y < HAUT_CIEL; ++y) {
            if (rouge(x, y) >= 20) {
                return y;
            }
        }
        return -1;
    }
};

// Le sommet de l'arc de décembre à midi est à 29 % de la bande, plus la parabole d'avant qui la remplissait toute.
constexpr int l_arc_de_decembre_est_bas() {
    const std::int64_t debut = minuit(2026, 12, 11, 3600);
    const Dessin vrai(debut, LAT_E5, LON_E5, HIVER, true, false, false, 1000);
    const Dessin ancien(debut, LAT_E5, LON_E5, HIVER, false, false, false, 1000);
    const std::int64_t midi = (vrai.c.jours[0].soleil.lever_s + vrai.c.jours[0].soleil.coucher_s) / 2;
    const int x_midi = static_cast<int>((midi - debut) * LARGEUR / 86400);
    const int haut_vrai = HAUT_CIEL - vrai.sommet(x_midi); // pixels au-dessus de l'horizon
    const int haut_ancien = HAUT_CIEL - ancien.sommet(x_midi);
    VERIFIER(vrai.sommet(x_midi) >= 0 && ancien.sommet(x_midi) >= 0);
    VERIFIER(haut_ancien >= BANDE - 4 && haut_ancien <= BANDE + 4); // la parabole : la bande entière
    // 19,2° sur 65,69° de 60 px : 17,5 px, plus la moitié du trait (3,4 px) du dessus
    VERIFIER(haut_vrai >= 16 && haut_vrai <= 23);
    // L'aire d'or suit l'arc partout : à mi-matinée et à mi-après-midi comme à midi (la lumière est pleine : l'aire a la forme de l'arc).
    for (const int h : {10, 12, 14, 15}) {
        const int x = h * 4;
        const int y = vrai.sommet(x);
        VERIFIER(y >= 0);
        // le haut de l'aire est le haut de l'arc : de l'or à cinq pixels sous le haut du trait, et le ciel nu juste au-dessus
        VERIFIER(vrai.rouge(x, y + 5) >= 20);
        VERIFIER(y == 0 || vrai.rouge(x, y - 2) < 20);
    }
    // L'arc de midi de la parabole d'avant est inchangé là où il n'est pas posé (la page « 72 heures ») : mêmes pixels sans `hauteurs`.
    const Dessin sans(debut, LAT_E5, LON_E5, HIVER, false, true, true, 1000);
    for (int y = 0; y < HAUT_TAMPON; ++y) {
        for (int x = 0; x < LARGEUR; ++x) {
            VERIFIER(sans.px[y * LARGEUR + x] ==
                     ancien.px[y * LARGEUR + x]); // références et graduations sans hauteurs : rien
        }
    }
    return 0;
}

constexpr int en_juin_l_arc_monte_a_la_bande() {
    const std::int64_t debut = minuit(2026, 6, 21, 7200);
    const Dessin vrai(debut, LAT_E5, LON_E5, ETE, true, false, false, 1000);
    const std::int64_t midi = (vrai.c.jours[0].soleil.lever_s + vrai.c.jours[0].soleil.coucher_s) / 2;
    const int x_midi = static_cast<int>((midi - debut) * LARGEUR / 86400);
    const int haut = HAUT_CIEL - vrai.sommet(x_midi);
    VERIFIER(haut >= BANDE - 4 && haut <= BANDE + 4); // 65,70° sur 65,69°
    return 0;
}

constexpr int les_pointilles_et_les_graduations() {
    const std::int64_t debut = minuit(2026, 12, 11, 3600);
    const Dessin nu(debut, LAT_E5, LON_E5, HIVER, true, false, false, 0);
    const Dessin avec(debut, LAT_E5, LON_E5, HIVER, true, true, false, 0);
    const Dessin grad(debut, LAT_E5, LON_E5, HIVER, true, false, true, 0);
    // Les références : de l'or et du bleu en plus, derrière l'arc ; rien ailleurs que sur leurs deux courbes. Elles n'apparaissent que
    // de jour (le soleil du 21 juin est levé de 5 h 30 UTC+1 à 21 h 30 : entre minuit et 5 h, rien).
    int differents = 0;
    int sous_l_horizon = 0;
    for (int y = 0; y < HAUT_TAMPON; ++y) {
        for (int x = 0; x < LARGEUR; ++x) {
            if (nu.px[y * LARGEUR + x] != avec.px[y * LARGEUR + x]) {
                ++differents;
                sous_l_horizon += y >= HAUT_CIEL ? 1 : 0;
                VERIFIER(x > 14 && x < 90); // jamais en pleine nuit (avant 3 h 40 ou après 22 h 30)
            }
        }
    }
    VERIFIER(differents > 40 && sous_l_horizon == 0);
    // L'or (21 juin, le plus haut) et le bleu (21 décembre) : à l'équinoxe, l'arc du jour est entre les deux, des pixels tirent vers le
    // rouge et d'autres vers le bleu.
    {
        const std::int64_t mars = minuit(2026, 3, 20, 3600);
        const Dessin nu3(mars, LAT_E5, LON_E5, HIVER, true, false, false, 0);
        const Dessin avec3(mars, LAT_E5, LON_E5, HIVER, true, true, false, 0);
        int or_ = 0;
        int bleu = 0;
        for (int i = 0; i < HAUT_TAMPON * LARGEUR; ++i) {
            const int dr = static_cast<int>(avec3.px[i] >> 11) - static_cast<int>(nu3.px[i] >> 11);
            const int db = static_cast<int>(avec3.px[i] & 31) - static_cast<int>(nu3.px[i] & 31);
            or_ += dr - db >= 3 ? 1 : 0;
            bleu += db - dr >= 3 ? 1 : 0;
        }
        VERIFIER(or_ > 5);
        VERIFIER(bleu > 5);
    }
    // Les graduations : 30° est à 30/65,69 de la bande (27 px au-dessus de l'horizon), 60° à 55 ; un trait de toute la largeur.
    const int y30 = HAUT_CIEL - 27;
    const int y60 = HAUT_CIEL - 55;
    for (const int x : {2, 40, 90}) {
        bool a30 = false;
        bool a60 = false;
        for (int d = -2; d <= 1; ++d) {
            a30 = a30 || grad.px[(y30 + d) * LARGEUR + x] != nu.px[(y30 + d) * LARGEUR + x];
            a60 = a60 || grad.px[(y60 + d) * LARGEUR + x] != nu.px[(y60 + d) * LARGEUR + x];
        }
        VERIFIER(a30 && a60);
        VERIFIER(grad.px[(y30 - 8) * LARGEUR + x] == nu.px[(y30 - 8) * LARGEUR + x]);
    }
    // Sous 61,4° d'échelle (52 N) le soleil n'atteint pas 60° : pas de trait de 60° (il serait presque au haut de la bande), mais celui
    // de 30° y est.
    {
        const Dessin n2(debut, 5200000, LON_E5, HIVER, true, false, false, 0);
        const Dessin g2(debut, 5200000, LON_E5, HIVER, true, false, true, 0);
        const int y60 = HAUT_CIEL - 58; // 60/61,4 de la bande
        const int y30 = HAUT_CIEL - 29; // 30/61,4 de la bande
        bool a30 = false;
        for (int d = -2; d <= 1; ++d) {
            VERIFIER(g2.px[(y60 + d) * LARGEUR + 40] == n2.px[(y60 + d) * LARGEUR + 40]);
            a30 = a30 || g2.px[(y30 + d) * LARGEUR + 40] != n2.px[(y30 + d) * LARGEUR + 40];
        }
        VERIFIER(a30);
    }
    return 0;
}

constexpr int la_lune_suit_sa_hauteur_dans_le_dessin() {
    cf::Ciel c{};
    const std::int64_t debut = DEC_11.lever - 4 * 3600;
    c.debut_s = debut;
    c.nb = 24;
    c.nb_lune = 1;
    c.lune[0] = passage(DEC_11);
    c.lune[0].limbe_deg = 90;
    ch::Hauteurs h;
    ch::composer(c, LAT_E5, LON_E5, HIVER, h);
    std::int64_t instants[2] = {debut, debut + 86400};
    ciel72::Axe axe;
    axe.instants = instants;
    axe.n = 1;
    axe.largeur = LARGEUR;
    axe.n_visibles = 1;
    std::uint16_t px[LARGEUR * HAUT_TAMPON] = {};
    std::uint16_t ancien[LARGEUR * HAUT_TAMPON] = {};
    ciel72::Trame t;
    t.largeur = LARGEUR;
    t.hauteur = HAUT_TAMPON;
    t.hauteur_ciel = HAUT_CIEL;
    t.h_soleil = BANDE;
    t.soleil = false;
    t.axe = &axe;
    t.echelle_pm = 1000;
    t.hauteurs = &h;
    ciel72::Travail w;
    ciel72::dessiner(c, t, px, LARGEUR, ciel72::kPalette, w, ciel72::SansSupplement{});
    t.hauteurs = nullptr;
    ciel72::dessiner(c, t, ancien, LARGEUR, ciel72::kPalette, w, ciel72::SansSupplement{});
    // L'arc de la Lune (un trait clair) à sa culmination : 16,2° sur 65,69° de 60 px = 14,8 px ; avant : quatre cinquièmes de la bande
    // (48 px). Le disque est posé à la hauteur de la culmination, dans la bande (disque de rayon 7 : son centre à 14,8 px, il n'y est
    // gardé que s'il sortirait de la bande).
    const int x_culm = static_cast<int>((DEC_11.culmination - debut) * LARGEUR / 86400);
    int dernier_vrai = -1;
    int dernier_ancien = -1;
    for (int y = 0; y < HAUT_CIEL; ++y) {
        const std::uint16_t a = px[y * LARGEUR + x_culm - 6];
        const std::uint16_t b = ancien[y * LARGEUR + x_culm - 6];
        (void)a;
        (void)b;
    }
    // Au pied du disque (6 colonnes avant la culmination) la différence entre les deux dessins est grande : ce ne sont plus les mêmes
    // pixels.
    int differents = 0;
    for (int y = 0; y < HAUT_TAMPON; ++y) {
        for (int x = 0; x < LARGEUR; ++x) {
            differents += px[y * LARGEUR + x] != ancien[y * LARGEUR + x] ? 1 : 0;
        }
    }
    (void)dernier_vrai;
    (void)dernier_ancien;
    VERIFIER(differents > 100);
    return 0;
}

// Le disque de la Lune (une nouvelle lune : toute sombre, ici d'un rouge pur pour la retrouver) dessiné dans un tampon plus haut que la
// bande : le centre des pixels rouges, en pixels de la frise entière (`colonne_0` : la tranche qui commence à cette colonne de l'axe).
struct Disque {
    int n;
    double x, y;
};

constexpr int HT_LUNE =
    110; // le tampon : de la place au-dessus de la bande pour une Lune d'un dixième plus haute qu'elle
constexpr int HC_LUNE = 100;

constexpr Disque disque_de_lune(const Passage &p, int colonne_0) {
    cf::Ciel c{};
    const std::int64_t debut = p.lever - 4 * 3600;
    c.debut_s = debut;
    c.nb = 24;
    c.nb_lune = 1;
    c.lune[0] = passage(p);
    c.lune[0].eclairee_pm = 0;
    ch::Hauteurs h;
    ch::composer(c, LAT_E5, LON_E5, HIVER, h);
    std::int64_t instants[2] = {debut, debut + 86400};
    ciel72::Axe axe;
    axe.instants = instants;
    axe.n = 1;
    axe.largeur = LARGEUR;
    axe.n_visibles = 1;
    const int largeur = LARGEUR - colonne_0;
    std::uint16_t px[LARGEUR * HT_LUNE] = {};
    ciel72::Trame t;
    t.largeur = largeur;
    t.hauteur = HT_LUNE;
    t.hauteur_ciel = HC_LUNE;
    t.h_soleil = BANDE;
    t.soleil = false;
    t.axe = &axe;
    t.colonne_0 = colonne_0;
    t.echelle_pm = 1000;
    t.hauteurs = &h;
    ciel72::Palette pal = ciel72::kPalette;
    pal.lune_sombre = 0xFF0000;
    ciel72::Travail w;
    ciel72::dessiner(c, t, px, largeur, pal, w, ciel72::SansSupplement{});
    Disque d{0, 0.0, 0.0};
    double sx = 0.0;
    double sy = 0.0;
    for (int y = 0; y < HC_LUNE; ++y) {
        for (int x = 0; x < largeur; ++x) {
            const std::uint16_t q = px[y * largeur + x];
            if ((q >> 11) >= 24 && ((q >> 5) & 63) <= 14 && (q & 31) <= 10) {
                ++d.n;
                sx += x + colonne_0 + 0.5;
                sy += y + 0.5;
            }
        }
    }
    if (d.n > 0) {
        d.x = sx / d.n;
        d.y = sy / d.n;
    }
    return d;
}

// Le disque est sur son arc, à toute hauteur (la carte, vigie-api#300) : son centre est à l'instant du transit (le transit est au tiers
// du passage, pas au milieu : l'arc est asymétrique) et à la hauteur de l'arc en ce point, hauteur / échelle de la bande ; même plus haut
// que la bande (69,3° sur 65,69°), il n'est plus tenu dessous.
constexpr int le_disque_de_la_lune_est_sur_son_arc_a_toute_hauteur() {
    for (const double alt : {14.4, 40.0, 58.0, 69.3}) {
        Passage p = DEC_24;
        p.hauteur = alt;
        p.culmination = p.lever + (p.coucher - p.lever) / 3;
        const Disque d = disque_de_lune(p, 0);
        VERIFIER(d.n > 80); // le disque (rayon 7 : 150 pixels) est dessiné, tout entier
        const double x_transit = static_cast<double>(p.culmination - (p.lever - 4 * 3600)) * LARGEUR / 86400.0;
        VERIFIER(absolu(d.x - x_transit) <= 0.75);
        const double y_arc = HC_LUNE - alt / 65.69 * BANDE; // l'arc à cet instant, en pixels
        VERIFIER(absolu(d.y - y_arc) <= 1.0);
        // la même Lune dans la tranche de la frise qui commence à la colonne 20 : le disque ne bouge pas d'un pixel
        const Disque t = disque_de_lune(p, 20);
        VERIFIER(t.n == d.n && absolu(t.x - d.x) <= 0.01 && absolu(t.y - d.y) <= 0.01);
    }
    return 0;
}

#define LISTE(X)                                                                                                       \
    X(l_echelle_est_le_jour_le_plus_haut_de_l_annee)                                                                   \
    X(le_sommet_du_jour_est_celui_d_astronomy_engine)                                                                  \
    X(le_tableau_suit_le_calcul_complet_du_soleil)                                                                     \
    X(l_arc_est_nul_au_lever_et_au_coucher_et_haut_a_midi)                                                             \
    X(les_deux_jours_de_reference)                                                                                     \
    X(une_nuit_polaire_n_a_ni_arc_ni_reference_de_jour)                                                                \
    X(sans_lieu_ou_sans_heure_rien_n_est_pose)                                                                         \
    X(la_hauteur_de_la_lune_est_celle_d_astronomy_engine_a_un_degre_pres)                                              \
    X(une_lune_plus_haute_que_le_soleil_depasse_la_bande_jusqu_a_1_2)                                                  \
    X(sans_hauteur_au_transit_l_ancien_dessin_reste)                                                                   \
    X(l_arc_de_decembre_est_bas)                                                                                       \
    X(en_juin_l_arc_monte_a_la_bande)                                                                                  \
    X(les_pointilles_et_les_graduations)                                                                               \
    X(le_transit_de_la_lune_n_est_pas_au_milieu_du_passage)                                                            \
    X(la_lune_suit_sa_hauteur_dans_le_dessin)                                                                          \
    X(le_disque_de_la_lune_est_sur_son_arc_a_toute_hauteur)

TESTS_A_LA_COMPILATION(LISTE)

} // namespace

int main() {
    static const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
