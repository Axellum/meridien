// Noyau pur : ce qu'on dessine SOUS LE NUAGE d'un créneau (une heure, ou un quart d'heure quand AROME-PI le donne) sur les frises sans
// icônes de l'accueil (ADR-0037) : des gouttes, des points, des flocons, des grains, un éclair, des traits de brouillard. C++17
// standard, aucun include ESP-IDF ni LVGL, entiers seulement : évaluable à la compilation. Le dessin (formes, couleurs de thème) est
// dans main/ui_sous_nuage.cpp ; ce fichier dit QUOI dessiner (`classer`) et OÙ poser les symboles (`pour_chaque_symbole`), pour que
// les règles se testent sans écran.
//
// Les formes et les règles viennent des esquisses du 10/12/2026 validées par Axel (brouillons/meridien-refonte/ciel-frises/
// ciel_frises.js : nature, goutteS, flocon, eclair, semis).
//
// RÈGLE D'HONNÊTETÉ : jamais de signe inventé. Code inconnu, pluie inconnue, genre inconnu : RIEN. Un code qui ne dit rien de ce qui
// tombe (ciel clair, nuageux, ou un code que Vigie ne rend pas) ne dessine rien ; une pluie mesurée sous le bruit (0,1 mm/h) non plus.
// Un signe demande une donnée qui le dit : le type de temps (code WMO), une quantité de pluie, ou le genre d'AROME-PI.
//
// DE QUOI ON PART (par ordre de priorité, du plus fin au plus grossier) :
//   1. le GENRE d'AROME-PI du quart d'heure (France seulement), s'il est connu, décide du genre de précipitation : « aucun » veut dire
//      rien ne tombe, même si le code de l'heure dit « pluie » (le quart d'heure est plus fin que l'heure) ;
//   2. sinon le CODE WMO du créneau (Vigie : `weather_code`, `code_hourly`, `daily[].code` ; table `par_code`) ;
//   3. sinon la QUANTITÉ de pluie (mm/h) : au moins 0,1 mm/h, c'est de la pluie (un code qui ne parle pas de précipitation ne dit pas
//      que c'est de la neige).
// L'INTENSITÉ (1 à 3) est celle du code (faible, modérée, forte) ou, si elle est plus forte, celle de la quantité : trois tiers de
// l'échelle logarithmique du radar de l'écran (0,05 à 32 mm/h : visuel_frises.hpp), soit 0,1 à 0,43, 0,43 à 3,7 et plus de 3,7 mm/h.
// Une GRÊLE (diagnostic d'AROME à 8 kg/m² ou plus : le seuil de « petite grêle » de Météo-France, repris par vigie-api) l'emporte sur
// le genre. L'ORAGE suit la règle de la carte Vigie de Home Assistant (`niveau_orage`, vigie-api#401) : sur les heures qu'AROME couvre
// (`storms.hours` de Vigie, France), son niveau ; au-delà, le code de l'heure (95 à 99 : probable) ; `classer` seul ne voit que le code.
// Le BROUILLARD vient du code (45, 48) ou d'une visibilité de moins de 1 000 m (« visibilité réduite » de vigie-api), de moins de
// 200 m pour le niveau 2 (« très réduite ») ; mais la visibilité ne dit « brouillard » que si rien ne tombe : une forte pluie la réduit
// aussi (vigie-api le dit : « brume ou forte précipitation »), et un signe de brouillard sur une averse serait inventé.
#pragma once

#include <cstddef>
#include <cstdint>

#include "ecran/entete_soleil.hpp"
#include "ecran/visuel_echelles.hpp"
#include "ecran/visuel_frises.hpp"
#include "ecran/visuel_previsions.hpp"
#include "ecran/visuel_themes.hpp"

namespace ecran::sous_nuage {

using visuel::INCONNU;
using visuel::INCONNU_DIX;

// Ce qui tombe : un seul genre à la fois (un créneau pluie ET neige est « pluie et neige mêlées »).
enum class Precip : std::uint8_t { Rien = 0, Pluie, Bruine, Neige, PluieNeige, Grele };

// Ce qu'on dessine sous le nuage d'un créneau. Un créneau peut avoir un orage ET de la pluie, ou du brouillard seul.
struct Signe {
    Precip precip = Precip::Rien;
    std::uint8_t intensite = 0; // 0 à 3 ; 0 si `precip` est Rien (faible, modérée, forte)
    std::uint8_t brouillard =
        0; // 0 : pas de brouillard ; 1 : visibilité réduite (code 45 ou 48, ou moins de 1 000 m) ; 2 : très réduite (moins de 200 m)
    bool orage = false; // l'éclair : le code 95 à 99, ou l'orage d'AROME (`niveau_orage`)
    // Les gouttes graduées de la pluie (13/12/2026, la carte Vigie de Home Assistant, vigie-api#276) : leur niveau, 1 sous 1 mm/h, 2 sous
    // 4, 3 sous 16, 4 au-delà (au moins celui du code, 3 au plus) ; 0 hors de la pluie. Leur couleur : le palier du radar
    // (visuel::indice_radar) de la pluie, ou du bas de leur niveau s'il est plus haut.
    std::uint8_t goutte = 0;
    std::uint8_t palier = 0;
    // Le niveau de l'orage, la couleur de l'éclair (`teintes_eclair`) : 1 possible, 2 probable, 3 fort ; 0 sans orage.
    std::uint8_t niveau_orage = 0;
    constexpr bool vide() const noexcept { return precip == Precip::Rien && brouillard == 0 && !orage; }
};
// L'égalité dit la NATURE du signe : ce qui tombe, sa force, le brouillard, l'orage. `meme_dessin` y ajoute le niveau et la teinte des
// gouttes graduées : deux pas voisins ne font une suite (ciel_frises::pour_chaque_suite) que s'ils se dessinent pareil.
constexpr bool operator==(const Signe &a, const Signe &b) noexcept {
    return a.precip == b.precip && a.intensite == b.intensite && a.brouillard == b.brouillard && a.orage == b.orage &&
           a.niveau_orage == b.niveau_orage;
}
constexpr bool operator!=(const Signe &a, const Signe &b) noexcept { return !(a == b); }
constexpr bool meme_dessin(const Signe &a, const Signe &b) noexcept {
    return a == b && a.goutte == b.goutte && a.palier == b.palier;
}

// Ce que l'on sait d'un créneau. Chaque champ non donné reste à son inconnu.
struct Creneau {
    int code = INCONNU; // code WMO 0 à 99 (visuel::CODE_INCONNU de la série : INCONNU ici)
    int pluie_cent_mm_h =
        INCONNU_DIX; // intensité de la pluie, centièmes de mm/h (le cumul d'une heure en mm vaut mm/h)
    visuel::GenreAromePi genre = visuel::GenreAromePi::Inconnu; // quart d'heure d'AROME-PI
    int grele_dix_kg_m2 = INCONNU_DIX;                          // diagnostic de grêle d'AROME-PI, kg/m² × 10
    int visibilite_m = INCONNU;                                 // visibilité la plus basse, m
};

// ---- seuils (la source de chacun est dite dans l'en-tête) --------------------------------------------------------------------
inline constexpr int PLUIE_MIN_CENT =
    10; // 0,1 mm/h : en dessous, du bruit de modèle (les esquisses ne dessinent rien sous 0,1)
inline constexpr int PLUIE_MODEREE_CENT = 43; // 0,43 mm/h : le premier tiers de l'échelle logarithmique 0,05 à 32 mm/h
inline constexpr int PLUIE_FORTE_CENT = 370;  // 3,7 mm/h : le deuxième tiers
inline constexpr int GRELE_PETITE_DIX = 80;   // 8 kg/m² : « petite grêle » (Météo-France)
inline constexpr int GRELE_FORTE_DIX = 160;   // 16 kg/m² : « grêle »
inline constexpr int VISIBILITE_REDUITE_M = 1000;
inline constexpr int VISIBILITE_TRES_REDUITE_M = 200;

// Le niveau (0 à 3) d'une pluie de `cent` centièmes de mm/h ; 0 si elle est inconnue ou sous le bruit.
constexpr int niveau_pluie(int cent) noexcept {
    if (cent < PLUIE_MIN_CENT) // INCONNU_DIX est très négatif : l'inconnu ne passe pas
        return 0;
    return cent < PLUIE_MODEREE_CENT ? 1 : (cent < PLUIE_FORTE_CENT ? 2 : 3);
}

// Ce que dit le CODE WMO d'un créneau. Les codes que Vigie rend (Open-Meteo, Météo-France, MET Norway) : 0 à 3 (ciel), 45 et 48
// (brouillard), 51 à 57 (bruine, dont verglaçante 56 et 57), 61 à 67 (pluie, dont verglaçante 66 et 67), 71 à 77 (neige et grains de
// neige), 80 à 82 (averses de pluie), 85 et 86 (averses de neige), 95 à 99 (orage ; 96 et 99 avec grêle). Tout autre code, y compris
// ceux de la table WMO que Vigie ne rend pas (4 à 44, 46, 47, 49, 50, 52, 54, 58 à 60, 62, 64, 68 à 70, 72, 74, 76, 78, 79, 83 à
// 84, 87 à 94) : rien, jamais une supposition. La pluie verglaçante n'a pas de signe à elle (la couleur est celle de la pluie).
// Un orage dit « avec pluie » dans la définition WMO (95 et 97 : « avec pluie et/ou neige à l'heure de l'observation », sans grêle) :
// 95 est dessiné pluie modérée, 97 pluie forte ; 98 (avec tempête de sable ou de poussière) : l'éclair seul ; 96 et 99 : grêle.
constexpr Signe par_code(int code) noexcept {
    Signe s;
    const auto qui = [&s](Precip p, int niveau) {
        s.precip = p;
        s.intensite = static_cast<std::uint8_t>(niveau);
    };
    switch (code) {
    case 45:
    case 48:
        s.brouillard = 1;
        break;
    case 51: // bruine faible
    case 56: // bruine verglaçante faible
        qui(Precip::Bruine, 1);
        break;
    case 53:
        qui(Precip::Bruine, 2);
        break;
    case 55: // bruine dense
    case 57: // bruine verglaçante dense
        qui(Precip::Bruine, 3);
        break;
    case 61:
    case 66: // pluie verglaçante faible
    case 80:
        qui(Precip::Pluie, 1);
        break;
    case 63:
    case 81:
        qui(Precip::Pluie, 2);
        break;
    case 65:
    case 67: // pluie verglaçante forte
    case 82:
        qui(Precip::Pluie, 3);
        break;
    case 71:
    case 77: // grains de neige
    case 85:
        qui(Precip::Neige, 1);
        break;
    case 73:
        qui(Precip::Neige, 2);
        break;
    case 75:
    case 86:
        qui(Precip::Neige, 3);
        break;
    case 95:
        s.orage = true;
        qui(Precip::Pluie, 2);
        break;
    case 96:
        s.orage = true;
        qui(Precip::Grele, 2);
        break;
    case 97:
        s.orage = true;
        qui(Precip::Pluie, 3);
        break;
    case 98:
        s.orage = true;
        break;
    case 99:
        s.orage = true;
        qui(Precip::Grele, 3);
        break;
    default:
        break;
    }
    s.niveau_orage = s.orage ? 2 : 0; // le code dit l'orage probable (la carte : `stormByHour`)
    return s;
}

// Le genre de précipitation qu'AROME-PI donne pour un quart d'heure. `Inconnu` : pas de réponse (jamais appelée avec lui).
constexpr Precip depuis_genre(visuel::GenreAromePi g) noexcept {
    using G = visuel::GenreAromePi;
    switch (g) {
    case G::Pluie:
    case G::Verglacante: // pas de signe propre : la pluie (verglaçante) ; la couleur est celle de la pluie
        return Precip::Pluie;
    case G::Bruine:
        return Precip::Bruine;
    case G::Neige:
    case G::NeigeFondue:
        return Precip::Neige;
    case G::PluieNeige:
        return Precip::PluieNeige;
    case G::GlaceGranules:
    case G::
        NeigeRoulee: // grésil, neige roulée : des grains blancs, comme la grêle (la grêle est plus grosse mais se dessine pareil)
    case G::Grele:
        return Precip::Grele;
    case G::Aucun:
    case G::Inconnu:
        break;
    }
    return Precip::Rien;
}

constexpr int plus_grand(int a, int b) noexcept { return a > b ? a : b; }

// Le bas de chaque niveau de goutte (mm/h × 100 ; la carte : `DROP_FROM`) : 0,1 1 4 16 mm/h.
inline constexpr int GOUTTE_DES_CENT[5] = {0, 10, 100, 400, 1600};

// Ce qu'on dessine sous le nuage d'un créneau.
constexpr Signe classer(const Creneau &e) noexcept {
    const bool code_connu = e.code >= 0 && e.code <= 99;
    const Signe c = code_connu ? par_code(e.code) : Signe{};
    const int niveau_mm = niveau_pluie(e.pluie_cent_mm_h);
    Signe s;
    s.orage = c.orage;
    s.niveau_orage = c.niveau_orage;

    // 1) ce qui tombe
    Precip p = Precip::Rien;
    int niveau = 0;
    if (e.genre != visuel::GenreAromePi::Inconnu) { // le quart d'heure d'AROME-PI décide du genre
        p = depuis_genre(e.genre);
        if (p != Precip::Rien)
            niveau = e.pluie_cent_mm_h == INCONNU_DIX
                         ? 1
                         : niveau_mm;      // sans quantité : le genre seul dit qu'il tombe quelque chose
    } else if (c.precip != Precip::Rien) { // le code l'annonce : il tombe, même si la quantité arrondie est nulle
        p = c.precip;
        niveau = plus_grand(c.intensite, niveau_mm);
    } else if (niveau_mm > 0) { // rien ne dit le genre, mais une pluie est mesurée
        p = Precip::Pluie;
        niveau = niveau_mm;
    }
    // une grêle diagnostiquée l'emporte sur le genre
    if (e.grele_dix_kg_m2 != INCONNU_DIX && e.grele_dix_kg_m2 >= GRELE_PETITE_DIX) {
        p = Precip::Grele;
        niveau = plus_grand(niveau, e.grele_dix_kg_m2 >= GRELE_FORTE_DIX ? 3 : 2);
    }
    if (niveau == 0)
        p = Precip::Rien;
    s.precip = p;
    s.intensite = static_cast<std::uint8_t>(niveau);
    if (p == Precip::Pluie) {
        const int r = e.pluie_cent_mm_h != INCONNU_DIX && e.pluie_cent_mm_h > 0 ? e.pluie_cent_mm_h : 0;
        int k = 1;
        for (int i = 1; i <= 4; ++i)
            k = r >= GOUTTE_DES_CENT[i] ? i : k;
        const int k_code = code_connu && c.precip == Precip::Pluie ? (c.intensite < 3 ? c.intensite : 3) : 1;
        k = plus_grand(k, k_code);
        s.goutte = static_cast<std::uint8_t>(k);
        s.palier = static_cast<std::uint8_t>(visuel::indice_radar(plus_grand(r, GOUTTE_DES_CENT[k])));
    }

    // 2) le brouillard : le code, ou la visibilité quand rien ne tombe (la visibilité baisse aussi sous une forte précipitation)
    int brume = c.brouillard;
    if (p == Precip::Rien && e.visibilite_m >= 0) { // INCONNU vaut -1
        const int v = e.visibilite_m < VISIBILITE_TRES_REDUITE_M ? 2 : (e.visibilite_m < VISIBILITE_REDUITE_M ? 1 : 0);
        brume = plus_grand(brume, v);
    }
    s.brouillard = static_cast<std::uint8_t>(brume);
    return s;
}

// ---- les créneaux des prévisions ---------------------------------------------------------------------------------------------

constexpr int code_ou_inconnu(int code) noexcept { return code >= 0 && code <= 99 ? code : INCONNU; }

// Le type de temps (code WMO 0..99, ou INCONNU) de l'heure UTC qui contient `t`, pour dessiner ce qui tombe : le code de
// `Previsions::heures` d'abord (72 h), puis `serie_code` (`code_hourly`, ou le repli de Vigie dans ses `serie_code_horaire_nb`
// premières heures). Jamais le code d'un JOUR : au-delà de `serie_code_horaire_nb`, le repli `HeuresPuisJour` porte le code du jour
// entier, qui ne dit pas ce qui tombe à cette heure-là (ADR-0037). La seule lecture du code de l'heure : la fenêtre d'un jour
// (visuel_jour.hpp, ADR-0038) et les frises (ciel_frises.hpp, ADR-0039) s'en servent.
constexpr int code_heure(const visuel::Previsions &p, std::int64_t t) noexcept {
    const std::int64_t h = t - ((t % 3600) + 3600) % 3600; // l'heure UTC qui contient t
    const int nb_heures = p.nb_heures < visuel::PREV_HEURES_MAX ? p.nb_heures : visuel::PREV_HEURES_MAX;
    if (nb_heures > 0 && h >= p.heures[0].instant_s && (h - p.heures[0].instant_s) % 3600 == 0) {
        const std::int64_t k = (h - p.heures[0].instant_s) / 3600;
        if (k < nb_heures && p.heures[k].instant_s == h && code_ou_inconnu(p.heures[k].code) != INCONNU) {
            return p.heures[k].code;
        }
    }
    if (p.serie_code_source == visuel::SourceSerieCode::Aucune || h < p.serie_code_debut_s ||
        (h - p.serie_code_debut_s) % 3600 != 0) {
        return INCONNU;
    }
    const std::int64_t i = (h - p.serie_code_debut_s) / 3600;
    const int nb = p.serie_code_nb < visuel::PREV_SERIE_MAX ? p.serie_code_nb : visuel::PREV_SERIE_MAX;
    if (i >= nb || (p.serie_code_source == visuel::SourceSerieCode::HeuresPuisJour && i >= p.serie_code_horaire_nb)) {
        return INCONNU;
    }
    return code_ou_inconnu(p.serie_code[i]); // CODE_INCONNU (255) : INCONNU
}

// Le niveau d'orage de l'heure UTC qui contient `t` : une seule règle pour les heures et les jours de toutes les frises (la carte Vigie
// de Home Assistant, `stormByHour`, vigie-api#401 ; Axel, le 20/12/2026 : « sur une frise je vois les orages, sur l'autre non »). Sur
// les heures qu'AROME couvre (`storms`, France), son niveau : 0 aucun, 1 possible, 2 probable, 3 fort ; au-delà, ou sans `storms`, le
// code de l'heure (`code_heure`) : 95 à 99, probable (2). Jamais un éclair que les sources ne donnent pas.
constexpr int niveau_orage(const visuel::Previsions &p, std::int64_t t) noexcept {
    const std::int64_t h = t - ((t % 3600) + 3600) % 3600;
    const int nb = p.nb_orage < visuel::PREV_ORAGE_MAX ? p.nb_orage : visuel::PREV_ORAGE_MAX;
    if (nb > 0 && h >= p.orage_debut_s && (h - p.orage_debut_s) % 3600 == 0 && (h - p.orage_debut_s) / 3600 < nb) {
        const int n = p.orage_niveau[(h - p.orage_debut_s) / 3600];
        if (n >= 0) {
            return n > 3 ? 3 : n;
        }
    }
    const int code = code_heure(p, h);
    return code >= 95 && code <= 99 ? 2 : 0;
}

// Le plus fort niveau d'orage des heures qui touchent [debut, fin) (la carte : `stormLevel`) ; 0 aucun.
constexpr int niveau_orage_entre(const visuel::Previsions &p, std::int64_t debut, std::int64_t fin) noexcept {
    int r = 0;
    for (std::int64_t t = debut - ((debut % 3600) + 3600) % 3600; t < fin; t += 3600) {
        const int n = niveau_orage(p, t);
        r = n > r ? n : r;
    }
    return r;
}

// Ce qui tombe à `t` est de la neige (« Il neige », ADR-0046 ; la carte Vigie de Home Assistant : `kindAt`, `SNOWY`) : le genre du
// pas d'AROME-PI qui contient `t` s'il précipite (neige, neige mouillée, neige roulée), sinon le code de l'heure (`code_heure` : 71 à
// 77, 85, 86), sinon `code_maintenant`, le temps qu'il fait.
constexpr bool neige_a(const visuel::Previsions &p, std::int64_t t, int code_maintenant) noexcept {
    const int nq = p.nb_aromepi < visuel::PREV_AROMEPI_MAX ? p.nb_aromepi : visuel::PREV_AROMEPI_MAX;
    if (nq > 0 && p.aromepi_pas_s > 0 && t >= p.aromepi_debut_s && (t - p.aromepi_debut_s) / p.aromepi_pas_s < nq) {
        const visuel::GenreAromePi g = p.aromepi[(t - p.aromepi_debut_s) / p.aromepi_pas_s].genre;
        if (g != visuel::GenreAromePi::Inconnu && g != visuel::GenreAromePi::Aucun) {
            return g == visuel::GenreAromePi::Neige || g == visuel::GenreAromePi::NeigeFondue ||
                   g == visuel::GenreAromePi::NeigeRoulee;
        }
    }
    const int heure = code_heure(p, t);
    const int c = heure != INCONNU ? heure : code_maintenant;
    return (c >= 71 && c <= 77) || c == 85 || c == 86;
}

// Le signe `s` avec l'orage de la règle (`niveau_orage_entre`) à la place de celui de son code.
constexpr Signe avec_orage(Signe s, int niveau) noexcept {
    s.orage = niveau > 0;
    s.niveau_orage = static_cast<std::uint8_t>(niveau > 0 ? niveau : 0);
    return s;
}

// Une heure de `Previsions::heures` (le code de l'heure et sa pluie).
constexpr Creneau creneau_de_heure(const visuel::HeureFrise &h) noexcept {
    Creneau c;
    c.code = code_ou_inconnu(h.code);
    c.pluie_cent_mm_h = h.pluie_cent_mm;
    return c;
}

// L'heure `i` de la série de 14 jours (`serie_code`, `serie_pluie_cent_mm`) ; hors de la série : rien de connu.
constexpr Creneau creneau_de_serie(const visuel::Previsions &p, int i) noexcept {
    Creneau c;
    if (i < 0 || i >= visuel::PREV_SERIE_MAX)
        return c;
    c.code = p.serie_code[i] == visuel::CODE_INCONNU ? INCONNU : code_ou_inconnu(p.serie_code[i]);
    c.pluie_cent_mm_h = p.serie_pluie_cent_mm[i];
    return c;
}

// Un pas de 15 min d'AROME-PI ; `code_de_l_heure` est le code de l'heure qui le contient (l'orage et le brouillard du code
// restent ceux de l'heure, AROME-PI ne dit pas l'orage). Son cumul de 15 minutes vaut quatre fois autant en mm/h.
constexpr Creneau creneau_de_quart(const visuel::PasAromePi &q, int code_de_l_heure) noexcept {
    Creneau c;
    c.code = code_ou_inconnu(code_de_l_heure);
    c.pluie_cent_mm_h = q.pluie_cent_mm == INCONNU_DIX ? INCONNU_DIX : q.pluie_cent_mm * 4;
    c.genre = q.genre;
    c.grele_dix_kg_m2 = q.grele_dix_kg_m2;
    c.visibilite_m = q.visibilite_m;
    return c;
}

// ---- les couleurs : des rôles du thème, jamais une valeur en dur ----------------------------------------------------------------
// Aucun rôle nouveau : la bruine est un mélange de la pluie et de la neige, le contour de l'éclair son jaune assombri de 60 % de noir
// (le texte posé sur une couleur est blanc dans le thème clair), les traits du brouillard sa brume éclaircie par le texte du thème.
struct Couleurs {
    std::uint32_t goutte;      // rôle « pluie »
    std::uint32_t bruine;      // pluie et neige à parts égales : plus claire que la goutte
    std::uint32_t flocon;      // rôle « neige »
    std::uint32_t grain;       // rôle « neige »
    std::uint32_t grain_bord;  // rôle « pluie » : le bord qui détache le grain d'un fond clair
    std::uint32_t eclair;      // rôle « éclair »
    std::uint32_t eclair_bord; // l'éclair assombri
    std::uint32_t brume;       // rôle « brume » : le voile
    std::uint32_t brume_trait; // la brume éclaircie : les tirets
};

constexpr Couleurs couleurs(const visuel::ThemePrincipal &t) noexcept {
    const auto role = [&t](visuel::Role r) { return t.role[static_cast<std::size_t>(r)]; };
    const std::uint32_t pluie = role(visuel::Role::pluie);
    const std::uint32_t neige = role(visuel::Role::neige);
    const std::uint32_t eclair = role(visuel::Role::eclair);
    const std::uint32_t brume = role(visuel::Role::brume);
    Couleurs c{};
    c.goutte = pluie;
    c.bruine = visuel::en_hex(visuel::melanger(visuel::depuis_hex(pluie), visuel::depuis_hex(neige), 500));
    c.flocon = neige;
    c.grain = neige;
    c.grain_bord = pluie;
    c.eclair = eclair;
    c.eclair_bord = visuel::en_hex(visuel::melanger(visuel::depuis_hex(eclair), visuel::Rgb{0, 0, 0}, 600));
    c.brume = brume;
    c.brume_trait = visuel::en_hex(visuel::melanger(visuel::depuis_hex(brume), visuel::depuis_hex(t.texte), 500));
    return c;
}

// La couleur d'un éclair par le niveau de son orage (la carte : `skyBoltColour`, vigie-api#401) : possible plus pâle (le jaune de
// l'éclair mêlé à 45 % au verre des cases du ciel), probable dans ce jaune, fort dans l'orange des alertes officielles ; un autre
// niveau : le jaune. Son bord : la même assombrie à 60 % (la carte : `mix(col, '#000000', 0.6)`).
struct TeintesEclair {
    std::uint32_t fond;
    std::uint32_t bord;
};
constexpr TeintesEclair teintes_eclair(const visuel::ThemePrincipal &t, int niveau) noexcept {
    const std::uint32_t jaune = t.role[static_cast<std::size_t>(visuel::Role::eclair)];
    const std::uint32_t fond =
        niveau == 1   ? visuel::en_hex(visuel::melanger(visuel::depuis_hex(jaune),
                                                        visuel::depuis_hex(entete_soleil::kPalette.verre), 450))
        : niveau >= 3 ? t.officielle[3]
                      : jaune;
    return {fond, visuel::en_hex(visuel::melanger(visuel::depuis_hex(fond), visuel::Rgb{0, 0, 0}, 600))};
}

// ---- le semis : où poser les symboles ----------------------------------------------------------------------------------------
// Les esquisses remplissent la zone sous le nuage de rangées de symboles décalées d'une demi-case une rangée sur deux, dont une part
// (la densité) est tirée au sort sur une graine stable (la même colonne donne le même dessin à chaque repeinture). Ici le tirage est un
// hachage d'entiers et chaque symbole est gardé ENTIER dans la zone : jamais coupé, jamais en dehors.

enum class Forme : std::uint8_t { Goutte, Point, Flocon, Grain };

inline constexpr int DENSITE_PM[4] = {0, 450, 700, 950}; // part des cases remplies par intensité 1, 2 et 3

namespace detail {

// Pas de la grille et étendue d'un symbole, en dixièmes d'unité d'esquisse (1 unité = 1 px à k_pm = 1000).
struct Gabarit {
    int pas_x;
    int pas_y;
    int demi_largeur;
    int haut; // au-dessus du centre
    int bas;  // sous le centre
};
constexpr Gabarit gabarit(Precip p) noexcept {
    switch (p) {
    case Precip::Bruine:
        return {65, 80, 16, 16, 16};
    case Precip::Neige:
    case Precip::PluieNeige: // une rangée de gouttes, une de flocons : la grille des flocons, les plus larges
        return {110, 100, 37, 37, 37};
    case Precip::Grele:
        return {85, 80, 28, 28, 28};
    case Precip::Pluie:
    case Precip::Rien:
        break;
    }
    return {85, 80, 25, 40, 38};
}

constexpr std::uint32_t hacher(std::uint32_t a, std::uint32_t b, std::uint32_t c) noexcept {
    std::uint32_t k = a * 0x9E3779B1U + b * 0x85EBCA6BU + c * 0xC2B2AE35U + 0x27D4EB2FU;
    k ^= k >> 15;
    k *= 0x2C1B3C6DU;
    k ^= k >> 12;
    k *= 0x297A2D39U;
    k ^= k >> 15;
    return k;
}

constexpr Forme forme_de(Precip p, int rang) noexcept {
    switch (p) {
    case Precip::Bruine:
        return Forme::Point;
    case Precip::Neige:
        return Forme::Flocon;
    case Precip::PluieNeige:
        return rang % 2 == 0 ? Forme::Goutte : Forme::Flocon; // une rangée de gouttes, une de flocons
    case Precip::Grele:
        return Forme::Grain;
    case Precip::Pluie:
    case Precip::Rien:
        break;
    }
    return Forme::Goutte;
}

constexpr int echelle(int dixiemes_d_unite, int k_pm) noexcept {
    return dixiemes_d_unite * k_pm / 1000;
} // dixièmes de pixel

// Le parcours : appelle `f(forme, x, y)` (centre du symbole, pixels depuis le coin haut gauche de la zone) pour chaque symbole tiré.
// `forcer_un` : si aucune case n'est tirée, pose un symbole au milieu (une intensité faible sur une petite zone ne doit pas
// effacer le signe). Rend le nombre de symboles posés.
template <class F>
constexpr int parcourir(Precip p, int intensite, int w, int h, int k_pm, std::uint32_t graine, bool forcer_un,
                        F &&f) noexcept {
    if (p == Precip::Rien || intensite < 1 || intensite > 3 || w <= 0 || h <= 0 || k_pm <= 0)
        return 0;
    const Gabarit g = gabarit(p);
    const int W = w * 10; // dixièmes de pixel
    const int H = h * 10;
    const int pas_x = echelle(g.pas_x, k_pm) > 0 ? echelle(g.pas_x, k_pm) : 1;
    const int pas_y = echelle(g.pas_y, k_pm) > 0 ? echelle(g.pas_y, k_pm) : 1;
    const int dl = echelle(g.demi_largeur, k_pm);
    const int dh = echelle(g.haut, k_pm);
    const int db = echelle(g.bas, k_pm);
    if (W < 2 * dl || H < dh + db)
        return 0; // la zone ne tient pas un symbole entier : rien plutôt qu'un symbole coupé
    const int rangs = (H - dh - db) / pas_y + 1;
    const int y0 = dh + (H - dh - db - (rangs - 1) * pas_y) / 2;
    const int libre = W - 2 * dl; // largeur où poser les centres
    const int cases = libre / pas_x + 1;
    const int x0 = dl + (libre - (cases - 1) * pas_x) / 2;
    int posees = 0;
    for (int r = 0; r < rangs; ++r) {
        const int decalage = (r % 2) * (pas_x / 2);
        for (int j = 0; j < cases; ++j) {
            int x = x0 + j * pas_x + decalage;
            if (x > W - dl)
                continue; // la rangée décalée n'a pas la place de sa dernière case
            if (static_cast<int>(hacher(graine, static_cast<std::uint32_t>(r), static_cast<std::uint32_t>(j)) %
                                 1000U) >= DENSITE_PM[intensite])
                continue;
            const int jitter =
                (static_cast<int>(hacher(graine + 7U, static_cast<std::uint32_t>(j), static_cast<std::uint32_t>(r)) %
                                  1000U) -
                 500) *
                pas_x * 3 / 10000; // ± 0,15 pas
            x += jitter;
            x = x < dl ? dl : (x > W - dl ? W - dl : x);
            f(forme_de(p, r), (x + 5) / 10, (y0 + r * pas_y + 5) / 10);
            ++posees;
        }
    }
    if (posees == 0 && forcer_un) {
        f(forme_de(p, 0), W / 20, (y0 + (rangs / 2) * pas_y + 5) / 10);
        posees = 1;
    }
    return posees;
}

} // namespace detail

// Appelle `f(forme, x, y)` pour chaque symbole de la précipitation `p` d'intensité `intensite` (1 à 3), dans une zone de w x h pixels
// (x, y : le centre du symbole, depuis le coin haut gauche de la zone). `k_pm` : la taille des symboles en millièmes de la taille
// des esquisses (1000 = une goutte de 8 px de haut). `graine` : la même graine donne toujours le même semis. Au moins un symbole est
// posé si la zone peut en tenir un entier ; sinon aucun (jamais un symbole coupé).
template <class F>
constexpr void pour_chaque_symbole(Precip p, int intensite, int w, int h, int k_pm, std::uint32_t graine,
                                   F &&f) noexcept {
    detail::parcourir(p, intensite, w, h, k_pm, graine, true, f);
}

// Le nombre de symboles que `pour_chaque_symbole` poserait.
constexpr int compter_symboles(Precip p, int intensite, int w, int h, int k_pm, std::uint32_t graine) noexcept {
    int n = 0;
    detail::parcourir(p, intensite, w, h, k_pm, graine, true, [&n](Forme, int, int) { ++n; });
    return n;
}

// ---- les gouttes graduées (13/12/2026, la carte : `skyDrops`, `dropPlaces`) -------------------------------------------------------
// Des gouttes qui grossissent, se serrent et foncent avec la pluie ; la bruine en points fins. Par niveau (`Signe::goutte`) : le rayon
// d'une goutte et le pas entre deux (dixièmes d'unité), la part des places tirées (‰). Rangées décalées d'une demi-case une sur deux,
// au pas vertical de 6,5 unités (la bruine : 6 x 5 unités, 55 %, des points de 1,05 unité), une graine stable ; au moins une.
inline constexpr int GOUTTE_RAYON_10[5] = {0, 20, 25, 30, 35};
inline constexpr int GOUTTE_PAS_10[5] = {0, 110, 90, 80, 70};
inline constexpr int GOUTTE_PART_PM[5] = {0, 550, 750, 950, 1000};
inline constexpr int BRUINE_RAYON_10 = 11; // 1,05 unité

// La plus petite largeur (pixels) où `pour_chaque_goutte` pose une goutte de niveau `niveau` (0 : la bruine), plus un pixel : une
// tranche plus étroite est élargie autour de son milieu (la carte : `need`, 13/12/2026, vigie-api#286). 0 hors des niveaux.
constexpr int largeur_min_goutte_px(int niveau, int k_pm) noexcept {
    if (niveau < 0 || niveau > 4 || k_pm <= 0)
        return 0;
    const bool bruine = niveau == 0;
    const int r = detail::echelle(bruine ? BRUINE_RAYON_10 : GOUTTE_RAYON_10[niveau], k_pm);
    const int mx = bruine ? 20 : r + 10; // dixièmes de pixel, comme `pour_chaque_goutte`
    return (2 * mx + 9) / 10 + 1;
}

// Appelle `f(x, y, rayon)` (dixièmes de pixel depuis le coin haut gauche de la zone de w x h pixels ; le rayon du ventre d'une goutte,
// ou d'un point de bruine) pour chaque goutte de la pluie de niveau `niveau` (1 à 4 ; 0 : la bruine). `k_pm` : la taille, en millièmes
// des unités de la 7B.
template <class F>
constexpr void pour_chaque_goutte(int niveau, int w, int h, int k_pm, std::uint32_t graine, F &&f) noexcept {
    if (niveau < 0 || niveau > 4 || w <= 0 || h <= 0 || k_pm <= 0)
        return;
    const bool bruine = niveau == 0;
    const int r = detail::echelle(bruine ? BRUINE_RAYON_10 : GOUTTE_RAYON_10[niveau], k_pm);
    const int sx = detail::echelle(bruine ? 60 : GOUTTE_PAS_10[niveau], k_pm);
    const int sy = detail::echelle(bruine ? 50 : 65, k_pm);
    const int part = bruine ? 550 : GOUTTE_PART_PM[niveau];
    const int mx = bruine ? 20 : r + 10; // dixièmes de pixel
    const int my = bruine ? 20 : r * 11 / 10;
    const int W = w * 10;
    const int H = h * 10 + (bruine ? 0 : 20); // la carte : la zone des gouttes a deux pixels de plus
    if (sx <= 0 || sy <= 0)
        return;
    const int libre = W - 2 * mx;
    if (libre < 0)
        return;
    const int rangs = (H - 2 * my) / sy + 1 > 1 ? (H - 2 * my) / sy + 1 : 1;
    const int n = libre / sx + 1;
    const int x0 = mx + (libre - (n - 1) * sx) / 2;
    const int y0 = my + (H - 2 * my - (rangs - 1) * sy) / 2;
    int posees = 0;
    for (int rg = 0; rg < rangs; ++rg) {
        for (int j = 0; j < n; ++j) {
            const int x = x0 + j * sx + (rg % 2 != 0 ? sx / 2 : 0);
            if (x > W - mx)
                continue;
            if (static_cast<int>(detail::hacher(graine, static_cast<std::uint32_t>(rg), static_cast<std::uint32_t>(j)) %
                                 1000U) >= part)
                continue;
            const int decale = (static_cast<int>(detail::hacher(graine + 3U, static_cast<std::uint32_t>(j),
                                                                static_cast<std::uint32_t>(rg)) %
                                                 100U) -
                                50) *
                               sx / 400;
            f(x + decale, y0 + rg * sy, r);
            ++posees;
        }
    }
    if (posees == 0)
        f(W / 2, H / 2, r);
}

// Le brouillard : des traits de tirets gris, posés au bas de la zone. `f(x1, x2, y)` pour chaque tiret. Niveau 1 : deux traits, niveau
// 2 : trois. Les tirets de 7 unités séparés de 4 (les esquisses), les traits à 25, 52 et 79 % de la hauteur depuis le bas, chacun décalé
// d'une demi-case par rapport au précédent.
template <class F> constexpr void pour_chaque_tiret(int w, int h, int k_pm, int niveau, F &&f) noexcept {
    if (niveau < 1 || w <= 0 || h <= 0 || k_pm <= 0)
        return;
    const int tiret = detail::echelle(70, k_pm) > 30 ? detail::echelle(70, k_pm) : 30; // dixièmes de pixel
    const int trou = detail::echelle(40, k_pm) > 20 ? detail::echelle(40, k_pm) : 20;
    const int marge = detail::echelle(20, k_pm);
    const int traits = niveau >= 2 ? 3 : 2;
    for (int r = 0; r < traits; ++r) {
        const int y = (h * 10 - h * 10 * (25 + 27 * r) / 100 + 5) / 10;
        const int debut = marge + (r % 2) * detail::echelle(40, k_pm);
        for (int x = debut; x + 10 <= w * 10 - marge; x += tiret + trou) {
            const int fin = x + tiret < w * 10 - marge ? x + tiret : w * 10 - marge;
            f((x + 5) / 10, (fin + 5) / 10, y);
        }
    }
}

// L'éclair : sept points, en dixièmes d'unité d'esquisse autour de son centre (x vers la droite, y vers le bas). La pointe est en
// bas (D). Sa hauteur totale est de 16 unités.
inline constexpr int ECLAIR_X[7] = {15, -40, -4, -20, 42, 6, 26};
inline constexpr int ECLAIR_Y[7] = {-80, 10, 10, 80, -14, -14, -80};
// Les cinq triangles qui le remplissent (indices dans ECLAIR_X / ECLAIR_Y), sans trou ni recouvrement : A B C, A C F, A F G, C D E, C E F.
inline constexpr int ECLAIR_TRIANGLES[5][3] = {{0, 1, 2}, {0, 2, 5}, {0, 5, 6}, {2, 3, 4}, {2, 4, 5}};

// La taille de l'éclair (millièmes de la taille des esquisses) : 1,15 fois celle des autres symboles, réduite si la zone est trop
// basse pour le contenir entier (16 unités + 1 de marge de chaque côté).
constexpr int echelle_eclair_pm(int h, int k_pm) noexcept {
    const int voulue = k_pm * 115 / 100;
    const int permise = h * 1000 / 18;
    return voulue < permise ? voulue : permise;
}

} // namespace ecran::sous_nuage
