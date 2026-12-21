// Tests du noyau pur : ce qu'on dessine sous le nuage d'un créneau (ADR-0037) : le classement (genre, intensité, brouillard, orage) et
// le semis des symboles. Tous évalués à la compilation et à l'exécution.
#include "ecran/visuel_previsions.hpp"
#include "ecran/visuel_sous_nuage.hpp"
#include "mini.hpp"

using namespace ecran::sous_nuage;
using ecran::visuel::GenreAromePi;
using ecran::visuel::INCONNU;
using ecran::visuel::INCONNU_DIX;

namespace {

constexpr Signe signe(Precip p, int intensite, int brouillard = 0, bool orage = false) {
    Signe s;
    s.precip = p;
    s.intensite = static_cast<std::uint8_t>(intensite);
    s.brouillard = static_cast<std::uint8_t>(brouillard);
    s.orage = orage;
    s.niveau_orage = orage ? 2 : 0; // un orage du code est probable (sous_nuage::niveau_orage)
    return s;
}

constexpr Creneau avec_code(int code, int pluie = INCONNU_DIX) {
    Creneau c;
    c.code = code;
    c.pluie_cent_mm_h = pluie;
    return c;
}

// La table complète des codes WMO 0 à 99 : ce que chacun dessine. Tout code absent de la liste ne dessine RIEN.
constexpr int codes_de_la_table_wmo() {
    for (int code = 0; code <= 99; ++code) {
        Signe attendu;
        switch (code) {
        case 45:
        case 48:
            attendu = signe(Precip::Rien, 0, 1);
            break;
        case 51:
        case 56:
            attendu = signe(Precip::Bruine, 1);
            break;
        case 53:
            attendu = signe(Precip::Bruine, 2);
            break;
        case 55:
        case 57:
            attendu = signe(Precip::Bruine, 3);
            break;
        case 61:
        case 66:
        case 80:
            attendu = signe(Precip::Pluie, 1);
            break;
        case 63:
        case 81:
            attendu = signe(Precip::Pluie, 2);
            break;
        case 65:
        case 67:
        case 82:
            attendu = signe(Precip::Pluie, 3);
            break;
        case 71:
        case 77:
        case 85:
            attendu = signe(Precip::Neige, 1);
            break;
        case 73:
            attendu = signe(Precip::Neige, 2);
            break;
        case 75:
        case 86:
            attendu = signe(Precip::Neige, 3);
            break;
        case 95:
            attendu = signe(Precip::Pluie, 2, 0, true);
            break;
        case 96:
            attendu = signe(Precip::Grele, 2, 0, true);
            break;
        case 97:
            attendu = signe(Precip::Pluie, 3, 0, true);
            break;
        case 98:
            attendu = signe(Precip::Rien, 0, 0, true);
            break;
        case 99:
            attendu = signe(Precip::Grele, 3, 0, true);
            break;
        default:
            break;
        }
        VERIFIER(par_code(code) == attendu);
        VERIFIER(classer(avec_code(code)) == attendu); // sans pluie connue, le code seul décide
    }
    return 0;
}

constexpr int le_ciel_clair_et_nuageux_ne_dessinent_rien() {
    for (int code = 0; code <= 3; ++code)
        VERIFIER(classer(avec_code(code)).vide());
    return 0;
}

// HONNÊTETÉ : rien ne dit ce qui tombe, rien n'est dessiné.
constexpr int sans_donnee_aucun_signe_n_est_invente() {
    VERIFIER(classer(Creneau{}).vide());
    VERIFIER(classer(avec_code(INCONNU, INCONNU_DIX)).vide());
    VERIFIER(classer(avec_code(-1)).vide());
    VERIFIER(classer(avec_code(100)).vide());
    VERIFIER(classer(avec_code(255)).vide());
    VERIFIER(classer(avec_code(0, 0)).vide());
    VERIFIER(classer(avec_code(INCONNU, 9)).vide()); // 0,09 mm/h : sous le bruit
    VERIFIER(classer(avec_code(2, 5)).vide());
    VERIFIER(par_code(0) == Signe{});
    // une pluie inconnue ne vaut pas zéro, ni une pluie : sous un code qui ne dit rien, rien
    VERIFIER(classer(avec_code(3, INCONNU_DIX)).vide());
    // une visibilité inconnue ne fait pas de brouillard, ni une visibilité négative
    Creneau c;
    c.visibilite_m = -5;
    VERIFIER(classer(c).vide());
    c.visibilite_m = INCONNU;
    VERIFIER(classer(c).vide());
    // un grêle inconnu, ou sous le seuil, ne dessine pas de grain
    c = Creneau{};
    c.grele_dix_kg_m2 = INCONNU_DIX;
    VERIFIER(classer(c).vide());
    c.grele_dix_kg_m2 = 79;
    VERIFIER(classer(c).vide());
    return 0;
}

constexpr int la_quantite_de_pluie_donne_l_intensite() {
    VERIFIER(niveau_pluie(INCONNU_DIX) == 0);
    VERIFIER(niveau_pluie(0) == 0);
    VERIFIER(niveau_pluie(9) == 0);
    VERIFIER(niveau_pluie(10) == 1);
    VERIFIER(niveau_pluie(42) == 1);
    VERIFIER(niveau_pluie(43) == 2);
    VERIFIER(niveau_pluie(369) == 2);
    VERIFIER(niveau_pluie(370) == 3);
    VERIFIER(niveau_pluie(5000) == 3);
    // sans code mais avec de la pluie mesurée : de la pluie
    VERIFIER(classer(avec_code(INCONNU, 10)) == signe(Precip::Pluie, 1));
    VERIFIER(classer(avec_code(INCONNU, 100)) == signe(Precip::Pluie, 2));
    VERIFIER(classer(avec_code(INCONNU, 800)) == signe(Precip::Pluie, 3));
    // sous un ciel nuageux, une pluie mesurée est de la pluie (le code n'a pas toujours le dernier mot)
    VERIFIER(classer(avec_code(3, 100)) == signe(Precip::Pluie, 2));
    // la quantité relève l'intensité d'un code faible, jamais ne l'abaisse
    VERIFIER(classer(avec_code(61, 800)) == signe(Precip::Pluie, 3));
    VERIFIER(classer(avec_code(65, 12)) == signe(Precip::Pluie, 3));
    VERIFIER(classer(avec_code(61, 0)) == signe(Precip::Pluie, 1)); // le code annonce de la pluie : au moins faible
    // la quantité ne change pas le genre : une bruine abondante reste de la bruine
    VERIFIER(classer(avec_code(51, 800)) == signe(Precip::Bruine, 3));
    VERIFIER(classer(avec_code(71, 300)) == signe(Precip::Neige, 2));
    return 0;
}

constexpr int un_orage_dessine_l_eclair_et_la_pluie_ensemble() {
    const Signe s = classer(avec_code(95, 150));
    VERIFIER(s.orage);
    VERIFIER(s.precip == Precip::Pluie);
    VERIFIER(s.intensite == 2);
    VERIFIER(!s.vide());
    // l'orage seul (98 : pas de précipitation dite)
    const Signe t = classer(avec_code(98));
    VERIFIER(t.orage && t.precip == Precip::Rien && t.intensite == 0 && !t.vide());
    // orage avec grêle
    VERIFIER(classer(avec_code(99)) == signe(Precip::Grele, 3, 0, true));
    return 0;
}

// L'orage suit la règle de la carte Vigie de Home Assistant (`stormByHour`, vigie-api#401) : sur les heures qu'AROME couvre, son
// niveau, même « aucun » sous un code d'orage ; au-delà, le code de l'heure, 95 à 99, probable. Jamais un éclair inventé.
constexpr int l_orage_suit_la_regle_de_la_carte() {
    using ecran::visuel::SourceSerieCode;
    constexpr std::int64_t T0 = 1796864400; // une heure UTC ronde (10/12/2026 00:00 UTC)
    ecran::visuel::Previsions p{};
    p.serie_code_source = SourceSerieCode::CodeHourly;
    p.serie_code_debut_s = T0;
    p.serie_code_nb = 10;
    p.serie_code_horaire_nb = 10;
    const int codes[10] = {95, 3, 95, 3, 3, 96, 3, 99, 61, 98};
    for (int i = 0; i < 10; ++i) {
        p.serie_code[i] = static_cast<std::uint8_t>(codes[i]);
    }
    // Sans AROME : le code seul, probable ; rien hors de la série.
    VERIFIER(niveau_orage(p, T0) == 2 && niveau_orage(p, T0 + 3599) == 2 && niveau_orage(p, T0 + 3600) == 0);
    VERIFIER(niveau_orage(p, T0 + 7 * 3600) == 2 && niveau_orage(p, T0 + 9 * 3600) == 2 &&
             niveau_orage(p, T0 - 1) == 0);
    VERIFIER(niveau_orage(p, T0 + 10 * 3600) == 0);
    // AROME couvre T0 à T0 + 5 h : aucun sous le code 95, possible sous un ciel couvert, une heure non couverte (-1) garde son code.
    p.orage_debut_s = T0;
    p.nb_orage = 5;
    const std::int8_t arome[5] = {0, 1, -1, 3, 2};
    for (int i = 0; i < 5; ++i) {
        p.orage_niveau[i] = arome[i];
    }
    VERIFIER(niveau_orage(p, T0) == 0);              // AROME ne voit rien : pas d'éclair, même sous le code 95
    VERIFIER(niveau_orage(p, T0 + 3600 + 600) == 1); // possible, l'heure qui contient l'instant
    VERIFIER(niveau_orage(p, T0 + 2 * 3600) == 2);   // non couverte : le code 95
    VERIFIER(niveau_orage(p, T0 + 3 * 3600) == 3);   // fort
    VERIFIER(niveau_orage(p, T0 + 4 * 3600) == 2);   // probable sans code d'orage
    VERIFIER(niveau_orage(p, T0 + 5 * 3600) == 2);   // au-delà d'AROME : le code 96
    VERIFIER(niveau_orage(p, T0 + 6 * 3600) == 0);   // au-delà, un code sans orage
    p.orage_niveau[1] = 7;                           // un niveau hors de la plage : fort au plus
    VERIFIER(niveau_orage(p, T0 + 3600) == 3);
    p.orage_niveau[1] = 1;
    // Le plus fort des heures qui touchent un intervalle (la carte : `stormLevel`).
    VERIFIER(niveau_orage_entre(p, T0, T0 + 3 * 3600) == 2 && niveau_orage_entre(p, T0 + 1800, T0 + 3600 + 1) == 1);
    VERIFIER(niveau_orage_entre(p, T0, T0 + 4 * 3600) == 3 && niveau_orage_entre(p, T0, T0) == 0);
    VERIFIER(niveau_orage_entre(p, T0 + 6 * 3600, T0 + 7 * 3600) == 0);
    // Le signe prend l'orage de la règle à la place de celui de son code.
    const Signe s = classer(avec_code(95, 150));
    VERIFIER(s.orage && s.niveau_orage == 2);
    VERIFIER(avec_orage(s, 0) == signe(Precip::Pluie, 2) && !avec_orage(s, 0).orage);
    const Signe f = avec_orage(signe(Precip::Pluie, 1), 3);
    VERIFIER(f.orage && f.niveau_orage == 3 && f.precip == Precip::Pluie && f.intensite == 1);
    VERIFIER(avec_orage(Signe{}, -1).vide() && classer(avec_code(3)).niveau_orage == 0);
    return 0;
}

// L'éclair a la couleur de son niveau (la carte : `skyBoltColour`) : possible plus pâle, probable dans le jaune de l'éclair, fort dans
// l'orange des alertes ; un bord plus sombre ; trois couleurs différentes dans chaque thème.
constexpr int l_eclair_a_la_couleur_de_son_niveau() {
    const TeintesEclair pale = teintes_eclair(ecran::visuel::kThemeCiel, 1);
    VERIFIER(pale.fond == 0x9C8D43); // la carte : mix('#FFD93D', '#22304A', 0.45)
    VERIFIER(teintes_eclair(ecran::visuel::kThemeCiel, 2).fond == 0xFFD93D);
    VERIFIER(teintes_eclair(ecran::visuel::kThemeCiel, 3).fond == 0xFFA24D);
    for (const ecran::visuel::ThemePrincipal *t : {&ecran::visuel::kThemeCiel, &ecran::visuel::kThemeTableauSombre,
                                                   &ecran::visuel::kThemeHorloge, &ecran::visuel::kThemeClair}) {
        const TeintesEclair a = teintes_eclair(*t, 1), b = teintes_eclair(*t, 2), c = teintes_eclair(*t, 3);
        VERIFIER(a.fond != b.fond && b.fond != c.fond && a.fond != c.fond);
        VERIFIER(b.fond == t->role[static_cast<int>(ecran::visuel::Role::eclair)] && c.fond == t->officielle[3]);
        VERIFIER(a.bord != a.fond && b.bord != b.fond && c.bord != c.fond);
        VERIFIER(teintes_eclair(*t, 0).fond == b.fond && teintes_eclair(*t, 9).fond == c.fond);
    }
    return 0;
}

constexpr int le_brouillard_peut_etre_seul() {
    const Signe s = classer(avec_code(45));
    VERIFIER(s.brouillard == 1 && s.precip == Precip::Rien && s.intensite == 0 && !s.orage);
    VERIFIER(classer(avec_code(48)).brouillard == 1);
    // la visibilité : < 1 000 m réduite, < 200 m très réduite (seuils de vigie-api)
    Creneau c;
    c.visibilite_m = 999;
    VERIFIER(classer(c).brouillard == 1);
    c.visibilite_m = 1000;
    VERIFIER(classer(c).brouillard == 0);
    c.visibilite_m = 200;
    VERIFIER(classer(c).brouillard == 1);
    c.visibilite_m = 199;
    VERIFIER(classer(c).brouillard == 2);
    c.visibilite_m = 0;
    VERIFIER(classer(c).brouillard == 2);
    // le code 45 ET une visibilité très réduite : le plus fort
    c.code = 45;
    c.visibilite_m = 100;
    VERIFIER(classer(c).brouillard == 2);
    c.visibilite_m = 5000;
    VERIFIER(classer(c).brouillard == 1);
    // une forte pluie réduit la visibilité : ce n'est pas du brouillard
    c = Creneau{};
    c.code = 65;
    c.pluie_cent_mm_h = 800;
    c.visibilite_m = 150;
    const Signe p = classer(c);
    VERIFIER(p.brouillard == 0 && p.precip == Precip::Pluie && p.intensite == 3);
    return 0;
}

constexpr int le_quart_d_heure_d_arome_pi_decide_du_genre() {
    const auto quart = [](GenreAromePi g, int pluie_cent_mm_15min) {
        ecran::visuel::PasAromePi q;
        q.genre = g;
        q.pluie_cent_mm = static_cast<std::int16_t>(pluie_cent_mm_15min);
        return creneau_de_quart(q, INCONNU);
    };
    VERIFIER(classer(quart(GenreAromePi::Pluie, 11)) == signe(Precip::Pluie, 2));  // 0,11 mm en 15 min = 0,44 mm/h
    VERIFIER(classer(quart(GenreAromePi::Pluie, 2)) == signe(Precip::Rien, 0));    // 0,08 mm/h : bruit
    VERIFIER(classer(quart(GenreAromePi::Pluie, 100)) == signe(Precip::Pluie, 3)); // 4 mm/h
    VERIFIER(classer(quart(GenreAromePi::Bruine, 12)) == signe(Precip::Bruine, 2));
    VERIFIER(classer(quart(GenreAromePi::Neige, 100)) == signe(Precip::Neige, 3));
    VERIFIER(classer(quart(GenreAromePi::NeigeFondue, 11)) == signe(Precip::Neige, 2));
    VERIFIER(classer(quart(GenreAromePi::PluieNeige, 11)) == signe(Precip::PluieNeige, 2));
    VERIFIER(classer(quart(GenreAromePi::Verglacante, 11)) == signe(Precip::Pluie, 2));
    VERIFIER(classer(quart(GenreAromePi::GlaceGranules, 11)) == signe(Precip::Grele, 2));
    VERIFIER(classer(quart(GenreAromePi::NeigeRoulee, 11)) == signe(Precip::Grele, 2));
    VERIFIER(classer(quart(GenreAromePi::Grele, 11)) == signe(Precip::Grele, 2));
    // « aucun » : rien ne tombe, même si le code de l'heure disait pluie (le quart d'heure est plus fin)
    ecran::visuel::PasAromePi q;
    q.genre = GenreAromePi::Aucun;
    q.pluie_cent_mm = 0;
    VERIFIER(classer(creneau_de_quart(q, 61)).vide());
    // mais l'orage du code de l'heure reste
    VERIFIER(classer(creneau_de_quart(q, 95)) == signe(Precip::Rien, 0, 0, true));
    // genre inconnu : le code de l'heure parle
    q.genre = GenreAromePi::Inconnu;
    q.pluie_cent_mm = INCONNU_DIX;
    VERIFIER(classer(creneau_de_quart(q, 63)) == signe(Precip::Pluie, 2));
    // un genre de précipitation sans quantité : le genre seul dit qu'il tombe quelque chose (faible)
    VERIFIER(classer(quart(GenreAromePi::Pluie, INCONNU_DIX)) == signe(Precip::Pluie, 1));
    // le cumul de 15 minutes vaut 4 fois autant en mm/h ; l'inconnu reste inconnu
    VERIFIER(creneau_de_quart(q, 3).pluie_cent_mm_h == INCONNU_DIX);
    q.pluie_cent_mm = 7;
    VERIFIER(creneau_de_quart(q, 3).pluie_cent_mm_h == 28);
    // un code hors plage devient inconnu
    VERIFIER(creneau_de_quart(q, 255).code == INCONNU);
    return 0;
}

constexpr int la_grele_diagnostiquee_l_emporte() {
    Creneau c;
    c.grele_dix_kg_m2 = 80;
    VERIFIER(classer(c) == signe(Precip::Grele, 2));
    c.grele_dix_kg_m2 = 160;
    VERIFIER(classer(c) == signe(Precip::Grele, 3));
    c.grele_dix_kg_m2 = 79;
    VERIFIER(classer(c).vide());
    // sur de la pluie : la grêle l'emporte, au moins aussi forte que la pluie
    c = avec_code(65, 800);
    c.grele_dix_kg_m2 = 100;
    VERIFIER(classer(c) == signe(Precip::Grele, 3));
    c = avec_code(61);
    c.genre = GenreAromePi::Pluie;
    c.grele_dix_kg_m2 = 100;
    VERIFIER(classer(c) == signe(Precip::Grele, 2));
    return 0;
}

constexpr int les_heures_et_la_serie_donnent_leur_creneau() {
    ecran::visuel::HeureFrise h;
    VERIFIER(classer(creneau_de_heure(h)).vide()); // heure sans donnée : rien
    h.code = 63;
    h.pluie_cent_mm = 120;
    VERIFIER(classer(creneau_de_heure(h)) == signe(Precip::Pluie, 2));
    h.code = 300; // hors plage : inconnu, la pluie parle seule
    VERIFIER(creneau_de_heure(h).code == INCONNU);
    VERIFIER(classer(creneau_de_heure(h)) == signe(Precip::Pluie, 2));

    ecran::visuel::Previsions *p = nullptr;
    (void)p;
    return 0;
}

// La seule lecture du code de l'heure (la fenêtre d'un jour et les frises) : `hourly` d'abord, puis la série des codes, jamais le code
// d'un jour.
// « Il neige » (ADR-0046 ; la carte : `kindAt`, `SNOWY`) : le genre du pas d'AROME-PI s'il précipite, sinon le code de l'heure, sinon
// le temps qu'il fait.
constexpr int la_neige_suit_aromepi_puis_le_code_de_l_heure() {
    using ecran::visuel::GenreAromePi;
    constexpr std::int64_t T0 = 1796864400; // une heure UTC ronde (10/12/2026 00:00 UTC)
    ecran::visuel::Previsions p{};
    VERIFIER(!neige_a(p, T0, INCONNU) && neige_a(p, T0, 73) && neige_a(p, T0, 85) &&
             !neige_a(p, T0, 61)); // le temps qu'il fait
    p.nb_heures = 2;
    p.heures[0].instant_s = T0;
    p.heures[0].code = 71;
    p.heures[1].instant_s = T0 + 3600;
    p.heures[1].code = 63;
    VERIFIER(neige_a(p, T0 + 600, 61) &&
             !neige_a(p, T0 + 3600, 73)); // le code de l'heure passe devant le temps qu'il fait
    p.nb_aromepi = 4;
    p.aromepi_debut_s = T0;
    p.aromepi_pas_s = 900;
    p.aromepi[0].genre = GenreAromePi::Pluie;
    p.aromepi[1].genre = GenreAromePi::NeigeFondue;
    p.aromepi[2].genre = GenreAromePi::Aucun;
    p.aromepi[3].genre = GenreAromePi::PluieNeige;
    VERIFIER(!neige_a(p, T0 + 100, 73));  // AROME-PI dit pluie : pas de neige, quoi que dise le code de l'heure
    VERIFIER(neige_a(p, T0 + 900, 61));   // neige mouillée
    VERIFIER(neige_a(p, T0 + 1800, 61));  // AROME-PI ne précipite pas : le code de l'heure (71)
    VERIFIER(!neige_a(p, T0 + 2700, 73)); // pluie et neige mêlées : pas « Il neige » (la carte : `SNOWY`)
    p.aromepi[0].genre = GenreAromePi::NeigeRoulee;
    VERIFIER(neige_a(p, T0, 61));
    p.aromepi[0].genre = GenreAromePi::Neige;
    VERIFIER(neige_a(p, T0, 61) && !neige_a(p, T0 + 3600, 61)); // au-delà des pas d'AROME-PI : le code de l'heure (63)
    return 0;
}

constexpr int le_code_de_l_heure_vient_de_hourly_puis_de_la_serie_jamais_d_un_jour() {
    using ecran::visuel::SourceSerieCode;
    constexpr std::int64_t T0 = 1796864400; // une heure UTC ronde (10/12/2026 00:00 UTC)
    ecran::visuel::Previsions p{};
    VERIFIER(code_heure(p, T0) == INCONNU); // rien de connu
    p.nb_heures = 3;
    for (int i = 0; i < 3; ++i) {
        p.heures[i].instant_s = T0 + i * 3600;
        p.heures[i].code = 3;
    }
    p.heures[1].code = 71;
    p.heures[2].code = INCONNU;
    VERIFIER(code_heure(p, T0 + 3600) == 71 && code_heure(p, T0 + 3600 + 1799) == 71); // l'heure UTC qui contient t
    VERIFIER(code_heure(p, T0 + 2 * 3600) == INCONNU); // `hourly` ne la connaît pas, et pas de série
    p.serie_code_source = SourceSerieCode::CodeHourly;
    p.serie_code_debut_s = T0;
    p.serie_code_nb = 200;
    p.serie_code_horaire_nb = 200;
    for (int i = 0; i < 200; ++i) {
        p.serie_code[i] = 61;
    }
    p.serie_code[150] = ecran::visuel::CODE_INCONNU;
    VERIFIER(code_heure(p, T0 + 3600) == 71);            // `hourly` d'abord
    VERIFIER(code_heure(p, T0 + 2 * 3600) == 61);        // la série pour une heure que `hourly` ne connaît pas
    VERIFIER(code_heure(p, T0 + 100 * 3600) == 61);      // au-delà des heures de `hourly`
    VERIFIER(code_heure(p, T0 + 150 * 3600) == INCONNU); // une heure sans code
    VERIFIER(code_heure(p, T0 + 200 * 3600) == INCONNU && code_heure(p, T0 - 3600) == INCONNU); // hors de la série
    // Le repli de Vigie sans `code_hourly` : horaire sur ses `serie_code_horaire_nb` premières heures ; le code du jour, au-delà, n'est
    // jamais lu.
    p.serie_code_source = SourceSerieCode::HeuresPuisJour;
    p.serie_code_horaire_nb = 72;
    VERIFIER(code_heure(p, T0 + 71 * 3600) == 61 && code_heure(p, T0 + 72 * 3600) == INCONNU);
    p.serie_code_source = SourceSerieCode::Aucune; // aucune série : `hourly` seul
    VERIFIER(code_heure(p, T0 + 71 * 3600) == INCONNU && code_heure(p, T0 + 3600) == 71);
    p.serie_code_source = SourceSerieCode::CodeHourly; // une série qui ne commence pas à une heure ronde n'est pas lue
    p.serie_code_debut_s = T0 + 60;
    VERIFIER(code_heure(p, T0 + 10 * 3600) == INCONNU);
    return 0;
}

// ---- le semis ----

struct Compte {
    int n = 0;
    int gouttes = 0, points = 0, flocons = 0, grains = 0;
    bool dedans = true;
};

constexpr Compte semer(Precip p, int intensite, int w, int h, int k_pm, std::uint32_t graine) {
    Compte c;
    const detail::Gabarit g = detail::gabarit(p);
    const int dl = detail::echelle(g.demi_largeur, k_pm);
    const int dh = detail::echelle(g.haut, k_pm);
    const int db = detail::echelle(g.bas, k_pm);
    pour_chaque_symbole(p, intensite, w, h, k_pm, graine, [&](Forme f, int x, int y) {
        ++c.n;
        c.gouttes += f == Forme::Goutte;
        c.points += f == Forme::Point;
        c.flocons += f == Forme::Flocon;
        c.grains += f == Forme::Grain;
        // entier dans la zone, à un demi-pixel d'arrondi près
        if (x * 10 + 5 < dl || x * 10 - 5 > w * 10 - dl || y * 10 + 5 < dh || y * 10 - 5 > h * 10 - db)
            c.dedans = false;
    });
    return c;
}

constexpr int les_symboles_restent_entiers_dans_la_zone() {
    for (Precip p : {Precip::Pluie, Precip::Bruine, Precip::Neige, Precip::PluieNeige, Precip::Grele})
        for (int i = 1; i <= 3; ++i)
            for (int w : {9, 20, 47, 120})
                for (int h : {10, 18, 30, 64})
                    for (int k : {600, 1000, 1500}) {
                        const Compte c = semer(p, i, w, h, k, 12345U + static_cast<std::uint32_t>(w * 7 + h));
                        VERIFIER(c.dedans);
                    }
    return 0;
}

constexpr int une_zone_trop_petite_ne_dessine_rien() {
    VERIFIER(semer(Precip::Pluie, 2, 3, 3, 1000, 1U).n == 0);
    VERIFIER(semer(Precip::Neige, 3, 100, 4, 1000, 1U).n == 0);
    VERIFIER(semer(Precip::Pluie, 2, 0, 50, 1000, 1U).n == 0);
    VERIFIER(semer(Precip::Pluie, 2, 50, -1, 1000, 1U).n == 0);
    VERIFIER(semer(Precip::Pluie, 2, 50, 50, 0, 1U).n == 0);
    return 0;
}

constexpr int rien_ou_intensite_nulle_ne_dessine_rien() {
    VERIFIER(semer(Precip::Rien, 3, 100, 40, 1000, 1U).n == 0);
    VERIFIER(semer(Precip::Pluie, 0, 100, 40, 1000, 1U).n == 0);
    VERIFIER(semer(Precip::Pluie, 4, 100, 40, 1000, 1U).n == 0);
    return 0;
}

constexpr int une_zone_qui_tient_un_symbole_en_a_au_moins_un() {
    for (std::uint32_t graine = 0; graine < 30; ++graine)
        VERIFIER(semer(Precip::Pluie, 1, 8, 12, 1000, graine).n >= 1);
    return 0;
}

constexpr int le_semis_est_stable_et_croit_avec_l_intensite() {
    VERIFIER(compter_symboles(Precip::Pluie, 2, 80, 40, 1000, 9U) ==
             compter_symboles(Precip::Pluie, 2, 80, 40, 1000, 9U));
    int total[4] = {0, 0, 0, 0};
    for (std::uint32_t graine = 0; graine < 20; ++graine)
        for (int i = 1; i <= 3; ++i)
            total[i] += compter_symboles(Precip::Pluie, i, 80, 40, 1000, graine);
    VERIFIER(total[1] < total[2]);
    VERIFIER(total[2] < total[3]);
    VERIFIER(total[1] > 0);
    // des graines différentes ne donnent pas toutes le même dessin
    bool different = false;
    for (std::uint32_t graine = 1; graine < 10; ++graine)
        different = different || compter_symboles(Precip::Pluie, 2, 80, 40, 1000, graine) !=
                                     compter_symboles(Precip::Pluie, 2, 80, 40, 1000, 0U);
    VERIFIER(different);
    return 0;
}

constexpr int chaque_genre_dessine_sa_forme() {
    const Compte pluie = semer(Precip::Pluie, 3, 120, 50, 1000, 3U);
    VERIFIER(pluie.n > 0 && pluie.gouttes == pluie.n);
    const Compte bruine = semer(Precip::Bruine, 3, 120, 50, 1000, 3U);
    VERIFIER(bruine.n > 0 && bruine.points == bruine.n);
    const Compte neige = semer(Precip::Neige, 3, 120, 50, 1000, 3U);
    VERIFIER(neige.n > 0 && neige.flocons == neige.n);
    const Compte grele = semer(Precip::Grele, 3, 120, 50, 1000, 3U);
    VERIFIER(grele.n > 0 && grele.grains == grele.n);
    // la neige mêlée : des gouttes ET des flocons
    const Compte melee = semer(Precip::PluieNeige, 3, 120, 50, 1000, 3U);
    VERIFIER(melee.gouttes > 0 && melee.flocons > 0 && melee.gouttes + melee.flocons == melee.n);
    return 0;
}

constexpr int les_tirets_du_brouillard_restent_dans_la_zone() {
    for (int niveau : {1, 2})
        for (int w : {12, 40, 120})
            for (int h : {8, 20, 40}) {
                int n = 0;
                bool dedans = true;
                int rangees_y[4] = {-1, -1, -1, -1};
                int nb_y = 0;
                pour_chaque_tiret(w, h, 1000, niveau, [&](int x1, int x2, int y) {
                    ++n;
                    if (x1 < 0 || x2 > w || x1 >= x2 || y < 0 || y > h)
                        dedans = false;
                    bool connu = false;
                    for (int i = 0; i < nb_y; ++i)
                        connu = connu || rangees_y[i] == y;
                    if (!connu && nb_y < 4)
                        rangees_y[nb_y++] = y;
                });
                VERIFIER(dedans);
                VERIFIER(n > 0 || w < 12);
                VERIFIER(nb_y == (niveau == 2 ? 3 : 2) || n == 0);
            }
    int n = 0;
    pour_chaque_tiret(100, 30, 1000, 0, [&](int, int, int) { ++n; }); // pas de brouillard : pas de tiret
    VERIFIER(n == 0);
    pour_chaque_tiret(0, 30, 1000, 1, [&](int, int, int) { ++n; });
    VERIFIER(n == 0);
    return 0;
}

constexpr int les_couleurs_sont_celles_du_theme() {
    for (const ecran::visuel::ThemePrincipal *t :
         {&ecran::visuel::kThemeCiel, &ecran::visuel::kThemeTableauSombre, &ecran::visuel::kThemeHorloge}) {
        const Couleurs c = couleurs(*t);
        VERIFIER(c.goutte == t->role[static_cast<int>(ecran::visuel::Role::pluie)]);
        VERIFIER(c.flocon == t->role[static_cast<int>(ecran::visuel::Role::neige)]);
        VERIFIER(c.eclair == t->role[static_cast<int>(ecran::visuel::Role::eclair)]);
        VERIFIER(c.brume == t->role[static_cast<int>(ecran::visuel::Role::brume)]);
        VERIFIER(c.bruine != c.goutte && c.bruine != c.flocon); // entre les deux
        VERIFIER(c.eclair_bord != c.eclair && c.brume_trait != c.brume);
    }
    return 0;
}

constexpr int l_eclair_tient_dans_sa_zone() {
    // sa pointe (y = +8 unités) et son haut (y = -8) tiennent dans 16 unités ; la largeur dans ±4,2
    int xmin = 1000, xmax = -1000, ymin = 1000, ymax = -1000;
    for (int i = 0; i < 7; ++i) {
        xmin = ECLAIR_X[i] < xmin ? ECLAIR_X[i] : xmin;
        xmax = ECLAIR_X[i] > xmax ? ECLAIR_X[i] : xmax;
        ymin = ECLAIR_Y[i] < ymin ? ECLAIR_Y[i] : ymin;
        ymax = ECLAIR_Y[i] > ymax ? ECLAIR_Y[i] : ymax;
    }
    VERIFIER(ymin == -80 && ymax == 80);
    VERIFIER(xmin >= -42 && xmax <= 42);
    for (int t = 0; t < 5; ++t)
        for (int k = 0; k < 3; ++k)
            VERIFIER(ECLAIR_TRIANGLES[t][k] >= 0 && ECLAIR_TRIANGLES[t][k] < 7);
    // sa taille : 1,15 fois les autres symboles, réduite pour tenir dans la hauteur donnée
    VERIFIER(echelle_eclair_pm(100, 1000) == 1150);
    VERIFIER(echelle_eclair_pm(18, 1000) == 1000);
    VERIFIER(echelle_eclair_pm(9, 1000) == 500);
    // à cette taille, 16 unités (+1 de marge) tiennent dans la hauteur donnée
    for (int h = 9; h < 40; ++h)
        VERIFIER(16 * echelle_eclair_pm(h, 1000) / 1000 + 1 <= h);
    return 0;
}

} // namespace

// ---- les gouttes graduées (13/12/2026, la carte Vigie de Home Assistant : `signOf`, `dropPlaces`) ----

// Le niveau de la goutte : 1 sous 1 mm/h, 2 sous 4, 3 sous 16, 4 au-delà ; au moins celui du code (3 au plus) ; sa couleur, le palier du
// radar de la pluie (ou du bas de son niveau). La bruine et la neige n'ont pas de goutte. L'égalité dit la nature ; `meme_dessin`, aussi
// le niveau et la couleur.
constexpr int la_goutte_grossit_avec_la_pluie() {
    VERIFIER(classer(avec_code(INCONNU, 50)).goutte == 1);
    VERIFIER(classer(avec_code(INCONNU, 200)).goutte == 2);
    VERIFIER(classer(avec_code(INCONNU, 500)).goutte == 3);
    VERIFIER(classer(avec_code(INCONNU, 2000)).goutte == 4);
    VERIFIER(classer(avec_code(INCONNU, 100)).goutte == 2 && classer(avec_code(INCONNU, 99)).goutte == 1);
    VERIFIER(classer(avec_code(INCONNU, 50)).palier == ecran::visuel::indice_radar(50));
    // Le code d'une forte pluie, peu de pluie mesurée : au moins le niveau 3, à la couleur du bas de ce niveau (4 mm/h).
    const Signe fort = classer(avec_code(65, 20));
    VERIFIER(fort.precip == Precip::Pluie && fort.goutte == 3 && fort.palier == ecran::visuel::indice_radar(400));
    VERIFIER(classer(avec_code(65, 2000)).goutte == 4); // le code ne plafonne pas la pluie mesurée
    VERIFIER(classer(avec_code(61, 0)).goutte == 1);    // le code d'une pluie faible sans pluie connue : la plus petite
    VERIFIER(classer(avec_code(51, 300)).goutte == 0 && classer(avec_code(71, 300)).goutte == 0);
    VERIFIER(classer(avec_code(INCONNU, 0)).goutte == 0);
    // Même nature, dessin différent : une suite se coupe.
    const Signe a = classer(avec_code(INCONNU, 150));
    const Signe b = classer(avec_code(INCONNU, 250));
    VERIFIER(a == b && a.palier != b.palier && !meme_dessin(a, b) && meme_dessin(a, a));
    return 0;
}

// Le semis des gouttes : au moins une, plus serrées quand la pluie est forte, la même graine donne le même semis, rien hors des bornes
// raisonnables de la zone ; la bruine en points.
constexpr int les_gouttes_se_serrent_avec_la_pluie() {
    constexpr int W = 60;
    constexpr int H = 30;
    int n[5] = {};
    for (int k = 0; k <= 4; ++k) {
        bool dedans = true;
        int rayon = 0;
        pour_chaque_goutte(k, W, H, 1000, 7U, [&](int x, int y, int r) {
            ++n[k];
            rayon = r;
            dedans = dedans && x >= 0 && x <= W * 10 + r && y >= 0 && y <= H * 10 + 20;
        });
        VERIFIER(n[k] >= 1 && dedans);
        VERIFIER(rayon == (k == 0 ? BRUINE_RAYON_10 : GOUTTE_RAYON_10[k]));
    }
    VERIFIER(n[4] > n[1] && n[3] > n[1]);
    // Au niveau 4, toutes les places sont tirées : au pas de 7 unités, 8 gouttes par rangée (7 sur les rangées décalées d'une
    // demi-case), 4 rangées (au pas du niveau 1, 11 unités, il n'y en aurait que 18).
    VERIFIER(n[4] == 30);
    int a = 0;
    int b = 0;
    pour_chaque_goutte(2, W, H, 1000, 11U, [&](int x, int y, int) { a += x * 7 + y; });
    pour_chaque_goutte(2, W, H, 1000, 11U, [&](int x, int y, int) { b += x * 7 + y; });
    VERIFIER(a == b);
    // Une zone qui n'a place que pour une goutte en garde au moins une (au milieu si le semis n'en pose pas) ; une zone plus étroite
    // que les marges d'une goutte n'en a aucune (la carte : `dropPlaces`) ; rien hors des niveaux.
    for (std::uint32_t g = 0; g < 8; ++g) {
        int petit = 0;
        pour_chaque_goutte(1, 6, 3, 1000, g, [&](int, int, int) { ++petit; });
        VERIFIER(petit == 1);
    }
    int etroit = 0;
    pour_chaque_goutte(4, 4, 3, 1000, 1U, [&](int, int, int) { ++etroit; });
    VERIFIER(etroit == 0);
    int aucun = 0;
    pour_chaque_goutte(5, W, H, 1000, 1U, [&](int, int, int) { ++aucun; });
    pour_chaque_goutte(-1, W, H, 1000, 1U, [&](int, int, int) { ++aucun; });
    pour_chaque_goutte(2, 0, H, 1000, 1U, [&](int, int, int) { ++aucun; });
    VERIFIER(aucun == 0);
    return 0;
}

// La plus petite largeur d'une suite de gouttes (la carte : `need`) : une goutte y tient, une de moins n'y tient pas ; elle croît
// avec la goutte ; la bruine a ses marges de 2 pixels.
constexpr int une_suite_etroite_a_la_largeur_d_une_goutte() {
    for (int k = 0; k <= 4; ++k) {
        const int w = largeur_min_goutte_px(k, 1000);
        int dedans = 0;
        pour_chaque_goutte(k, w, 20, 1000, 3U, [&](int, int, int) { ++dedans; });
        int dehors = 0;
        pour_chaque_goutte(k, w - 2, 20, 1000, 3U, [&](int, int, int) { ++dehors; });
        VERIFIER(dedans >= 1 && dehors == 0);
        VERIFIER(k < 2 || w > largeur_min_goutte_px(k - 1, 1000));
    }
    VERIFIER(largeur_min_goutte_px(0, 1000) == 5 && largeur_min_goutte_px(1, 1000) == 7);
    VERIFIER(largeur_min_goutte_px(4, 2000) > largeur_min_goutte_px(4, 1000));
    VERIFIER(largeur_min_goutte_px(5, 1000) == 0 && largeur_min_goutte_px(-1, 1000) == 0 &&
             largeur_min_goutte_px(2, 0) == 0);
    return 0;
}

#define LISTE(X)                                                                                                       \
    X(codes_de_la_table_wmo)                                                                                           \
    X(une_suite_etroite_a_la_largeur_d_une_goutte)                                                                     \
    X(le_ciel_clair_et_nuageux_ne_dessinent_rien)                                                                      \
    X(sans_donnee_aucun_signe_n_est_invente)                                                                           \
    X(la_quantite_de_pluie_donne_l_intensite)                                                                          \
    X(un_orage_dessine_l_eclair_et_la_pluie_ensemble)                                                                  \
    X(l_orage_suit_la_regle_de_la_carte)                                                                               \
    X(l_eclair_a_la_couleur_de_son_niveau)                                                                             \
    X(le_brouillard_peut_etre_seul)                                                                                    \
    X(le_quart_d_heure_d_arome_pi_decide_du_genre)                                                                     \
    X(la_grele_diagnostiquee_l_emporte)                                                                                \
    X(les_heures_et_la_serie_donnent_leur_creneau)                                                                     \
    X(le_code_de_l_heure_vient_de_hourly_puis_de_la_serie_jamais_d_un_jour)                                            \
    X(les_symboles_restent_entiers_dans_la_zone)                                                                       \
    X(une_zone_trop_petite_ne_dessine_rien)                                                                            \
    X(rien_ou_intensite_nulle_ne_dessine_rien)                                                                         \
    X(une_zone_qui_tient_un_symbole_en_a_au_moins_un)                                                                  \
    X(le_semis_est_stable_et_croit_avec_l_intensite)                                                                   \
    X(chaque_genre_dessine_sa_forme)                                                                                   \
    X(les_tirets_du_brouillard_restent_dans_la_zone)                                                                   \
    X(les_couleurs_sont_celles_du_theme)                                                                               \
    X(l_eclair_tient_dans_sa_zone)                                                                                     \
    X(la_goutte_grossit_avec_la_pluie)                                                                                 \
    X(les_gouttes_se_serrent_avec_la_pluie)                                                                            \
    X(la_neige_suit_aromepi_puis_le_code_de_l_heure)

TESTS_A_LA_COMPILATION(LISTE)

int main() {
    static const Cas cas[] = {LISTE(CAS)};
    return lancer_tous(cas);
}
