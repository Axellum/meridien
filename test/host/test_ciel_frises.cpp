// Tests du ciel dessiné des frises de l'accueil B (ciel_frises.hpp, ADR-0039) et de l'axe des frises dans la trame du ciel
// (visuel_ciel72_trame.hpp : `Axe`, `colonne_0`, le tramage qui suit l'axe, le `Supplement`).
//
// Les données sont INVENTÉES (aucune mesure) : Lorient (47,75 N, 3,37 O, fuseau fixe +1 h), une série de 14 jours à partir du minuit
// local du 10 décembre 2026. La règle vérifiée est celle d'Axel (10/12/2026) : au-delà de 72 heures, nuages, lumière et pluie sont
// dessinés au grain de la source (3 h, puis 6 h), jamais comme s'ils étaient connus heure par heure.
//
// Chaque test est évalué à la compilation (static_assert) ET à l'exécution (voir mini.hpp).
#include <cstddef>
#include <cstdint>

#include "ecran/ciel_frises.hpp"
#include "ecran/frises_glisse.hpp"
#include "ecran/heure_lieu.hpp"
#include "ecran/visuel_ciel72_trame.hpp"
#include "mini.hpp"

using namespace ecran::ciel_frises;
namespace visuel = ecran::visuel;
namespace heure = ecran::heure;
namespace ciel72 = ecran::ciel72;
namespace glisse = ecran::glisse;

namespace {

constexpr std::int32_t LAT_E5 = 4775000; // Lorient
constexpr std::int32_t LON_E5 = -337000;
constexpr std::int64_t MINUIT =
    heure::detail::jours_depuis_epoch(2026, 12, 10) * 86400 - 3600; // 10/12/2026 00:00 à +1 h
constexpr heure::Fuseau FUSEAU = heure::fuseau_fixe(3600);
constexpr int SERIE = 200; // plus de 144 heures : les trois grains

// Une série de 200 heures à partir du minuit local : nuages hauts 10 %, moyens 20 %, bas 30 % sauf ce que le test change ; lumière du
// ciel clair à moitié ; pas de pluie.
struct Banc {
    visuel::Previsions p;
    Frises f;
    constexpr Banc() : p{}, f{} {
        p.version = 1;
        p.nb_serie = SERIE;
        p.serie_debut_s = MINUIT;
        for (int i = 0; i < SERIE; ++i) {
            p.serie_nuages_hauts_pct[i] = 10;
            p.serie_nuages_moyens_pct[i] = 20;
            p.serie_nuages_bas_pct[i] = 30;
            p.serie_pluie_cent_mm[i] = 0;
            p.serie_temp_dix[i] = 100;
            const std::int64_t t = MINUIT + static_cast<std::int64_t>(i) * 3600;
            const int clair = visuel::ciel_clair_wm2(ecran::soleil::hauteur_deg(t + 1800, 47.75, -3.37));
            p.serie_lumiere_wm2[i] = static_cast<std::int16_t>(clair / 2);
        }
    }
    constexpr Entrees entrees(int jours = 8) const {
        Entrees e;
        e.previsions = &p;
        e.fuseau = &FUSEAU;
        e.latitude_e5 = LAT_E5;
        e.longitude_e5 = LON_E5;
        e.debut_s = MINUIT;
        e.fin_s = MINUIT + static_cast<std::int64_t>(jours) * 86400;
        return e;
    }
    constexpr void composer_(int jours = 8) { composer(entrees(jours), f); }
};

constexpr int indice(std::int64_t t) { return static_cast<int>((t - MINUIT) / 3600); }

// ---- la composition ------------------------------------------------------------------------------------------------------------

constexpr int le_ciel_va_de_minuit_a_minuit() {
    Banc b;
    b.composer_(8);
    const Ciel &c = b.f.ciel;
    VERIFIER(c.debut_s == MINUIT && c.nb == 8 * 24);
    VERIFIER(c.nb_jours == 8);
    VERIFIER(c.jours[0].debut_s == MINUIT && c.jours[1].debut_s == MINUIT + 86400);
    VERIFIER(c.jours[3].soleil.situation == ecran::soleil::Situation::Normal);
    VERIFIER(c.h[0].heure == 0 && c.h[13].heure == 13);
    VERIFIER(c.h[5].nuage[ciel72::BAS] == 30 && c.h[5].nuage[ciel72::HAUT] == 10);
    // Un début qui n'est pas une heure ronde (fuseau à 30 minutes) : l'heure UTC d'avant.
    Entrees e = b.entrees(2);
    e.debut_s = MINUIT + 1800;
    composer(e, b.f);
    VERIFIER(b.f.ciel.debut_s == MINUIT && b.f.ciel.nb == 48);
    return 0;
}

// Le grain est celui de visuel::grain_source_h (une seule source, ADR-0037), compté depuis le début de la série.
constexpr int le_grain_suit_la_source() {
    Banc b;
    b.composer_(8);
    VERIFIER(b.f.grain[0] == 1 && b.f.grain[71] == 1 && b.f.grain[72] == 3 && b.f.grain[143] == 3);
    VERIFIER(b.f.grain[144] == 6 && b.f.grain[150] == 6);
    for (int i = 0; i < b.f.ciel.nb; ++i) {
        VERIFIER(b.f.grain[i] == visuel::grain_source_h(i));
    }
    return 0;
}

constexpr int au_dela_de_72_h_les_nuages_vont_d_une_heure_native_a_l_autre() {
    Banc b;
    // Heures natives à 3 h : 75 h (MINUIT est 23 h UTC : 75 h après est 2 h UTC… on prend des instants UTC multiples de 3 h).
    std::int64_t a0 = MINUIT + 80 * 3600;
    a0 -= ((a0 / 3600) % 3) * 3600; // une heure UTC multiple de 3, au-delà de 72 h
    const int i0 = indice(a0);
    VERIFIER(i0 >= 72 && i0 + 3 < 144);
    b.p.serie_nuages_bas_pct[i0] = 0;
    b.p.serie_nuages_bas_pct[i0 + 3] = 90;
    // Les heures entre les deux : Vigie en sert, le dessin ne les lit pas.
    b.p.serie_nuages_bas_pct[i0 + 1] = 100;
    b.p.serie_nuages_bas_pct[i0 + 2] = 5;
    b.composer_(8);
    const Ciel &c = b.f.ciel;
    VERIFIER(c.h[i0].nuage[ciel72::BAS] == 0);
    VERIFIER(c.h[i0 + 1].nuage[ciel72::BAS] == 30); // un tiers du chemin de 0 à 90
    VERIFIER(c.h[i0 + 2].nuage[ciel72::BAS] == 60);
    VERIFIER(c.h[i0 + 3].nuage[ciel72::BAS] == 90);
    // Avant 72 h, chaque heure compte.
    b.p.serie_nuages_bas_pct[10] = 77;
    b.composer_(8);
    VERIFIER(b.f.ciel.h[10].nuage[ciel72::BAS] == 77);
    return 0;
}

constexpr int la_lumiere_d_un_bloc_suit_le_ciel_clair() {
    Banc b;
    // Un bloc de 3 h en milieu de journée, au-delà de 72 h : la série donne 0, puis tout, puis 0 (des heures inventées par
    // l'interpolation) ; le dessin garde la part du bloc, appliquée au ciel clair de chaque heure.
    std::int64_t a0 = MINUIT + 4 * 86400 + 11 * 3600;
    a0 -= ((a0 / 3600) % 3) * 3600;
    const int i0 = indice(a0);
    VERIFIER(b.f.grain[0] == 0); // rien de composé encore
    int clair[3] = {};
    int somme = 0;
    for (int q = 0; q < 3; ++q) {
        clair[q] = visuel::ciel_clair_wm2(ecran::soleil::hauteur_deg(a0 + q * 3600 + 1800, 47.75, -3.37));
        somme += clair[q];
    }
    VERIFIER(clair[0] > 50 && clair[1] > 50 && clair[2] > 50);
    b.p.serie_lumiere_wm2[i0] = 0;
    b.p.serie_lumiere_wm2[i0 + 1] = static_cast<std::int16_t>(somme / 2);
    b.p.serie_lumiere_wm2[i0 + 2] = 0;
    b.composer_(8);
    const int part = (somme / 2) * 1000 / somme;
    for (int q = 0; q < 3; ++q) {
        VERIFIER(b.f.ciel.h[i0 + q].lumiere_wm2 == clair[q] * part / 1000);
        VERIFIER(b.f.ciel.h[i0 + q].soleil_pm >= 490 && b.f.ciel.h[i0 + q].soleil_pm <= 510); // la moitié du ciel clair
    }
    // Avant 72 h, la lumière de l'heure.
    VERIFIER(b.f.ciel.h[12].lumiere_wm2 == b.p.serie_lumiere_wm2[12]);
    return 0;
}

constexpr int la_pluie_au_grain_de_sa_source() {
    Banc b;
    b.p.serie_pluie_cent_mm[5] = 120; // une heure : un bloc d'une heure
    b.p.serie_pluie_cent_mm[6] = 40;
    std::int64_t a0 = MINUIT + 100 * 3600;
    a0 -= ((a0 / 3600) % 3) * 3600;
    const int i0 = indice(a0);
    b.p.serie_pluie_cent_mm[i0] = 90; // un bloc de 3 h : la moyenne
    b.p.serie_pluie_cent_mm[i0 + 1] = 30;
    b.p.serie_pluie_cent_mm[i0 + 2] = 0;
    b.composer_(8);
    const Frises &f = b.f;
    VERIFIER(f.nb_blocs == 3);
    VERIFIER(f.blocs[0].debut_s == MINUIT + 5 * 3600 && f.blocs[0].fin_s == MINUIT + 6 * 3600 &&
             f.blocs[0].cent_mm_h == 120);
    VERIFIER(f.blocs[1].debut_s == MINUIT + 6 * 3600 && f.blocs[1].cent_mm_h == 40);
    VERIFIER(f.blocs[2].debut_s == a0 && f.blocs[2].fin_s == a0 + 3 * 3600 && f.blocs[2].cent_mm_h == 40);
    // Chaque heure du bloc porte la moyenne, jamais son heure à elle.
    VERIFIER(f.ciel.h[i0].pluie_cent == 40 && f.ciel.h[i0 + 2].pluie_cent == 40);
    VERIFIER(bloc_a(f, a0 + 7000) == 2 && bloc_a(f, MINUIT + 5 * 3600) == 0 && bloc_a(f, MINUIT + 9 * 3600) == -1);
    return 0;
}

constexpr int les_previsions_riches_d_abord() {
    Banc b;
    b.p.nb_heures = 3;
    for (int i = 0; i < 3; ++i) {
        visuel::HeureFrise &h = b.p.heures[i];
        h.instant_s = MINUIT + (10 + i) * 3600;
        h.nuages_hauts_pct = 0;
        h.nuages_moyens_pct = 0;
        h.nuages_bas_pct = 99;
        h.lumiere_wm2 = 7;
        h.pluie_cent_mm = 300;
        h.temp_dix = 55;
    }
    b.composer_(2);
    const Ciel &c = b.f.ciel;
    VERIFIER(c.h[11].nuage[ciel72::BAS] == 99 && c.h[11].temp_dix == 55 && b.f.ciel.h[11].lumiere_wm2 == 7);
    VERIFIER(c.h[9].nuage[ciel72::BAS] == 30 && c.h[13].nuage[ciel72::BAS] == 30); // la série autour
    VERIFIER(b.f.nb_blocs == 3 && b.f.blocs[0].debut_s == MINUIT + 10 * 3600 && b.f.blocs[0].cent_mm_h == 300);
    return 0;
}

constexpr int une_valeur_inconnue_reste_inconnue() {
    Banc b;
    b.p.serie_nuages_moyens_pct[20] = visuel::PCT_INCONNU;
    b.p.serie_lumiere_wm2[20] = static_cast<std::int16_t>(visuel::INCONNU);
    b.p.serie_pluie_cent_mm[20] = static_cast<std::int16_t>(visuel::INCONNU_DIX);
    b.composer_(8);
    VERIFIER(b.f.ciel.h[20].nuage[ciel72::MOYEN] == -1);
    VERIFIER(b.f.ciel.h[20].lumiere_wm2 == visuel::INCONNU);
    VERIFIER(!visuel::connu(b.f.ciel.h[20].pluie_cent));
    // Une heure des prévisions riches dont l'étage moyen est inconnu : inconnu aussi, pas un ciel clair.
    b.p.nb_heures = 1;
    b.p.heures[0].instant_s = MINUIT + 5 * 3600;
    b.p.heures[0].nuages_hauts_pct = 10;
    b.p.heures[0].nuages_bas_pct = 40;
    b.composer_(8);
    VERIFIER(b.f.ciel.h[5].nuage[ciel72::MOYEN] == -1 && b.f.ciel.h[5].nuage[ciel72::BAS] == 40);
    b.p.nb_heures = 0;
    // Au-delà de la série : rien de connu, rien d'inventé.
    b.composer_(10);
    VERIFIER(b.f.ciel.nb == 240);
    VERIFIER(b.f.ciel.h[230].nuage[ciel72::BAS] == -1 && b.f.ciel.h[230].lumiere_wm2 == visuel::INCONNU);
    // Sans prévisions : un ciel vide.
    Entrees e = b.entrees(2);
    e.previsions = nullptr;
    composer(e, b.f);
    VERIFIER(b.f.ciel.nb == 0 && b.f.nb_blocs == 0);
    return 0;
}

// ---- l'axe des frises dans la trame ----------------------------------------------------------------------------------------------

// Quatre colonnes d'une heure, trois visibles sur 100 pixels : bords 0, 33, 67, 100, 133.
struct AxeBanc {
    std::int64_t inst[5] = {};
    ciel72::Axe a;
    constexpr AxeBanc() {
        for (int i = 0; i < 5; ++i) {
            inst[i] = MINUIT + (12 + i) * 3600;
        }
        a.instants = inst;
        a.n = 4;
        a.largeur = 100;
        a.n_visibles = 3;
    }
};

constexpr int l_axe_suit_les_bords_des_colonnes() {
    const AxeBanc b;
    namespace d = ciel72::detail;
    VERIFIER(d::bord_axe(b.a, 1) == 33 && d::bord_axe(b.a, 2) == 67 && d::bord_axe(b.a, 4) == 133);
    VERIFIER(d::colonne_axe(b.a, 32) == 0 && d::colonne_axe(b.a, 33) == 1 && d::colonne_axe(b.a, 132) == 3);
    VERIFIER(d::colonne_axe(b.a, -5) == 0 && d::colonne_axe(b.a, 500) == 3);
    // Le centre du pixel 33 (premier de la colonne 1, 34 pixels) : 13 h plus 1/68 d'heure.
    VERIFIER(d::instant_axe(b.a, 33) == MINUIT + 13 * 3600 + 3600 / 68);
    VERIFIER(d::abscisse_q8_axe(b.a, MINUIT + 13 * 3600) == 33 * 256);
    VERIFIER(d::abscisse_q8_axe(b.a, MINUIT + 13 * 3600 + 1800) == 33 * 256 + 17 * 256);
    VERIFIER(d::colonne_instant(b.a, MINUIT + 16 * 3600 - 1) == 3);
    VERIFIER(d::heure_q8_axe(b.a, MINUIT + 12 * 3600) == 33 * 256);
    return 0;
}

// Le ciel d'une petite frise, dessiné sur un axe de colonnes.
struct Image {
    std::uint16_t px[133 * 40] = {};
};

constexpr ciel72::Trame trame_frise(const ciel72::Axe *a, int colonne_0, int largeur) {
    ciel72::Trame t;
    t.largeur = largeur;
    t.hauteur = 40;
    t.hauteur_ciel = 30;
    t.prolongement_haut_256 = ciel72::PROLONGEMENT_HAUT_256;
    t.prolongement_bas_256 = ciel72::PROLONGEMENT_BAS_256;
    t.h_soleil = 12;
    t.centre_nappe[0] = 6;
    t.centre_nappe[1] = 13;
    t.centre_nappe[2] = 21;
    t.epaisseur_nappe[0] = 5;
    t.epaisseur_nappe[1] = 7;
    t.epaisseur_nappe[2] = 9;
    t.axe = a;
    t.colonne_0 = colonne_0;
    return t;
}

constexpr int une_fenetre_est_au_pixel_de_la_bande() {
    Banc b;
    b.composer_(2);
    const AxeBanc ax;
    ciel72::Travail w;
    Image bande;
    ciel72::dessiner(b.f.ciel, trame_frise(&ax.a, 0, 133), bande.px, 133, ciel72::kPalette, w,
                     ciel72::SansSupplement{});
    // La fenêtre décalée de 33 (la colonne 1 à gauche), puis deux tranches de 50 et 33 colonnes : les mêmes pixels.
    Image fen;
    ciel72::dessiner(b.f.ciel, trame_frise(&ax.a, 33, 100), fen.px, 100, ciel72::kPalette, w, ciel72::SansSupplement{});
    Image tr;
    ciel72::dessiner(b.f.ciel, trame_frise(&ax.a, 0, 50), tr.px, 133, ciel72::kPalette, w, ciel72::SansSupplement{});
    ciel72::dessiner(b.f.ciel, trame_frise(&ax.a, 50, 83), tr.px + 50, 133, ciel72::kPalette, w,
                     ciel72::SansSupplement{});
    for (int y = 0; y < 40; ++y) {
        for (int x = 0; x < 100; ++x) {
            VERIFIER(fen.px[y * 100 + x] == bande.px[y * 133 + 33 + x]);
        }
        for (int x = 0; x < 133; ++x) {
            VERIFIER(tr.px[y * 133 + x] == bande.px[y * 133 + x]);
        }
    }
    // Sans axe sans colonne : rien.
    ciel72::Axe vide;
    Image rien;
    ciel72::dessiner(b.f.ciel, trame_frise(&vide, 0, 50), rien.px, 133, ciel72::kPalette, w, ciel72::SansSupplement{});
    VERIFIER(rien.px[0] == 0 && rien.px[40 * 133 - 1] == 0);
    return 0;
}

// ---- ce que la frise ajoute ------------------------------------------------------------------------------------------------------

constexpr int canal_bleu(std::uint16_t p) { return p & 31; }
constexpr int canal_rouge(std::uint16_t p) { return p >> 11; }

constexpr int la_pluie_voile_le_ciel_sous_le_nuage() {
    Banc b;
    b.p.serie_pluie_cent_mm[13] = 800; // de 13 h à 14 h : la colonne 1
    b.composer_(2);
    const AxeBanc ax;
    ciel72::Travail w;
    Image sec, pluie;
    Supplement s;
    s.f = &b.f;
    s.voile_haut = 21; // le milieu de la nappe basse
    ciel72::dessiner(b.f.ciel, trame_frise(&ax.a, 0, 133), sec.px, 133, ciel72::kPalette, w, ciel72::SansSupplement{});
    ciel72::dessiner(b.f.ciel, trame_frise(&ax.a, 0, 133), pluie.px, 133, ciel72::kPalette, w, s);
    // Sous le nuage de la colonne 1 : plus bleu ; ailleurs, au-dessus du nuage et dans la colonne 0 : rien de changé.
    VERIFIER(canal_bleu(pluie.px[27 * 133 + 50]) > canal_bleu(sec.px[27 * 133 + 50]) ||
             canal_rouge(pluie.px[27 * 133 + 50]) < canal_rouge(sec.px[27 * 133 + 50]));
    VERIFIER(pluie.px[27 * 133 + 10] == sec.px[27 * 133 + 10]);
    VERIFIER(pluie.px[5 * 133 + 50] == sec.px[5 * 133 + 50]);
    // Une pluie faible voile moins qu'une forte.
    b.p.serie_pluie_cent_mm[13] = 30;
    b.composer_(2);
    Image faible;
    ciel72::dessiner(b.f.ciel, trame_frise(&ax.a, 0, 133), faible.px, 133, ciel72::kPalette, w, s);
    const int i = 27 * 133 + 50;
    const auto ecart = [&](const Image &im) {
        const int db = canal_bleu(im.px[i]) - canal_bleu(sec.px[i]);
        const int dr = canal_rouge(im.px[i]) - canal_rouge(sec.px[i]);
        return (db < 0 ? -db : db) + (dr < 0 ? -dr : dr);
    };
    VERIFIER(ecart(faible) > 0 && ecart(faible) < ecart(pluie));
    return 0;
}

// Le passé du jour, éteint. La lumière n'est plus un ajout du `Supplement` : elle est dans la trame, sous la courbe du soleil
// (ADR-0040, test_visuel_ciel72.cpp).
constexpr int le_passe_est_eteint() {
    Banc b;
    b.composer_(2);
    const AxeBanc ax; // de midi à 16 h
    ciel72::Travail w;
    Image nue, eteint;
    ciel72::dessiner(b.f.ciel, trame_frise(&ax.a, 0, 133), nue.px, 133, ciel72::kPalette, w, ciel72::SansSupplement{});
    // Le passé, éteint : avant 14 h, plus sombre ; après, comme avant.
    Supplement passe;
    passe.f = &b.f;
    passe.horizon = false;
    passe.passe_avant_s = MINUIT + 14 * 3600;
    ciel72::dessiner(b.f.ciel, trame_frise(&ax.a, 0, 133), eteint.px, 133, ciel72::kPalette, w, passe);
    VERIFIER(canal_rouge(eteint.px[10 * 133 + 10]) < canal_rouge(nue.px[10 * 133 + 10]) ||
             canal_bleu(eteint.px[10 * 133 + 10]) < canal_bleu(nue.px[10 * 133 + 10]));
    VERIFIER(eteint.px[10 * 133 + 100] == nue.px[10 * 133 + 100]);
    // Un grisé du passé plus fort (opa_passe = 178) assombrit davantage le passé sans toucher le futur.
    Image fort;
    passe.opa_passe = 178;
    ciel72::dessiner(b.f.ciel, trame_frise(&ax.a, 0, 133), fort.px, 133, ciel72::kPalette, w, passe);
    VERIFIER(canal_rouge(fort.px[10 * 133 + 10]) < canal_rouge(eteint.px[10 * 133 + 10]) ||
             canal_bleu(fort.px[10 * 133 + 10]) < canal_bleu(eteint.px[10 * 133 + 10]));
    VERIFIER(fort.px[10 * 133 + 100] == nue.px[10 * 133 + 100]);
    return 0;
}

// Hors des séries horaires, le jour de la source, au grain du jour : sa part de soleil fait la couche et la lumière, son cumul une
// pluie égale sur le jour ; un jour sans durée d'ensoleillement reste inconnu (jamais un ciel clair inventé).
constexpr int hors_des_series_le_jour_de_la_source() {
    Banc b;
    b.p.nb_jours = 10;
    for (int j = 0; j < 10; ++j) {
        b.p.jours[j].date_s = MINUIT + static_cast<std::int64_t>(j) * 86400;
    }
    b.p.jours[8].pluie_dix_mm = 24; // 2,4 mm : 0,1 mm/h sur 24 h
    b.p.jours[9].ensoleillement_min = 240;
    b.p.jours[9].pluie_dix_mm = 48; // 4,8 mm : 0,2 mm/h
    for (int i = SERIE - 4; i < SERIE; ++i) {
        b.p.serie_pluie_cent_mm[i] = 50; // la fin de la série pleut : son bloc de 6 h s'arrête avec elle
    }
    b.composer_(10);
    const Frises &f = b.f;
    const Ciel &c = f.ciel;
    VERIFIER(f.grain[SERIE - 1] != GRAIN_JOUR && f.grain[SERIE] == GRAIN_JOUR); // la série d'abord
    // Le jour 9 : 4 h de soleil sur sa durée du jour.
    const int part = detail::part_soleil_jour_pm(b.p, 9, LAT_E5, LON_E5);
    VERIFIER(part > 400 && part < 520); // ≈ 8 h 30 de jour à Lorient en décembre
    const int midi = 9 * 24 + 12;
    VERIFIER(c.h[midi].couche == 100 - (part + 5) / 10);
    VERIFIER(c.h[midi].nuage[ciel72::BAS] == -1);
    const int clair_midi =
        visuel::ciel_clair_wm2(ecran::soleil::hauteur_deg(c.debut_s + midi * 3600 + 1800, 47.75, -3.37));
    VERIFIER(c.h[midi].lumiere_wm2 == clair_midi * part / 1000 && c.h[midi].lumiere_wm2 > 0);
    VERIFIER(c.h[midi].pluie_cent == 20 && c.h[9 * 24].pluie_cent == 20);
    // Le jour 8, sans durée d'ensoleillement : des nuages inconnus, mais sa pluie.
    VERIFIER(c.h[SERIE + 2].couche == -1 && c.h[SERIE + 2].nuage[ciel72::MOYEN] == -1);
    VERIFIER(f.ciel.h[SERIE + 2].lumiere_wm2 == visuel::INCONNU);
    VERIFIER(c.h[SERIE + 2].pluie_cent == 10);
    // Les blocs : la fin du jour 8 depuis la fin de la série, puis le jour 9 entier, chacun une fois.
    const int b8 = bloc_a(f, MINUIT + static_cast<std::int64_t>(SERIE + 3) * 3600);
    const int b9 = bloc_a(f, MINUIT + static_cast<std::int64_t>(midi) * 3600);
    VERIFIER(b8 >= 0 && b9 == b8 + 1 && b9 == f.nb_blocs - 1);
    const int b7 = bloc_a(f, MINUIT + static_cast<std::int64_t>(SERIE - 1) * 3600);
    VERIFIER(b7 >= 0 && b8 == b7 + 1 && f.blocs[b7].fin_s == MINUIT + static_cast<std::int64_t>(SERIE) * 3600);
    for (int k = 1; k < f.nb_blocs; ++k) {
        VERIFIER(f.blocs[k - 1].fin_s <= f.blocs[k].debut_s); // rangés, sans recouvrement
    }
    VERIFIER(f.blocs[b8].debut_s == MINUIT + static_cast<std::int64_t>(SERIE) * 3600);
    VERIFIER(f.blocs[b8].fin_s == MINUIT + 9 * 86400 && f.blocs[b8].cent_mm_h == 10);
    VERIFIER(f.blocs[b9].debut_s == MINUIT + 9 * 86400 && f.blocs[b9].fin_s == MINUIT + 10 * 86400);
    VERIFIER(f.blocs[b9].cent_mm_h == 20);
    return 0;
}

// ---- ce qui tombe sous le nuage (ADR-0037, branché le 11/12/2026) ------------------------------------------------------------------

namespace sn = ecran::sous_nuage;
using Genre = visuel::GenreAromePi;

// La série des types de temps : `nb` heures de ciel couvert (code 3, rien ne tombe) à partir du minuit, d'une source donnée.
constexpr void codes(visuel::Previsions &p, visuel::SourceSerieCode source, int nb, int horaire_nb) {
    p.serie_code_source = source;
    p.serie_code_debut_s = MINUIT;
    p.serie_code_nb = nb;
    p.serie_code_horaire_nb = horaire_nb;
    for (int i = 0; i < visuel::PREV_SERIE_MAX; ++i) {
        p.serie_code[i] = i < nb ? 3 : visuel::CODE_INCONNU;
    }
}

// Le signe du bloc qui contient `t` (vide sans bloc).
constexpr sn::Signe signe_a(const Frises &f, std::int64_t t) {
    const int k = bloc_a(f, t);
    return k >= 0 ? f.blocs[k].signe : sn::Signe{};
}

constexpr std::int64_t heure_s(int h) { return MINUIT + static_cast<std::int64_t>(h) * 3600; }

constexpr int le_type_de_temps_dit_ce_qui_tombe() {
    Banc b;
    codes(b.p, visuel::SourceSerieCode::CodeHourly, SERIE, 72);
    b.p.serie_code[10] = 71; // neige faible annoncée, sans quantité : un bloc de neige sans pluie
    b.p.serie_code[20] = 45; // brouillard, sec
    b.p.serie_code[30] = 95; // orage, 2 mm/h
    b.p.serie_pluie_cent_mm[30] = 200;
    b.p.serie_pluie_cent_mm[5] = 120;          // ciel couvert et 1,2 mm/h : de la pluie, par la quantité
    b.p.serie_code[40] = visuel::CODE_INCONNU; // code inconnu, pas de pluie : rien
    b.p.serie_code[50] = 3; // l'heure des prévisions riches dit la neige : elle passe devant la série
    b.p.nb_heures = 1;
    b.p.heures[0].instant_s = heure_s(50);
    b.p.heures[0].code = 73;
    b.p.heures[0].pluie_cent_mm = 0;
    // Un bloc de 3 h au-delà de 72 h : la neige que le code annonce l'emporte sur la pluie que la quantité seule supposerait.
    std::int64_t a0 = MINUIT + 100 * 3600;
    a0 -= ((a0 / 3600) % 3) * 3600;
    const int i0 = indice(a0);
    b.p.serie_code[i0 + 1] = 71;
    b.p.serie_code[i0 + 2] = 71;
    for (int q = 0; q < 3; ++q) {
        b.p.serie_pluie_cent_mm[i0 + q] = 30;
    }
    b.composer_(8);
    const Frises &f = b.f;
    const sn::Signe neige = signe_a(f, heure_s(10));
    VERIFIER(neige.precip == sn::Precip::Neige && neige.intensite == 1 && !neige.orage);
    VERIFIER(f.blocs[bloc_a(f, heure_s(10))].cent_mm_h == 0); // pas de barre, mais les flocons
    const sn::Signe brume = signe_a(f, heure_s(20));
    VERIFIER(brume.brouillard == 1 && brume.precip == sn::Precip::Rien);
    const sn::Signe orage = signe_a(f, heure_s(30));
    VERIFIER(orage.orage && orage.precip == sn::Precip::Pluie && orage.intensite == 2);
    const sn::Signe pluie = signe_a(f, heure_s(5));
    VERIFIER(pluie.precip == sn::Precip::Pluie && pluie.intensite == 2);
    VERIFIER(bloc_a(f, heure_s(40)) == -1 && bloc_a(f, heure_s(41)) == -1);
    const sn::Signe riche = signe_a(f, heure_s(50));
    VERIFIER(riche.precip == sn::Precip::Neige && riche.intensite == 2);
    const int k = bloc_a(f, a0);
    VERIFIER(k >= 0 && f.blocs[k].debut_s == a0 && f.blocs[k].fin_s == a0 + 3 * 3600);
    VERIFIER(f.blocs[k].signe.precip == sn::Precip::Neige && f.blocs[k].cent_mm_h == 30);
    return 0;
}

// Un brouillard sec fait un bloc (ses traits), mais pas le voile bleu de la pluie sous le nuage.
constexpr int un_brouillard_sec_ne_voile_pas() {
    Banc b;
    b.composer_(2);
    const AxeBanc ax; // de midi à 16 h ; la colonne 1 est 13 h
    ciel72::Travail w;
    Image sec;
    Supplement s;
    s.f = &b.f;
    s.voile_haut = 21;
    ciel72::dessiner(b.f.ciel, trame_frise(&ax.a, 0, 133), sec.px, 133, ciel72::kPalette, w, s);
    codes(b.p, visuel::SourceSerieCode::CodeHourly, SERIE, 72);
    b.p.serie_code[13] = 45;
    b.composer_(2);
    VERIFIER(bloc_a(b.f, heure_s(13)) >= 0 && signe_a(b.f, heure_s(13)).brouillard == 1);
    Image brume;
    ciel72::dessiner(b.f.ciel, trame_frise(&ax.a, 0, 133), brume.px, 133, ciel72::kPalette, w, s);
    for (int y = 0; y < 40; ++y) {
        VERIFIER(brume.px[y * 133 + 50] == sec.px[y * 133 + 50]);
    }
    return 0;
}

// Le repli de Vigie sans `code_hourly` : au-delà de 72 h, le code est celui du JOUR ; il ne se dessine pas comme celui d'une heure (la
// quantité seule dit alors qu'il pleut). Un bloc au grain du jour ne lit pas les codes non plus.
constexpr int le_code_d_un_jour_n_est_pas_celui_d_une_heure() {
    Banc b;
    codes(b.p, visuel::SourceSerieCode::HeuresPuisJour, SERIE, 72);
    for (int i = 72; i < SERIE; ++i) {
        b.p.serie_code[i] = 71; // un jour de neige
    }
    b.p.serie_code[50] = 71; // une heure de neige, dans les 72 heures
    b.composer_(8);
    VERIFIER(b.f.nb_blocs == 1 && b.f.blocs[0].debut_s == heure_s(50));
    VERIFIER(b.f.blocs[0].signe.precip == sn::Precip::Neige);
    // Il pleut au-delà de 72 h : de la pluie, pas la neige du jour.
    std::int64_t a0 = MINUIT + 100 * 3600;
    a0 -= ((a0 / 3600) % 3) * 3600;
    for (int q = 0; q < 3; ++q) {
        b.p.serie_pluie_cent_mm[indice(a0) + q] = 50;
    }
    b.composer_(8);
    VERIFIER(signe_a(b.f, a0).precip == sn::Precip::Pluie);
    // Le même code servi heure par heure (`code_hourly`, au grain de sa source) : la neige.
    b.p.serie_code_source = visuel::SourceSerieCode::CodeHourly;
    b.composer_(8);
    VERIFIER(signe_a(b.f, a0).precip == sn::Precip::Neige);
    // Hors de la série des pluies, le jour de la source : sa pluie seule, même si un code horaire existe.
    b.p.serie_code_nb = 240;
    for (int i = SERIE; i < 240; ++i) {
        b.p.serie_code[i] = 71;
    }
    b.p.nb_jours = 10;
    for (int j = 0; j < 10; ++j) {
        b.p.jours[j].date_s = MINUIT + static_cast<std::int64_t>(j) * 86400;
    }
    b.p.jours[8].pluie_dix_mm = 48;
    b.composer_(10);
    const int k = bloc_a(b.f, heure_s(SERIE + 2));
    VERIFIER(k >= 0 && b.f.grain[SERIE + 2] == GRAIN_JOUR && b.f.blocs[k].signe.precip == sn::Precip::Pluie);
    return 0;
}

// Les pas de 15 min d'AROME-PI (France) prennent la place de l'heure qu'ils couvrent : leur pluie, leur genre, leur visibilité, leur
// grêle. Un quart dont ni la pluie ni le genre ne sont connus garde ce que dit l'heure ; avant et après eux, l'heure.
constexpr int les_quarts_d_heure_d_arome_pi() {
    Banc b;
    for (int h = 13; h <= 15; ++h) {
        b.p.serie_pluie_cent_mm[h] = 200;
    }
    b.p.nb_aromepi = 8;
    b.p.aromepi_pas_s = PAS_QUART_S;
    b.p.aromepi_debut_s = heure_s(13) + 1800; // de 13 h 30 à 15 h 30
    const auto pas = [&b](int k, int pluie, Genre genre, int visibilite, int grele) {
        visuel::PasAromePi &q = b.p.aromepi[k];
        q.pluie_cent_mm = static_cast<std::int16_t>(pluie);
        q.genre = genre;
        q.visibilite_m = visibilite;
        q.grele_dix_kg_m2 = static_cast<std::int16_t>(grele);
    };
    const int X = visuel::INCONNU_DIX;
    pas(0, 50, Genre::Pluie, 20000, X);            // 13 h 30 : 2 mm/h
    pas(1, 0, Genre::Aucun, 20000, X);             // 13 h 45 : rien, malgré la pluie de l'heure
    pas(2, 25, Genre::Neige, 20000, X);            // 14 h 00 : neige, 1 mm/h
    pas(3, X, Genre::Inconnu, visuel::INCONNU, X); // 14 h 15 : inconnu, l'heure
    pas(4, 0, Genre::Aucun, 150, X);               // 14 h 30 : brouillard épais
    pas(5, 10, Genre::Pluie, 20000, 170);          // 14 h 45 : grêle
    pas(6, 0, Genre::Aucun, 20000, X);
    pas(7, 0, Genre::Aucun, 20000, X);
    b.composer_(2);
    const Frises &f = b.f;
    VERIFIER(f.quarts_debut_s == heure_s(13) + 1800 && f.quarts_fin_s == heure_s(15) + 1800);
    struct Attendu {
        std::int64_t debut, fin;
        int cent;
        sn::Precip precip;
        int brouillard;
    };
    // Avant le premier quart d'heure, rien ne tombe : les tranches commencent maintenant (la carte : `rainSlices`, vigie-api#286).
    VERIFIER(bloc_a(f, heure_s(13) + 900) == -1);
    const Attendu attendu[] = {
        {heure_s(13) + 1800, heure_s(13) + 2700, 200, sn::Precip::Pluie, 0}, // le quart : 50 × 4
        {heure_s(14), heure_s(14) + 900, 100, sn::Precip::Neige, 0},
        {heure_s(14) + 900, heure_s(14) + 1800, 200, sn::Precip::Pluie, 0}, // l'heure, à la place du quart inconnu
        {heure_s(14) + 1800, heure_s(14) + 2700, 0, sn::Precip::Rien, 2},
        {heure_s(14) + 2700, heure_s(15), 40, sn::Precip::Grele, 0},
        {heure_s(15) + 1800, heure_s(16), 200, sn::Precip::Pluie, 0}, // l'heure, après AROME-PI
    };
    VERIFIER(f.nb_blocs == 6);
    for (int k = 0; k < 6; ++k) {
        const Bloc &bl = f.blocs[k];
        VERIFIER(bl.debut_s == attendu[k].debut && bl.fin_s == attendu[k].fin && bl.cent_mm_h == attendu[k].cent);
        VERIFIER(bl.signe.precip == attendu[k].precip && bl.signe.brouillard == attendu[k].brouillard);
        VERIFIER(bl.mouille == (attendu[k].cent > 0));
    }
    VERIFIER(f.blocs[4].signe.intensite == 3); // 17 kg/m² : la grêle forte
    // Un autre pas que 15 minutes n'est pas lu : l'heure partout.
    b.p.aromepi_pas_s = 600;
    b.composer_(2);
    VERIFIER(b.f.quarts_fin_s == 0 && b.f.nb_blocs == 3 && b.f.blocs[0].fin_s == heure_s(14));
    return 0;
}

// ---- la pluie tranche par tranche (13/12/2026, la carte Vigie de Home Assistant : `rainSlices`, vigie-api#286 et #288) ---------

// Le radar par 5 minutes (dès 13 h 10), puis AROME-PI au quart d'heure à partir de la fin du radar, puis l'heure. Une seule règle de la
// pluie : un pas du radar pleut s'il n'est pas nul, un quart d'heure si son genre n'est pas « none » ou s'il donne 0,05 mm, une heure
// dès 0,1 mm/h ; une tranche qui pleut se dessine à 0,1 mm/h au moins, sa quantité reste la sienne.
struct BancTranches : Banc {
    constexpr BancTranches() : Banc() {
        p.serie_pluie_cent_mm[13] = 50;
        p.serie_pluie_cent_mm[15] = 300;
        p.proche_source = visuel::SourcePluieProche::Radar;
        p.proche_pas_s = PAS_RADAR_S;
        p.proche_debut_s = heure_s(13) + 600;
        p.nb_proche = 12;
        const int X = visuel::INCONNU_DIX;
        const int radar[12] = {0, 30, 0, 0, 5, X, 200, 0, 0, 0, 0, 0};
        for (int k = 0; k < 12; ++k) {
            p.proche_cent_mm_h[k] = static_cast<std::int16_t>(radar[k]);
        }
        p.nb_aromepi = 8;
        p.aromepi_pas_s = PAS_QUART_S;
        p.aromepi_debut_s = heure_s(13); // de 13 h à 15 h ; ses quatre premiers quarts sont sous le radar
        const auto pas = [this](int k, int pluie, Genre genre) {
            p.aromepi[k].pluie_cent_mm = static_cast<std::int16_t>(pluie);
            p.aromepi[k].genre = genre;
        };
        for (int k = 0; k < 4; ++k) {
            pas(k, 100, Genre::Pluie); // sous le radar : jamais lus
        }
        pas(4, 2, Genre::Pluie);   // 14 h 00 : 0,02 mm, le genre dit pluie : il pleut (à 0,1 mm/h)
        pas(5, 3, Genre::Aucun);   // 14 h 15 : 0,03 mm sans genre : sec
        pas(6, 6, Genre::Aucun);   // 14 h 30 : 0,06 mm : il pleut
        pas(7, X, Genre::Inconnu); // 14 h 45 : inconnu, l'heure (sèche)
    }
};

constexpr int la_pluie_tranche_par_tranche() {
    BancTranches b;
    b.composer_(2);
    const Frises &f = b.f;
    VERIFIER(f.radar_debut_s == heure_s(13) + 600 && f.radar_fin_s == heure_s(14) + 600);
    VERIFIER(f.quarts_debut_s == heure_s(13) && f.quarts_fin_s == heure_s(15));
    VERIFIER(f.tranches_fin_s == heure_s(SERIE));
    struct Attendu {
        std::int64_t debut, fin;
        int cent, quantite;
    };
    const Attendu attendu[] = {
        {heure_s(13) + 900, heure_s(13) + 1200, 30, 30},  // le radar : 0,3 mm/h
        {heure_s(13) + 1800, heure_s(13) + 2100, 10, 5},  // 0,05 mm/h : il pleut, dessiné à 0,1
        {heure_s(13) + 2100, heure_s(13) + 2400, 50, 50}, // le pas inconnu : l'heure
        {heure_s(13) + 2400, heure_s(13) + 2700, 200, 200},
        {heure_s(14) + 600, heure_s(14) + 900, 10, 8}, // AROME-PI dès la fin du radar
        {heure_s(14) + 1800, heure_s(14) + 2700, 24, 24},
        {heure_s(15), heure_s(16), 300, 300}, // après AROME-PI : l'heure
    };
    VERIFIER(f.nb_blocs == 7);
    for (int k = 0; k < 7; ++k) {
        const Bloc &bl = f.blocs[k];
        VERIFIER(bl.debut_s == attendu[k].debut && bl.fin_s == attendu[k].fin && bl.mouille);
        VERIFIER(bl.cent_mm_h == attendu[k].cent && bl.cent_quantite == attendu[k].quantite);
        VERIFIER(bl.signe.precip == sn::Precip::Pluie && bl.signe.goutte >= 1);
    }
    // Avant le radar (le passé de l'heure), et dans ses pas secs, rien ne tombe.
    VERIFIER(bloc_a(f, heure_s(13) + 300) == -1 && bloc_a(f, heure_s(13) + 700) == -1);
    VERIFIER(bloc_a(f, heure_s(13) + 3000) == -1 && bloc_a(f, heure_s(14) + 1000) == -1);
    // La quantité de chaque case : la somme de ses tranches qui pleuvent, en millièmes de mm.
    VERIFIER(quantite_milli_mm(f, heure_s(13), heure_s(14)) == 238); // (30 + 5 + 50 + 200) / 12
    VERIFIER(quantite_milli_mm(f, heure_s(14), heure_s(15)) == 67);  // 8 / 12 (le quart entamé par le radar) + 24 / 4
    VERIFIER(quantite_milli_mm(f, heure_s(15), heure_s(16)) == 3000);
    VERIFIER(quantite_milli_mm(f, heure_s(16), heure_s(17)) == 0);
    VERIFIER(quantite_milli_mm(f, heure_s(13), heure_s(13) + 1050) == 13); // une demi-tranche : 30 × 150 s
    // La pluie proche d'un modèle n'est pas un pas du radar : AROME-PI la donne déjà au quart d'heure.
    b.p.proche_source = visuel::SourcePluieProche::Modele;
    b.composer_(2);
    VERIFIER(f.radar_debut_s == 0 && f.radar_fin_s == 0 && bloc_a(f, heure_s(13) + 500) == 0);
    // AROME-PI commence une heure avant le radar : il repart de la fin du radar, ses quarts d'avant ne sont pas lus ; l'heure d'avant,
    // sèche, le reste (la carte : `rainSlices`).
    b.p.proche_source = visuel::SourcePluieProche::Radar;
    b.p.aromepi_debut_s = heure_s(12);
    b.p.nb_aromepi = 12;
    for (int k = 11; k >= 4; --k) {
        b.p.aromepi[k] = b.p.aromepi[k - 4];
    }
    for (int k = 0; k < 4; ++k) {
        b.p.aromepi[k].pluie_cent_mm = 100; // 12 h : 1 mm par quart, jamais lu
        b.p.aromepi[k].genre = Genre::Pluie;
    }
    b.composer_(2);
    VERIFIER(f.nb_blocs == 7 && bloc_a(f, heure_s(12) + 300) == -1 && bloc_a(f, heure_s(12) + 3000) == -1);
    VERIFIER(f.blocs[0].debut_s == heure_s(13) + 900 && f.blocs[4].debut_s == heure_s(14) + 600);
    return 0;
}

// Les tranches de la barre : le radar par 5 minutes à partir de maintenant, AROME-PI au quart d'heure, puis l'heure ; rien avant le
// premier pas connu, rien après la série.
constexpr int les_tranches_de_la_barre() {
    BancTranches b;
    b.composer_(2);
    const Frises &f = b.f;
    struct Tranche {
        std::int64_t a, b;
        int cent;
        bool mouille;
    };
    Tranche t[16] = {};
    int n = 0;
    const auto lire = [&](std::int64_t a, std::int64_t z, std::int64_t depuis) {
        n = 0;
        pour_chaque_tranche(f, a, z, depuis, [&](std::int64_t x, std::int64_t y, int cent, bool m) {
            if (n < 16) {
                t[n] = {x, y, cent, m};
            }
            ++n;
        });
    };
    lire(heure_s(13), heure_s(14), heure_s(13) + 700); // maintenant : 13 h 11 min 40 s
    VERIFIER(n == 10);
    VERIFIER(t[0].a == heure_s(13) + 700 && t[0].b == heure_s(13) + 900 && !t[0].mouille && t[0].cent == 0);
    VERIFIER(t[1].a == heure_s(13) + 900 && t[1].b == heure_s(13) + 1200 && t[1].mouille && t[1].cent == 30);
    VERIFIER(t[3].mouille == false && t[4].cent == 10 && t[5].cent == 50 && t[6].cent == 200 && !t[9].mouille);
    VERIFIER(t[9].b == heure_s(14));
    lire(heure_s(14), heure_s(15), 0);
    VERIFIER(n == 6);
    VERIFIER(t[1].b == heure_s(14) + 600 && !t[1].mouille);                               // la fin du radar
    VERIFIER(t[2].a == heure_s(14) + 600 && t[2].b == heure_s(14) + 900 && t[2].mouille); // le quart entamé
    VERIFIER(t[3].b == heure_s(14) + 1800 && !t[3].mouille && t[4].cent == 24 &&
             !t[5].mouille); // le quart inconnu : l'heure
    lire(heure_s(15), heure_s(17), 0);
    VERIFIER(n == 2 && t[0].b == heure_s(16) && t[0].cent == 300 && !t[1].mouille);
    lire(heure_s(12), heure_s(13), 0); // avant le radar : rien
    VERIFIER(n == 0);
    lire(heure_s(SERIE), heure_s(SERIE + 2), 0); // après la série : rien
    VERIFIER(n == 0);
    // Sans radar ni AROME-PI : les heures, dès maintenant.
    b.p.nb_proche = 0;
    b.p.nb_aromepi = 0;
    b.composer_(2);
    lire(heure_s(15), heure_s(16), heure_s(15) + 600);
    VERIFIER(n == 1 && t[0].a == heure_s(15) + 600 && t[0].cent == 300);
    return 0;
}

// Le signe d'une tranche fine : ses gouttes viennent de sa seule pluie ; la bruine de l'heure reste de la bruine ; l'orage et le
// brouillard de l'heure couvrent les tranches sèches ; la neige de l'heure reste la neige.
constexpr int le_signe_d_une_tranche() {
    BancTranches b;
    codes(b.p, visuel::SourceSerieCode::CodeHourly, SERIE, 72);
    b.p.serie_code[13] = 95; // l'orage
    b.composer_(2);
    const sn::Signe sec = signe_a(b.f, heure_s(13) + 1300);
    VERIFIER(sec.precip == sn::Precip::Rien && sec.orage && b.f.blocs[bloc_a(b.f, heure_s(13) + 1300)].cent_mm_h == 0);
    VERIFIER(!b.f.blocs[bloc_a(b.f, heure_s(13) + 1300)].mouille);
    const sn::Signe mouille = signe_a(b.f, heure_s(13) + 1000);
    VERIFIER(mouille.precip == sn::Precip::Pluie && mouille.orage && mouille.goutte == 1);
    const sn::Signe fort = signe_a(b.f, heure_s(13) + 2500);
    VERIFIER(fort.precip == sn::Precip::Pluie && fort.goutte == 2); // 2 mm/h
    // Le code de l'heure dit bruine : les tranches mouillées en bruine ; neige : la neige partout dans l'heure, même sèche.
    b.p.serie_code[13] = 53;
    b.composer_(2);
    VERIFIER(signe_a(b.f, heure_s(13) + 1000).precip == sn::Precip::Bruine);
    VERIFIER(signe_a(b.f, heure_s(13) + 1300).vide());
    b.p.serie_code[13] = 71;
    b.composer_(2);
    VERIFIER(signe_a(b.f, heure_s(13) + 1300).precip == sn::Precip::Neige);
    // Le signe d'une tranche, à part : une heure de neige garde la sienne, une heure sèche n'a rien à donner.
    sn::Signe neige;
    neige.precip = sn::Precip::Neige;
    neige.intensite = 2;
    VERIFIER(detail::signe_de_tranche(neige, 0, false) == neige);
    sn::Signe brume;
    brume.brouillard = 2;
    const sn::Signe tb = detail::signe_de_tranche(brume, 40, true);
    VERIFIER(tb.precip == sn::Precip::Pluie && tb.brouillard == 2 && tb.goutte == 1);
    VERIFIER(detail::signe_de_tranche(sn::Signe{}, 0, false).vide());
    return 0;
}

// Les suites de pas voisins au même signe, colonne par colonne, pour chacune des trois parts.
constexpr int les_suites_de_signes_par_colonne() {
    Banc b; // un `Frises` posé à la main : cinq blocs, un trou de 2 700 à 3 600 s
    Frises &f = b.f;
    sn::Signe p1, p1o, p2o, p2, brume;
    p1.precip = p1o.precip = p2o.precip = p2.precip = sn::Precip::Pluie;
    p1.intensite = p1o.intensite = 1;
    p2.intensite = p2o.intensite = 2;
    p1o.orage = p2o.orage = true;
    brume.brouillard = 1;
    const sn::Signe s[5] = {p1, p1o, p2o, p2, brume};
    const std::int64_t bornes[5][2] = {{0, 900}, {900, 1800}, {1800, 2700}, {3600, 4500}, {4500, 7200}};
    f.nb_blocs = 5;
    for (int k = 0; k < 5; ++k) {
        f.blocs[k].debut_s = bornes[k][0];
        f.blocs[k].fin_s = bornes[k][1];
        f.blocs[k].signe = s[k];
    }
    struct Suite {
        std::int64_t a = 0, b = 0;
        sn::Signe s;
    };
    struct Liste {
        Suite v[8];
        int n = 0;
    };
    const auto lire = [&f](std::int64_t t0, std::int64_t t1, std::int64_t pas, std::int64_t depuis,
                           sn::Signe (*part)(const sn::Signe &)) {
        Liste l;
        pour_chaque_suite(f, t0, t1, pas, depuis, part, [&l](std::int64_t a, std::int64_t b, const sn::Signe &x) {
            l.v[l.n].a = a;
            l.v[l.n].b = b;
            l.v[l.n].s = x;
            ++l.n;
        });
        return l;
    };
    // La frise des heures, au quart d'heure. La première heure : ce qui tombe en deux suites (faible, puis modérée), l'orage en une,
    // pas de brouillard.
    const Liste t = lire(0, 3600, 900, 0, ce_qui_tombe);
    VERIFIER(t.n == 2 && t.v[0].a == 0 && t.v[0].b == 1800 && t.v[0].s.intensite == 1 && !t.v[0].s.orage);
    VERIFIER(t.v[1].a == 1800 && t.v[1].b == 2700 && t.v[1].s.intensite == 2);
    const Liste o = lire(0, 3600, 900, 0, l_orage);
    VERIFIER(o.n == 1 && o.v[0].a == 900 && o.v[0].b == 2700 && o.v[0].s.orage && o.v[0].s.precip == sn::Precip::Rien);
    VERIFIER(lire(0, 3600, 900, 0, le_brouillard).n == 0);
    // La seconde heure : la pluie, puis le brouillard jusqu'au bout de la colonne.
    const Liste t2 = lire(3600, 7200, 900, 0, ce_qui_tombe);
    VERIFIER(t2.n == 1 && t2.v[0].a == 3600 && t2.v[0].b == 4500 && t2.v[0].s.intensite == 2);
    const Liste br = lire(3600, 7200, 900, 0, le_brouillard);
    VERIFIER(br.n == 1 && br.v[0].a == 4500 && br.v[0].b == 7200 && br.v[0].s.brouillard == 1);
    // La frise des jours, à l'heure : chaque heure prend le plus marquant de ses quarts ; les deux heures de pluie modérée font une
    // suite malgré le trou d'un quart d'heure.
    const Liste j = lire(0, 7200, 3600, 0, ce_qui_tombe);
    VERIFIER(j.n == 1 && j.v[0].a == 0 && j.v[0].b == 7200 && j.v[0].s.intensite == 2);
    const Liste jo = lire(0, 7200, 3600, 0, l_orage);
    VERIFIER(jo.n == 1 && jo.v[0].a == 0 && jo.v[0].b == 3600);
    const Liste jb = lire(0, 7200, 3600, 0, le_brouillard);
    VERIFIER(jb.n == 1 && jb.v[0].a == 3600 && jb.v[0].b == 7200);
    // Rien avant `depuis` (le passé du jour) : la première suite commence avec lui.
    const Liste d = lire(0, 3600, 900, 1200, ce_qui_tombe);
    VERIFIER(d.n == 2 && d.v[0].a == 1200 && d.v[0].b == 1800 && d.v[1].a == 1800 && d.v[1].b == 2700);
    VERIFIER(lire(0, 3600, 900, 3600, ce_qui_tombe).n == 0);
    // Hors des blocs : rien.
    VERIFIER(lire(7200, 9000, 900, 0, ce_qui_tombe).n == 0 && lire(-900, 0, 900, 0, ce_qui_tombe).n == 0);
    // `ce_qui_tombe` garde la taille et la teinte radar des gouttes graduées.
    sn::Signe gradu;
    gradu.precip = sn::Precip::Pluie;
    gradu.intensite = 2;
    gradu.goutte = 3;
    gradu.palier = 5;
    gradu.orage = true;
    gradu.brouillard = 1;
    const sn::Signe garde = ce_qui_tombe(gradu);
    VERIFIER(garde.precip == sn::Precip::Pluie && garde.intensite == 2 && garde.goutte == 3 && garde.palier == 5 &&
             !garde.orage && garde.brouillard == 0);
    return 0;
}

// Un seul éclair par colonne de la frise des jours, à son heure la plus forte (la carte : `stormPeakIn`, vigie-api#401) : la première à
// égalité, au milieu de sa part de la colonne ; rien avant `depuis` ; aucun sans orage.
constexpr int un_eclair_par_jour_a_son_heure_la_plus_forte() {
    Banc b;
    Frises &f = b.f;
    const auto orage = [](int niveau) {
        sn::Signe s;
        s.precip = sn::Precip::Pluie;
        s.intensite = 1;
        return sn::avec_orage(s, niveau);
    };
    // Quatre blocs : 1 h possible, 3 h fort (par quarts : 3 h 00 fort, 3 h 15 probable), 5 h fort, 8 h sans orage.
    const sn::Signe s[5] = {orage(1), orage(3), orage(2), orage(3), orage(0)};
    const std::int64_t bornes[5][2] = {{3600, 7200}, {10800, 11700}, {11700, 14400}, {18000, 21600}, {28800, 32400}};
    f.nb_blocs = 5;
    for (int k = 0; k < 5; ++k) {
        f.blocs[k].debut_s = bornes[k][0];
        f.blocs[k].fin_s = bornes[k][1];
        f.blocs[k].signe = s[k];
    }
    const EclairColonne e = eclair_de_colonne(f, 0, 86400, 0);
    VERIFIER(e.niveau == 3 && e.instant_s == 10800 + 1800); // la première heure la plus forte, en son milieu
    const EclairColonne d = eclair_de_colonne(f, 0, 86400, 12000);
    VERIFIER(d.niveau == 3 &&
             d.instant_s == 18000 + 1800); // 3 h est passée en partie : 5 h, plus forte que ce qui reste de 3 h
    const EclairColonne m = eclair_de_colonne(f, 0, 86400, 10800 + 2400);
    VERIFIER(m.niveau == 3 && m.instant_s == 18000 + 1800);
    const EclairColonne r = eclair_de_colonne(f, 0, 86400, 3600 + 1200);
    VERIFIER(r.niveau == 3 && r.instant_s == 10800 + 1800);
    const EclairColonne p =
        eclair_de_colonne(f, 0, 10800, 3600 + 1200); // seulement 1 h, vue depuis 1 h 20 : le milieu du reste
    VERIFIER(p.niveau == 1 && p.instant_s == 3600 + 1200 + 1200);
    VERIFIER(eclair_de_colonne(f, 21600, 86400, 0).niveau == 0); // sans orage
    VERIFIER(eclair_de_colonne(f, 0, 86400, 86400).niveau == 0); // tout est passé
    VERIFIER(eclair_de_colonne(f, 0, 1800, 0).niveau == 0);
    return 0;
}

// Le signe d'un bloc prend l'orage de la règle de la carte (sous_nuage::niveau_orage) : le plus fort de ses heures ; AROME l'emporte
// sur le code ; un bloc au grain du jour (sans code) aussi.
constexpr int le_signe_d_un_bloc_suit_la_regle_de_l_orage() {
    Banc b;
    visuel::Previsions &p = b.p;
    p.serie_code_source = visuel::SourceSerieCode::CodeHourly;
    p.serie_code_debut_s = MINUIT;
    p.serie_code_nb = SERIE;
    p.serie_code_horaire_nb = SERIE;
    for (int i = 0; i < SERIE; ++i) {
        p.serie_code[i] = 3;
    }
    p.serie_code[2] = 95;
    p.serie_code[6] = 95;
    VERIFIER(detail::signe_bloc(p, heure_s(2), heure_s(3), 100, true).niveau_orage == 2);
    VERIFIER(!detail::signe_bloc(p, heure_s(3), heure_s(4), 100, true).orage);
    p.orage_debut_s = heure_s(0);
    p.nb_orage = 6;
    const std::int8_t arome[6] = {0, 1, 0, 3, -1, 2};
    for (int i = 0; i < 6; ++i) {
        p.orage_niveau[i] = arome[i];
    }
    VERIFIER(!detail::signe_bloc(p, heure_s(2), heure_s(3), 100, true).orage); // AROME ne voit rien sous le code 95
    const sn::Signe s = detail::signe_bloc(p, heure_s(0), heure_s(6), 100, true);
    VERIFIER(s.orage && s.niveau_orage == 3); // le plus fort des six heures
    VERIFIER(detail::signe_bloc(p, heure_s(0), heure_s(3), 100, false).niveau_orage == 1); // au grain du jour
    VERIFIER(detail::signe_bloc(p, heure_s(6), heure_s(7), 100, true).niveau_orage == 2);  // au-delà d'AROME, le code
    VERIFIER(detail::signe_de_tranche(s, 50, true).niveau_orage == 3 && l_orage(s).niveau_orage == 3);
    return 0;
}

// Les rafales d'AROME-PI : la plus forte des quatre quarts d'une heure, seulement si les quatre sont connues.
constexpr int les_rafales_au_quart_d_heure() {
    visuel::Previsions p{};
    p.nb_aromepi = 10;
    p.aromepi_pas_s = PAS_QUART_S;
    p.aromepi_debut_s = heure_s(13) + 1800;
    const int r[10] = {40, 50, 60, 55, 45, 70, 30, 35, 20, -1};
    for (int k = 0; k < 10; ++k) {
        p.aromepi[k].rafales_kmh = static_cast<std::int16_t>(r[k]);
    }
    VERIFIER(rafales_quarts_dix_kmh(p, heure_s(14)) == 700);
    VERIFIER(rafales_quarts_dix_kmh(p, heure_s(13)) == visuel::INCONNU_DIX); // à moitié avant AROME-PI
    VERIFIER(rafales_quarts_dix_kmh(p, heure_s(15)) == visuel::INCONNU_DIX); // un quart sans rafale
    p.aromepi[9].rafales_kmh = 25;
    p.nb_aromepi = 9;
    VERIFIER(rafales_quarts_dix_kmh(p, heure_s(15)) ==
             visuel::INCONNU_DIX); // trois quarts seulement (le dixième n'est pas servi)
    p.aromepi_pas_s = 600;
    VERIFIER(rafales_quarts_dix_kmh(p, heure_s(14)) == visuel::INCONNU_DIX);
    return 0;
}

// Le pire : quatorze jours de pluie heure par heure, 72 heures riches, 24 quarts d'heure décalés d'une demi-heure, quatorze jours de
// la source. Tous les blocs tiennent : la dernière heure de la série est dans le dernier bloc.
constexpr int les_blocs_tiennent_dans_la_place() {
    Banc b;
    visuel::Previsions &p = b.p;
    p.nb_serie = visuel::PREV_SERIE_MAX;
    for (int i = 0; i < visuel::PREV_SERIE_MAX; ++i) {
        p.serie_pluie_cent_mm[i] = 100;
    }
    p.nb_heures = visuel::PREV_HEURES_MAX;
    for (int i = 0; i < visuel::PREV_HEURES_MAX; ++i) {
        p.heures[i].instant_s = heure_s(i);
        p.heures[i].pluie_cent_mm = 100;
    }
    p.nb_aromepi = visuel::PREV_AROMEPI_MAX;
    p.aromepi_pas_s = PAS_QUART_S;
    p.aromepi_debut_s = heure_s(0) + 1800;
    for (int k = 0; k < visuel::PREV_AROMEPI_MAX; ++k) {
        p.aromepi[k].pluie_cent_mm = 25;
        p.aromepi[k].genre = Genre::Pluie;
    }
    p.nb_jours = visuel::PREV_JOURS_MAX;
    for (int j = 0; j < visuel::PREV_JOURS_MAX; ++j) {
        p.jours[j].date_s = MINUIT + static_cast<std::int64_t>(j) * 86400;
        p.jours[j].pluie_dix_mm = 50;
    }
    // Le radar par 5 minutes, avant AROME-PI : douze tranches de plus.
    p.proche_source = visuel::SourcePluieProche::Radar;
    p.proche_pas_s = PAS_RADAR_S;
    p.proche_debut_s = heure_s(0) + 1200;
    p.nb_proche = visuel::PREV_PROCHE_MAX;
    for (int k = 0; k < visuel::PREV_PROCHE_MAX; ++k) {
        p.proche_cent_mm_h[k] = 100;
    }
    b.composer_(HEURES / 24);
    VERIFIER(b.f.nb_blocs > 100 && b.f.nb_blocs < BLOCS_MAX);
    const Bloc &dernier = b.f.blocs[b.f.nb_blocs - 1];
    VERIFIER(dernier.debut_s <= heure_s(visuel::PREV_SERIE_MAX - 1) &&
             dernier.fin_s > heure_s(visuel::PREV_SERIE_MAX - 1));
    return 0;
}

// La nuit, les nappes des frises passent du blanc à l'ardoise (esquisse ciel_frises.js) ; la page « 72 heures » garde les siennes.
constexpr int la_nuit_les_nappes_sont_ardoise() {
    Banc b;
    for (int i = 0; i < SERIE; ++i) {
        b.p.serie_nuages_bas_pct[i] = 100;
    }
    b.composer_(2);
    AxeBanc ax; // de minuit à 4 h : la nuit
    for (int i = 0; i < 5; ++i) {
        ax.inst[i] = MINUIT + (1 + i) * 3600;
    }
    ciel72::Travail w;
    Image jour, nuit;
    ciel72::Trame t = trame_frise(&ax.a, 0, 133);
    ciel72::Palette pal = ciel72::kPalette;
    pal.nappe_nuit = kPalette.nappe_nuit;
    ciel72::dessiner(b.f.ciel, t, jour.px, 133, pal, w, ciel72::SansSupplement{});
    t.nappes_de_nuit = true;
    ciel72::dessiner(b.f.ciel, t, nuit.px, 133, pal, w, ciel72::SansSupplement{});
    // Au milieu de la nappe basse (ligne 21) : plus sombre ; au-dessus des nuages, rien de changé.
    VERIFIER(canal_rouge(nuit.px[21 * 133 + 60]) < canal_rouge(jour.px[21 * 133 + 60]));
    VERIFIER(nuit.px[1 * 133 + 60] == jour.px[1 * 133 + 60] ||
             canal_rouge(nuit.px[1 * 133 + 60]) <= canal_rouge(jour.px[1 * 133 + 60]));
    return 0;
}

// Le voile de la pluie : bleu le jour, l'ombre du ciel la nuit, mêlés à l'aube (13/12/2026, la même règle que la carte Vigie de Home
// Assistant, vigie-api#274). Une nuit pluvieuse est plus sombre qu'une nuit sèche sous le nuage, jamais plus claire.
constexpr int canal_vert(std::uint16_t p) { return (p >> 5) & 63; }

constexpr int la_nuit_le_voile_de_la_pluie_est_sombre() {
    Banc b;
    b.composer_(2);
    const auto teinte = [&b](std::int64_t debut, std::int64_t fin) {
        return ciel72::teinte_voile_pluie(b.f.ciel, debut, fin, kPalette.voile_pluie, kPalette.voile_pluie_nuit);
    };
    VERIFIER(kPalette.voile_pluie_nuit == ciel72::kPalette.ombre);
    VERIFIER(teinte(heure_s(12), heure_s(13)) == kPalette.voile_pluie);    // midi : le bleu du jour
    VERIFIER(teinte(heure_s(2), heure_s(3)) == kPalette.voile_pluie_nuit); // 2 h : l'ombre du ciel
    VERIFIER(teinte(heure_s(22), heure_s(23)) == kPalette.voile_pluie_nuit);
    // Un créneau centré sur le lever : les deux à parts égales (le crépuscule de son MILIEU, 500 ‰ ; celui de son début : 381 ‰).
    const std::int64_t lever = b.f.ciel.jours[0].soleil.lever_s;
    VERIFIER(b.f.ciel.jours[0].soleil.situation == ecran::soleil::Situation::Normal && lever > heure_s(7) &&
             lever < heure_s(10));
    const std::uint32_t aube = teinte(lever - 600, lever + 600);
    VERIFIER((aube & 255U) >= 130 && (aube & 255U) <= 150); // 0x18 + (0xFF - 0x18) / 2 = 139

    // Dessinée : une pluie de 2 h à 3 h (la colonne 1 d'un axe de 1 h à 5 h), sous la nappe basse.
    AxeBanc ax;
    for (int i = 0; i < 5; ++i) {
        ax.inst[i] = MINUIT + (1 + i) * 3600;
    }
    ciel72::Travail w;
    Supplement s;
    s.f = &b.f;
    s.voile_haut = 21;
    Image sec, pluie;
    ciel72::dessiner(b.f.ciel, trame_frise(&ax.a, 0, 133), sec.px, 133, ciel72::kPalette, w, s);
    b.p.serie_pluie_cent_mm[2] = 800;
    b.composer_(2);
    ciel72::dessiner(b.f.ciel, trame_frise(&ax.a, 0, 133), pluie.px, 133, ciel72::kPalette, w, s);
    for (int y = 22; y < 30; ++y) {
        const int i = y * 133 + 50;
        VERIFIER(canal_rouge(pluie.px[i]) <= canal_rouge(sec.px[i]) &&
                 canal_vert(pluie.px[i]) <= canal_vert(sec.px[i]) && canal_bleu(pluie.px[i]) <= canal_bleu(sec.px[i]));
    }
    VERIFIER(canal_bleu(pluie.px[27 * 133 + 50]) < canal_bleu(sec.px[27 * 133 + 50])); // plus sombre, pas plus bleu
    VERIFIER(pluie.px[27 * 133 + 10] == sec.px[27 * 133 + 10]); // la colonne 0, sèche : rien de changé
    return 0;
}

// Les nappes lissées : une heure seule de nuages bas est étalée sur ses voisines ; sans lissage, chaque heure garde la sienne.
constexpr int le_lissage_des_nappes() {
    Banc b;
    for (int i = 0; i < SERIE; ++i) {
        b.p.serie_nuages_bas_pct[i] = 0;
    }
    b.p.serie_nuages_bas_pct[13] = 90;
    b.composer_(2);
    namespace d = ciel72::detail;
    VERIFIER(d::nappe_lissee_pm(b.f.ciel, 13, ciel72::BAS, 1) == 900);
    VERIFIER(d::nappe_lissee_pm(b.f.ciel, 13, ciel72::BAS, 3) == 300);
    VERIFIER(d::nappe_lissee_pm(b.f.ciel, 12, ciel72::BAS, 3) == 300 &&
             d::nappe_lissee_pm(b.f.ciel, 11, ciel72::BAS, 3) == 0);
    VERIFIER(d::nappe_lissee_pm(b.f.ciel, 0, ciel72::BAS, 3) == 0); // au bord : les heures qui existent
    return 0;
}

// ---- la pluie et le vent du ciel (13/12/2026, la carte Vigie de Home Assistant : `rainCurtain`, `windBand`) ----

// Le voile de la pluie : rien hors des suites de blocs mouillés, la hauteur de chaque bloc à son milieu, zéro aux bouts d'une suite,
// jamais au-dessus du plus haut de la suite (la courbe ne dépasse pas ses points), et la couleur du palier de sa pluie.
constexpr int le_voile_de_la_pluie_suit_ses_blocs() {
    Banc b;
    b.p.serie_pluie_cent_mm[5] = 120; // une suite de deux heures : 1,2 puis 0,4 mm/h
    b.p.serie_pluie_cent_mm[6] = 40;
    b.p.serie_pluie_cent_mm[20] = 600; // une averse seule
    b.composer_(8);
    const Frises &f = b.f;
    constexpr int PLEIN = 15;
    const std::int64_t h5 = MINUIT + 5 * 3600;
    VERIFIER(!rideau_a(f, kPalette, h5 - 1, PLEIN).dedans);
    VERIFIER(!rideau_a(f, kPalette, MINUIT + 7 * 3600 + 10, PLEIN).dedans);
    VERIFIER(!rideau_a(f, kPalette, MINUIT + 12 * 3600, PLEIN).dedans);
    VERIFIER(!rideau_a(f, kPalette, h5 + 1800, 0).dedans); // sans place, rien
    const Rideau m0 = rideau_a(f, kPalette, h5 + 1800, PLEIN);
    VERIFIER(m0.dedans && m0.h_q8 == detail::hauteur_rideau_q8(120, PLEIN));
    VERIFIER(m0.couleur == kPalette.pluie_ciel[visuel::indice_radar(120)]);
    VERIFIER(m0.haut_q8 == detail::hauteur_rideau_q8(120, PLEIN)); // le plus haut de la suite
    const Rideau m1 = rideau_a(f, kPalette, h5 + 3600 + 1800, PLEIN);
    VERIFIER(m1.h_q8 == detail::hauteur_rideau_q8(40, PLEIN) && m1.h_q8 < m0.h_q8 && m1.haut_q8 == m0.haut_q8);
    VERIFIER(rideau_a(f, kPalette, h5, PLEIN).h_q8 == 0); // le pied de la suite
    // La montée ne redescend pas, la courbe reste entre 0 et le plus haut, minute par minute.
    int avant = -1;
    for (std::int64_t t = h5; t < h5 + 7200; t += 60) {
        const Rideau r = rideau_a(f, kPalette, t, PLEIN);
        VERIFIER(r.dedans && r.h_q8 >= 0 && r.h_q8 <= r.haut_q8);
        if (t <= h5 + 1800) {
            VERIFIER(r.h_q8 >= avant);
        }
        avant = r.h_q8;
    }
    // L'averse seule : une bosse symétrique, sa couleur, plus haute que la petite pluie.
    const std::int64_t h20 = MINUIT + 20 * 3600;
    const Rideau a = rideau_a(f, kPalette, h20 + 1800, PLEIN);
    VERIFIER(a.dedans && a.h_q8 == a.haut_q8 && a.h_q8 > m0.h_q8);
    VERIFIER(a.couleur == kPalette.pluie_ciel[visuel::indice_radar(600)]);
    const int g = rideau_a(f, kPalette, h20 + 900, PLEIN).h_q8;
    const int d = rideau_a(f, kPalette, h20 + 2700, PLEIN).h_q8;
    VERIFIER(g > 0 && g < a.h_q8 && (g - d <= 2 && d - g <= 2));
    // Une pluie sous le bruit ne fait pas de voile, une pluie visible au moins 3 pixels.
    VERIFIER(detail::hauteur_rideau_q8(0, PLEIN) == 0 && detail::hauteur_rideau_q8(5, PLEIN) == 0);
    VERIFIER(detail::hauteur_rideau_q8(10, PLEIN) >= 3 * 256 && detail::hauteur_rideau_q8(3200, PLEIN) <= PLEIN * 256);
    return 0;
}

// La bande du vent prend la teinte de sa force, ou de 60 % de sa rafale quand elle est plus forte ; la rafale se dit 5 km/h au-dessus.
constexpr int le_vent_prend_la_teinte_de_sa_force() {
    constexpr int INC = visuel::INCONNU_DIX;
    VERIFIER(teinte_vent(kPalette, INC, INC) == kPalette.vent_force[0]);
    VERIFIER(teinte_vent(kPalette, 90, INC) == kPalette.vent_force[0]);
    VERIFIER(teinte_vent(kPalette, 100, INC) == kPalette.vent_force[1]);
    VERIFIER(teinte_vent(kPalette, 290, 300) == kPalette.vent_force[2]);
    VERIFIER(teinte_vent(kPalette, 120, 500) == kPalette.vent_force[3]); // 60 % de 50 km/h : 30
    VERIFIER(teinte_vent(kPalette, 610, INC) == kPalette.vent_force[6]);
    VERIFIER(teinte_vent(kPalette, 900, 1200) == kPalette.vent_force[7]);
    VERIFIER(teinte_vent(kPalette, INC, 1000) == kPalette.vent_force[6]); // vent inconnu : sa rafale seule
    VERIFIER(rafale_a_dire(100, 150) && !rafale_a_dire(100, 149) && !rafale_a_dire(INC, 300) &&
             !rafale_a_dire(100, INC));
    for (int i = 1; i < 4; ++i) {
        VERIFIER(PALIERS_VENT_KMH[i] > PALIERS_VENT_KMH[i - 1]);
    }
    return 0;
}

// Les chiffres de vent/rafales suivent les paliers 20/30/40/60 km/h (arrondis à l'unité comme l'affichage) et le seuil de bande chaude.
constexpr int la_teinte_des_chiffres_du_vent_suit_ses_paliers() {
    constexpr int INC = visuel::INCONNU_DIX;
    constexpr std::uint32_t DEF = 0x123456;
    VERIFIER(teinte_chiffre_vent(kPalette, INC, DEF) == DEF);
    VERIFIER(teinte_chiffre_vent(kPalette, -10, DEF) == DEF);
    VERIFIER(teinte_chiffre_vent(kPalette, 0, DEF) == DEF);
    VERIFIER(teinte_chiffre_vent(kPalette, 194, DEF) == DEF);
    VERIFIER(teinte_chiffre_vent(kPalette, 195, DEF) == kPalette.chiffre_vent[0]);
    VERIFIER(teinte_chiffre_vent(kPalette, 294, DEF) == kPalette.chiffre_vent[0]);
    VERIFIER(teinte_chiffre_vent(kPalette, 295, DEF) == kPalette.chiffre_vent[1]);
    VERIFIER(teinte_chiffre_vent(kPalette, 394, DEF) == kPalette.chiffre_vent[1]);
    VERIFIER(teinte_chiffre_vent(kPalette, 395, DEF) == kPalette.chiffre_vent[2]);
    VERIFIER(teinte_chiffre_vent(kPalette, 594, DEF) == kPalette.chiffre_vent[2]);
    VERIFIER(teinte_chiffre_vent(kPalette, 595, DEF) == kPalette.chiffre_vent[3]);
    VERIFIER(teinte_chiffre_vent(kPalette, 1200, DEF) == kPalette.chiffre_vent[3]);
    VERIFIER(!bande_vent_chaude(INC, INC));
    VERIFIER(!bande_vent_chaude(290, 300));
    VERIFIER(bande_vent_chaude(300, INC));
    VERIFIER(bande_vent_chaude(120, 500));
    VERIFIER(!bande_vent_chaude(INC, 490));
    VERIFIER(bande_vent_chaude(INC, 500));
    VERIFIER(teinte_fond_vent(kPalette, INC, INC) == kPalette.fond_vent[0]);
    VERIFIER(teinte_fond_vent(kPalette, 190, INC) == kPalette.fond_vent[0]);
    VERIFIER(teinte_fond_vent(kPalette, 200, INC) == kPalette.fond_vent[1]);
    VERIFIER(teinte_fond_vent(kPalette, 300, INC) == kPalette.fond_vent[2]);
    VERIFIER(teinte_fond_vent(kPalette, 120, 500) == kPalette.fond_vent[2]); // 60 % de 50 km/h : 30
    VERIFIER(teinte_fond_vent(kPalette, 400, INC) == kPalette.fond_vent[3]);
    VERIFIER(teinte_fond_vent(kPalette, 600, INC) == kPalette.fond_vent[4]);
    VERIFIER(teinte_fond_vent(kPalette, INC, 1000) == kPalette.fond_vent[4]);
    return 0;
}

// La pluie écrite prend la classe du radar de son intensité (mm tombés en une heure) : 0,1 0,5 1 2 4 8 16 32 mm/h.
constexpr int la_pluie_ecrite_prend_la_classe_du_radar() {
    VERIFIER(teinte_quantite(kPalette, 0) == kPalette.quantite[0] &&
             teinte_quantite(kPalette, 50) == kPalette.quantite[0]);
    VERIFIER(teinte_quantite(kPalette, 499) == kPalette.quantite[0] &&
             teinte_quantite(kPalette, 500) == kPalette.quantite[1]);
    VERIFIER(teinte_quantite(kPalette, 1999) == kPalette.quantite[2] &&
             teinte_quantite(kPalette, 2000) == kPalette.quantite[3]);
    VERIFIER(teinte_quantite(kPalette, 7999) == kPalette.quantite[4] &&
             teinte_quantite(kPalette, 8000) == kPalette.quantite[5]);
    VERIFIER(teinte_quantite(kPalette, 32000) == kPalette.quantite[7] &&
             teinte_quantite(kPalette, 900000) == kPalette.quantite[7]);
    return 0;
}

#define LISTE(X)                                                                                                       \
    X(le_ciel_va_de_minuit_a_minuit)                                                                                   \
    X(le_grain_suit_la_source)                                                                                         \
    X(au_dela_de_72_h_les_nuages_vont_d_une_heure_native_a_l_autre)                                                    \
    X(la_lumiere_d_un_bloc_suit_le_ciel_clair)                                                                         \
    X(la_pluie_au_grain_de_sa_source)                                                                                  \
    X(les_previsions_riches_d_abord)                                                                                   \
    X(une_valeur_inconnue_reste_inconnue)                                                                              \
    X(l_axe_suit_les_bords_des_colonnes)                                                                               \
    X(une_fenetre_est_au_pixel_de_la_bande)                                                                            \
    X(la_pluie_voile_le_ciel_sous_le_nuage)                                                                            \
    X(le_passe_est_eteint)                                                                                             \
    X(hors_des_series_le_jour_de_la_source)                                                                            \
    X(la_nuit_les_nappes_sont_ardoise)                                                                                 \
    X(la_nuit_le_voile_de_la_pluie_est_sombre)                                                                         \
    X(le_lissage_des_nappes)                                                                                           \
    X(le_type_de_temps_dit_ce_qui_tombe)                                                                               \
    X(un_brouillard_sec_ne_voile_pas)                                                                                  \
    X(le_code_d_un_jour_n_est_pas_celui_d_une_heure)                                                                   \
    X(les_quarts_d_heure_d_arome_pi)                                                                                   \
    X(la_pluie_tranche_par_tranche)                                                                                    \
    X(les_tranches_de_la_barre)                                                                                        \
    X(le_signe_d_une_tranche)                                                                                          \
    X(les_suites_de_signes_par_colonne)                                                                                \
    X(un_eclair_par_jour_a_son_heure_la_plus_forte)                                                                    \
    X(le_signe_d_un_bloc_suit_la_regle_de_l_orage)                                                                     \
    X(les_rafales_au_quart_d_heure)                                                                                    \
    X(les_blocs_tiennent_dans_la_place)                                                                                \
    X(le_voile_de_la_pluie_suit_ses_blocs)                                                                             \
    X(le_vent_prend_la_teinte_de_sa_force)                                                                             \
    X(la_teinte_des_chiffres_du_vent_suit_ses_paliers)                                                                 \
    X(la_pluie_ecrite_prend_la_classe_du_radar)

TESTS_A_LA_COMPILATION(LISTE)

} // namespace

int main() {
    static const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
