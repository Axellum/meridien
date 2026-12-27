// Tests du noyau pur de la page « 72 heures » en ciel dessiné : la composition (visuel_ciel72.hpp) et le tampon du ciel
// (visuel_ciel72_trame.hpp), ADR-0033.
//
// Les données sont INVENTÉES (aucune mesure) : un ciel de décembre à Lorient (47,75 N, 3,37 O, fuseau fixe +1 h) sur une fenêtre qui
// part du minuit local du 9 décembre 2026. Les valeurs attendues sont celles du contrat de visuel_previsions.hpp et de la forme du
// dessin choisi par Axel (esquisse D1a) : le lever et le coucher sont ceux de ecran/soleil.hpp (testé ailleurs, contre l'IMCCE), la
// courbe du soleil est une petite parabole, l'épaisseur d'une nappe suit la couverture.
//
// Chaque test est évalué à la compilation (static_assert) ET à l'exécution (voir mini.hpp).
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "ecran/heure_lieu.hpp"
#include "ecran/meteo_natif_commun.hpp"
#include "ecran/visuel_ciel72.hpp"
#include "ecran/visuel_ciel72_trame.hpp"
#include "ecran/visuel_echelles.hpp"
#include "ecran/visuel_themes.hpp"
#include "mini.hpp"

using namespace ecran::ciel72;
namespace visuel = ecran::visuel;
namespace heure = ecran::heure;
namespace soleil = ecran::soleil;
namespace meteo = ecran::meteo;
using sv = std::string_view;

namespace {

constexpr std::int32_t LAT_E5 = 4775000; // Lorient
constexpr std::int32_t LON_E5 = -337000;
constexpr std::int64_t MINUIT_LOCAL_S =
    heure::detail::jours_depuis_epoch(2026, 12, 9) * 86400 - 3600; // 2026-12-09 00:00 à +1 h
constexpr heure::Fuseau FUSEAU = heure::fuseau_fixe(3600);

// Des prévisions de 24 ou 72 heures à partir du minuit local : ciel clair, sans pluie, sauf ce que le test change.
struct Banc {
    visuel::Previsions p;
    Ciel c;
    constexpr explicit Banc(int nb = 72) : p{}, c{} {
        p.version = 1;
        p.source = visuel::SourcePrevisions::Exemple;
        p.nb_heures = nb;
        for (int i = 0; i < nb; ++i) {
            visuel::HeureFrise &h = p.heures[i];
            h.instant_s = MINUIT_LOCAL_S + static_cast<std::int64_t>(i) * 3600;
            h.temp_dix = 100;
            h.pluie_cent_mm = 0;
            h.nuages_hauts_pct = 0;
            h.nuages_moyens_pct = 0;
            h.nuages_bas_pct = 0;
            h.vent_dix_kmh = 100;
            h.rafales_dix_kmh = 200;
            h.direction_deg = 270;
        }
    }
    constexpr void composer() { ecran::ciel72::composer(Entrees{&p, &FUSEAU, LAT_E5, LON_E5}, c); }
};

constexpr int heure_locale_de(std::int64_t instant_s) { return heure::en_heure_locale(instant_s, FUSEAU).heure; }
constexpr int minute_locale_de(std::int64_t instant_s) { return heure::en_heure_locale(instant_s, FUSEAU).minute; }

// ---- le texte des mm/h (l'échelle de la pluie est celle de l'accueil : visuel_frises.hpp, testée dans test_visuel_frises.cpp) ------

constexpr bool meme(const char *a, sv b) { return sv(a) == b; }

constexpr int les_mm_par_heure_s_ecrivent_avec_la_virgule_de_la_langue() {
    char s[16] = {};
    VERIFIER(formater_mm_h(260, ',', s, sizeof s) == 3 && meme(s, "2,6"));
    VERIFIER(formater_mm_h(260, '.', s, sizeof s) == 3 && meme(s, "2.6"));
    VERIFIER(formater_mm_h(900, ',', s, sizeof s) == 1 && meme(s, "9"));   // un entier n'a pas de décimale
    VERIFIER(formater_mm_h(905, ',', s, sizeof s) == 3 && meme(s, "9,1")); // arrondi au dixième, moitié vers le haut
    VERIFIER(formater_mm_h(995, ',', s, sizeof s) == 2 && meme(s, "10"));  // le report passe à l'unité
    VERIFIER(formater_mm_h(1234, ',', s, sizeof s) == 4 && meme(s, "12,3"));
    VERIFIER(formater_mm_h(-1, ',', s, sizeof s) == 0 && s[0] == '\0'); // inconnue : rien d'écrit
    char petit[4] = {'x', 'x', 'x', 'x'};
    VERIFIER(formater_mm_h(260, ',', petit, sizeof petit) == 0 && petit[0] == '\0'); // pas de place : rien d'écrit
    return 0;
}

// Le libellé « 2,6 mm/h » de la pluie de la première heure sortait de l'écran à gauche (sa colonne est collée au bord de la carte), celui de la
// dernière heure à droite : il est décalé vers l'intérieur, jamais rogné.
constexpr int un_libelle_au_bord_de_la_carte_est_decale_vers_l_interieur_jamais_rogne() {
    // la carte du banc 1280x720 : de 15 (compris) à 1265 (exclu) ; « 2,6 mm/h » y fait 60 px, « 12,3 mm/h » 71 (impair)
    constexpr int MIN = 15;
    constexpr int MAX = 1265;
    VERIFIER(cadrer_libelle(640, 60, MIN, MAX) == 640);           // au milieu : il ne bouge pas
    VERIFIER(cadrer_libelle(MIN + 30, 60, MIN, MAX) == MIN + 30); // il tient pile à gauche : il ne bouge pas
    VERIFIER(cadrer_libelle(MAX - 30, 60, MIN, MAX) == MAX - 30); // il tient pile à droite : il ne bouge pas
    VERIFIER(cadrer_libelle(MIN + 10, 60, MIN, MAX) ==
             MIN + 30); // la première heure : son bord gauche est sur le bord de la carte
    VERIFIER(cadrer_libelle(MAX - 10, 60, MIN, MAX) ==
             MAX - 30); // la dernière heure : son bord droit est sur le bord de la carte
    VERIFIER(cadrer_libelle(MAX - 10, 71, MIN, MAX) ==
             MAX - 36); // largeur impaire : le pixel de plus est à droite du centre
    VERIFIER(cadrer_libelle(MIN + 10, 71, MIN, MAX) == MIN + 35); // et à gauche, il ne reste que la moitié basse
    VERIFIER(cadrer_libelle(640, 2000, MIN, MAX) ==
             MIN + (MAX - MIN) / 2); // plus large que la carte : centré dans la carte
    VERIFIER(cadrer_libelle(MIN + 5, 2000, MIN, MAX) == MIN + (MAX - MIN) / 2);
    // pour toute largeur et tout centre d'une petite place [0, 100[ : il tient, il ne bouge que s'il le faut, et au plus court
    for (int largeur = 1; largeur <= 100; largeur += 3) {
        int precedent = -1000;
        for (int centre = -60; centre <= 160; ++centre) {
            const int x = cadrer_libelle(centre, largeur, 0, 100);
            const int gauche = x - largeur / 2;
            VERIFIER(gauche >= 0 && gauche + largeur <= 100); // il tient dans la place
            const int gauche_voulue = centre - largeur / 2;
            const bool tenait = gauche_voulue >= 0 && gauche_voulue + largeur <= 100;
            VERIFIER(!tenait || x == centre);                           // s'il tenait, il ne bouge pas
            VERIFIER(tenait || gauche == 0 || gauche + largeur == 100); // sinon il est collé au bord, au plus court
            VERIFIER(x >= precedent); // et jamais d'un côté à l'autre quand le centre avance
            precedent = x;
        }
    }
    return 0;
}

// ---- la composition --------------------------------------------------------------------------------------------------------------

constexpr int sans_previsions_le_ciel_est_vide() {
    Ciel c;
    composer(Entrees{}, c);
    VERIFIER(c.nb == 0 && c.nb_jours == 0);
    Banc b(72);
    ecran::ciel72::composer(Entrees{&b.p, nullptr, LAT_E5, LON_E5}, b.c); // pas de fuseau
    VERIFIER(b.c.nb == 0);
    b.p.nb_heures = 0;
    b.composer();
    VERIFIER(b.c.nb == 0);
    Banc d(72);
    d.p.heures[0].instant_s = 0; // une première heure sans instant : rien à placer sur l'axe du temps
    d.composer();
    VERIFIER(d.c.nb == 0);
    return 0;
}

constexpr int les_trois_jours_et_le_minuit_de_chacun() {
    Banc b(72);
    b.composer();
    VERIFIER(b.c.nb == 72 && b.c.debut_s == MINUIT_LOCAL_S);
    VERIFIER(b.c.nb_jours == 3); // du mercredi 9 au vendredi 11 : la fenêtre part à minuit pile et finit à minuit pile
    VERIFIER(b.c.jours[0].jour_semaine == 3 && b.c.jours[0].jour_mois == 9); // mercredi 9 décembre 2026
    VERIFIER(b.c.jours[1].jour_semaine == 4 && b.c.jours[1].jour_mois == 10);
    VERIFIER(b.c.jours[2].jour_semaine == 5 && b.c.jours[2].jour_mois == 11);
    VERIFIER(b.c.jours[1].debut_s == MINUIT_LOCAL_S + 86400 && b.c.jours[2].debut_s == MINUIT_LOCAL_S + 2 * 86400);
    // une fenêtre qui part à 11 h couvre quatre jours
    Banc d(72);
    for (int i = 0; i < 72; ++i) {
        d.p.heures[i].instant_s += 11 * 3600;
    }
    d.composer();
    VERIFIER(d.c.nb_jours == 4);
    VERIFIER(d.c.jours[0].debut_s == d.c.debut_s); // le premier jour commence avec la fenêtre, pas à minuit
    VERIFIER(d.c.jours[1].debut_s == MINUIT_LOCAL_S + 86400 && d.c.jours[3].jour_mois == 12);
    return 0;
}

constexpr int le_lever_et_le_coucher_sont_ceux_de_lorient_en_decembre() {
    Banc b(72);
    b.composer();
    for (int j = 0; j < b.c.nb_jours; ++j) {
        const soleil::LeverCoucher &s = b.c.jours[j].soleil;
        VERIFIER(s.situation == soleil::Situation::Normal);
        const int lever_min = heure_locale_de(s.lever_s) * 60 + minute_locale_de(s.lever_s);
        const int coucher_min = heure_locale_de(s.coucher_s) * 60 + minute_locale_de(s.coucher_s);
        VERIFIER(lever_min >= 8 * 60 + 40 && lever_min <= 8 * 60 + 55);      // 8 h 47 à Lorient le 9 décembre
        VERIFIER(coucher_min >= 17 * 60 + 8 && coucher_min <= 17 * 60 + 25); // 17 h 18
    }
    return 0;
}

// Les mêmes heures de lever et de coucher que le lecteur de Vigie (meteo::natif::remplir_soleil, meteo_natif_commun.hpp) : jour par jour
// même appel de soleil::lever_coucher_e5 sur le minuit local ; au pôle, la page lit la situation (nuit ou jour polaire), le lecteur la
// range en lever == coucher (nuit) ou minuit à fin du jour (jour).
constexpr int le_lever_et_le_coucher_sont_ceux_du_lecteur_de_vigie() {
    Banc b(72);
    b.composer();
    VERIFIER(b.c.nb_jours == 3); // 9, 10 et 11 décembre : la fenêtre part de minuit et dure 72 heures
    for (int j = 0; j < b.c.nb_jours; ++j) {
        meteo::Jour k;
        k.date_s = b.c.jours[j].debut_s -
                   detail::seconde_du_jour(b.c.jours[j].debut_s, FUSEAU); // minuit local, comme Jour::date_s
        meteo::natif::remplir_soleil(k, k.date_s + 86400, LAT_E5, LON_E5);
        VERIFIER(k.lever_s == b.c.jours[j].soleil.lever_s && k.coucher_s == b.c.jours[j].soleil.coucher_s);
    }
    // au Svalbard (78 N, 15 E) : nuit polaire en décembre, jour polaire en juin
    Banc nuit(24);
    ecran::ciel72::composer(Entrees{&nuit.p, &FUSEAU, 7800000, 1500000}, nuit.c);
    VERIFIER(nuit.c.nb == 24 && nuit.c.jours[0].soleil.situation == soleil::Situation::NuitPolaire);
    meteo::Jour k;
    k.date_s = nuit.c.jours[0].debut_s - detail::seconde_du_jour(nuit.c.jours[0].debut_s, FUSEAU);
    meteo::natif::remplir_soleil(k, k.date_s + 86400, 7800000, 1500000);
    VERIFIER(k.sans_soleil() && k.lever_s == k.date_s);
    return 0;
}

// Des sources qui ne donnent que 24 heures (repli Open-Meteo, MET Norway, NWS : ni nuages ni lumière) ou 35 (AROME outre-mer) : la page
// compose ce qu'on lui donne, sans inventer le reste.
constexpr int une_fenetre_plus_courte_que_72_heures_est_composee_telle_quelle() {
    Banc b(35);
    b.composer();
    VERIFIER(b.c.nb == 35 && b.c.nb_jours == 2); // 9 décembre, puis 10 décembre jusqu'à 10 h
    Banc c(24);
    for (int i = 0; i < 24; ++i) {
        visuel::HeureFrise &h = c.p.heures[i];
        h.nuages_hauts_pct = visuel::PCT_INCONNU;
        h.nuages_moyens_pct = visuel::PCT_INCONNU;
        h.nuages_bas_pct = visuel::PCT_INCONNU;
        h.lumiere_wm2 = visuel::INCONNU;
    }
    c.composer();
    VERIFIER(c.c.nb == 24 && c.c.nb_jours == 1 && !c.c.nuages_connus);
    VERIFIER(c.c.h[12].lumiere_wm2 == visuel::INCONNU &&
             c.c.h[12].soleil_pm == 500); // ni clair ni couvert : pas de soleil inventé
    VERIFIER(c.c.h[12].temp_dix == 100 && c.c.h[12].heure == 12);
    return 0;
}

constexpr int une_serie_avec_un_trou_s_arrete_au_trou() {
    Banc b(72);
    b.p.heures[30].instant_s += 3600; // l'heure 30 saute une heure
    b.composer();
    VERIFIER(b.c.nb == 30); // 30 heures justes plutôt que 72 avec un trou
    return 0;
}

constexpr int la_pluie_inconnue_n_est_pas_une_pluie_nulle() {
    Banc b(72);
    b.p.heures[5].pluie_cent_mm = visuel::INCONNU_DIX; // inconnue
    b.p.heures[6].pluie_cent_mm = 0;                   // mesurée : pas de pluie
    b.p.heures[7].pluie_cent_mm = 9;                   // 0,09 mm : en dessous de la barre
    b.p.heures[8].pluie_cent_mm = 10;                  // 0,1 mm/h : la plus petite barre
    b.composer();
    VERIFIER(b.c.h[5].pluie_cent == visuel::INCONNU_DIX && !visuel::pluie_visible(b.c.h[5].pluie_cent));
    VERIFIER(b.c.h[6].pluie_cent == 0 && !visuel::pluie_visible(b.c.h[6].pluie_cent));
    VERIFIER(b.c.h[7].pluie_cent == 9 && !visuel::pluie_visible(b.c.h[7].pluie_cent));
    VERIFIER(b.c.h[8].pluie_cent == 10 && visuel::pluie_visible(b.c.h[8].pluie_cent));
    return 0;
}

constexpr int la_pointe_est_le_sommet_de_chaque_episode_assez_fort() {
    Banc b(72);
    // épisode 1 : 20 h → 23 h, sommet 2,6 mm/h à 21 h ; épisode 2 : 40 h seul à 1,9 mm/h (trop faible) ; épisode 3 : 50 h → 52 h, 9 mm/h
    b.p.heures[20].pluie_cent_mm = 80;
    b.p.heures[21].pluie_cent_mm = 260;
    b.p.heures[22].pluie_cent_mm = 120;
    b.p.heures[40].pluie_cent_mm = 190;
    b.p.heures[50].pluie_cent_mm = 300;
    b.p.heures[51].pluie_cent_mm = 900;
    b.p.heures[52].pluie_cent_mm = 400;
    b.composer();
    VERIFIER(b.c.nb_pointes == 2);
    VERIFIER(b.c.pointes[0].heure == 21 && b.c.pointes[0].cent_mm_h == 260);
    VERIFIER(b.c.pointes[1].heure == 51 && b.c.pointes[1].cent_mm_h == 900);
    // un épisode qui va jusqu'au bout de la fenêtre a quand même sa pointe
    Banc d(72);
    d.p.heures[70].pluie_cent_mm = 250;
    d.p.heures[71].pluie_cent_mm = 600;
    d.composer();
    VERIFIER(d.c.nb_pointes == 1 && d.c.pointes[0].heure == 71);
    return 0;
}

constexpr int la_part_de_soleil_compare_la_lumiere_au_ciel_clair() {
    Banc b(72);
    // Le midi solaire de Lorient tombe vers 13 h 05 (fuseau +1 h) : les heures 12 et 13 ont toutes deux un ciel clair de ~300 W/m².
    for (int i = 0; i < 72; ++i) {
        b.p.heures[i].lumiere_wm2 = 0;
    }
    b.p.heures[12].lumiere_wm2 = 290; // presque tout le ciel clair
    b.p.heures[13].lumiere_wm2 = 100; // un tiers
    b.p.heures[11].lumiere_wm2 = 0;   // le soleil est levé, la lumière est nulle : couvert
    b.composer();
    VERIFIER(b.c.h[12].soleil_pm >= 850 && b.c.h[12].soleil_pm <= 1000);
    VERIFIER(b.c.h[13].soleil_pm >= 200 && b.c.h[13].soleil_pm <= 450);
    VERIFIER(b.c.h[11].soleil_pm <= 20);
    return 0;
}

constexpr int sans_lumiere_la_part_de_soleil_vient_des_nuages() {
    Banc b(72);
    for (int i = 0; i < 72; ++i) {
        b.p.heures[i].lumiere_wm2 = visuel::INCONNU;
    }
    b.p.heures[12].nuages_bas_pct = 100;   // 1 - 0,85 = 150 ‰
    b.p.heures[13].nuages_moyens_pct = 40; // 1 - 0,85 x 0,4 = 660 ‰
    b.p.heures[14].nuages_hauts_pct = 100; // les nuages hauts ne cachent pas le soleil dans ce modèle : 1000 ‰
    b.composer();
    VERIFIER(b.c.h[12].soleil_pm == 150);
    VERIFIER(b.c.h[13].soleil_pm == 660);
    VERIFIER(b.c.h[14].soleil_pm == 1000);
    // sans lumière ni nuages : ni clair ni couvert
    Banc d(72);
    for (int i = 0; i < 72; ++i) {
        d.p.heures[i].lumiere_wm2 = visuel::INCONNU;
        d.p.heures[i].nuages_bas_pct = visuel::INCONNU;
        d.p.heures[i].nuages_moyens_pct = visuel::INCONNU;
        d.p.heures[i].nuages_hauts_pct = visuel::INCONNU;
    }
    d.composer();
    VERIFIER(d.c.h[12].soleil_pm == 500 && !d.c.nuages_connus);
    VERIFIER(d.c.h[12].nuage[HAUT] == -1 && d.c.h[12].nuage[MOYEN] == -1 && d.c.h[12].nuage[BAS] == -1);
    return 0;
}

constexpr int les_extremes_de_temperature_ignorent_les_valeurs_inconnues() {
    Banc b(72);
    b.p.heures[3].temp_dix = 150;
    b.p.heures[4].temp_dix = -20;
    b.p.heures[5].temp_dix = visuel::INCONNU_DIX;
    b.composer();
    VERIFIER(b.c.temp_min_dix == -20 && b.c.temp_max_dix == 150);
    Banc d(72);
    for (int i = 0; i < 72; ++i) {
        d.p.heures[i].temp_dix = visuel::INCONNU_DIX;
    }
    d.composer();
    VERIFIER(d.c.temp_min_dix == visuel::INCONNU_DIX && d.c.temp_max_dix == visuel::INCONNU_DIX);
    return 0;
}

constexpr int l_heure_locale_de_chaque_colonne_suit_le_fuseau() {
    Banc b(72);
    b.composer();
    VERIFIER(b.c.h[0].heure == 0 && b.c.h[0].minute == 0);
    VERIFIER(b.c.h[13].heure == 13 && b.c.h[24].heure == 0 && b.c.h[71].heure == 23);
    // un fuseau à la demi-heure : les minutes ne sont pas perdues
    constexpr heure::Fuseau kolkata = heure::fuseau_fixe(19800);
    Banc d(72);
    ecran::ciel72::composer(Entrees{&d.p, &kolkata, LAT_E5, LON_E5}, d.c);
    VERIFIER(d.c.h[0].minute == 30);
    return 0;
}

// ---- la courbe du soleil ---------------------------------------------------------------------------------------------------------

constexpr int la_courbe_du_soleil_est_une_parabole_entre_le_lever_et_le_coucher() {
    Banc b(72);
    b.composer();
    const soleil::LeverCoucher &s = b.c.jours[0].soleil;
    const std::int64_t midi = s.lever_s + (s.coucher_s - s.lever_s) / 2;
    VERIFIER(hauteur_soleil_pm(b.c, midi) >= 998);            // le sommet
    VERIFIER(hauteur_soleil_pm(b.c, s.lever_s - 3600) == -1); // avant le lever : couché
    VERIFIER(hauteur_soleil_pm(b.c, s.coucher_s + 60) == -1); // après le coucher
    VERIFIER(hauteur_soleil_pm(b.c, s.lever_s) <= 0 || hauteur_soleil_pm(b.c, s.lever_s) == -1); // sur l'horizon
    const std::int64_t sixieme = s.lever_s + (s.coucher_s - s.lever_s) / 6; // 4 x (1/6) x (5/6) = 556 ‰
    VERIFIER(hauteur_soleil_pm(b.c, sixieme) >= 553 && hauteur_soleil_pm(b.c, sixieme) <= 558);
    const std::int64_t quart = s.lever_s + (s.coucher_s - s.lever_s) /
                                               4; // 4 x (1/4) x (3/4) = 750 ‰ : une parabole, pas une sinusoïde (707 ‰)
    VERIFIER(hauteur_soleil_pm(b.c, quart) >= 747 && hauteur_soleil_pm(b.c, quart) <= 752);
    // le lendemain a sa propre courbe
    const soleil::LeverCoucher &s2 = b.c.jours[1].soleil;
    VERIFIER(hauteur_soleil_pm(b.c, s2.lever_s + (s2.coucher_s - s2.lever_s) / 2) >= 998);
    return 0;
}

// ---- le creux de la nuit ---------------------------------------------------------------------------------------------------------

constexpr int le_creux_de_nuit_va_du_coucher_au_lever_en_passant_par_son_point_bas() {
    Banc b(72);
    b.composer();
    const soleil::LeverCoucher &j0 = b.c.jours[0].soleil;
    const soleil::LeverCoucher &j1 = b.c.jours[1].soleil;
    VERIFIER(creux_nuit_pm(b.c, j0.coucher_s + 1) >= 0 &&
             creux_nuit_pm(b.c, j0.coucher_s + 1) <= 5); // au coucher : sur l'horizon
    VERIFIER(creux_nuit_pm(b.c, j1.lever_s - 1) >= 0 && creux_nuit_pm(b.c, j1.lever_s - 1) <= 5); // au lever : de même
    const std::int64_t milieu = j0.coucher_s + (j1.lever_s - j0.coucher_s) / 2;
    VERIFIER(creux_nuit_pm(b.c, milieu) >= 998); // le plus bas, au milieu de la nuit
    const std::int64_t quart = j0.coucher_s + (j1.lever_s - j0.coucher_s) / 4;
    VERIFIER(creux_nuit_pm(b.c, quart) >= 747 &&
             creux_nuit_pm(b.c, quart) <= 752);            // la même parabole que le jour, retournée
    VERIFIER(creux_nuit_pm(b.c, j0.lever_s + 3600) == -1); // en plein jour : pas de creux
    VERIFIER(creux_nuit_pm(b.c, j1.coucher_s - 60) == -1);
    return 0;
}

// Une fenêtre qui part entre minuit et le lever (3 h) a besoin du coucher d'HIER pour son premier creux ; celle qui finit après le coucher
// (20 h), du lever de DEMAIN pour le dernier. Chacun est le jour voisin : à 24 h près du lever du premier ou du dernier jour de la fenêtre.
constexpr int le_creux_d_une_fenetre_qui_part_ou_finit_de_nuit_a_ses_deux_bouts() {
    Banc tot(72);
    for (int i = 0; i < 72; ++i) {
        tot.p.heures[i].instant_s += 3 * 3600; // la fenêtre part à 3 h le 9 décembre : la nuit a commencé hier soir
    }
    tot.composer();
    VERIFIER(tot.c.soleil_avant.situation == soleil::Situation::Normal);
    const std::int64_t ecart_avant = tot.c.jours[0].soleil.lever_s - tot.c.soleil_avant.lever_s;
    VERIFIER(ecart_avant > 86000 && ecart_avant < 87000);          // le lever d'hier, un jour avant celui d'aujourd'hui
    VERIFIER(tot.c.soleil_avant.coucher_s < tot.c.debut_s);        // et son coucher est avant la fenêtre
    const int au_debut = creux_nuit_pm(tot.c, tot.c.debut_s + 60); // 3 h 01 : la nuit a commencé hier à 17 h 20
    VERIFIER(au_debut > 0 && au_debut < 1000);

    Banc tard(72);
    for (int i = 0; i < 72; ++i) {
        tard.p.heures[i].instant_s += 20 * 3600; // la fenêtre part à 20 h le 9 décembre et finit à 20 h le 12
    }
    tard.composer();
    VERIFIER(tard.c.soleil_apres.situation == soleil::Situation::Normal);
    const std::int64_t ecart_apres = tard.c.soleil_apres.lever_s - tard.c.jours[tard.c.nb_jours - 1].soleil.lever_s;
    VERIFIER(ecart_apres > 86000 && ecart_apres < 87000); // le lever de demain, un jour après celui du dernier jour
    VERIFIER(tard.c.soleil_apres.lever_s > tard.c.debut_s + 72 * 3600); // et il est après la fin de la fenêtre
    VERIFIER(creux_nuit_pm(tard.c, tard.c.debut_s + 72 * 3600 - 60) >
             0); // à 20 h le dernier jour il fait nuit : le creux va jusqu'au bord
    return 0;
}

constexpr int en_nuit_polaire_le_creux_est_au_plus_bas_toute_la_journee() {
    Banc b(24);
    ecran::ciel72::composer(Entrees{&b.p, &FUSEAU, 7800000, 1500000},
                            b.c); // Svalbard en décembre : le soleil ne se lève pas
    VERIFIER(b.c.jours[0].soleil.situation == soleil::Situation::NuitPolaire);
    VERIFIER(creux_nuit_pm(b.c, b.c.debut_s + 3600) == 1000 && creux_nuit_pm(b.c, b.c.debut_s + 23 * 3600) == 1000);
    VERIFIER(hauteur_soleil_pm(b.c, b.c.debut_s + 12 * 3600) == -1); // et il n'y a pas de parabole de jour
    return 0;
}

// ---- le tampon du ciel -----------------------------------------------------------------------------------------------------------

constexpr int rouge5(std::uint16_t v) { return (v >> 11) & 31; }
constexpr int vert6(std::uint16_t v) { return (v >> 5) & 63; }
constexpr int bleu5(std::uint16_t v) { return v & 31; }

constexpr int luminosite(std::uint16_t v) {
    return rouge5(v) * 8 + vert6(v) * 4 + bleu5(v) * 8;
} // somme des canaux, 0..765

struct Image {
    std::uint16_t px[48 * 40] = {};
    constexpr std::uint16_t en(int x, int y) const { return px[y * 48 + x]; }
};

constexpr Trame petite_trame() {
    Trame t;
    t.largeur = 48;
    t.hauteur = 40;
    t.echelle_pm = 145; // 40 / 276
    t.h_soleil = 30;
    t.epaisseur_courbe_16 = 20;
    t.centre_nappe[HAUT] = 8;
    t.centre_nappe[MOYEN] = 16;
    t.centre_nappe[BAS] = 26;
    t.epaisseur_nappe[HAUT] = 5;
    t.epaisseur_nappe[MOYEN] = 7;
    t.epaisseur_nappe[BAS] = 10;
    return t;
}

constexpr int le_ciel_de_nuit_est_sombre_et_celui_de_midi_est_bleu() {
    Banc b(24); // 24 heures à partir de minuit : 2 px par heure
    b.composer();
    Image im;
    dessiner(b.c, petite_trame(), im.px, 48);
    // minuit (colonne 2) : sombre ; midi solaire (colonne 25) : plus clair et plus bleu que rouge
    VERIFIER(luminosite(im.en(2, 20)) < 200);
    VERIFIER(luminosite(im.en(25, 3)) > luminosite(im.en(2, 20)) + 100);
    VERIFIER(bleu5(im.en(25, 3)) * 8 > rouge5(im.en(25, 3)) * 8); // le ciel de jour tire sur le bleu
    // au-dessus de la courbe (à 40 - 30 = 10 px du haut), pas d'or : plus de disque au sommet (ADR-0040)
    VERIFIER(rouge5(im.en(25, 2)) < 24 || bleu5(im.en(25, 2)) > 14);
    return 0;
}

constexpr int le_tampon_est_trame_donc_un_degrade_ne_fait_pas_de_bandes() {
    Banc b(24);
    b.composer();
    Image im;
    dessiner(b.c, petite_trame(), im.px, 48);
    // sur une ligne de nuit (le haut du ciel, colonnes 0..7), au moins deux valeurs voisines différentes dans un dégradé lent : le
    // tramage alterne les deux niveaux possibles d'un canal
    int distinctes = 0;
    for (int x = 1; x < 8; ++x) {
        if (im.en(x, 4) != im.en(x - 1, 4)) {
            ++distinctes;
        }
    }
    VERIFIER(distinctes >= 1);
    return 0;
}

constexpr int une_nappe_pleine_est_claire_et_une_couverture_inconnue_ne_dessine_rien() {
    Banc b(24);
    for (int i = 0; i < 24; ++i) {
        b.p.heures[i].nuages_bas_pct = 100;
    }
    b.composer();
    Image avec;
    dessiner(b.c, petite_trame(), avec.px, 48);
    // la nappe basse est centrée sur la ligne 26, épaisse de 10 + 1,4 px à pleine couverture : claire au centre, sombre au-dessus
    VERIFIER(luminosite(avec.en(2, 26)) > 400);
    VERIFIER(luminosite(avec.en(2, 26)) > luminosite(avec.en(2, 12)) + 250);
    VERIFIER(luminosite(avec.en(2, 18)) < 250); // entre la nappe moyenne (absente) et la basse : le ciel nu
    // la même couverture INCONNUE : rien n'est dessiné (jamais une nappe de 0 % qui ressemble à un ciel clair)
    Banc inconnu(24);
    for (int i = 0; i < 24; ++i) {
        inconnu.p.heures[i].nuages_bas_pct = visuel::INCONNU;
        inconnu.p.heures[i].nuages_moyens_pct = visuel::INCONNU;
        inconnu.p.heures[i].nuages_hauts_pct = visuel::INCONNU;
    }
    inconnu.composer();
    Image sans;
    dessiner(inconnu.c, petite_trame(), sans.px, 48);
    VERIFIER(luminosite(sans.en(2, 26)) < 250);
    return 0;
}

constexpr int la_nappe_est_plus_fine_quand_la_couverture_baisse() {
    Banc b(24);
    for (int i = 0; i < 24; ++i) {
        b.p.heures[i].nuages_bas_pct = i < 12 ? 100 : 30;
    }
    b.composer();
    Image im;
    dessiner(b.c, petite_trame(), im.px, 48);
    // à 100 % la nappe couvre jusqu'à ~5,7 px de part et d'autre de la ligne 26 ; à 30 %, ~2,6 px
    VERIFIER(luminosite(im.en(4, 31)) > luminosite(im.en(44, 31)) + 150);
    return 0;
}

constexpr int le_tampon_ne_deborde_pas_sur_le_pas_de_ligne() {
    Banc b(24);
    b.composer();
    std::uint16_t px[60 * 40] = {};
    for (std::uint16_t &v : px) {
        v = 0xABCD; // sentinelle
    }
    dessiner(b.c, petite_trame(), px, 60); // lignes de 60 pixels, ciel de 48 : les 12 derniers ne sont pas à nous
    for (int y = 0; y < 40; ++y) {
        for (int x = 48; x < 60; ++x) {
            VERIFIER(px[y * 60 + x] == 0xABCD);
        }
        VERIFIER(px[y * 60 + 47] != 0xABCD); // et les 48 premiers sont écrits
    }
    return 0;
}

constexpr int un_ciel_vide_ne_touche_pas_au_tampon() {
    Ciel vide;
    std::uint16_t px[48 * 40] = {};
    px[0] = 0x1234;
    dessiner(vide, petite_trame(), px, 48);
    VERIFIER(px[0] == 0x1234 && px[48 * 40 - 1] == 0);
    Banc b(24);
    b.composer();
    dessiner(b.c, petite_trame(), nullptr, 48); // tampon nul : rien à écrire, rien ne plante
    Trame zero = petite_trame();
    zero.largeur = 0;
    dessiner(b.c, zero, px, 48);
    VERIFIER(px[0] == 0x1234);
    return 0;
}

constexpr int la_palette_est_ordonnee() {
    // la pointe de pluie s'écrit au-dessus d'un palier de l'échelle de l'accueil : on ne la pose pas entre deux couleurs
    bool palier = false;
    for (const int p : visuel::PALIERS_RADAR_CENT) {
        palier = palier || p == SEUIL_POINTE_CENT;
    }
    VERIFIER(palier);
    VERIFIER(kPalette.opa_nappe[HAUT] < kPalette.opa_nappe[MOYEN] &&
             kPalette.opa_nappe[MOYEN] < kPalette.opa_nappe[BAS]);
    return 0;
}

// ---- les jours, les nuages et le crépuscule : ce que les tests du dessus ne voyaient pas -------------------------------------------

// Une fenêtre qui part à 20 h : le premier jour est court, le deuxième commence au minuit LOCAL qui suit (pas 24 h après le début).
constexpr int une_fenetre_qui_part_le_soir_change_de_jour_a_minuit() {
    Banc b(72);
    for (int i = 0; i < 72; ++i) {
        b.p.heures[i].instant_s += 20 * 3600; // 20 h locale
    }
    b.composer();
    VERIFIER(b.c.nb_jours == 4); // 20 h du 9 au 20 h du 12 : les jours 9, 10, 11 et 12
    VERIFIER(b.c.jours[0].debut_s == b.c.debut_s);
    for (int j = 1; j < 4; ++j) {
        VERIFIER(b.c.jours[j].debut_s == MINUIT_LOCAL_S + static_cast<std::int64_t>(j) * 86400);
    }
    return 0;
}

constexpr int les_nuages_ne_sont_connus_que_si_un_etage_l_est() {
    Banc clair(24); // 0 % partout : une mesure, pas un manque
    clair.composer();
    VERIFIER(clair.c.nuages_connus);
    Banc inconnu(24);
    for (int i = 0; i < 24; ++i) {
        inconnu.p.heures[i].nuages_bas_pct = visuel::INCONNU;
        inconnu.p.heures[i].nuages_moyens_pct = visuel::INCONNU;
        inconnu.p.heures[i].nuages_hauts_pct = visuel::INCONNU;
    }
    inconnu.composer();
    VERIFIER(!inconnu.c.nuages_connus);
    Banc un_seul(24);
    for (int i = 0; i < 24; ++i) {
        un_seul.p.heures[i].nuages_bas_pct = visuel::INCONNU;
        un_seul.p.heures[i].nuages_moyens_pct = visuel::INCONNU;
    }
    un_seul.composer();
    VERIFIER(un_seul.c.nuages_connus); // les hauts restent connus
    return 0;
}

// ---- la couverture TOTALE, seule connue (AROME Outre-mer) : UNE couche sur la rangée du milieu (ADR-0033, point 12) ------------------

// Une source sans aucun étage de nuages : seule `nuages_total_pct` est remplie par le test.
constexpr void sans_etages(Banc &b, int nb) {
    for (int i = 0; i < nb; ++i) {
        b.p.heures[i].nuages_bas_pct = visuel::INCONNU;
        b.p.heures[i].nuages_moyens_pct = visuel::INCONNU;
        b.p.heures[i].nuages_hauts_pct = visuel::INCONNU;
    }
}

constexpr int sans_etage_la_couverture_totale_devient_une_couche_unique() {
    Banc b(24);
    sans_etages(b, 24);
    for (int i = 0; i < 24; ++i) {
        b.p.heures[i].nuages_total_pct = i * 4; // 0, 4 ... 92 %
    }
    b.p.heures[5].nuages_total_pct = visuel::INCONNU;
    b.p.heures[6].nuages_total_pct = 101; // hors 0..100 : inconnue aussi
    b.composer();
    VERIFIER(b.c.couche_connue && !b.c.nuages_connus);
    VERIFIER(b.c.h[0].couche == 0); // 0 % est une mesure (« ciel dégagé »), pas un manque
    VERIFIER(b.c.h[1].couche == 4 && b.c.h[23].couche == 92);
    VERIFIER(b.c.h[5].couche == -1 && b.c.h[6].couche == -1);
    for (int i = 0; i < 24; ++i) {
        VERIFIER(b.c.h[i].nuage[HAUT] == -1 && b.c.h[i].nuage[MOYEN] == -1 &&
                 b.c.h[i].nuage[BAS] == -1); // jamais un étage inventé
    }
    // ni étage ni couverture totale : rien n'est connu, rien n'est dessiné
    Banc rien(24);
    sans_etages(rien, 24);
    rien.composer();
    VERIFIER(!rien.c.couche_connue && !rien.c.nuages_connus);
    // seule la dernière heure donne sa couverture : la couche existe, pour cette heure-là
    Banc une(24);
    sans_etages(une, 24);
    une.p.heures[23].nuages_total_pct = 55;
    une.composer();
    VERIFIER(une.c.couche_connue && une.c.h[23].couche == 55 && une.c.h[22].couche == -1);
    return 0;
}

constexpr int des_qu_une_heure_donne_un_etage_la_couverture_totale_n_est_plus_dessinee() {
    Banc b(24);
    sans_etages(b, 24);
    for (int i = 0; i < 24; ++i) {
        b.p.heures[i].nuages_total_pct = 80;
    }
    b.p.heures[10].nuages_bas_pct = 30; // un seul étage, au milieu de la fenêtre
    b.composer();
    VERIFIER(b.c.nuages_connus && !b.c.couche_connue);
    for (int i = 0; i < 24; ++i) {
        VERIFIER(b.c.h[i].couche == -1); // pas une heure en couche : les étages parlent seuls, aucune étiquette ne ment
    }
    // l'étage de la toute dernière heure suffit aussi
    Banc fin(24);
    sans_etages(fin, 24);
    for (int i = 0; i < 24; ++i) {
        fin.p.heures[i].nuages_total_pct = 80;
    }
    fin.p.heures[23].nuages_hauts_pct = 0; // 0 % est une mesure
    fin.composer();
    VERIFIER(fin.c.nuages_connus && !fin.c.couche_connue && fin.c.h[0].couche == -1);
    return 0;
}

constexpr int la_couche_unique_regle_le_soleil_comme_un_etage_moyen_ou_bas() {
    Banc b(72);
    sans_etages(b, 72);
    b.p.heures[12].nuages_total_pct = 100; // 1 - 0,85 = 150 ‰
    b.p.heures[13].nuages_total_pct = 40;  // 660 ‰
    b.p.heures[14].nuages_total_pct = 0;   // un ciel dégagé mesuré : 1000 ‰
    b.composer();                          // heures[15] : rien de connu, ni clair ni couvert
    VERIFIER(b.c.h[12].soleil_pm == 150 && b.c.h[13].soleil_pm == 660 && b.c.h[14].soleil_pm == 1000);
    VERIFIER(b.c.h[15].soleil_pm == 500);
    // la lumière mesurée l'emporte toujours sur la couverture
    Banc m(72);
    sans_etages(m, 72);
    m.p.heures[12].nuages_total_pct = 100;
    m.p.heures[12].lumiere_wm2 = 120;
    m.composer();
    VERIFIER(m.c.h[12].soleil_pm == visuel::part_ciel_clair_pm(120, visuel::ciel_clair_wm2(soleil::hauteur_deg(
                                                                        m.p.heures[12].instant_s + 1800,
                                                                        soleil::detail::degres_depuis_e5(LAT_E5),
                                                                        soleil::detail::degres_depuis_e5(LON_E5)))));
    return 0;
}

constexpr int la_couche_unique_est_dessinee_comme_une_nappe_du_milieu_et_pas_comme_un_autre_etage() {
    Banc couche(24);
    sans_etages(couche, 24);
    Banc moyen(
        24); // les mêmes prévisions, avec la couverture donnée par l'étage du milieu (les hauts et les bas restent à 0 %)
    Banc bas(24);
    for (int i = 0; i < 24; ++i) {
        couche.p.heures[i].nuages_total_pct = 100;
        moyen.p.heures[i].nuages_moyens_pct = 100;
        bas.p.heures[i].nuages_bas_pct = 100;
    }
    couche.composer();
    moyen.composer();
    bas.composer();
    Image a, b, c;
    dessiner(couche.c, petite_trame(), a.px, 48);
    dessiner(moyen.c, petite_trame(), b.px, 48);
    dessiner(bas.c, petite_trame(), c.px, 48);
    // la couche unique est dessinée au pixel près comme la nappe du milieu pleine (fond, étoiles, lueurs et nappe) ...
    bool pareil_que_le_milieu = true;
    bool pareil_que_le_bas = true;
    for (int i = 0; i < 48 * 40; ++i) {
        pareil_que_le_milieu = pareil_que_le_milieu && a.px[i] == b.px[i];
        pareil_que_le_bas = pareil_que_le_bas && a.px[i] == c.px[i];
    }
    VERIFIER(pareil_que_le_milieu);
    // ... et pas comme celle du bas ou du haut : elle est sur la rangée du milieu (centre 16, demi-épaisseur 5,7 px à pleine couverture)
    VERIFIER(!pareil_que_le_bas);
    VERIFIER(luminosite(a.en(2, 16)) > 400 && luminosite(a.en(2, 16)) > luminosite(a.en(2, 8)) + 250);
    VERIFIER(luminosite(a.en(2, 26)) <
             250); // la rangée du bas reste un ciel nu : l'altitude des nuages n'est pas connue
    return 0;
}

constexpr int la_couche_unique_voile_les_etoiles_et_pale_la_lueur_comme_un_etage_moyen() {
    // Les étoiles de la nuit sont voilées par les nuages moyens et bas, et la lueur de l'aube pâlit : la couche unique (la couverture totale
    // d'une source sans étages) fait pareil, à pixel près, à toute couverture. Sinon un ciel « couvert à 70 % » garderait ses étoiles.
    for (const int pct : {30, 70}) {
        Banc couche(24);
        sans_etages(couche, 24);
        Banc moyen(24);
        for (int i = 0; i < 24; ++i) {
            couche.p.heures[i].nuages_total_pct = pct;
            moyen.p.heures[i].nuages_moyens_pct = pct;
        }
        couche.composer();
        moyen.composer();
        Image a, b;
        dessiner(couche.c, petite_trame(), a.px, 48);
        dessiner(moyen.c, petite_trame(), b.px, 48);
        bool pareil = true;
        for (int i = 0; i < 48 * 40; ++i) {
            pareil = pareil && a.px[i] == b.px[i];
        }
        VERIFIER(pareil);
    }
    return 0;
}

constexpr int le_crepuscule_monte_sur_quarante_deux_minutes_de_chaque_cote_du_lever() {
    Banc b(24);
    b.composer();
    const soleil::LeverCoucher &s = b.c.jours[0].soleil;
    VERIFIER(detail::crepuscule_pm(b.c, s.lever_s) >= 495 &&
             detail::crepuscule_pm(b.c, s.lever_s) <= 505); // à moitié levé : 500 ‰
    VERIFIER(detail::crepuscule_pm(b.c, s.lever_s - 2520) == 0);
    VERIFIER(detail::crepuscule_pm(b.c, s.lever_s - 3600) == 0);
    VERIFIER(detail::crepuscule_pm(b.c, s.lever_s + 2520) == 1000);
    VERIFIER(detail::crepuscule_pm(b.c, s.lever_s + (s.coucher_s - s.lever_s) / 2) == 1000);
    VERIFIER(detail::crepuscule_pm(b.c, s.coucher_s) >= 495 && detail::crepuscule_pm(b.c, s.coucher_s) <= 505);
    return 0;
}

constexpr int la_nuit_noire_laisse_vingt_quatre_minutes_autour_du_lever_et_du_coucher() {
    Banc b(72);
    b.composer();
    const soleil::LeverCoucher &s = b.c.jours[0].soleil;
    VERIFIER(!detail::nuit_noire(b.c, s.lever_s + 3 * 3600)); // plein jour
    VERIFIER(detail::nuit_noire(b.c, b.c.debut_s));           // minuit
    VERIFIER(!detail::nuit_noire(b.c, s.lever_s - 1300));     // l'aube commence
    VERIFIER(detail::nuit_noire(b.c, s.lever_s - 1500));      // encore la nuit
    VERIFIER(!detail::nuit_noire(b.c, s.coucher_s + 1300));   // le crépuscule finit
    VERIFIER(detail::nuit_noire(b.c, s.coucher_s + 1500));    // la nuit est tombée
    return 0;
}

// ---- le tampon : la courbe, la lumière, le tramage, le pas de ligne ----------------------------------------------------------------

constexpr bool proche_de(std::uint16_t v, std::uint32_t rgb, int tolerance) {
    const int r = static_cast<int>((rgb >> 16) & 255U);
    const int g = static_cast<int>((rgb >> 8) & 255U);
    const int b = static_cast<int>(rgb & 255U);
    const auto ecart = [](int a, int c) { return a > c ? a - c : c - a; };
    return ecart(rouge5(v) * 8, r) <= tolerance && ecart(vert6(v) * 4, g) <= tolerance &&
           ecart(bleu5(v) * 8, b) <= tolerance;
}

// Une courbe plus épaisse que celle de petite_trame (1,8 px au lieu de 0,2) pour que son centre soit franc.
constexpr Trame trame_epaisse() {
    Trame t = petite_trame();
    t.epaisseur_courbe_16 = 200;
    return t;
}

constexpr int la_courbe_du_soleil_est_opaque_en_son_centre() {
    Banc b(24);
    b.composer();
    Image im;
    dessiner(b.c, trame_epaisse(), im.px, 48);
    // au quart de la journée la courbe est à sin(45°) = 707 ‰ de sa hauteur (30 px) ; le ciel est dégagé : or franc
    const soleil::LeverCoucher &s = b.c.jours[0].soleil;
    const std::int64_t t = s.lever_s + (s.coucher_s - s.lever_s) / 4;
    const int x = static_cast<int>((t - b.c.debut_s) / 1800) -
                  1; // la colonne dont le centre est le plus près (2 colonnes par heure)
    const int hauteur =
        hauteur_soleil_pm(b.c, b.c.debut_s + (2 * static_cast<std::int64_t>(x) + 1) * 86400 / 96) * 30 / 1000;
    const int y = 40 - hauteur;
    VERIFIER(proche_de(im.en(x, y), kPalette.soleil_or, 12));
    return 0;
}

// La lumière prévue est une aire d'or SOUS la courbe du soleil, de hauteur « part de soleil x hauteur de la courbe » (ADR-0040). Au grand
// soleil (la lumière mesurée dépasse le ciel clair), elle remplit l'arc ; au-dessus de la courbe et la nuit, rien ne change.
constexpr int au_grand_soleil_la_lumiere_remplit_l_arc() {
    Banc sans(24), avec(24);
    for (int i = 0; i < 24; ++i) {
        avec.p.heures[i].lumiere_wm2 = 1999;
    }
    sans.composer();
    avec.composer();
    VERIFIER(avec.c.h[12].soleil_pm == 1000 &&
             sans.c.h[12].soleil_pm == 1000); // la même courbe d'or : seule l'aire change
    Image a, b;
    dessiner(sans.c, petite_trame(), a.px, 48);
    dessiner(avec.c, petite_trame(), b.px, 48);
    // à midi, sous la courbe (à 10 px du haut) : de l'or, plus de rouge que le ciel ; jusqu'en bas
    VERIFIER(rouge5(b.en(25, 20)) > rouge5(a.en(25, 20)) + 4);
    VERIFIER(rouge5(b.en(25, 38)) > rouge5(a.en(25, 38)));
    // au-dessus de la courbe et la nuit : rien de changé
    VERIFIER(b.en(25, 3) == a.en(25, 3));
    VERIFIER(b.en(2, 30) == a.en(2, 30));
    return 0;
}

// À moitié de soleil, l'aire monte à mi-hauteur de la courbe : à midi la courbe est à 30 px de l'horizon, l'aire à 15 px (25 px du haut).
constexpr int la_moitie_du_soleil_remplit_la_moitie_de_l_arc() {
    Banc b(24);
    b.composer();
    for (int i = 0; i < 24; ++i) {
        b.c.h[i].soleil_pm = 500;
    }
    Image ref, im;
    dessiner(b.c, petite_trame(), ref.px, 48); // la même courbe, sans lumière connue : sans aire
    for (int i = 0; i < 24; ++i) {
        b.c.h[i].lumiere_wm2 = 100;
    }
    dessiner(b.c, petite_trame(), im.px, 48);
    VERIFIER(im.en(25, 20) == ref.en(25, 20));                // entre la courbe et le haut de l'aire : le ciel
    VERIFIER(rouge5(im.en(25, 30)) > rouge5(ref.en(25, 30))); // dans l'aire : de l'or
    return 0;
}

// Une lumière inconnue ne devient jamais une aire : la part de soleil que le composeur déduit alors des nuages (ici 1000 ‰, ciel dégagé)
// colore la courbe, rien de plus. Sous la courbe, le ciel est celui d'une trame sans soleil.
constexpr int une_lumiere_inconnue_ne_devient_jamais_une_aire() {
    Banc b(24); // la lumière du banc est inconnue
    b.composer();
    VERIFIER(b.c.h[12].lumiere_wm2 < 0 && b.c.h[12].soleil_pm == 1000);
    Trame sans_soleil = petite_trame();
    sans_soleil.soleil = false;
    Image avec_courbe, sans_courbe;
    dessiner(b.c, petite_trame(), avec_courbe.px, 48);
    dessiner(b.c, sans_soleil, sans_courbe.px, 48);
    VERIFIER(avec_courbe.en(25, 20) == sans_courbe.en(25, 20));
    VERIFIER(avec_courbe.en(25, 30) == sans_courbe.en(25, 30));
    return 0;
}

// La part de l'aire entre deux heures : de l'une à l'autre si les deux lumières sont connues ; une heure connue à côté d'une inconnue tient
// sa moitié de l'intervalle ; sinon inconnue (-1).
constexpr int la_part_de_l_aire_ne_vient_que_des_heures_dont_la_lumiere_est_connue() {
    Banc b(24);
    b.composer();
    b.c.h[10].lumiere_wm2 = 100;
    b.c.h[10].soleil_pm = 200;
    b.c.h[11].lumiere_wm2 = 100;
    b.c.h[11].soleil_pm = 600;
    VERIFIER(b.c.h[9].lumiere_wm2 < 0 && b.c.h[12].lumiere_wm2 < 0); // le banc : inconnues autour
    const std::int64_t centre10 = b.c.debut_s + 10 * 3600 + 1800;
    VERIFIER(detail::part_lumiere_pm(b.c, centre10) == 200);
    VERIFIER(detail::part_lumiere_pm(b.c, centre10 + 1800) == 400);        // à mi-chemin de 10 h et 11 h
    VERIFIER(detail::part_lumiere_pm(b.c, centre10 + 3600 + 1700) == 600); // la moitié de 11 h vers 12 h
    VERIFIER(detail::part_lumiere_pm(b.c, centre10 + 3600 + 1900) == -1);  // l'autre moitié : celle de 12 h, inconnue
    VERIFIER(detail::part_lumiere_pm(b.c, centre10 - 1700) == 200);        // la moitié de 10 h vers 9 h
    VERIFIER(detail::part_lumiere_pm(b.c, centre10 - 1900) == -1);         // celle de 9 h, inconnue
    return 0;
}

constexpr int le_tramage_alterne_les_deux_niveaux_de_chaque_canal() {
    bool rouge[32] = {};
    bool vert[64] = {};
    bool bleu[32] = {};
    for (int y = 0; y < 4; ++y) {
        for (int x = 0; x < 4; ++x) {
            const std::uint16_t v = detail::en_rgb565(4, 2, 4, x, y); // entre deux niveaux de chaque canal
            rouge[rouge5(v)] = true;
            vert[vert6(v)] = true;
            bleu[bleu5(v)] = true;
        }
    }
    VERIFIER(rouge[0] && rouge[1] && vert[0] && vert[1] && bleu[0] && bleu[1]);
    return 0;
}

constexpr int un_pas_de_ligne_trop_court_est_refuse() {
    Banc b(24);
    b.composer();
    std::uint16_t px[48 * 40] = {};
    for (std::uint16_t &v : px) {
        v = 0xABCD;
    }
    dessiner(b.c, petite_trame(), px, 40); // le ciel fait 48 px de large : la ligne de 40 ne le contient pas
    for (const std::uint16_t v : px) {
        VERIFIER(v == 0xABCD);
    }
    return 0;
}

// ---- les textes posés sur le ciel se lisent ----------------------------------------------------------------------------------------
// Contraste WCAG 2.x (même calcul que test_visuel_themes.cpp, recopié : celui-là est dans un espace de noms anonyme). Seuil 4,5:1.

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
constexpr double lineaire(int c8) {
    const double c = c8 / 255.0;
    return c <= 0.04045 ? c / 12.92 : [](double x) { return x * x * racine5(x * x); }((c + 0.055) / 1.055);
}
constexpr double luminance(std::uint32_t rgb) {
    return 0.2126 * lineaire(static_cast<int>((rgb >> 16) & 255U)) +
           0.7152 * lineaire(static_cast<int>((rgb >> 8) & 255U)) + 0.0722 * lineaire(static_cast<int>(rgb & 255U));
}
constexpr double contraste(std::uint32_t a, std::uint32_t b) {
    const double la = luminance(a);
    const double lb = luminance(b);
    return la > lb ? (la + 0.05) / (lb + 0.05) : (lb + 0.05) / (la + 0.05);
}
constexpr double TEXTE = 4.5;

// La teinte du ciel prolongée sous l'horizon : un tampon plus haut que le ciel garde les rangées du ciel telles quelles, continue la teinte
// de la colonne, et ses rangées les plus claires restent assez sombres pour les textes de la page.
constexpr std::uint16_t sol_565() {
    const std::uint32_t c = kPalette.sol;
    return static_cast<std::uint16_t>((((c >> 16) & 255U) >> 3) << 11 | (((c >> 8) & 255U) >> 2) << 5 |
                                      ((c & 255U) >> 3));
}

struct ImageHaute {
    std::uint16_t px[48 * 70] = {};
    constexpr std::uint16_t en(int x, int y) const { return px[y * 48 + x]; }
};

constexpr Trame trame_prolongee(int haut_256, int bas_256) {
    Trame t = petite_trame();
    t.hauteur = 70;
    t.hauteur_ciel = 40;
    t.prolongement_haut_256 = haut_256;
    t.prolongement_bas_256 = bas_256;
    return t;
}

constexpr std::uint32_t rvb888(std::uint16_t v) {
    const int r = rouge5(v);
    const int g = vert6(v);
    const int b = bleu5(v);
    return (static_cast<std::uint32_t>((r << 3) | (r >> 2)) << 16) |
           (static_cast<std::uint32_t>((g << 2) | (g >> 4)) << 8) | static_cast<std::uint32_t>((b << 3) | (b >> 2));
}

constexpr int le_prolongement_continue_la_teinte_sans_toucher_au_ciel() {
    Banc b(72);
    b.composer();
    Image court;
    dessiner(b.c, petite_trame(), court.px, 48);
    ImageHaute haute;
    dessiner(b.c, trame_prolongee(PROLONGEMENT_HAUT_256, PROLONGEMENT_BAS_256), haute.px, 48);
    for (int y = 0; y < 40; ++y) {
        for (int x = 0; x < 48; ++x) {
            VERIFIER(haute.en(x, y) == court.en(x, y)); // les rangées du ciel ne dépendent pas du prolongement
        }
    }
    const int x_midi = 8; // la colonne de midi (12 h sur 72) : le ciel est bleu
    VERIFIER(luminosite(haute.en(x_midi, 40)) > luminosite(haute.en(x_midi, 69))); // la teinte s'estompe vers le bas
    VERIFIER(luminosite(haute.en(x_midi, 40)) >
             luminosite(sol_565())); // et la première rangée est plus claire que le sol nu
    // sans teinte (0 et 0) le prolongement est le sol, tel quel
    ImageHaute nue;
    dessiner(b.c, trame_prolongee(0, 0), nue.px, 48);
    for (int x = 0; x < 48; ++x) {
        const int ecart = luminosite(nue.en(x, 55)) - luminosite(sol_565());
        VERIFIER(ecart >= -20 && ecart <= 20); // à un cran de tramage près (un cran par canal : 8 + 4 + 8)
    }
    return 0;
}

constexpr int les_textes_sous_l_horizon_se_lisent_sur_la_teinte_prolongee() {
    const visuel::ThemePrincipal &th = visuel::kThemeCiel;
    Banc b(72);
    b.composer();
    ImageHaute im;
    dessiner(b.c, trame_prolongee(PROLONGEMENT_HAUT_256, PROLONGEMENT_HAUT_256), im.px,
             48); // la plus forte teinte, sur toute la hauteur
    std::uint32_t clair = 0;
    int meilleur = -1;
    for (int y = 40; y < 70; ++y) {
        for (int x = 0; x < 48; ++x) {
            if (luminosite(im.en(x, y)) > meilleur) {
                meilleur = luminosite(im.en(x, y));
                clair = rvb888(im.en(x, y));
            }
        }
    }
    VERIFIER(contraste(th.texte, clair) >= TEXTE && contraste(th.texte_2, clair) >= TEXTE);
    VERIFIER(contraste(th.avertissement, clair) >= TEXTE);
    VERIFIER(contraste(th.metrique[static_cast<int>(visuel::Metrique::VENT)], clair) >= TEXTE);
    for (std::uint32_t teinte : th.rampe.teinte) {
        VERIFIER(contraste(teinte, clair) >= TEXTE);
    }
    return 0;
}

constexpr int les_textes_de_la_page_se_lisent_sur_ce_qu_il_y_a_derriere() {
    const visuel::ThemePrincipal &th = visuel::kThemeCiel;
    // sur le ciel, chaque texte a un liseré sombre (halo) : c'est contre lui que se mesure sa lisibilité
    VERIFIER(contraste(kPalette.accent, kPalette.halo) >= TEXTE);
    VERIFIER(contraste(th.texte, kPalette.halo) >= TEXTE);
    VERIFIER(contraste(kPalette.soleil_or, kPalette.halo) >= TEXTE);
    // l'en-tête sur le fond de la page
    VERIFIER(contraste(kPalette.accent, kPalette.fond_page) >= TEXTE);
    VERIFIER(contraste(th.texte, kPalette.fond_page) >= TEXTE);
    VERIFIER(contraste(th.texte_3, kPalette.fond_page) >= TEXTE);
    // sous l'horizon, sur le sol : températures (toute la rampe), vent, heures, pointes de pluie éclaircies
    VERIFIER(contraste(th.texte, kPalette.sol) >= TEXTE && contraste(th.texte_2, kPalette.sol) >= TEXTE);
    VERIFIER(contraste(th.avertissement, kPalette.sol) >= TEXTE);
    VERIFIER(contraste(th.metrique[static_cast<int>(visuel::Metrique::VENT)], kPalette.sol) >= TEXTE);
    for (std::uint32_t teinte : th.rampe.teinte) {
        VERIFIER(contraste(teinte, kPalette.sol) >= TEXTE);
    }
    for (int k = 0; k < visuel::NB_PALIERS_RADAR; ++k) {
        if (visuel::PALIERS_RADAR_CENT[k] >= SEUIL_POINTE_CENT) { // seuls ces niveaux ont une pointe écrite
            const std::uint32_t clair = visuel::en_hex(
                visuel::melanger(visuel::depuis_hex(th.radar[k]), visuel::depuis_hex(kPalette.blanc), 350));
            VERIFIER(contraste(clair, kPalette.sol) >= TEXTE);
        }
    }
    return 0;
}

} // namespace

// ---- la Lune (13/12/2026, la carte Vigie de Home Assistant : `moon.passes`) ----

// Le trajet d'un passage : rien hors du ciel, 1000 ‰ à la culmination, deux demi-paraboles (1 − k²) de part et d'autre.
constexpr int le_trajet_de_la_lune_est_deux_demi_paraboles() {
    visuel::PassageLune l;
    l.lever_s = 1000;
    l.culmination_s = 1000 + 6 * 3600;
    l.coucher_s = 1000 + 14 * 3600; // la descente plus longue que la montée
    VERIFIER(detail::forme_lune_pm(l, 999) == 0 && detail::forme_lune_pm(l, l.lever_s) == 0);
    VERIFIER(detail::forme_lune_pm(l, l.coucher_s) == 0 && detail::forme_lune_pm(l, l.coucher_s + 60) == 0);
    VERIFIER(detail::forme_lune_pm(l, l.culmination_s) == 1000);
    VERIFIER(detail::forme_lune_pm(l, l.lever_s + 3 * 3600) == 750);       // à mi-montée : 1 − 0,5²
    VERIFIER(detail::forme_lune_pm(l, l.culmination_s + 4 * 3600) == 750); // à mi-descente
    VERIFIER(detail::forme_lune_pm(l, l.culmination_s + 2 * 3600) >
             detail::forme_lune_pm(l, l.culmination_s + 6 * 3600));
    return 0;
}

// La phase du disque : la part éclairée du côté du limbe (90° : à droite, 270° : à gauche), et sa part qui suit l'éclairement.
constexpr int la_phase_de_la_lune_suit_son_limbe() {
    constexpr int R = 10 * 256;
    const int c90 = visuel::detail::cos_tour_milliemes(0);
    const int s90 = visuel::detail::cos_tour_milliemes(-250);
    VERIFIER(c90 >= 997 && s90 >= -3 && s90 <= 3);
    // Un premier quartier (500 ‰), limbe à 90° : la droite éclairée, la gauche sombre.
    VERIFIER(detail::part_eclairee_lune(8 * 256, 0, R, 500, c90, s90) == 256);
    VERIFIER(detail::part_eclairee_lune(-8 * 256, 0, R, 500, c90, s90) == 0);
    // Limbe à 270° : le demi-tour, la gauche éclairée.
    const int c270 = visuel::detail::cos_tour_milliemes(500);
    const int s270 = visuel::detail::cos_tour_milliemes(500 - 250);
    VERIFIER(detail::part_eclairee_lune(-8 * 256, 0, R, 500, c270, s270) == 256);
    VERIFIER(detail::part_eclairee_lune(8 * 256, 0, R, 500, c270, s270) == 0);
    // Pleine lune : tout est éclairé ; nouvelle lune : rien.
    VERIFIER(detail::part_eclairee_lune(-9 * 256, 0, R, 1000, c90, s90) == 256);
    VERIFIER(detail::part_eclairee_lune(9 * 256, 0, R, 0, c90, s90) == 0);
    // Un croissant (180 ‰) : le centre reste sombre.
    VERIFIER(detail::part_eclairee_lune(0, 0, R, 180, c90, s90) == 0);
    return 0;
}

// Les passages gardés dans le ciel : ceux qui le croisent et dont les trois instants se suivent ; au plus PREV_LUNE_MAX.
constexpr int le_ciel_garde_les_passages_qui_le_croisent() {
    visuel::Previsions p{};
    Ciel c{};
    c.nb = 24;
    c.debut_s = 100000;
    const std::int64_t fin = c.debut_s + 24 * 3600;
    const auto passage = [](std::int64_t lever, std::int64_t culm, std::int64_t coucher) {
        visuel::PassageLune l;
        l.lever_s = lever;
        l.culmination_s = culm;
        l.coucher_s = coucher;
        l.eclairee_pm = 400;
        return l;
    };
    p.lune[0] = passage(c.debut_s - 50000, c.debut_s - 30000, c.debut_s - 10); // fini avant le ciel
    p.lune[1] = passage(c.debut_s - 3600, c.debut_s + 3600, c.debut_s + 9000); // à cheval sur le début
    p.lune[2] = passage(fin - 3600, fin + 3600, fin + 9000);                   // à cheval sur la fin
    p.lune[3] = passage(fin, fin + 3600, fin + 9000);                          // après le ciel
    p.lune[4] = passage(c.debut_s + 100, c.debut_s + 50, c.debut_s + 9000);    // instants dans le désordre
    p.nb_lune = 5;
    poser_lune(p, c);
    VERIFIER(c.nb_lune == 2 && c.lune[0].culmination_s == c.debut_s + 3600 && c.lune[1].culmination_s == fin + 3600);
    VERIFIER(c.lune[0].eclairee_pm == 400);
    Ciel vide{};
    poser_lune(p, vide); // un ciel sans heures n'a pas de Lune
    VERIFIER(vide.nb_lune == 0);
    return 0;
}

constexpr int les_heures_s_espacent_quand_leur_libelle_ne_tient_pas() {
    VERIFIER(pas_des_heures(41, 30) == 3); // « 21h » sur la 7B
    VERIFIER(pas_des_heures(41, 41) == 3); // au pixel près
    VERIFIER(pas_des_heures(41, 42) == 6); // « 21:00 »
    VERIFIER(pas_des_heures(41, 82) == 6);
    VERIFIER(pas_des_heures(41, 83) == 12);
    return 0;
}

#define LISTE(X)                                                                                                       \
    X(les_heures_s_espacent_quand_leur_libelle_ne_tient_pas)                                                           \
    X(les_mm_par_heure_s_ecrivent_avec_la_virgule_de_la_langue)                                                        \
    X(un_libelle_au_bord_de_la_carte_est_decale_vers_l_interieur_jamais_rogne)                                         \
    X(sans_previsions_le_ciel_est_vide)                                                                                \
    X(les_trois_jours_et_le_minuit_de_chacun)                                                                          \
    X(le_lever_et_le_coucher_sont_ceux_de_lorient_en_decembre)                                                         \
    X(le_lever_et_le_coucher_sont_ceux_du_lecteur_de_vigie)                                                            \
    X(une_fenetre_plus_courte_que_72_heures_est_composee_telle_quelle)                                                 \
    X(une_serie_avec_un_trou_s_arrete_au_trou)                                                                         \
    X(la_pluie_inconnue_n_est_pas_une_pluie_nulle)                                                                     \
    X(la_pointe_est_le_sommet_de_chaque_episode_assez_fort)                                                            \
    X(la_part_de_soleil_compare_la_lumiere_au_ciel_clair)                                                              \
    X(sans_lumiere_la_part_de_soleil_vient_des_nuages)                                                                 \
    X(les_extremes_de_temperature_ignorent_les_valeurs_inconnues)                                                      \
    X(l_heure_locale_de_chaque_colonne_suit_le_fuseau)                                                                 \
    X(la_courbe_du_soleil_est_une_parabole_entre_le_lever_et_le_coucher)                                               \
    X(le_creux_de_nuit_va_du_coucher_au_lever_en_passant_par_son_point_bas)                                            \
    X(le_creux_d_une_fenetre_qui_part_ou_finit_de_nuit_a_ses_deux_bouts)                                               \
    X(en_nuit_polaire_le_creux_est_au_plus_bas_toute_la_journee)                                                       \
    X(le_ciel_de_nuit_est_sombre_et_celui_de_midi_est_bleu)                                                            \
    X(le_tampon_est_trame_donc_un_degrade_ne_fait_pas_de_bandes)                                                       \
    X(une_nappe_pleine_est_claire_et_une_couverture_inconnue_ne_dessine_rien)                                          \
    X(la_nappe_est_plus_fine_quand_la_couverture_baisse)                                                               \
    X(le_tampon_ne_deborde_pas_sur_le_pas_de_ligne)                                                                    \
    X(un_ciel_vide_ne_touche_pas_au_tampon)                                                                            \
    X(une_fenetre_qui_part_le_soir_change_de_jour_a_minuit)                                                            \
    X(les_nuages_ne_sont_connus_que_si_un_etage_l_est)                                                                 \
    X(sans_etage_la_couverture_totale_devient_une_couche_unique)                                                       \
    X(des_qu_une_heure_donne_un_etage_la_couverture_totale_n_est_plus_dessinee)                                        \
    X(la_couche_unique_regle_le_soleil_comme_un_etage_moyen_ou_bas)                                                    \
    X(la_couche_unique_voile_les_etoiles_et_pale_la_lueur_comme_un_etage_moyen)                                        \
    X(la_couche_unique_est_dessinee_comme_une_nappe_du_milieu_et_pas_comme_un_autre_etage)                             \
    X(le_crepuscule_monte_sur_quarante_deux_minutes_de_chaque_cote_du_lever)                                           \
    X(la_nuit_noire_laisse_vingt_quatre_minutes_autour_du_lever_et_du_coucher)                                         \
    X(la_courbe_du_soleil_est_opaque_en_son_centre)                                                                    \
    X(au_grand_soleil_la_lumiere_remplit_l_arc)                                                                        \
    X(la_moitie_du_soleil_remplit_la_moitie_de_l_arc)                                                                  \
    X(une_lumiere_inconnue_ne_devient_jamais_une_aire)                                                                 \
    X(la_part_de_l_aire_ne_vient_que_des_heures_dont_la_lumiere_est_connue)                                            \
    X(le_tramage_alterne_les_deux_niveaux_de_chaque_canal)                                                             \
    X(un_pas_de_ligne_trop_court_est_refuse)                                                                           \
    X(les_textes_de_la_page_se_lisent_sur_ce_qu_il_y_a_derriere)                                                       \
    X(le_prolongement_continue_la_teinte_sans_toucher_au_ciel)                                                         \
    X(les_textes_sous_l_horizon_se_lisent_sur_la_teinte_prolongee)                                                     \
    X(la_palette_est_ordonnee)                                                                                         \
    X(le_trajet_de_la_lune_est_deux_demi_paraboles)                                                                    \
    X(la_phase_de_la_lune_suit_son_limbe)                                                                              \
    X(le_ciel_garde_les_passages_qui_le_croisent)

TESTS_A_LA_COMPILATION(LISTE)

int main() {
    static const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
