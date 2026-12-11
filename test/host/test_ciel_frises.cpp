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

constexpr int le_grain_suit_la_source() {
    VERIFIER(grain_h(0) == 1 && grain_h(71) == 1 && grain_h(72) == 3 && grain_h(143) == 3 && grain_h(144) == 6);
    Banc b;
    b.composer_(8);
    VERIFIER(b.f.grain[0] == 1 && b.f.grain[71] == 1 && b.f.grain[72] == 3 && b.f.grain[150] == 6);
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
        VERIFIER(b.f.lumiere_wm2[i0 + q] == clair[q] * part / 1000);
        VERIFIER(b.f.ciel.h[i0 + q].soleil_pm >= 490 && b.f.ciel.h[i0 + q].soleil_pm <= 510); // la moitié du ciel clair
    }
    // Avant 72 h, la lumière de l'heure.
    VERIFIER(b.f.lumiere_wm2[12] == b.p.serie_lumiere_wm2[12]);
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
    VERIFIER(c.h[11].nuage[ciel72::BAS] == 99 && c.h[11].temp_dix == 55 && b.f.lumiere_wm2[11] == 7);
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
    VERIFIER(b.f.lumiere_wm2[20] == visuel::INCONNU);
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
    VERIFIER(b.f.ciel.h[230].nuage[ciel72::BAS] == -1 && b.f.lumiere_wm2[230] == visuel::INCONNU);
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
    t.rayon_disque = 3;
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

constexpr int la_lumiere_et_le_passe() {
    Banc b;
    b.composer_(2);
    const AxeBanc ax; // de midi à 16 h : du soleil
    ciel72::Travail w;
    Image nue, lum;
    Supplement s;
    s.f = &b.f;
    s.horizon = false;
    s.lumiere_base = 38;
    s.lumiere_hauteur = 6;
    s.lumiere_sommet = 300;
    s.secondes_par_px = 108;
    ciel72::dessiner(b.f.ciel, trame_frise(&ax.a, 0, 133), nue.px, 133, ciel72::kPalette, w, ciel72::SansSupplement{});
    ciel72::dessiner(b.f.ciel, trame_frise(&ax.a, 0, 133), lum.px, 133, ciel72::kPalette, w, s);
    // Au-dessus de la base, dans l'aire : de l'or (plus de rouge) ; dans le ciel : rien de changé.
    VERIFIER(canal_rouge(lum.px[37 * 133 + 20]) > canal_rouge(nue.px[37 * 133 + 20]));
    VERIFIER(lum.px[10 * 133 + 20] == nue.px[10 * 133 + 20]);
    // Pas de lumière avant `lumiere_depuis_s` (14 h) : à 12 h 36, rien ; à 15 h, de l'or.
    Supplement depuis = s;
    depuis.lumiere_depuis_s = MINUIT + 14 * 3600;
    Image tard;
    ciel72::dessiner(b.f.ciel, trame_frise(&ax.a, 0, 133), tard.px, 133, ciel72::kPalette, w, depuis);
    VERIFIER(tard.px[37 * 133 + 20] == nue.px[37 * 133 + 20]);
    VERIFIER(canal_rouge(tard.px[37 * 133 + 100]) > canal_rouge(nue.px[37 * 133 + 100]));
    // Le passé, éteint : avant 14 h, plus sombre ; après, comme avant.
    Supplement passe;
    passe.f = &b.f;
    passe.horizon = false;
    passe.passe_avant_s = MINUIT + 14 * 3600;
    Image eteint;
    ciel72::dessiner(b.f.ciel, trame_frise(&ax.a, 0, 133), eteint.px, 133, ciel72::kPalette, w, passe);
    VERIFIER(canal_rouge(eteint.px[10 * 133 + 10]) < canal_rouge(nue.px[10 * 133 + 10]) ||
             canal_bleu(eteint.px[10 * 133 + 10]) < canal_bleu(nue.px[10 * 133 + 10]));
    VERIFIER(eteint.px[10 * 133 + 100] == nue.px[10 * 133 + 100]);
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
    VERIFIER(f.lumiere_wm2[midi] == f.clair_wm2[midi] * part / 1000 && f.lumiere_wm2[midi] > 0);
    VERIFIER(c.h[midi].pluie_cent == 20 && c.h[9 * 24].pluie_cent == 20);
    // Le jour 8, sans durée d'ensoleillement : des nuages inconnus, mais sa pluie.
    VERIFIER(c.h[SERIE + 2].couche == -1 && c.h[SERIE + 2].nuage[ciel72::MOYEN] == -1);
    VERIFIER(f.lumiere_wm2[SERIE + 2] == visuel::INCONNU);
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
    X(la_lumiere_et_le_passe)                                                                                          \
    X(hors_des_series_le_jour_de_la_source)                                                                            \
    X(la_nuit_les_nappes_sont_ardoise)                                                                                 \
    X(le_lissage_des_nappes)

TESTS_A_LA_COMPILATION(LISTE)

} // namespace

int main() {
    static const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
