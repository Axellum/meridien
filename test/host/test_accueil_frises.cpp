// Tests des frises de l'accueil B : accueil_frises.hpp (ADR-0032) — la force de la pluie, la part de soleil d'une colonne, le
// sommet de la ligne de la lumière, la pluie de l'heure (« Il pleut », la fin, « dans 15 min ») et le passage des prévisions (ou, à
// défaut, de la météo de l'accueil) aux colonnes. Les échelles communes (bâtonnets, lueur, nuages, lumière) sont testées avec
// visuel_frises.hpp (test_visuel_frises.cpp).
//
// Les pas de 5 min du cas principal sont ceux de l'esquisse validée (brouillons/meridien-refonte/donnees.js, `pluie5`) ; les autres
// valeurs sont écrites à la main. Les nombres attendus des formules (Haurwitz) ont été calculés à la main et
// sont rappelés en commentaire. Chaque test est évalué à la compilation ET à l'exécution.
#include <cstdint>
#include <string_view>

#include "ecran/accueil_frises.hpp"
#include "ecran/entete_soleil.hpp"
#include "mini.hpp"

using namespace ecran::frises;
using ecran::visuel::HeurePrevue;
using ecran::visuel::JourPrevu;
using ecran::visuel::PCT_INCONNU;
using ecran::visuel::Previsions;
using ecran::visuel::VueMeteo;

namespace {

// 9 décembre 2026, minuit à Paris (UTC+1).
constexpr std::int64_t MINUIT = 1'796'770'800;
constexpr std::int64_t T(int h, int m, int s = 0) { return MINUIT + h * 3600 + m * 60 + s; }
constexpr int X = INCONNU_DIX;

// ---- la pluie : seuil et force ----------------------------------------------------------------------------------------------

constexpr int la_force_d_une_pluie() {
    VERIFIER(!pluvieux(9) && !pluvieux(5) && pluvieux(10)); // le seuil du bâtonnet : 0,1 mm/h
    VERIFIER(!pluvieux(X) && !pluvieux(INCONNU));
    // Les bornes de l'API Vigie, 2 et 8 mm/h (ADR-0046) : leurs valeurs limites.
    VERIFIER(force_pluie(190) == Force::Faible); // 1,9 mm/h
    VERIFIER(force_pluie(199) == Force::Faible);
    VERIFIER(force_pluie(200) == Force::Moderee); // 2,0 mm/h
    VERIFIER(force_pluie(790) == Force::Moderee); // 7,9 mm/h
    VERIFIER(force_pluie(799) == Force::Moderee);
    VERIFIER(force_pluie(800) == Force::Forte); // 8,0 mm/h
    VERIFIER(force_pluie(100) == Force::Faible &&
             force_pluie(300) == Force::Moderee);  // les bornes de 1 et 3 mm/h ne comptent plus
    VERIFIER(mot_force(Force::Moderee)[6] == 'm'); // « pluie|modérée »
    VERIFIER(mot_force(Force::Forte)[6] == 'f');
    VERIFIER(mot_force(Force::Faible)[7] == 'a');
    return 0;
}

// ---- part de soleil, sommet de la lumière ---------------------------------------------------------------------------------

constexpr int la_part_de_soleil() {
    VERIFIER(soleil_du_code(0) == 900);
    VERIFIER(soleil_du_code(1) == 750);
    VERIFIER(soleil_du_code(2) == 500);
    VERIFIER(soleil_du_code(3) == 120);
    VERIFIER(soleil_du_code(45) == 100);
    VERIFIER(soleil_du_code(61) == 60);
    VERIFIER(soleil_du_code(INCONNU) == 300);
    // Une heure : sa lumière sur le ciel clair du milieu de l'heure, à Lorient (47,75° N, 3,37° O) ; inconnue sans lieu ou la nuit.
    const Lieu lorient{true, 47.75, -3.37};
    const int midi =
        soleil_de_l_heure(150, T(12, 0), lorient); // milieu de l'heure 11 h 30 UTC : la moitié du ciel clair
    VERIFIER(midi == ecran::visuel::part_ciel_clair_pm(
                         150, ecran::visuel::ciel_clair_wm2(ecran::soleil::hauteur_deg(T(12, 30), 47.75, -3.37))));
    VERIFIER(midi >= 480 && midi <= 530);
    VERIFIER(soleil_de_l_heure(150, T(12, 0), Lieu{}) == INCONNU);
    VERIFIER(soleil_de_l_heure(0, T(22, 0), lorient) == INCONNU); // la nuit : pas de ciel clair à comparer
    VERIFIER(soleil_de_l_heure(INCONNU, T(12, 0), lorient) == INCONNU);
    VERIFIER(soleil_du_jour(186, 511, 61) == 363);
    VERIFIER(soleil_du_jour(INCONNU, 511, 0) == 900);
    VERIFIER(soleil_du_jour(186, 0, 3) == 120);
    VERIFIER(soleil_du_jour(900, 511, 0) == 1000);
    return 0;
}

constexpr int le_sommet_de_la_lumiere() {
    // Lorient (47,75° N, 3,37° O) le 9 décembre à son midi solaire (12 h 06 UTC) : déclinaison -23,0°, soleil à 19,3°,
    // 1098 × 0,330 × e^(-0,179) = 303 W/m².
    const int hiver = sommet_lumiere(T(13, 6), 47.75, -3.37);
    VERIFIER(hiver >= 295 && hiver <= 310);
    // Le 21 juin 2026 à 12 h 15 UTC : déclinaison 23,4°, soleil à 65,7° : 1098 × 0,911 × e^(-0,065) = 938 W/m².
    const int ete = sommet_lumiere(1'782'044'100, 47.75, -3.37);
    VERIFIER(ete >= 925 && ete <= 950);
    VERIFIER(sommet_lumiere(T(13, 6), 80.0, -3.37) == SOMMET_LUMIERE_MIN); // nuit polaire
    VERIFIER(sommet_lumiere(T(13, 6), -47.75, -3.37) > 900);               // l'été austral
    return 0;
}

// ---- la pluie de l'heure ---------------------------------------------------------------------------------------------------

// L'esquisse : 2,1 2,8 3,4 2,6 1,6 0,9 0,5 0,2 0,1 puis sec, par 5 min à partir de 10 h 40.
constexpr std::int16_t ESQUISSE[12] = {210, 280, 340, 260, 160, 90, 50, 20, 10, 0, 0, 0};

constexpr int la_pluie_en_cours_a_sa_force_et_sa_fin() {
    const PluieHeure r = pluie_de_l_heure(ESQUISSE, 12, T(10, 40), 300, T(10, 40));
    VERIFIER(r.genre == Genre::EnCours);
    VERIFIER(r.force == Force::Moderee);
    VERIFIER(r.fin_s == T(11, 25)); // le premier pas sec ; 0,1 mm/h est encore de la pluie
    VERIFIER(r.n == 12 && r.pas_s == 300);
    VERIFIER(r.debut_s == T(10, 40));
    VERIFIER(r.cent_mm_h[2] == 340 && r.cent_mm_h[11] == 0);
    // Deux minutes plus tard : même pas en cours, même fenêtre.
    const PluieHeure s = pluie_de_l_heure(ESQUISSE, 12, T(10, 40), 300, T(10, 42));
    VERIFIER(s.debut_s == T(10, 40) && s.fin_s == T(11, 25));
    return 0;
}

constexpr int la_fenetre_avance_avec_le_pas_en_cours() {
    const PluieHeure r = pluie_de_l_heure(ESQUISSE, 12, T(10, 40), 300, T(10, 50));
    VERIFIER(r.debut_s == T(10, 50));
    VERIFIER(r.cent_mm_h[0] == 340);
    VERIFIER(r.cent_mm_h[9] == 0);
    VERIFIER(r.cent_mm_h[10] == X && r.cent_mm_h[11] == X); // au-delà de la série : inconnu, jamais 0
    VERIFIER(r.genre == Genre::EnCours);
    VERIFIER(r.force == Force::Moderee); // 3,4 mm/h : modérée, de 2 à 8 mm/h (ADR-0046)
    return 0;
}

constexpr int une_pluie_a_venir_dit_dans_combien_de_minutes() {
    constexpr std::int16_t v[12] = {0, 0, 0, 50, 120, 0, 0, 0, 0, 0, 0, 0};
    const PluieHeure r = pluie_de_l_heure(v, 12, T(10, 40), 300, T(10, 40));
    VERIFIER(r.genre == Genre::Bientot);
    VERIFIER(r.dans_min == 15);
    VERIFIER(r.force == Force::Faible); // celle du premier pas pluvieux
    const PluieHeure s = pluie_de_l_heure(v, 12, T(10, 40), 300, T(10, 41, 1));
    VERIFIER(s.dans_min == 14); // 13 min 59 s : arrondi au-dessus
    return 0;
}

constexpr int une_heure_seche_ou_inconnue() {
    constexpr std::int16_t sec[12] = {};
    VERIFIER(pluie_de_l_heure(sec, 12, T(10, 40), 300, T(10, 40)).genre == Genre::Rien);
    constexpr std::int16_t trou[12] = {X, X, X, X, X, X, X, X, X, X, X, X};
    VERIFIER(pluie_de_l_heure(trou, 12, T(10, 40), 300, T(10, 40)).genre == Genre::Inconnu);
    VERIFIER(pluie_de_l_heure(ESQUISSE, 0, T(10, 40), 300, T(10, 40)).genre == Genre::Inconnu);
    VERIFIER(pluie_de_l_heure(nullptr, 12, T(10, 40), 300, T(10, 40)).genre == Genre::Inconnu);
    VERIFIER(pluie_de_l_heure(ESQUISSE, 12, T(10, 40), 0, T(10, 40)).genre == Genre::Inconnu);
    VERIFIER(pluie_de_l_heure(ESQUISSE, 12, T(10, 40), 300, T(10, 39)).genre == Genre::Inconnu); // pas encore commencée
    VERIFIER(pluie_de_l_heure(ESQUISSE, 12, T(10, 40), 300, T(11, 40)).genre == Genre::Inconnu); // toute passée
    VERIFIER(pluie_de_l_heure(ESQUISSE, 12, T(10, 40), 300, T(11, 40)).n == 0);                  // et sans fenêtre
    return 0;
}

constexpr int un_trou_ne_dit_pas_que_la_pluie_finit() {
    constexpr std::int16_t v[4] = {210, 100, X, 0};
    const PluieHeure r = pluie_de_l_heure(v, 4, T(10, 0), 900, T(10, 5));
    VERIFIER(r.genre == Genre::EnCours);
    VERIFIER(r.fin_s == 0);
    VERIFIER(r.n == 4 && r.pas_s == 900); // les modèles : quatre quarts d'heure font l'heure
    constexpr std::int16_t jusqu_au_bout[12] = {210, 210, 210, 210, 210, 210, 210, 210, 210, 210, 210, 210};
    VERIFIER(pluie_de_l_heure(jusqu_au_bout, 12, T(10, 40), 300, T(10, 40)).fin_s == 0);
    return 0;
}

constexpr int sans_pas_ce_que_dit_l_appareil() {
    VERIFIER(pluie_sans_pas(-1, X).genre == Genre::Rien);
    VERIFIER(pluie_sans_pas(-2, 300).genre == Genre::Inconnu);
    VERIFIER(pluie_sans_pas(61, X).genre == Genre::Rien); // dans plus d'une heure : rien dans l'heure
    const PluieHeure dans_une_heure = pluie_sans_pas(60, X);
    VERIFIER(dans_une_heure.genre == Genre::Bientot && dans_une_heure.dans_min == 60);
    VERIFIER(!dans_une_heure.force_connue);
    const PluieHeure maintenant = pluie_sans_pas(0, 850);
    VERIFIER(maintenant.genre == Genre::EnCours && maintenant.force_connue && maintenant.force == Force::Forte);
    VERIFIER(pluie_sans_pas(0, 350).force == Force::Moderee);
    VERIFIER(maintenant.n == 0 && maintenant.fin_s == 0); // pas de bâtonnets, pas de fin inventée
    VERIFIER(!pluie_sans_pas(0, 5).force_connue);         // l'heure n'est pas pluvieuse : la force n'est pas dite
    VERIFIER(!pluie_sans_pas(0, X).force_connue);
    // Avec des pas, la force est connue.
    VERIFIER(pluie_de_l_heure(ESQUISSE, 12, T(10, 40), 300, T(10, 40)).force_connue);
    constexpr std::int16_t v[12] = {0, 0, 0, 0, 120};
    VERIFIER(pluie_de_l_heure(v, 12, T(10, 40), 300, T(10, 40)).force_connue);
    return 0;
}

// Ce que le radar a mesuré au lieu (`wet_now`, ADR-0046 ; la carte : `measuredNow`) passe devant la prévision du pas en cours.
constexpr int le_radar_mesure_le_pas_en_cours() {
    constexpr std::int16_t sec[12] = {};
    // Mouillé : il pleut, même si la prévision du pas est sèche ; au moins 0,1 mm/h, au moins le débit du radar. Sans débit lu, la
    // force n'est pas dite (« Il pleut », jamais « faible » inventé ; la revue de Fable de #91).
    const PluieHeure a = pluie_de_l_heure(sec, 12, T(10, 40), 300, T(10, 42), Mesure{1, X});
    VERIFIER(a.genre == Genre::EnCours && a.cent_mm_h[0] == 10 && !a.force_connue && a.fin_s == T(10, 45));
    const PluieHeure b = pluie_de_l_heure(sec, 12, T(10, 40), 300, T(10, 42), Mesure{1, 450});
    VERIFIER(b.genre == Genre::EnCours && b.cent_mm_h[0] == 450 && b.force == Force::Moderee && b.force_connue);
    VERIFIER(pluie_de_l_heure(sec, 12, T(10, 40), 300, T(10, 42), Mesure{1, 0}).force_connue); // 0 lu : faible, mesuré
    VERIFIER(pluie_de_l_heure(ESQUISSE, 12, T(10, 40), 300, T(10, 40), Mesure{1, 50}).cent_mm_h[0] ==
             210); // le plus fort
    VERIFIER(pluie_de_l_heure(ESQUISSE, 12, T(10, 40), 300, T(10, 40), Mesure{1, 50}).cent_mm_h[1] ==
             280); // les suivants : la prévision
    // Sec : le pas en cours ne pleut pas, quoi que la prévision en dise ; la pluie à venir commence après lui.
    constexpr std::int16_t v[12] = {300, 0, 120, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    const PluieHeure c = pluie_de_l_heure(v, 12, T(10, 40), 300, T(10, 42), Mesure{0, X});
    VERIFIER(c.genre == Genre::Bientot && c.cent_mm_h[0] == 0 && c.dans_min == 8);
    VERIFIER(pluie_de_l_heure(v, 12, T(10, 40), 300, T(10, 42), Mesure{}).genre ==
             Genre::EnCours); // sans mesure : la prévision
    // Sans pas : la mesure passe devant ce que dit l'appareil.
    VERIFIER(pluie_sans_pas(-1, X, Mesure{1, 900}).genre == Genre::EnCours);
    VERIFIER(pluie_sans_pas(-1, X, Mesure{1, 900}).force == Force::Forte);
    VERIFIER(pluie_sans_pas(-1, X, Mesure{1, 900}).force_connue);
    VERIFIER(pluie_sans_pas(-2, X, Mesure{1, X}).genre == Genre::EnCours); // sans débit lu : « Il pleut », sans force
    VERIFIER(!pluie_sans_pas(-2, X, Mesure{1, X}).force_connue);
    VERIFIER(!pluie_sans_pas(-2, 350, Mesure{1, X}).force_connue); // pas même celle de l'heure prévue
    VERIFIER(pluie_sans_pas(0, 350, Mesure{0, X}).genre == Genre::Inconnu);
    VERIFIER(pluie_sans_pas(20, X, Mesure{0, X}).genre == Genre::Bientot);
    // La mesure vaut 20 minutes, et seulement si le radar l'a donnée.
    Previsions p{};
    VERIFIER(mesure_de(p, T(10, 31)).etat == -1);
    p.pluie_mesuree = 1;
    p.radar_s = T(10, 30);
    p.radar_cent_mm_h = 120;
    VERIFIER(mesure_de(p, T(10, 50)).etat == 1 && mesure_de(p, T(10, 50)).cent_mm_h == 120); // 20 minutes pile
    VERIFIER(mesure_de(p, T(10, 50, 1)).etat == -1);
    // Une image datée après l'horloge : 5 minutes d'avance au plus (une horloge un peu en retard), sinon pas de mesure.
    VERIFIER(mesure_de(p, T(10, 25)).etat == 1);
    VERIFIER(mesure_de(p, T(10, 24, 59)).etat == -1);
    VERIFIER(mesure_de(p, T(9, 30)).etat == -1); // l'horloge d'une heure en retard
    p.pluie_mesuree = 0;
    VERIFIER(mesure_de(p, T(10, 31)).etat == 0);
    p.radar_s = 0;
    VERIFIER(mesure_de(p, T(10, 31)).etat == -1);
    return 0;
}

constexpr int les_quarts_et_la_neige() {
    VERIFIER(quart_en_cent_mm_h(1) == 40);
    VERIFIER(quart_en_cent_mm_h(0) == 0);
    VERIFIER(quart_en_cent_mm_h(X) == X);
    VERIFIER(quart_en_cent_mm_h(-3) == X);
    VERIFIER(code_de_neige(71) && code_de_neige(77) && code_de_neige(85) && code_de_neige(86));
    VERIFIER(!code_de_neige(70) && !code_de_neige(78) && !code_de_neige(80) && !code_de_neige(INCONNU));
    return 0;
}

constexpr int la_prochaine_pluie_sur_24h() {
    ColonneHeure h[6];
    for (int i = 0; i < 6; ++i) {
        h[i].instant_s = T(11 + i, 0);
        h[i].pluie_cent_mm_h = 0;
        h[i].code = 3;
    }
    VERIFIER(!prochaine_pluie_24h(h, 6, T(10, 30)).trouvee);
    VERIFIER(!prochaine_pluie_24h(nullptr, 6, T(10, 30)).trouvee);
    // Première heure pluvieuse dans 3 h 30 : trouvée.
    h[3].pluie_cent_mm_h = 180;
    const ProchainePluie p = prochaine_pluie_24h(h, 6, T(10, 30));
    VERIFIER(p.trouvee && !p.neige && p.instant_s == T(14, 0) && p.cent_mm_h == 180);
    // Si c'est de la neige, drapeau neige.
    h[2].pluie_cent_mm_h = 90;
    h[2].code = 73;
    const ProchainePluie n = prochaine_pluie_24h(h, 6, T(10, 30));
    VERIFIER(n.trouvee && n.neige && n.instant_s == T(13, 0) && n.cent_mm_h == 90);
    // Au-delà de 24 h : ignorée.
    ColonneHeure loin[1];
    loin[0].instant_s = T(10, 30) + 24 * HEURE_S;
    loin[0].pluie_cent_mm_h = 200;
    VERIFIER(!prochaine_pluie_24h(loin, 1, T(10, 30)).trouvee);
    // Sous le seuil visible : ignorée.
    h[0].pluie_cent_mm_h = 5;
    VERIFIER(prochaine_pluie_24h(h, 6, T(10, 30)).instant_s == T(13, 0));
    return 0;
}

// ---- des prévisions aux colonnes -------------------------------------------------------------------------------------------

constexpr Previsions previsions_d_exemple() {
    Previsions p;
    p.version = 1;
    p.nb_heures = 5;
    for (int i = 0; i < 5; ++i) {
        ecran::visuel::HeureFrise &h = p.heures[i];
        h.instant_s = T(10 + i, 0);
        h.temp_dix = 110 + i * 5;
        h.code = 80;
        h.jour = 1;
        h.pluie_cent_mm = i == 1 ? 260 : 0;
        h.vent_dix_kmh = 240;
        h.rafales_dix_kmh = 410;
        h.direction_deg = 280;
        h.nuages_bas_pct = 90;
        h.nuages_moyens_pct = 60;
        h.nuages_hauts_pct = 40;
        h.lumiere_wm2 = 120;
    }
    p.nb_jours = 3;
    for (int i = 0; i < 3; ++i) {
        p.jours[i].date_s = MINUIT + i * 86400;
        p.jours[i].code = 80;
        p.jours[i].min_dix = 60;
        p.jours[i].max_dix = 130;
        p.jours[i].pluie_dix_mm = 40;
        p.jours[i].ensoleillement_min = 186;
        p.jours[i].vent_max_dix_kmh = 300;
        p.jours[i].direction_deg = 285;
    }
    // Série d'une heure : le premier jour seulement (24 h), les nuages bas montent de 10 en 10 %, la lumière à midi.
    p.nb_serie = 24;
    p.serie_debut_s = MINUIT;
    for (int i = 0; i < 24; ++i) {
        p.serie_pluie_cent_mm[i] = static_cast<std::int16_t>(i == 10 ? 260 : 0);
        p.serie_nuages_bas_pct[i] = static_cast<std::uint8_t>(i * 4);
        p.serie_nuages_moyens_pct[i] = PCT_INCONNU;
        p.serie_nuages_hauts_pct[i] = 30;
        p.serie_lumiere_wm2[i] = static_cast<std::int16_t>(i == 12 ? 250 : 0);
    }
    return p;
}

constexpr int la_frise_des_heures_commence_apres_l_heure_en_cours() {
    const Previsions p = previsions_d_exemple();
    VueMeteo m;
    ColonneHeure c[8] = {};
    const Lieu lorient{true, 47.75, -3.37};
    const int n = colonnes_heures(&p, m, T(10, 40), lorient, c, 8);
    VERIFIER(n == 4); // 10 h est l'heure en cours : 11 h, 12 h, 13 h, 14 h
    VERIFIER(c[0].instant_s == T(11, 0));
    VERIFIER(c[0].pluie_cent_mm_h == 260);
    VERIFIER(c[0].nuages_pct[0] == 40 && c[0].nuages_pct[1] == 60 && c[0].nuages_pct[2] == 90); // haut, moyen, bas
    VERIFIER(c[0].soleil_pm ==
             soleil_de_l_heure(120, T(11, 0), lorient)); // la lumière sur le ciel clair, pas les nuages
    VERIFIER(c[0].soleil_pm > 0);
    VERIFIER(c[0].lumiere_wm2 == 120);
    VERIFIER(c[0].vent_dix_kmh == 240 && c[0].rafales_dix_kmh == 410 && c[0].direction_deg == 280);
    VERIFIER(c[3].temp_dix == 130);
    VERIFIER(colonnes_heures(&p, m, T(10, 40), lorient, c, 2) == 2); // au plus n_max
    colonnes_heures(&p, m, T(10, 40), Lieu{}, c, 8);
    VERIFIER(c[0].soleil_pm == INCONNU); // sans lieu : pas de ciel clair (la lueur prend 300 ‰)
    return 0;
}

constexpr int sans_etage_la_frise_des_heures_porte_la_couverture_totale() {
    // AROME Outre-mer : la couverture totale de chaque heure, aucun étage (ni lumière) : la frise dessine UN trait par heure.
    Previsions p = previsions_d_exemple();
    for (int i = 0; i < 5; ++i) {
        p.heures[i].nuages_bas_pct = ecran::visuel::INCONNU;
        p.heures[i].nuages_moyens_pct = ecran::visuel::INCONNU;
        p.heures[i].nuages_hauts_pct = ecran::visuel::INCONNU;
        p.heures[i].nuages_total_pct = 20 * i; // 0, 20, 40, 60, 80 %
    }
    p.heures[3].nuages_total_pct = ecran::visuel::INCONNU; // une heure sans couverture : pas de trait
    VueMeteo m;
    ColonneHeure c[8] = {};
    const Lieu lorient{true, 47.75, -3.37};
    const int n = colonnes_heures(&p, m, T(10, 40), lorient, c, 8); // 11 h, 12 h, 13 h, 14 h
    VERIFIER(n == 4);
    VERIFIER(c[0].couverture_pct == 20 && c[1].couverture_pct == 40 && c[2].couverture_pct == INCONNU &&
             c[3].couverture_pct == 80);
    for (int i = 0; i < n; ++i) {
        // aucun étage inventé : la rangée « moyens » ne reçoit pas la couverture, c'est la frise qui la pose sur sa rangée du milieu
        VERIFIER(c[i].nuages_pct[0] == INCONNU && c[i].nuages_pct[1] == INCONNU && c[i].nuages_pct[2] == INCONNU);
    }
    p.heures[0].nuages_total_pct = 0; // l'heure en cours est exclue de la frise, mais un 0 est une mesure
    p.heures[1].nuages_total_pct = 0;
    colonnes_heures(&p, m, T(10, 40), lorient, c, 8);
    VERIFIER(c[0].couverture_pct == 0);
    return 0;
}

constexpr int avec_des_etages_la_frise_des_heures_ignore_la_couverture_totale() {
    Previsions p = previsions_d_exemple(); // des étages à toutes les heures
    for (int i = 0; i < 5; ++i) {
        p.heures[i].nuages_total_pct = 95;
    }
    VueMeteo m;
    ColonneHeure c[8] = {};
    const Lieu lorient{true, 47.75, -3.37};
    VERIFIER(colonnes_heures(&p, m, T(10, 40), lorient, c, 8) == 4);
    for (int i = 0; i < 4; ++i) {
        VERIFIER(c[i].couverture_pct == INCONNU); // les étages parlent seuls
        VERIFIER(c[i].nuages_pct[2] == 90);
    }
    // un seul étage connu, sur l'heure en cours (que la frise n'affiche pas), suffit : la fenêtre est « à étages », pas de mélange
    Previsions q = previsions_d_exemple();
    for (int i = 0; i < 5; ++i) {
        q.heures[i].nuages_bas_pct = ecran::visuel::INCONNU;
        q.heures[i].nuages_moyens_pct = ecran::visuel::INCONNU;
        q.heures[i].nuages_hauts_pct = ecran::visuel::INCONNU;
        q.heures[i].nuages_total_pct = 70;
    }
    q.heures[0].nuages_hauts_pct = 10;
    colonnes_heures(&q, m, T(10, 40), lorient, c, 8);
    VERIFIER(c[0].couverture_pct == INCONNU && c[3].couverture_pct == INCONNU);
    // sans prévisions riches, les 24 heures de l'accueil n'ont ni étage ni couverture : rien n'est inventé
    VueMeteo v;
    v.nb_heures = 2;
    v.heures[0] = HeurePrevue{T(11, 0), 100, 3, true, 20, 0};
    v.heures[1] = HeurePrevue{T(12, 0), 101, 3, true, 20, 0};
    VERIFIER(colonnes_heures(nullptr, v, T(10, 40), lorient, c, 8) == 2 && c[0].couverture_pct == INCONNU);
    return 0;
}

constexpr int sans_previsions_les_heures_de_l_accueil() {
    VueMeteo m;
    m.nb_heures = 3;
    for (int i = 0; i < 3; ++i) {
        m.heures[i] = HeurePrevue{T(10 + i, 0), 100 + i, 3, true, 20, i == 2 ? 7 : 0};
    }
    ColonneHeure c[8] = {};
    const int n = colonnes_heures(nullptr, m, T(10, 40), Lieu{true, 47.75, -3.37}, c, 8);
    VERIFIER(n == 2);
    VERIFIER(c[0].instant_s == T(11, 0) && c[0].temp_dix == 101);
    VERIFIER(c[1].pluie_cent_mm_h == 70);                                     // 0,7 mm sur l'heure
    VERIFIER(c[0].nuages_pct[0] == INCONNU && c[0].nuages_pct[2] == INCONNU); // pas de traits inventés
    VERIFIER(c[0].lumiere_wm2 == INCONNU);
    VERIFIER(c[0].vent_dix_kmh == X && c[0].direction_deg == INCONNU);
    VERIFIER(c[0].soleil_pm == 120); // celle du temps (couvert)
    Previsions vide;
    VERIFIER(colonnes_heures(&vide, m, T(10, 40), Lieu{}, c, 8) == 2); // prévisions vides : même repli
    return 0;
}

// La colonne « maintenant » (choix d'Axel du 10/12/2026) : l'heure en cours des prévisions pour les nuages, la lumière et la lueur,
// la météo du moment pour l'icône, la température et le vent (ceux de la carte de gauche).
constexpr int la_colonne_maintenant_prend_l_heure_en_cours_et_la_meteo_du_moment() {
    const Previsions p = previsions_d_exemple();
    const Lieu lorient{true, 47.75, -3.37};
    VueMeteo m;
    m.connue = true;
    m.code = 61;
    m.jour = true;
    m.temp_dix = 112;
    m.vent_dix_kmh = 190;
    m.rafales_dix_kmh = 330;
    m.direction_deg = 300;
    const ColonneHeure c = colonne_maintenant(&p, m, T(10, 40), lorient);
    VERIFIER(c.instant_s == T(10, 40));
    VERIFIER(c.code == 61 && c.temp_dix == 112);                                           // la météo du moment
    VERIFIER(c.vent_dix_kmh == 190 && c.rafales_dix_kmh == 330 && c.direction_deg == 300); // idem
    VERIFIER(c.nuages_pct[0] == 40 && c.nuages_pct[1] == 60 && c.nuages_pct[2] == 90);     // l'heure de 10 h
    VERIFIER(c.lumiere_wm2 == 120 && c.soleil_pm == soleil_de_l_heure(120, T(10, 0), lorient));
    VERIFIER(c.pluie_cent_mm_h == 0); // le cumul de 10 h (la pluie par 5 min est ailleurs : pluie_de_l_heure)
    // À la seconde où l'heure change, c'est la nouvelle qui compte (11 h : 2,6 mm).
    VERIFIER(colonne_maintenant(&p, m, T(11, 0), lorient).pluie_cent_mm_h == 260);
    VERIFIER(colonne_maintenant(&p, m, T(10, 59, 59), lorient).pluie_cent_mm_h == 0);
    return 0;
}

constexpr int la_colonne_maintenant_ne_devine_rien() {
    const Previsions p = previsions_d_exemple();
    const Lieu lorient{true, 47.75, -3.37};
    // Météo du moment inconnue : tout vient de l'heure en cours.
    VueMeteo m;
    ColonneHeure c = colonne_maintenant(&p, m, T(12, 5), lorient);
    VERIFIER(c.temp_dix == 120 && c.code == 80 && c.vent_dix_kmh == 240 && c.instant_s == T(12, 5));
    // Météo connue mais muette sur un champ : l'heure le garde (code -1, température et vent inconnus).
    m.connue = true;
    m.temp_dix = X;
    c = colonne_maintenant(&p, m, T(12, 5), lorient);
    VERIFIER(c.temp_dix == 120 && c.code == 80 && c.vent_dix_kmh == 240);
    // Une heure hors des prévisions : seule la météo du moment parle, rien n'est inventé.
    m.temp_dix = 90;
    c = colonne_maintenant(&p, m, T(20, 0), lorient);
    VERIFIER(c.temp_dix == 90);
    VERIFIER(c.nuages_pct[0] == INCONNU && c.nuages_pct[2] == INCONNU && c.lumiere_wm2 == INCONNU);
    VERIFIER(c.couverture_pct == INCONNU && c.vent_dix_kmh == X);
    // Sans prévisions riches : l'heure en cours de la météo de l'accueil (ni nuages, ni lumière, ni vent).
    VueMeteo v;
    v.connue = true;
    v.nb_heures = 2;
    v.heures[0] = HeurePrevue{T(10, 0), 100, 3, true, 20, 4};
    v.heures[1] = HeurePrevue{T(11, 0), 101, 3, true, 20, 0};
    c = colonne_maintenant(nullptr, v, T(10, 40), lorient);
    VERIFIER(c.temp_dix == 100 && c.code == 3 && c.pluie_cent_mm_h == 40 && c.soleil_pm == 120);
    VERIFIER(c.nuages_pct[1] == INCONNU && c.vent_dix_kmh == X);
    // Rien du tout : une colonne inconnue.
    c = colonne_maintenant(nullptr, VueMeteo{}, T(10, 40), lorient);
    VERIFIER(c.temp_dix == X && c.code == INCONNU && c.nuages_pct[0] == INCONNU && c.instant_s == T(10, 40));
    return 0;
}

constexpr int la_frise_des_jours_lit_les_series_d_une_heure() {
    const Previsions p = previsions_d_exemple();
    VueMeteo m;
    ColonneJour c[7] = {};
    const int n = colonnes_jours(&p, m, T(10, 40), 511, c, 7);
    VERIFIER(n == 3);
    VERIFIER(c[0].date_s == MINUIT);
    VERIFIER(c[0].soleil_pm == 363); // 3 h 06 de soleil sur 8 h 31 de jour
    VERIFIER(c[0].nuages_connus);
    VERIFIER(c[0].nuages_pct[0][0] == 30);      // hauts
    VERIFIER(c[0].nuages_pct[0][1] == INCONNU); // moyens : inconnus
    VERIFIER(c[0].nuages_pct[0][2] == 4);       // bas : 0, 4, 8 -> 4
    VERIFIER(c[0].nuages_pct[7][2] == 88);      // 84, 88, 92
    VERIFIER(c[0].lumiere_connue);
    VERIFIER(c[0].lumiere_wm2[12 - HEURE_LUMIERE_DEBUT] == 250);
    VERIFIER(c[0].lumiere_wm2[0] == 0);
    VERIFIER(c[0].pluie_horaire && c[0].pluie_cent_mm_h[10] == 260 && c[0].pluie_cent_mm_h[9] == 0);
    // Le lendemain n'a pas de série : ni traits, ni lumière, ni bâtonnets (jamais des 0 inventés).
    VERIFIER(!c[1].nuages_connus && !c[1].lumiere_connue && !c[1].pluie_horaire);
    VERIFIER(c[1].nuages_pct[3][2] == INCONNU);
    VERIFIER(c[1].pluie_cent_mm_h[10] == X);
    // Le lendemain à 1 h, aujourd'hui est fini : la frise commence au jour suivant.
    VERIFIER(colonnes_jours(&p, m, T(25, 0), 511, c, 7) == 2);
    VERIFIER(c[0].date_s == MINUIT + 86400);
    return 0;
}

constexpr int sans_previsions_les_jours_de_l_accueil() {
    VueMeteo m;
    m.nb_jours = 2;
    m.jours[0] = JourPrevu{MINUIT, 61, 60, 130, 80, 44, 10, 300, 285};
    m.jours[1] = JourPrevu{MINUIT + 86400, 0, 50, 120, 10, 0, 20, 150, 10};
    ColonneJour c[7] = {};
    const int n = colonnes_jours(nullptr, m, T(10, 40), 511, c, 7);
    VERIFIER(n == 2);
    VERIFIER(c[0].pluie_dix_mm == 44 && c[0].vent_dix_kmh == 300 && c[0].direction_deg == 285);
    VERIFIER(c[0].soleil_pm == 60); // celle du temps : pas d'ensoleillement connu
    VERIFIER(c[1].soleil_pm == 900);
    VERIFIER(!c[0].nuages_connus && !c[0].lumiere_connue && !c[0].pluie_horaire);
    VERIFIER(c[0].ensoleillement_min == INCONNU);
    return 0;
}

constexpr int le_cumul_d_un_jour() {
    VERIFIER(cumul_du_jour(X) == Cumul::Inconnu);
    VERIFIER(cumul_du_jour(-1) == Cumul::Inconnu);
    VERIFIER(cumul_du_jour(0) == Cumul::Sec);
    VERIFIER(cumul_du_jour(4) == Cumul::Sec);
    VERIFIER(cumul_du_jour(5) == Cumul::Millimetres);
    VERIFIER(millimetres_arrondis(5) == 1);
    VERIFIER(millimetres_arrondis(44) == 4);
    VERIFIER(millimetres_arrondis(45) == 5);
    // Écrit comme la carte : une décimale sous 1 mm (« 0,5 mm », jamais « 1 mm » pour 0,5), puis arrondi au mm.
    const auto ecrit = [](int dix, char sep) {
        struct S {
            char t[16] = {};
        } s;
        ecrire_cumul(s.t, 16, dix, sep);
        return s;
    };
    VERIFIER(std::string_view(ecrit(5, ',').t) == "0,5 mm");
    VERIFIER(std::string_view(ecrit(9, ',').t) == "0,9 mm");
    VERIFIER(std::string_view(ecrit(10, ',').t) == "1 mm");
    VERIFIER(std::string_view(ecrit(44, ',').t) == "4 mm");
    VERIFIER(std::string_view(ecrit(45, ',').t) == "5 mm");
    VERIFIER(std::string_view(ecrit(1234, ',').t) == "123 mm");
    VERIFIER(std::string_view(ecrit(7, '.').t) == "0.7 mm");
    VERIFIER(ecrit(4, ',').t[0] == '\0' && ecrit(X, ',').t[0] == '\0' && ecrit(-3, ',').t[0] == '\0'); // sec, inconnu
    char court[8] = {'z'};
    ecrire_cumul(court, 8, 5, ','); // trop court : rien n'est écrit
    VERIFIER(court[0] == 'z');
    return 0;
}

// ---- une météo qui a vieilli (ADR-0052) ----------------------------------------------------------------------------------------

constexpr int une_pluie_proche_de_plus_de_trente_minutes_se_tait() {
    Previsions p;
    p.nb_proche = 8;
    p.proche_pas_s = 900;
    p.proche_debut_s = T(9, 0);
    for (int i = 0; i < 8; ++i) {
        p.proche_cent_mm_h[i] = static_cast<std::int16_t>(i >= 4 ? 200 : 0); // la pluie arrive à 10 h
    }
    p.recu_s = T(9, 5);
    VueMeteo m;
    PluieHeure r = pluie_prochaine(&p, m, T(9, 35)); // 30 minutes pile : encore sûre
    VERIFIER(r.genre == Genre::Bientot && r.dans_min == 25);
    VERIFIER(pluie_prochaine(&p, m, T(9, 35, 1)).genre == Genre::Inconnu);
    VERIFIER(pluie_prochaine(&p, m, T(9, 50)).genre == Genre::Inconnu); // « Pluie dans 10 min », vieille de 45
    p.recu_s = 0;                                                       // âge inconnu
    VERIFIER(pluie_prochaine(&p, m, T(9, 35)).genre == Genre::Inconnu);
    p.recu_s = T(9, 5);
    p.perimee = true;
    VERIFIER(pluie_prochaine(&p, m, T(9, 35)).genre == Genre::Inconnu);
    // Les quarts d'heure de la météo suivent la même règle.
    m.connue = true;
    m.instant_s = T(9, 5);
    m.quarts_debut_s = T(9, 0);
    m.nb_quarts = 8;
    for (int i = 0; i < 8; ++i) {
        m.quarts_dix_mm[i] = static_cast<std::int16_t>(i >= 4 ? 5 : 0);
    }
    m.pluie_dans_min = -2; // l'appareil n'en sait rien non plus après 30 minutes
    r = pluie_prochaine(nullptr, m, T(9, 35));
    VERIFIER(r.genre == Genre::Bientot && r.dans_min == 25);
    VERIFIER(pluie_prochaine(nullptr, m, T(9, 50)).genre == Genre::Inconnu);
    m.perimee = true;
    VERIFIER(pluie_prochaine(nullptr, m, T(9, 35)).genre == Genre::Inconnu);
    return 0;
}

constexpr int une_meteo_perimee_donne_la_prevision_de_l_heure() {
    const Previsions p = previsions_d_exemple();
    VueMeteo hier;
    hier.connue = true;
    hier.code = 0;
    hier.jour = false;
    hier.temp_dix = 215;
    hier.ressenti_dix = 230;
    hier.vent_dix_kmh = 50;
    hier.humidite_pct = 40;
    hier.pression_dix_hpa = 10200;
    VueMeteo m = hier;
    actualiser_moment(m, &p, T(12, 5)); // à jour : rien ne change
    VERIFIER(m.temp_dix == 215 && m.code == 0 && m.ressenti_dix == 230);
    m.perimee = true;
    actualiser_moment(m, &p, T(12, 5));
    VERIFIER(m.temp_dix == 120 && m.code == 80 && m.jour);
    VERIFIER(m.vent_dix_kmh == 240 && m.rafales_dix_kmh == 410 && m.direction_deg == 280);
    VERIFIER(m.ressenti_dix == X && m.humidite_pct == INCONNU && m.pression_dix_hpa == X);
    // Au démarrage, l'heure n'est pas encore connue ni affichée : la météo du cache reste lisible.
    m = hier;
    m.perimee = true;
    actualiser_moment(m, &p, 0);
    VERIFIER(m.temp_dix == 215 && m.code == 0 && m.ressenti_dix == 230);
    // Aucune heure ne couvre le moment : masquée plutôt que fausse.
    m = hier;
    m.perimee = true;
    actualiser_moment(m, &p, T(20, 0));
    VERIFIER(m.temp_dix == X && m.code == INCONNU && m.vent_dix_kmh == X);
    // Sans prévisions riches : les heures de la météo.
    m = hier;
    m.perimee = true;
    m.nb_heures = 2;
    m.heures[0].instant_s = T(11, 0);
    m.heures[1].instant_s = T(12, 0);
    m.heures[1].temp_dix = 98;
    m.heures[1].code = 61;
    m.heures[1].jour = true;
    actualiser_moment(m, nullptr, T(12, 59, 59));
    VERIFIER(m.temp_dix == 98 && m.code == 61 && m.jour);
    return 0;
}

constexpr int la_palette_suit_le_fond_du_theme() {
    VERIFIER(&palette_de(ecran::visuel::kThemeCiel) == &PALETTE_SOMBRE);
    VERIFIER(&palette_de(ecran::visuel::kThemeTableauSombre) == &PALETTE_SOMBRE);
    VERIFIER(&palette_de(ecran::visuel::kThemeClair) == &PALETTE_CLAIRE);
    return 0;
}

// Le ciel des cases et leurs en-têtes sont sombres dans tous les thèmes : le thème clair y écrivait l'heure et les jours en noir.
constexpr int les_cases_ne_s_ecrivent_jamais_en_noir() {
    VERIFIER(&theme_des_cases(ecran::visuel::kThemeCiel) == &ecran::visuel::kThemeCiel);
    VERIFIER(&theme_des_cases(ecran::visuel::kThemeTableauSombre) == &ecran::visuel::kThemeTableauSombre);
    VERIFIER(&theme_des_cases(ecran::visuel::kThemeClair) == &ecran::visuel::kThemeCiel);
    for (const ecran::visuel::ThemePrincipal *t : ecran::visuel::THEMES) {
        const int encre = luminance(theme_des_cases(*t).texte);
        for (int pm = 0; pm <= 1000; pm += 100) {
            VERIFIER(encre - luminance(ecran::entete_soleil::teinte(ecran::entete_soleil::kPalette, pm)) >= 120);
        }
    }
    // Sous le thème clair, le verre des cases cache la page tant que le ciel n'est pas arrivé.
    VERIFIER(PALETTE_CASES_THEME_CLAIR.verre_frise.opa == 255);
    VERIFIER(luminance(ecran::visuel::kThemeCiel.texte) - luminance(PALETTE_CASES_THEME_CLAIR.verre_frise.rgb) >= 120);
    VERIFIER(PALETTE_CASES_THEME_CLAIR.accent == PALETTE_SOMBRE.accent);
    return 0;
}

constexpr int une_meteo_perimee_grise_la_palette() {
    constexpr std::uint32_t fond = 0x1B2A3D;
    constexpr PaletteFrises g = palette_grisee(PALETTE_SOMBRE, fond);
    VERIFIER(g.courbe_max == ecran::accueil::griser(PALETTE_SOMBRE.courbe_max, fond));
    VERIFIER(g.courbe_min == ecran::accueil::griser(PALETTE_SOMBRE.courbe_min, fond));
    VERIFIER(g.lune == ecran::accueil::griser(PALETTE_SOMBRE.lune, fond));
    VERIFIER(g.trait_nuage == ecran::accueil::griser(PALETTE_SOMBRE.trait_nuage, fond));
    VERIFIER(g.cadre_vent.rgb == ecran::accueil::griser(PALETTE_SOMBRE.cadre_vent.rgb, fond));
    VERIFIER(g.cadre_vent.opa == PALETTE_SOMBRE.cadre_vent.opa);
    VERIFIER(g.jauge[0] == ecran::accueil::griser(PALETTE_SOMBRE.jauge[0], fond));
    VERIFIER(g.jauge[4] == ecran::accueil::griser(PALETTE_SOMBRE.jauge[4], fond));
    VERIFIER(g.courbe_max != PALETTE_SOMBRE.courbe_max);
    // Le verre et le texte des pastilles pleines restent.
    VERIFIER(g.verre.rgb == PALETTE_SOMBRE.verre.rgb && g.verre.opa == PALETTE_SOMBRE.verre.opa);
    VERIFIER(g.pilule_texte == PALETTE_SOMBRE.pilule_texte);
    return 0;
}

// Le brouillard d'une station proche (ADR-0053) : 30 minutes, la distance depuis le lieu, rien sans lieu ni mesure.
constexpr int le_brouillard_mesure_se_dit_trente_minutes_et_depuis_le_lieu() {
    const Lieu lieu{true, 43.6, 1.44};
    Previsions p{};
    VERIFIER(!brouillard_de(p, lieu, T(10, 30)).present); // rien de mesuré
    p.brouillard_s = T(10, 0);
    p.brouillard_valable_s = 1800;
    p.brouillard_lat_e5 = 4360000;
    p.brouillard_lon_e5 = 144000;
    VERIFIER(brouillard_de(p, lieu, T(10, 30)).present && brouillard_de(p, lieu, T(10, 30)).mesure_s == T(10, 0));
    VERIFIER(!brouillard_de(p, lieu, T(10, 30, 1)).present); // passé l'âge que donne Vigie
    VERIFIER(brouillard_de(p, lieu, T(9, 55)).present);      // une horloge un peu en retard
    VERIFIER(!brouillard_de(p, lieu, T(9, 54, 59)).present);
    VERIFIER(!brouillard_de(p, Lieu{}, T(10, 5)).present); // sans lieu, pas de distance : rien
    const auto km = [&](double lat, double lon, const Lieu &ici) {
        p.brouillard_lat_e5 = static_cast<std::int32_t>(lat * 1e5);
        p.brouillard_lon_e5 = static_cast<std::int32_t>(lon * 1e5);
        const BrouillardMesure b = brouillard_de(p, ici, T(10, 5));
        return b.present ? b.km : -1;
    };
    VERIFIER(km(43.604, 1.44, lieu) == 0);                 // 445 m : à moins de 1 km
    VERIFIER(km(43.605, 1.44, lieu) == 1);                 // 556 m
    VERIFIER(km(43.7, 1.44, lieu) == 11);                  // 11,1 km au nord
    VERIFIER(km(43.6, 1.64, lieu) == 16);                  // 0,2 degré à l'est : 16,1 km, pas 22,2
    VERIFIER(km(43.6, 1.24, lieu) == 16);                  // autant à l'ouest
    VERIFIER(km(44.0, 1.44, lieu) == 44);                  // 44,5 km
    VERIFIER(km(44.1, 1.44, lieu) == -1);                  // 55,6 km : ce n'est plus « proche »
    VERIFIER(km(0, -179.95, Lieu{true, 0, 179.95}) == 11); // de part et d'autre du 180e méridien
    VERIFIER(km(0, 179.95, Lieu{true, 0, -179.95}) == 11);
    return 0;
}

// ---- les styles « Nuages » et « Classique » (ADR-0054) ----

constexpr int la_pluie_d_une_heure_s_ecrit_des_qu_elle_se_voit() {
    VERIFIER(pluie_a_ecrire_dix(INCONNU_DIX) == 0 && pluie_a_ecrire_dix(0) == 0 && pluie_a_ecrire_dix(9) == 0);
    VERIFIER(pluie_a_ecrire_dix(10) == 1 && pluie_a_ecrire_dix(14) == 1 && pluie_a_ecrire_dix(15) == 2);
    VERIFIER(pluie_a_ecrire_dix(1234) == 123);
    return 0;
}

// Une seule heure par jour, la même quelle que soit la fenêtre : deux jours, deux égalités, un reste de soir et une heure inconnue.
constexpr int une_heure_par_jour_ecrit_sa_lumiere() {
    constexpr int LUM[] = {120, 300, 300, 40, 0, 0, 10, INCONNU, 410, 409, 49};
    constexpr int N = sizeof LUM / sizeof LUM[0];
    ColonneHeure c[N];
    bool jour[N] = {};
    for (int i = 0; i < N; ++i) {
        c[i].lumiere_wm2 = LUM[i];
    }
    jour[5] = true;
    for (int i = 0; i < N; ++i) {
        VERIFIER(ecrit_sa_lumiere(c, jour, N, i) == (i == 1 || i == 8));
    }
    jour[10] = true; // un jour qui n'a plus que 49 W/m² : rien à écrire
    VERIFIER(!ecrit_sa_lumiere(c, jour, N, 10));
    c[10].lumiere_wm2 = LUMIERE_A_ECRIRE_MIN;
    VERIFIER(ecrit_sa_lumiere(c, jour, N, 10));
    VERIFIER(!ecrit_sa_lumiere(c, jour, N, -1) && !ecrit_sa_lumiere(c, jour, N, N));
    VERIFIER(!ecrit_sa_lumiere(nullptr, jour, N, 0) && !ecrit_sa_lumiere(c, nullptr, N, 0));
    return 0;
}

#define LISTE(X)                                                                                                       \
    X(les_cases_ne_s_ecrivent_jamais_en_noir)                                                                          \
    X(la_force_d_une_pluie)                                                                                            \
    X(la_part_de_soleil)                                                                                               \
    X(le_sommet_de_la_lumiere)                                                                                         \
    X(la_pluie_en_cours_a_sa_force_et_sa_fin)                                                                          \
    X(la_fenetre_avance_avec_le_pas_en_cours)                                                                          \
    X(une_pluie_a_venir_dit_dans_combien_de_minutes)                                                                   \
    X(une_heure_seche_ou_inconnue)                                                                                     \
    X(un_trou_ne_dit_pas_que_la_pluie_finit)                                                                           \
    X(sans_pas_ce_que_dit_l_appareil)                                                                                  \
    X(le_radar_mesure_le_pas_en_cours)                                                                                 \
    X(les_quarts_et_la_neige)                                                                                          \
    X(la_prochaine_pluie_sur_24h)                                                                                      \
    X(la_frise_des_heures_commence_apres_l_heure_en_cours)                                                             \
    X(sans_etage_la_frise_des_heures_porte_la_couverture_totale)                                                       \
    X(avec_des_etages_la_frise_des_heures_ignore_la_couverture_totale)                                                 \
    X(sans_previsions_les_heures_de_l_accueil)                                                                         \
    X(la_colonne_maintenant_prend_l_heure_en_cours_et_la_meteo_du_moment)                                              \
    X(la_colonne_maintenant_ne_devine_rien)                                                                            \
    X(la_frise_des_jours_lit_les_series_d_une_heure)                                                                   \
    X(sans_previsions_les_jours_de_l_accueil)                                                                          \
    X(le_cumul_d_un_jour)                                                                                              \
    X(une_pluie_proche_de_plus_de_trente_minutes_se_tait)                                                              \
    X(une_meteo_perimee_donne_la_prevision_de_l_heure)                                                                 \
    X(la_palette_suit_le_fond_du_theme)                                                                                \
    X(une_meteo_perimee_grise_la_palette)                                                                              \
    X(la_pluie_d_une_heure_s_ecrit_des_qu_elle_se_voit)                                                                \
    X(une_heure_par_jour_ecrit_sa_lumiere)                                                                             \
    X(le_brouillard_mesure_se_dit_trente_minutes_et_depuis_le_lieu)

TESTS_A_LA_COMPILATION(LISTE)

} // namespace

int main() {
    static const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
