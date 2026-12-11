// Noyau pur : la FENÊTRE D'UN JOUR (ADR-0038), ouverte par un toucher court sur une colonne de la frise des jours de l'accueil B. Ce
// fichier COMPOSE le jour, de minuit à minuit : le ciel (le même que celui de la page « 72 heures », par le même composeur), la courbe des
// températures, la lumière et ce qu'un ciel clair donnerait, la pluie au GRAIN RÉEL de la source, le vent, et les quatre tuiles (pluie,
// vent, soleil, min · max). Le dessin est dans main/ui_jour.cpp (LVGL) ; le ciel tramé dans visuel_ciel72_trame.hpp. C++17 standard,
// aucun include ESP-IDF ni LVGL, aucune allocation, évaluable à la compilation (test/host/test_visuel_jour.cpp, sur les vraies réponses
// de Vigie de test/host/donnees/).
//
// L'esquisse retenue par Axel le 10/12/2026 (« F1 · jour dessiné ») : brouillons/meridien-refonte/ciel-frises/ciel_frises.js du dépôt
// 00ProjetTab, `fenetreJour(lieu, j, 'F1')`, et png/planche_4_fenetre_jour.png.
//
// Règles tenues :
//   - RIEN N'EST RECOPIÉ du ciel de la page « 72 heures » : les heures du jour sont posées dans une `Previsions` de travail (fournie par
//     l'appelant, en PSRAM : jamais sur une pile) et passées à `ciel72::composer`, qui décide comme pour la page des étages de nuages ou
//     de la couche unique, de la part de soleil, du lever et du coucher. La trame (visuel_ciel72_trame.hpp) dessine ce ciel-là.
//   - Une valeur inconnue reste inconnue : une heure sans pluie connue n'a pas de barre, un vent inconnu pas de flèche, un jour sans
//     ensoleillement n'a pas d'heures de soleil. Le passé d'aujourd'hui n'est dans aucune série (elles partent de l'heure en cours) :
//     il reste vide, et l'écran l'estompe.
//   - L'HONNÊTETÉ DU GRAIN : au-delà de +72 h, la source ne donne que des pas de 3 h, puis de 6 h (ADR-0037). Une heure garde le pas de
//     sa source (`grain`) ; la pluie est rangée en BLOCS d'un pas entier (le plateau que Vigie répartit sur ses heures n'est pas une pluie
//     heure par heure), le nombre d'heures de pluie n'est dit que si le jour est connu heure par heure, et la fenêtre écrit le grain.
//   - Les extrêmes du jour et leur heure ne viennent de la courbe que si elle couvre le jour entier ; sinon (aujourd'hui, ou une série qui
//     s'arrête) ceux du jour de la source, sans heure. Même chose pour le vent le plus fort, ses rafales et son heure.
//   - CE QUI TOMBE, SOUS LE NUAGE (gouttes, bruine, flocons, grêle, brouillard, éclair) : les règles de la brique commune
//     (visuel_sous_nuage.hpp, ADR-0037), jamais d'autres. Un signe par pas de la source (le bloc de pluie : une heure au grain horaire, 3
//     ou 6 heures au-delà), d'après le type de temps de l'heure (`serie_code`, sinon le code de `hourly`) et la pluie du pas. Là où
//     AROME-PI donne ses quarts d'heure (France, les 5 à 6 prochaines heures), le quart d'heure remplace l'heure : un signe par quart.
//     L'éclair est posé une fois par pas (le code de l'heure le dit ; AROME-PI ne dit pas l'orage). Le code d'un JOUR (le repli d'une
//     Vigie sans `code_hourly`, au-delà de 72 h) ne place rien dans le temps : il ne dit que le genre (bruine, neige) d'une pluie mesurée,
//     jamais un brouillard, un orage, une grêle ni une intensité.
#pragma once

#include <cstddef>
#include <cstdint>

#include "ecran/accueil_frises.hpp"
#include "ecran/heure_lieu.hpp"
#include "ecran/soleil.hpp"
#include "ecran/visuel_ciel72.hpp"
#include "ecran/visuel_echelles.hpp"
#include "ecran/visuel_frises.hpp"
#include "ecran/visuel_previsions.hpp"
#include "ecran/visuel_sous_nuage.hpp"

namespace ecran::jour {

using visuel::INCONNU;
using visuel::INCONNU_DIX;

inline constexpr int HEURE_S = 3600;
inline constexpr int HEURES_MAX = 25; // un jour de changement d'heure en a 23 ou 25
inline constexpr int AMPLITUDE_MIN_DIX =
    50; // une journée presque plate reste presque plate : 5 °C au moins (l'esquisse)
inline constexpr int HAUT_LUMIERE_MIN_WM2 = 320; // haut de l'échelle de la lumière, au moins (l'esquisse : `top: 320`)

static_assert(HEURES_MAX <= ciel72::HEURES, "un jour tient dans le ciel de la page « 72 heures »");

// Le grain réel de la source (1, 3 ou 6 h) est celui du lot « données » : `visuel::grain_source_h` (visuel_previsions.hpp, ADR-0037).

// Un pas de la source : la pluie d'un bloc d'heures du jour [debut, fin) au même pas (une heure au grain horaire ; 3 ou 6 heures, coupées
// aux bords du jour, au-delà).
struct Bloc {
    std::int8_t debut = 0; // indice de la première heure du jour
    std::int8_t fin = 0;   // indice de l'heure qui suit la dernière
    std::int8_t grain = 1; // le pas de la source (1, 3 ou 6 h)
    std::int16_t pluie_cent =
        INCONNU_DIX; // intensité moyenne du pas, mm/h × 100 (le cumul d'une heure en centièmes de mm)
    // Ce qui tombe sous le nuage pendant ce pas (le code de sa première heure et la pluie du pas). Son éclair est dessiné par bloc ; la
    // pluie, la neige et le brouillard le sont par tranche (ci-dessous), parce qu'un quart d'heure d'AROME-PI peut remplacer l'heure.
    sous_nuage::Signe signe;
};

// Une tranche du jour où l'on dessine ce qui tombe : un pas de la source (un bloc, ou la part d'un bloc que les quarts d'heure ne
// couvrent pas) ou un quart d'heure d'AROME-PI. Jamais d'éclair (il est celui du bloc) ; jamais un signe vide (une tranche sans rien à
// dessiner n'est pas rangée).
struct Tranche {
    std::int16_t debut_min = 0; // minutes depuis le début du jour
    std::int16_t fin_min = 0;
    sous_nuage::Signe signe;
    bool quart = false; // un quart d'heure d'AROME-PI
};

// Les blocs, avant et après les quarts d'heure (un bloc coupé en deux au plus), et les quarts d'heure eux-mêmes.
inline constexpr int TRANCHES_MAX = 2 * HEURES_MAX + visuel::PREV_AROMEPI_MAX;

// Les tuiles du bas.
enum class TextePluie : std::uint8_t {
    Rien,          // le cumul est inconnu
    PasDePluie,    // « pas de pluie » : 0 mm
    MoinsDUnDemi,  // « moins de 0,5 mm » : le cumul dit « sec » (comme la frise) mais quelques gouttes sont prévues
    ConnueParPas,  // « connue par 6 h » : le jour n'est pas connu heure par heure
    HeuresDePluie, // « 3 h de pluie » (jamais « 0 h » : un cumul que la série ne montre pas est le cumul du jour)
    CumulDuJour, // « cumul du jour » : le cumul de la source, sans détail par heure (aujourd'hui, une série qui s'arrête)
};

struct Tuiles {
    int pluie_dix_mm = INCONNU_DIX; // le cumul du jour de la source, mm × 10
    TextePluie texte_pluie = TextePluie::Rien;
    int heures_pluie = 0; // heures de pluie visible (0,1 mm/h ou plus) ; dit seulement si TextePluie::HeuresDePluie
    int grain_pluie = 1;  // le pas dit par TextePluie::ConnueParPas
    int vent_dix = INCONNU_DIX;    // le vent le plus fort, km/h × 10
    int rafales_dix = INCONNU_DIX; // la plus forte rafale du jour (heure par heure seulement)
    int heure_vent = -1; // indice de l'heure du vent le plus fort ; -1 : le vent du jour de la source, sans heure
    int direction_vent = INCONNU; // d'où il vient, 0..359 ; INCONNU : pas de flèche
    int soleil_min = INCONNU;     // ensoleillement du jour, minutes
    int uv_dix = INCONNU_DIX;
    int tmin_dix = INCONNU_DIX;
    int tmax_dix = INCONNU_DIX;
    int heure_tmin = -1; // indices d'heures ; -1 : extrêmes du jour de la source, sans heure
    int heure_tmax = -1;
};

struct Jour {
    int indice = -1;          // dans Previsions::jours ; -1 : rien à montrer (« Météo indisponible »)
    std::int64_t debut_s = 0; // minuit local du jour (UTC)
    std::int64_t fin_s = 0;   // minuit local suivant
    int nb = 0;               // heures du jour : 23, 24 ou 25
    int jour_semaine = 0;     // 0 dimanche … 6 samedi
    int jour_mois = 1;
    int mois = 1;
    int an = 1970;
    bool aujourdhui = false; // `maintenant` est dans ce jour
    // Le ciel du jour, composé comme celui de la page « 72 heures » : `ciel.h[i]` est l'heure i du jour (nuages, couche, part de soleil,
    // pluie, température, vent, lumière, heure locale), `ciel.jours[0].soleil` le lever et le coucher.
    ciel72::Ciel ciel;
    std::int8_t grain[HEURES_MAX] = {}; // le pas de la source de chaque heure (1, 3, 6) ; 0 : aucune série ne la donne
    std::int16_t clair_wm2[HEURES_MAX] = {}; // la lumière d'un ciel clair au milieu de l'heure, W/m² (0 la nuit)
    int grain_min = 0; // le plus fin et le plus grossier des pas des heures connues ; 0 : aucune heure connue
    int grain_max = 0;
    int heure_grain = -1; // jour mêlé (grain_min < grain_max) : indice de la première heure au pas le plus grossier
    int nb_blocs = 0;
    Bloc blocs[HEURES_MAX] = {};
    // Ce qui tombe sous le nuage, tranche par tranche, dans l'ordre du temps ; `nb_quarts` : les quarts d'heure d'AROME-PI du jour (avec
    // ou sans signe), pour le dire.
    int nb_tranches = 0;
    Tranche tranches[TRANCHES_MAX] = {};
    int nb_quarts = 0;
    // La température au minuit suivant : le point qui ferme la courbe à 24 h, si une source la donne.
    int temp_fin_dix = INCONNU_DIX;
    // L'échelle de la courbe : AMPLITUDE_MIN_DIX au moins, centrée sur les températures connues du jour.
    int temp_bas_dix = INCONNU_DIX;
    int temp_haut_dix = INCONNU_DIX;
    int haut_lumiere_wm2 = HAUT_LUMIERE_MIN_WM2; // le haut de l'échelle de la lumière
    bool lumiere_connue = false;                 // au moins une heure a sa lumière
    Tuiles tuiles;
};

struct Entrees {
    const visuel::Previsions *previsions = nullptr;
    const heure::Fuseau *fuseau = nullptr;
    std::int32_t latitude_e5 = 0; // le lieu, degrés × 100 000
    std::int32_t longitude_e5 = 0;
    int jour = -1;                 // indice dans previsions->jours
    std::int64_t maintenant_s = 0; // instant UTC ; 0 : inconnu (aucun jour n'est « aujourd'hui »)
};

// ---- la colonne touchée ---------------------------------------------------------------------------------------------------------

// L'indice dans `p.jours` de la colonne `colonne` de la frise des jours, ou -1. La frise saute les jours déjà finis (une réponse d'hier :
// `frises::colonnes_jours`) ; cette fonction suit la même règle, vérifiée contre elle par les tests sur les vraies réponses.
constexpr int indice_de_colonne(const visuel::Previsions &p, std::int64_t maintenant_s, int colonne) noexcept {
    const int nb = p.nb_jours < visuel::PREV_JOURS_MAX ? p.nb_jours : visuel::PREV_JOURS_MAX;
    int n = 0;
    for (int i = 0; i < nb; ++i) {
        const bool fini =
            i + 1 < nb ? p.jours[i + 1].date_s <= maintenant_s : p.jours[i].date_s + 24 * HEURE_S <= maintenant_s;
        if (fini) {
            continue;
        }
        if (n == colonne) {
            return i;
        }
        ++n;
    }
    return -1;
}

// L'indice dans `p.jours` du jour qui commence à `date_s` (son minuit local), ou -1 : la fenêtre retrouve son jour dans chaque réponse.
constexpr int indice_du_jour(const visuel::Previsions &p, std::int64_t date_s) noexcept {
    const int nb = p.nb_jours < visuel::PREV_JOURS_MAX ? p.nb_jours : visuel::PREV_JOURS_MAX;
    for (int i = 0; i < nb; ++i) {
        if (date_s > 0 && p.jours[i].date_s == date_s) {
            return i;
        }
    }
    return -1;
}

// Le nombre de colonnes de la frise des jours tirées de `p` (au plus `n_max`), même règle.
constexpr int nombre_de_colonnes(const visuel::Previsions &p, std::int64_t maintenant_s, int n_max) noexcept {
    int n = 0;
    while (n < n_max && indice_de_colonne(p, maintenant_s, n) >= 0) {
        ++n;
    }
    return n;
}

namespace detail {

constexpr int min_i(int a, int b) noexcept { return a < b ? a : b; }
constexpr int max_i(int a, int b) noexcept { return a > b ? a : b; }

// L'indice de l'heure qui commence à `t` dans `p.heures`, ou -1.
constexpr int indice_heure(const visuel::Previsions &p, std::int64_t t) noexcept {
    if (p.nb_heures <= 0 || t < p.heures[0].instant_s) {
        return -1;
    }
    const std::int64_t k = (t - p.heures[0].instant_s) / HEURE_S;
    if (k >= p.nb_heures || k >= visuel::PREV_HEURES_MAX || p.heures[k].instant_s != t) {
        return -1;
    }
    return static_cast<int>(k);
}

constexpr int pct_ou(std::uint8_t serie, int heure) noexcept {
    const int v = frises::pct_serie(serie);
    return v >= 0 ? v : (heure >= 0 && heure <= 100 ? heure : INCONNU);
}

// L'heure `t` du jour, posée comme une heure de `Previsions::heures` : la série de 14 jours d'abord (pluie, nuages, lumière,
// température), l'heure de `heures` (72 h) pour le reste et pour ce que la série n'a pas ; tout ce qu'aucune ne donne reste inconnu.
constexpr visuel::HeureFrise heure_du_jour(const visuel::Previsions &p, std::int64_t t, int *grain) noexcept {
    visuel::HeureFrise h;
    h.instant_s = t;
    const int k = frises::indice_serie(p, t);
    const int hh = indice_heure(p, t);
    const visuel::HeureFrise *a = hh >= 0 ? &p.heures[hh] : nullptr;
    if (a != nullptr) {
        h = *a;
    }
    h.instant_s = t;
    if (k >= 0) {
        const int pluie = p.serie_pluie_cent_mm[k];
        if (visuel::connu(pluie) && pluie >= 0) {
            h.pluie_cent_mm = pluie;
        }
        h.nuages_bas_pct = pct_ou(p.serie_nuages_bas_pct[k], a != nullptr ? a->nuages_bas_pct : INCONNU);
        h.nuages_moyens_pct = pct_ou(p.serie_nuages_moyens_pct[k], a != nullptr ? a->nuages_moyens_pct : INCONNU);
        h.nuages_hauts_pct = pct_ou(p.serie_nuages_hauts_pct[k], a != nullptr ? a->nuages_hauts_pct : INCONNU);
        if (p.serie_lumiere_wm2[k] >= 0) {
            h.lumiere_wm2 = p.serie_lumiere_wm2[k];
        }
        if (visuel::connu(p.serie_temp_dix[k])) {
            h.temp_dix = p.serie_temp_dix[k];
        }
    }
    *grain = k >= 0 ? visuel::grain_source_h(k) : (a != nullptr ? 1 : 0);
    return h;
}

// Le type de temps (code WMO 0..99, ou INCONNU) de l'heure qui commence à `t` : `serie_code` d'abord (14 jours), le code de `hourly`
// sinon (une source sans série des codes : le repli d'Open-Meteo, MET Norway). `du_jour` : ce n'est que le code du JOUR (le repli
// d'une Vigie sans `code_hourly`, au-delà des heures de `hourly`), qui ne dit pas ce qui tombe à cette heure-là.
struct CodeHeure {
    int code = INCONNU;
    bool du_jour = false;
};

constexpr CodeHeure code_de_l_heure(const visuel::Previsions &p, std::int64_t t) noexcept {
    CodeHeure c;
    if (p.serie_code_nb > 0 && t >= p.serie_code_debut_s) {
        const std::int64_t k = (t - p.serie_code_debut_s) / HEURE_S;
        if (k < p.serie_code_nb && k < visuel::PREV_SERIE_MAX && p.serie_code[k] <= 99) { // CODE_INCONNU vaut 255
            c.code = p.serie_code[k];
            c.du_jour = p.serie_code_source == visuel::SourceSerieCode::HeuresPuisJour && k >= p.serie_code_horaire_nb;
            return c;
        }
    }
    const int hh = indice_heure(p, t);
    c.code = hh >= 0 ? sous_nuage::code_ou_inconnu(p.heures[hh].code) : INCONNU;
    return c;
}

// Ce qui tombe pendant un pas de la source : la brique commune (`sous_nuage::classer`) sur le code de sa première heure (les heures d'un
// même pas portent le même code) et la pluie moyenne du pas. Le code d'un jour ne dit que le genre d'une pluie mesurée.
constexpr sous_nuage::Signe signe_du_pas(const CodeHeure &c, int pluie_cent) noexcept {
    sous_nuage::Creneau e;
    e.pluie_cent_mm_h = pluie_cent;
    if (!c.du_jour) {
        e.code = c.code;
        return sous_nuage::classer(e);
    }
    sous_nuage::Signe s = sous_nuage::classer(e); // la pluie seule : de la pluie, ou rien
    const sous_nuage::Precip genre = sous_nuage::par_code(c.code).precip;
    if (s.precip == sous_nuage::Precip::Pluie &&
        (genre == sous_nuage::Precip::Bruine || genre == sous_nuage::Precip::Neige)) {
        s.precip = genre;
    }
    return s;
}

constexpr bool heure_connue(const visuel::HeureFrise &h) noexcept {
    return visuel::connu(h.temp_dix) || (visuel::connu(h.pluie_cent_mm) && h.pluie_cent_mm >= 0) ||
           h.lumiere_wm2 >= 0 || (h.nuages_bas_pct >= 0 && h.nuages_bas_pct <= 100) ||
           (h.nuages_moyens_pct >= 0 && h.nuages_moyens_pct <= 100) ||
           (h.nuages_hauts_pct >= 0 && h.nuages_hauts_pct <= 100) ||
           (h.nuages_total_pct >= 0 && h.nuages_total_pct <= 100) || visuel::connu(h.vent_dix_kmh);
}

// Les blocs de pluie : une heure connue au grain horaire est un bloc ; au-delà, les heures d'un même pas de la source (aligné sur l'heure
// UTC, comme les pas des modèles : 0, 3, 6… ou 0, 6, 12, 18 h UTC) n'en font qu'un, d'intensité moyenne. Une heure sans pluie connue
// coupe un bloc.
constexpr void ranger_blocs(Jour &j) noexcept {
    j.nb_blocs = 0;
    int i = 0;
    while (i < j.nb) {
        const int pluie = j.ciel.h[i].pluie_cent; // inconnue : INCONNU_DIX, négatif
        if (pluie < 0 || j.grain[i] <= 0) {
            ++i;
            continue;
        }
        const int g = j.grain[i];
        const std::int64_t pas = (j.debut_s + static_cast<std::int64_t>(i) * HEURE_S) / HEURE_S / g;
        int fin = i + 1;
        int somme = pluie;
        while (g > 1 && fin < j.nb && j.grain[fin] == g && j.ciel.h[fin].pluie_cent >= 0 &&
               (j.debut_s + static_cast<std::int64_t>(fin) * HEURE_S) / HEURE_S / g == pas) {
            somme += j.ciel.h[fin].pluie_cent;
            ++fin;
        }
        Bloc &b = j.blocs[j.nb_blocs++];
        b.debut = static_cast<std::int8_t>(i);
        b.fin = static_cast<std::int8_t>(fin);
        b.grain = static_cast<std::int8_t>(g);
        b.pluie_cent = static_cast<std::int16_t>((somme + (fin - i) / 2) / (fin - i));
        i = fin;
    }
}

// Range la tranche [debut_s, fin_s) du jour si elle a quelque chose à dessiner (sans éclair : il est celui du bloc).
constexpr void poser_tranche(Jour &j, std::int64_t debut_s, std::int64_t fin_s, sous_nuage::Signe s,
                             bool quart) noexcept {
    s.orage = false;
    if (fin_s <= debut_s || s.vide() || j.nb_tranches >= TRANCHES_MAX) {
        return;
    }
    Tranche &t = j.tranches[j.nb_tranches++];
    t.debut_min = static_cast<std::int16_t>((debut_s - j.debut_s) / 60);
    t.fin_min = static_cast<std::int16_t>((fin_s - j.debut_s) / 60);
    t.signe = s;
    t.quart = quart;
}

// Le signe de chaque bloc, puis les tranches : les blocs avant les quarts d'heure d'AROME-PI, les quarts d'heure (bornés au jour), les
// blocs après eux. Un bloc que les quarts d'heure couvrent en partie ne garde que la part qu'ils ne couvrent pas.
constexpr void ranger_tranches(const visuel::Previsions &p, Jour &j) noexcept {
    for (int k = 0; k < j.nb_blocs; ++k) {
        Bloc &b = j.blocs[k];
        b.signe =
            signe_du_pas(code_de_l_heure(p, j.debut_s + static_cast<std::int64_t>(b.debut) * HEURE_S), b.pluie_cent);
    }
    j.nb_tranches = 0;
    j.nb_quarts = 0;
    const int nq = min_i(p.nb_aromepi, visuel::PREV_AROMEPI_MAX);
    const int pas = p.aromepi_pas_s;
    std::int64_t q_debut = j.fin_s; // aucun quart d'heure dans le jour : tout aux blocs
    std::int64_t q_fin = j.fin_s;
    if (nq > 0 && pas > 0) {
        const std::int64_t premier = p.aromepi_debut_s > j.debut_s ? p.aromepi_debut_s : j.debut_s;
        const std::int64_t apres = p.aromepi_debut_s + static_cast<std::int64_t>(nq) * pas;
        const std::int64_t dernier = apres < j.fin_s ? apres : j.fin_s;
        if (premier < dernier) {
            q_debut = premier;
            q_fin = dernier;
        }
    }
    const auto debut_bloc = [&j](const Bloc &b) { return j.debut_s + static_cast<std::int64_t>(b.debut) * HEURE_S; };
    const auto fin_bloc = [&j](const Bloc &b) { return j.debut_s + static_cast<std::int64_t>(b.fin) * HEURE_S; };
    for (int k = 0; k < j.nb_blocs; ++k) {
        const Bloc &b = j.blocs[k];
        poser_tranche(j, debut_bloc(b), fin_bloc(b) < q_debut ? fin_bloc(b) : q_debut, b.signe, false);
    }
    if (q_debut < q_fin) {
        for (int k = 0; k < nq; ++k) {
            const std::int64_t debut = p.aromepi_debut_s + static_cast<std::int64_t>(k) * pas;
            const std::int64_t fin = debut + pas;
            if (fin <= j.debut_s || debut >= j.fin_s) {
                continue;
            }
            ++j.nb_quarts;
            // le code de l'heure (UTC, celle des séries) qui contient le quart d'heure : son brouillard reste celui de l'heure
            const CodeHeure c = code_de_l_heure(p, debut - debut % HEURE_S);
            const sous_nuage::Signe s =
                sous_nuage::classer(sous_nuage::creneau_de_quart(p.aromepi[k], c.du_jour ? INCONNU : c.code));
            poser_tranche(j, debut > j.debut_s ? debut : j.debut_s, fin < j.fin_s ? fin : j.fin_s, s, true);
        }
    }
    for (int k = 0; k < j.nb_blocs; ++k) {
        const Bloc &b = j.blocs[k];
        poser_tranche(j, debut_bloc(b) > q_fin ? debut_bloc(b) : q_fin, fin_bloc(b), b.signe, false);
    }
}

constexpr void composer_tuiles(const visuel::JourFrise &d, Jour &j) noexcept {
    Tuiles &t = j.tuiles;
    t = Tuiles{};
    // Le jour est-il connu heure par heure, en entier ? (aujourd'hui ne l'est jamais : son passé n'est dans aucune série)
    bool temp_entiere = true;
    bool pluie_entiere = true;
    bool vent_entier = true;
    for (int i = 0; i < j.nb; ++i) {
        const ciel72::HeureCiel &h = j.ciel.h[i];
        temp_entiere = temp_entiere && visuel::connu(h.temp_dix);
        pluie_entiere = pluie_entiere && h.pluie_cent >= 0; // INCONNU_DIX est négatif
        vent_entier = vent_entier && h.vent_dix >= 0;
    }
    // la pluie : le cumul de la source, dit comme la frise (« sec » sous 0,5 mm)
    t.pluie_dix_mm = d.pluie_dix_mm;
    t.grain_pluie = j.grain_max > 0 ? j.grain_max : 1;
    for (int i = 0; i < j.nb; ++i) {
        t.heures_pluie += visuel::pluie_visible(j.ciel.h[i].pluie_cent) ? 1 : 0;
    }
    const frises::Cumul cumul = frises::cumul_du_jour(d.pluie_dix_mm);
    if (cumul == frises::Cumul::Inconnu) {
        t.texte_pluie = TextePluie::Rien;
    } else if (cumul == frises::Cumul::Sec) {
        t.texte_pluie = d.pluie_dix_mm == 0 ? TextePluie::PasDePluie : TextePluie::MoinsDUnDemi;
    } else if (j.grain_max > 1) {
        t.texte_pluie = TextePluie::ConnueParPas;
    } else if (pluie_entiere && j.grain_max == 1 && t.heures_pluie > 0) {
        t.texte_pluie = TextePluie::HeuresDePluie;
    } else {
        t.texte_pluie = TextePluie::CumulDuJour;
    }
    // le vent : heure par heure si le jour entier l'est, sinon le vent le plus fort du jour de la source
    if (vent_entier && j.nb > 0) {
        int fort = 0;
        for (int i = 1; i < j.nb; ++i) {
            fort = j.ciel.h[i].vent_dix > j.ciel.h[fort].vent_dix ? i : fort;
        }
        t.vent_dix = j.ciel.h[fort].vent_dix;
        t.heure_vent = fort;
        t.direction_vent = j.ciel.h[fort].direction;
        for (int i = 0; i < j.nb; ++i) {
            const int r = j.ciel.h[i].rafales_dix;
            if (r >= 0 && r > t.rafales_dix) { // la première rafale connue l'emporte sur INCONNU_DIX
                t.rafales_dix = r;
            }
        }
    } else {
        t.vent_dix = visuel::connu(d.vent_max_dix_kmh) && d.vent_max_dix_kmh >= 0 ? d.vent_max_dix_kmh : INCONNU_DIX;
        t.direction_vent = d.direction_deg >= 0 && d.direction_deg < 360 ? d.direction_deg : INCONNU;
    }
    // le soleil
    t.soleil_min = d.ensoleillement_min >= 0 ? d.ensoleillement_min : INCONNU;
    t.uv_dix = visuel::connu(d.uv_dix) && d.uv_dix >= 0 ? d.uv_dix : INCONNU_DIX;
    // min · max : ceux de la courbe et leur heure si elle couvre le jour, sinon ceux du jour de la source
    if (temp_entiere && j.nb > 0) {
        int bas = 0;
        int haut = 0;
        for (int i = 1; i < j.nb; ++i) {
            bas = j.ciel.h[i].temp_dix < j.ciel.h[bas].temp_dix ? i : bas; // à égalité, la première heure
            haut = j.ciel.h[i].temp_dix > j.ciel.h[haut].temp_dix ? i : haut;
        }
        t.tmin_dix = j.ciel.h[bas].temp_dix;
        t.tmax_dix = j.ciel.h[haut].temp_dix;
        t.heure_tmin = bas;
        t.heure_tmax = haut;
    } else {
        t.tmin_dix = d.min_dix;
        t.tmax_dix = d.max_dix;
    }
}

} // namespace detail

// Compose le jour `e.jour` des prévisions. `travail` est une `Previsions` de travail (≈ 10 Ko : en PSRAM, jamais sur une pile) où les
// heures du jour sont posées pour le composeur du ciel. Sans prévisions, sans fuseau ou sans ce jour : `j.indice` vaut -1.
constexpr void composer(const Entrees &e, visuel::Previsions &travail, Jour &j) noexcept {
    // Remis à zéro champ par champ : `j.ciel = ciel72::Ciel{}` poserait un Ciel temporaire de 2 Ko sur la pile de la tâche LVGL (vu par
    // tools/pile_statique.py : 1 056 o de trop à l'ouverture de la fenêtre). ciel72::composer remet le ciel à zéro lui-même.
    j.indice = -1;
    j.nb = 0;
    j.nb_blocs = 0;
    j.nb_tranches = 0;
    j.nb_quarts = 0;
    j.ciel.nb = 0;
    j.ciel.nb_jours = 0;
    j.aujourdhui = false;
    if (e.previsions == nullptr || e.fuseau == nullptr || e.jour < 0 || e.jour >= e.previsions->nb_jours ||
        e.jour >= visuel::PREV_JOURS_MAX) {
        return;
    }
    const visuel::Previsions &p = *e.previsions;
    const visuel::JourFrise &d = p.jours[e.jour];
    if (d.date_s <= 0) {
        return;
    }
    j.debut_s = d.date_s;
    j.fin_s = ciel72::detail::minuit_suivant(d.date_s, *e.fuseau);
    j.nb = static_cast<int>((j.fin_s - j.debut_s) / HEURE_S);
    if (j.nb <= 0 || j.nb > HEURES_MAX) {
        j.nb = 0;
        return;
    }
    const heure::HeureLocale l = heure::en_heure_locale(d.date_s, *e.fuseau);
    j.jour_semaine = l.jour_semaine;
    j.jour_mois = l.jour;
    j.mois = l.mois;
    j.an = l.an;
    j.aujourdhui = e.maintenant_s >= j.debut_s && e.maintenant_s < j.fin_s;

    // les heures du jour, posées dans la `Previsions` de travail pour le composeur du ciel de la page « 72 heures »
    travail.version = p.version;
    travail.perimee = p.perimee;
    travail.nb_heures = j.nb;
    j.grain_min = 0;
    j.grain_max = 0;
    j.heure_grain = -1;
    j.lumiere_connue = false;
    const double lat = soleil::detail::degres_depuis_e5(e.latitude_e5);
    const double lon = soleil::detail::degres_depuis_e5(e.longitude_e5);
    j.haut_lumiere_wm2 = HAUT_LUMIERE_MIN_WM2;
    for (int i = 0; i < j.nb; ++i) {
        const std::int64_t t = j.debut_s + static_cast<std::int64_t>(i) * HEURE_S;
        int g = 0;
        travail.heures[i] = detail::heure_du_jour(p, t, &g);
        const bool connue = detail::heure_connue(travail.heures[i]);
        j.grain[i] = static_cast<std::int8_t>(connue ? g : 0);
        if (connue && g > 0) {
            j.grain_min = j.grain_min == 0 ? g : detail::min_i(j.grain_min, g);
            j.grain_max = detail::max_i(j.grain_max, g);
        }
        j.lumiere_connue = j.lumiere_connue || travail.heures[i].lumiere_wm2 >= 0;
        const int clair = visuel::ciel_clair_wm2(soleil::hauteur_deg(t + HEURE_S / 2, lat, lon));
        j.clair_wm2[i] = static_cast<std::int16_t>(clair);
        j.haut_lumiere_wm2 = detail::max_i(j.haut_lumiere_wm2, clair);
    }
    if (j.grain_min > 0 && j.grain_min < j.grain_max) {
        for (int i = 0; i < j.nb && j.heure_grain < 0; ++i) {
            j.heure_grain = j.grain[i] == j.grain_max ? i : -1;
        }
    }
    ciel72::composer({&travail, e.fuseau, e.latitude_e5, e.longitude_e5}, j.ciel);
    if (j.ciel.nb != j.nb) {
        j.nb = 0; // ne devrait pas arriver : les heures du jour se suivent toutes
        return;
    }
    j.indice = e.jour;
    int g_fin = 0;
    j.temp_fin_dix = detail::heure_du_jour(p, j.fin_s, &g_fin).temp_dix;

    // l'échelle de la courbe : au moins AMPLITUDE_MIN_DIX, centrée sur les températures connues du jour
    if (visuel::connu(j.ciel.temp_min_dix)) {
        const int amp = j.ciel.temp_max_dix - j.ciel.temp_min_dix;
        const int marge = amp < AMPLITUDE_MIN_DIX ? (AMPLITUDE_MIN_DIX - amp) / 2 : 0;
        j.temp_bas_dix = j.ciel.temp_min_dix - marge;
        j.temp_haut_dix = j.temp_bas_dix + detail::max_i(amp, AMPLITUDE_MIN_DIX);
    } else {
        j.temp_bas_dix = INCONNU_DIX;
        j.temp_haut_dix = INCONNU_DIX;
    }
    detail::ranger_blocs(j);
    detail::ranger_tranches(p, j);
    detail::composer_tuiles(d, j);
}

// Abscisse (en ‰ de la largeur de l'axe, 0..1000) d'un instant du jour ; bornée aux deux minuits.
constexpr int position_pm(const Jour &j, std::int64_t instant_s) noexcept {
    if (j.fin_s <= j.debut_s) {
        return 0;
    }
    const std::int64_t t = instant_s < j.debut_s ? j.debut_s : (instant_s > j.fin_s ? j.fin_s : instant_s);
    return static_cast<int>((t - j.debut_s) * 1000 / (j.fin_s - j.debut_s));
}

// Ordonnée (en ‰ de la hauteur de la courbe, 0 en bas, 1000 en haut) d'une température ; -1 si elle ou l'échelle est inconnue.
constexpr int hauteur_temp_pm(const Jour &j, int temp_dix) noexcept {
    if (!visuel::connu(temp_dix) || !visuel::connu(j.temp_bas_dix) || j.temp_haut_dix <= j.temp_bas_dix) {
        return -1;
    }
    return visuel::borner(static_cast<int>(static_cast<std::int64_t>(temp_dix - j.temp_bas_dix) * 1000 /
                                           (j.temp_haut_dix - j.temp_bas_dix)),
                          0, 1000);
}

// Estompe le passé d'aujourd'hui dans le tampon du ciel : chaque pixel RGB565 de `px` (`largeur` x `hauteur`, `pas` pixels par ligne) à
// gauche de `x_fin` est mêlé à `couleur` (0xRRGGBB) pour `pour_mille` ‰ ; le reste n'est pas touché. Le ciel garde ses coins arrondis (ils
// sont rognés au moment de poser l'image) ; un rectangle posé par-dessus aurait assombri les coins de la carte.
constexpr void estomper_rgb565(std::uint16_t *px, int pas, int largeur, int hauteur, int x_fin, std::uint32_t couleur,
                               int pour_mille) noexcept {
    if (px == nullptr || largeur <= 0 || hauteur <= 0 || pas < largeur) {
        return;
    }
    const int n = visuel::borner(x_fin, 0, largeur);
    const int pm = visuel::borner(pour_mille, 0, 1000);
    const int cr = static_cast<int>((couleur >> 16) & 0xFFU);
    const int cg = static_cast<int>((couleur >> 8) & 0xFFU);
    const int cb = static_cast<int>(couleur & 0xFFU);
    for (int y = 0; y < hauteur; ++y) {
        for (int x = 0; x < n; ++x) {
            std::uint16_t &v = px[static_cast<std::ptrdiff_t>(y) * pas + x];
            const int r5 = (v >> 11) & 0x1F;
            const int g6 = (v >> 5) & 0x3F;
            const int b5 = v & 0x1F;
            const int r = (r5 << 3) | (r5 >> 2);
            const int g = (g6 << 2) | (g6 >> 4);
            const int b = (b5 << 3) | (b5 >> 2);
            const int r2 = r + (cr - r) * pm / 1000;
            const int g2 = g + (cg - g) * pm / 1000;
            const int b2 = b + (cb - b) * pm / 1000;
            v = static_cast<std::uint16_t>(((r2 >> 3) << 11) | ((g2 >> 2) << 5) | (b2 >> 3));
        }
    }
}

// Ce que la fenêtre écrit du grain (« prévision heure par heure », « prévision par 6 h… », « … jusqu'à 11h, puis par 3 h »).
enum class TexteGrain : std::uint8_t { Aucun, HeureParHeure, ParPas, Mele };

constexpr TexteGrain texte_grain(const Jour &j) noexcept {
    if (j.grain_max <= 0) {
        return TexteGrain::Aucun;
    }
    if (j.grain_min == j.grain_max) {
        return j.grain_max == 1 ? TexteGrain::HeureParHeure : TexteGrain::ParPas;
    }
    return TexteGrain::Mele;
}

} // namespace ecran::jour
