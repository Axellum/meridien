// Noyau pur : le CIEL DESSINÉ des deux frises de l'accueil B (ADR-0039), sans icône météo. Le ciel est celui de la page « 72 heures »
// (visuel_ciel72_trame.hpp : fond jour ou nuit, étoiles, lueurs, courbe du soleil, trois nappes de nuages, teinte qui descend jusqu'en
// bas) sur un ciel plus long, de minuit à minuit sur quatorze jours, que ce fichier COMPOSE une fois par réponse de Vigie. Les deux frises,
// et la colonne « maintenant », en dessinent chacune une fenêtre sur leur propre axe du temps (`ciel72::Axe`).
//
// Ce que la trame du ciel ne sait pas et qu'ajoute `Supplement`, colonne par colonne : le voile de la pluie sous le nuage (bleu le jour,
// sombre la nuit), l'horizon et le passé du jour, éteint. La lumière prévue est dans la trame, en aire dorée sous la courbe du soleil
// (ADR-0040) : le composeur donne
// à chaque heure du ciel sa lumière (`HeureCiel::lumiere_wm2`, au grain de la source) et sa part de soleil.
//
// L'HONNÊTETÉ DU GRAIN (choix d'Axel du 10/12/2026) : au-delà de 72 heures, les nuages, la lumière et la pluie ne sont connus que par
// 3 heures, puis par 6 heures (mesuré le 10/12/2026 sur Lorient), même si Vigie sert une valeur par heure. Ils sont dessinés à ce grain :
//   - les nuages passent d'une heure native à la suivante (les heures UTC multiples du grain) en ligne droite, sans le détail horaire ;
//   - la lumière d'un bloc est le ciel clair de chaque heure fois la part de soleil DU BLOC (somme mesurée / somme du ciel clair) ;
//   - la pluie est un bloc du grain (son intensité moyenne), jamais une heure.
// Une valeur inconnue reste inconnue (jamais 0), comme dans visuel_previsions.hpp.
//
// CE QUI TOMBE (ADR-0037, branché le 11/12/2026) : chaque bloc porte aussi le SIGNE à dessiner sous le nuage (gouttes, flocons,
// brouillard, éclair : visuel_sous_nuage.hpp), classé avec le type de temps de ses heures et sa pluie. Là où AROME-PI donne des pas de
// 15 minutes (France, environ 5 heures), les blocs sont ces quarts d'heure : leur pluie, leur genre, leur visibilité. Le type de temps
// d'un jour (le repli `HeuresPuisJour` de Vigie) n'est jamais dessiné comme celui d'une heure.
//
// C++17 standard, aucun include ESP-IDF ni LVGL, aucune allocation, évaluable à la compilation (test/host/test_ciel_frises.cpp). Le
// ciel composé (`Frises`, 13 Ko) vit dans la PSRAM de l'appelant ; `composer` n'a presque rien sur la pile.
#pragma once

#include <cstdint>

#include "ecran/ciel_choix.hpp"
#include "ecran/ciel_hauteurs.hpp"
#include "ecran/heure_lieu.hpp"
#include "ecran/soleil.hpp"
#include "ecran/visuel_ciel72.hpp"
#include "ecran/visuel_ciel72_trame.hpp"
#include "ecran/visuel_frises.hpp"
#include "ecran/visuel_previsions.hpp"
#include "ecran/visuel_sous_nuage.hpp"

namespace ecran::ciel_frises {

inline constexpr int HEURES = visuel::PREV_SERIE_MAX + 48; // quatorze jours, plus la veille et le lendemain des bouts
inline constexpr int JOURS = 18;
static_assert(JOURS == ciel_hauteurs::JOURS_MAX && 4 * HEURES + 1 == ciel_hauteurs::QUARTS_MAX,
              "les tableaux de hauteurs ont une place par quart d'heure et par jour du ciel");
// Au plus : 72 heures, 24 blocs de 3 h, 32 de 6 h, les 24 quarts d'heure d'AROME-PI et les bouts d'heure qui les bordent, quelques
// jours au-delà de la série (test `les_blocs_tiennent_dans_la_place`).
inline constexpr int BLOCS_MAX = 192;
inline constexpr int PAS_QUART_S = 900; // le pas d'AROME-PI
inline constexpr int PAS_RADAR_S = 300; // le pas du radar PIAF (`rain_nowcast.rate_5m_mm_h`)
using Ciel = ciel72::CielDe<HEURES, JOURS>;

// Le grain de la source (1, 3 ou 6 heures) : `visuel::grain_source_h` (visuel_previsions.hpp, mesuré le 10/12/2026, ADR-0037), sans copie
// ici. Au-delà des séries horaires (une source qui ne donne que 39 h, Fort-de-France le 09/12/2026) : le jour de la source, au grain du
// jour (sa durée d'ensoleillement, son cumul de pluie). Jamais un ciel clair inventé.
inline constexpr int GRAIN_JOUR = 24;

// ---- couleurs : celles du ciel (une image, indépendante du thème de l'accueil), UNE place ------------------------------------------
struct Palette {
    std::uint32_t voile_pluie;      // le voile sous le nuage qui pleut, le jour
    std::uint32_t horizon;          // le trait de l'horizon (l'or du soleil)
    std::uint32_t passe;            // le voile du passé du jour
    std::uint32_t nappe_nuit;       // les nappes de nuages la nuit : ardoise (le jour, celles de la page « 72 heures »)
    std::uint32_t voile_pluie_nuit; // le même voile la nuit : l'ombre du ciel (ciel72::teinte_voile_pluie)
    // La pluie au pied du ciel (13/12/2026, la carte Vigie de Home Assistant, vigie-api#273, `SKY_RAIN`) : des bleus, orange
    // seulement dès 16 mm/h et rouge dès 32, sur les paliers du radar (visuel::PALIERS_RADAR_CENT : 0,1 0,5 1 2 4 8 16 32 mm/h).
    std::uint32_t pluie_ciel[visuel::NB_PALIERS_RADAR] = {0xCFE6FF, 0xA0CCFF, 0x70B0FF, 0x4A94FF,
                                                          0x2F78F2, 0x3A5BDD, 0xFF8C42, 0xEF4452};
    // Le vent en bande (13/12/2026, la carte, `WIND_FORCE`) : ni vert ni bleu (le bleu est à la pluie) ; ardoise jusqu'à 30 km/h, ocre,
    // orange, rouge dès 60, cramoisi dès 80 (paliers `PALIERS_VENT_KMH`). Le texte posé dessus : `texte_vent`.
    std::uint32_t vent_force[8] = {0x2E3A4E, 0x3A4861, 0x4D5A74, 0x7C6C3C, 0xA6732B, 0xBF612F, 0xC24A37, 0xA8305A};
    std::uint32_t texte_vent = 0xFFFFFF;
    // La pluie écrite en chiffres (la quantité d'une case d'heure, le cumul d'un jour) dans la classe du radar de son intensité (la
    // carte : `stripTone(P, 'rain', v)`, vigie-api#403 ; ADR-0046) : les teintes de `RAIN_SCALE`, éclaircies par la carte jusqu'à
    // 4,5:1 sur ses bandes sombres (test_visuel_themes.cpp : sur le halo et sur le verre).
    std::uint32_t quantite[visuel::NB_PALIERS_RADAR] = {0xA6CEE3, 0x98C5FC, 0xA8C1F7, 0x59D486,
                                                        0xFACC15, 0xFBAB73, 0xF3B3B3, 0xDEB0E3};
    // Les 5 fonds verre sombre du vent (20/12/2026, paliers HA `SCALES.wind`/`WIND_TONES` : <20, 20, 30, 40, 60 km/h).
    std::uint32_t fond_vent[5] = {0x22304A, 0x1A384A, 0x1E2F54, 0x2F234E, 0x461E3B};
    // Les chiffres de vent et rafales (20/12/2026, vigie-api#403, `SCALES.wind`/`SCALES.gust` et Android `StripTones.kt`, paliers
    // `PALIERS_CHIFFRE_VENT_KMH` : 20, 30, 40, 60 km/h), éclaircis pour lire à >= 4,5:1 sur `verre_vent`, `fond_vent` et la puce sombre.
    std::uint32_t chiffre_vent[4] = {0x80E6F2, 0x92B8F8, 0xC4A2F5, 0xF28EC2};
    std::uint32_t verre_vent = 0x22304A; // les pastilles de verre du vent (la carte : `SKY.glass`)
    // La petite pastille de la rafale, après la vitesse, sans tiret (ADR-0045 ; la carte : `.gch`, noir à 50 % pour les chiffres colorés).
    std::uint32_t fond_rafale = 0x000000;
    std::uint8_t opa_fond_rafale = 128;
    // Les gouttes graduées sous le nuage (13/12/2026, la carte : `DROP_RIM`, `DRIZZLE`) : leur liseré sombre, leur reflet, la bruine.
    std::uint32_t goutte_bord = 0x0B1426;
    std::uint32_t goutte_reflet = 0xFFFFFF;
    std::uint32_t bruine = 0xBFE0FF;
};

inline constexpr int PALIERS_VENT_KMH[8] = {0, 10, 20, 30, 40, 50, 60, 80};
inline constexpr int PALIERS_CHIFFRE_VENT_KMH[4] = {20, 30, 40, 60};

// Teinte d'un chiffre de vent ou de rafale selon les paliers de la famille Vigie (20, 30, 40, 60 km/h) ; sous 20 km/h ou inconnu : `defaut`.
constexpr std::uint32_t teinte_chiffre_vent(const Palette &pal, int vitesse_dix_kmh, std::uint32_t defaut) noexcept {
    if (!visuel::connu(vitesse_dix_kmh) || vitesse_dix_kmh < 0) {
        return defaut;
    }
    const int kmh = visuel::arrondi_dix(vitesse_dix_kmh);
    int k = -1;
    for (int i = 0; i < 4; ++i) {
        if (kmh >= PALIERS_CHIFFRE_VENT_KMH[i]) {
            k = i;
        }
    }
    return k < 0 ? defaut : pal.chiffre_vent[k];
}

// Fond verre sombre de la bande de vent, aligné sur les 5 paliers HA (<20, 20, 30, 40, 60 km/h ; vent ou 60 % de la rafale).
constexpr std::uint32_t teinte_fond_vent(const Palette &pal, int vent_dix_kmh, int rafales_dix_kmh) noexcept {
    int v = visuel::connu(vent_dix_kmh) && vent_dix_kmh > 0 ? vent_dix_kmh : 0;
    if (visuel::connu(rafales_dix_kmh) && rafales_dix_kmh * 6 / 10 > v) {
        v = rafales_dix_kmh * 6 / 10;
    }
    const int kmh = visuel::arrondi_dix(v);
    int k = 0;
    for (int i = 0; i < 4; ++i) {
        if (kmh >= PALIERS_CHIFFRE_VENT_KMH[i]) {
            k = i + 1;
        }
    }
    return pal.fond_vent[k];
}

// Vrai quand la bande de vent quitte les ardoises (0..29 km/h) pour les tons chauds (kaki, ocre, orange, rouge, cramoisi).
constexpr bool bande_vent_chaude(int vent_dix_kmh, int rafales_dix_kmh) noexcept {
    int v = visuel::connu(vent_dix_kmh) && vent_dix_kmh > 0 ? vent_dix_kmh : 0;
    if (visuel::connu(rafales_dix_kmh) && rafales_dix_kmh * 6 / 10 > v) {
        v = rafales_dix_kmh * 6 / 10;
    }
    return v >= PALIERS_VENT_KMH[3] * 10;
}

// La teinte de la bande du vent : la force du vent, ou de 60 % de sa rafale quand elle est plus forte (la carte) ; rien de connu : le
// premier palier.
constexpr std::uint32_t teinte_vent(const Palette &pal, int vent_dix_kmh, int rafales_dix_kmh) noexcept {
    int v = visuel::connu(vent_dix_kmh) && vent_dix_kmh > 0 ? vent_dix_kmh : 0;
    if (visuel::connu(rafales_dix_kmh) && rafales_dix_kmh * 6 / 10 > v) {
        v = rafales_dix_kmh * 6 / 10;
    }
    int k = 0;
    for (int i = 0; i < 8; ++i) {
        k = v >= PALIERS_VENT_KMH[i] * 10 ? i : k;
    }
    return pal.vent_force[k];
}

// La teinte d'une pluie écrite : la classe du radar de `milli_mm` tombés en une heure (mm/h × 1000) ; sous 0,1 mm, la première. Le cumul
// d'un jour prend la classe de son heure la plus pluvieuse (la carte : `dayRainTone`) : 40 mm en un jour ne finissent pas en violet.
constexpr std::uint32_t teinte_quantite(const Palette &pal, int milli_mm_en_une_heure) noexcept {
    return pal.quantite[visuel::indice_radar(milli_mm_en_une_heure / 10)];
}

// La rafale se dit après la vitesse dès qu'elle la dépasse de 5 km/h (la carte).
constexpr bool rafale_a_dire(int vent_dix_kmh, int rafales_dix_kmh) noexcept {
    return visuel::connu(vent_dix_kmh) && visuel::connu(rafales_dix_kmh) && vent_dix_kmh >= 0 &&
           rafales_dix_kmh >= vent_dix_kmh + 50;
}
inline constexpr Palette kPalette = {0x4FA8FF, visuel::kThemeCiel.lueur_soleil, 0x0D131D, 0x7E8CA6,
                                     ciel72::kPalette.ombre};

// Le temps qu'il fait au grain de sa source : [debut_s, fin_s), sa pluie et ce que l'on dessine sous le nuage. Un bloc existe s'il
// pleut (`mouille`) OU si son signe n'est pas vide (un brouillard sec, une neige que le code annonce sans quantité).
// Où il pleut, une seule règle (13/12/2026, la carte Vigie de Home Assistant, vigie-api#288, la question d'Axel : « pourquoi on n'a pas
// la même chose sur la détection de la pluie ? ») : un pas du radar pleut si son débit n'est pas nul ; un quart d'heure d'AROME-PI si
// son genre n'est pas « none » ou s'il donne au moins 0,05 mm ; une heure (ou un bloc plus long) à partir de 0,1 mm/h. Les gouttes, le
// voile, le ruban, les colonnes, la barre des tranches et la quantité sous la case suivent tous `mouille`.
struct Bloc {
    std::int64_t debut_s = 0;
    std::int64_t fin_s = 0;
    int cent_mm_h =
        0; // le débit dessiné, mm/h × 100 : au moins 0,1 mm/h quand il pleut (la couleur, le voile), 0 quand c'est sec
    std::int16_t cent_quantite = 0; // le débit tel quel quand il pleut (la quantité sous la case), mm/h × 100 ; 0 sinon
    bool mouille = false;
    sous_nuage::Signe signe; // 6 octets depuis les gouttes graduées (13/12/2026) : sizeof(Bloc) passe de 24 à 32
};
static_assert(sizeof(Bloc) == 32, "Bloc : 32 octets (192 blocs, 6 Ko en PSRAM)");

// Ce que les frises dessinent du temps qu'il fait, heure par heure de `ciel.debut_s` à `ciel.debut_s + 3600 × ciel.nb`.
struct Frises {
    Ciel ciel; // la lumière de chaque heure, au grain de la source : `ciel.h[i].lumiere_wm2`
    // La hauteur réelle du soleil et de la Lune (ADR-0044) : le quart d'heure, les jours de référence, les passages de la Lune ; 4,7 Ko.
    ciel_hauteurs::Hauteurs hauteurs;
    std::uint8_t grain[HEURES] = {}; // le grain de la source à cette heure (1, 3, 6 ou GRAIN_JOUR)
    int nb_blocs = 0;
    Bloc blocs[BLOCS_MAX] = {};
    // AROME-PI donne le temps au quart d'heure dans [quarts_debut_s, quarts_fin_s) ; vide (0, 0) hors de France.
    std::int64_t quarts_debut_s = 0;
    std::int64_t quarts_fin_s = 0;
    // Les tranches de la pluie (13/12/2026, la carte : `rainSlices`, vigie-api#286) : le radar par 5 minutes dans
    // [radar_debut_s, radar_fin_s) (vide sans radar), puis les quarts d'heure d'AROME-PI à partir de la fin du radar, puis l'heure
    // jusqu'à `tranches_fin_s` (la fin de la pluie heure par heure de la série).
    std::int64_t radar_debut_s = 0;
    std::int64_t radar_fin_s = 0;
    std::int64_t tranches_fin_s = 0;
};

struct Entrees {
    const visuel::Previsions *previsions = nullptr;
    const heure::Fuseau *fuseau = nullptr;
    std::int32_t latitude_e5 = 0;
    std::int32_t longitude_e5 = 0;
    std::int64_t debut_s = 0; // le premier instant dessiné (le minuit local d'aujourd'hui)
    std::int64_t fin_s = 0;   // le dernier (la fin du dernier jour)
};

namespace detail {

constexpr std::int64_t heure_utc_avant(std::int64_t t) noexcept {
    const std::int64_t r = t % 3600;
    return r < 0 ? t - r - 3600 : t - r;
}

// L'heure des prévisions riches à l'instant `t`, -1 sans elle.
constexpr int indice_heures(const visuel::Previsions &p, std::int64_t t) noexcept {
    const int nb = p.nb_heures < visuel::PREV_HEURES_MAX ? p.nb_heures : visuel::PREV_HEURES_MAX;
    if (nb <= 0 || t < p.heures[0].instant_s) {
        return -1;
    }
    const std::int64_t d = t - p.heures[0].instant_s;
    if (d % 3600 != 0 || d / 3600 >= nb) {
        return -1;
    }
    const int i = static_cast<int>(d / 3600);
    return p.heures[i].instant_s == t ? i : -1;
}

// L'heure de la série de 14 jours à l'instant `t`, -1 hors d'elle.
constexpr int indice_serie(const visuel::Previsions &p, std::int64_t t) noexcept {
    const int nb = p.nb_serie < visuel::PREV_SERIE_MAX ? p.nb_serie : visuel::PREV_SERIE_MAX;
    if (nb <= 0 || t < p.serie_debut_s || (t - p.serie_debut_s) % 3600 != 0) {
        return -1;
    }
    const std::int64_t i = (t - p.serie_debut_s) / 3600;
    return i < nb ? static_cast<int>(i) : -1;
}

constexpr int pct(std::uint8_t v) noexcept { return v <= 100 ? v : -1; }

// La couverture de l'étage `k` (0 haut, 1 moyen, 2 bas) à l'heure `i` de la série, -1 inconnue.
constexpr int etage_serie(const visuel::Previsions &p, int i, int k) noexcept {
    if (i < 0) {
        return -1;
    }
    return pct(k == 0 ? p.serie_nuages_hauts_pct[i]
                      : (k == 1 ? p.serie_nuages_moyens_pct[i] : p.serie_nuages_bas_pct[i]));
}

// Le grain de la source à l'instant `t` : l'heure tant que les prévisions riches la donnent, puis celui de la série.
constexpr int grain_a(const visuel::Previsions &p, std::int64_t t) noexcept {
    if (indice_heures(p, t) >= 0 || p.nb_serie <= 0 || t < p.serie_debut_s) {
        return 1;
    }
    const std::int64_t h = (t - p.serie_debut_s) / 3600;
    return visuel::grain_source_h(h < 100000 ? static_cast<int>(h) : 100000);
}

// Le début du bloc de grain `g` qui contient `t` : l'heure UTC multiple du grain, ou la première heure de ce grain.
constexpr std::int64_t debut_bloc(const visuel::Previsions &p, std::int64_t t, int g) noexcept {
    std::int64_t a = t - ((t / 3600) % g) * 3600;
    while (a < t && grain_a(p, a) != g) {
        a += 3600;
    }
    return a;
}

// Le jour de la source qui contient `t`, -1 sans lui.
constexpr int indice_jour(const visuel::Previsions &p, std::int64_t t) noexcept {
    const int nb = p.nb_jours < visuel::PREV_JOURS_MAX ? p.nb_jours : visuel::PREV_JOURS_MAX;
    for (int j = 0; j < nb; ++j) {
        const std::int64_t fin = j + 1 < nb ? p.jours[j + 1].date_s : p.jours[j].date_s + 86400;
        if (p.jours[j].date_s <= t && t < fin) {
            return j;
        }
    }
    return -1;
}

// La fin du jour `j` de la source (le minuit suivant).
constexpr std::int64_t fin_jour(const visuel::Previsions &p, int j) noexcept {
    const int nb = p.nb_jours < visuel::PREV_JOURS_MAX ? p.nb_jours : visuel::PREV_JOURS_MAX;
    return j + 1 < nb ? p.jours[j + 1].date_s : p.jours[j].date_s + 86400;
}

// La part de soleil du jour `j`, 0..1000 ‰ : sa durée d'ensoleillement sur sa durée du jour ; -1 inconnue (ni durée, ni soleil levé).
constexpr int part_soleil_jour_pm(const visuel::Previsions &p, int j, std::int32_t lat_e5,
                                  std::int32_t lon_e5) noexcept {
    const int minutes = p.jours[j].ensoleillement_min;
    if (minutes == visuel::INCONNU || minutes < 0) {
        return -1;
    }
    const soleil::LeverCoucher lc = soleil::lever_coucher_e5(p.jours[j].date_s, lat_e5, lon_e5);
    const std::int64_t duree = lc.situation == soleil::Situation::Normal        ? lc.coucher_s - lc.lever_s
                               : lc.situation == soleil::Situation::JourPolaire ? 86400
                                                                                : 0;
    if (duree <= 0) {
        return -1;
    }
    const std::int64_t part = static_cast<std::int64_t>(minutes) * 60 * 1000 / duree;
    return static_cast<int>(part > 1000 ? 1000 : part);
}

// Le poids d'un signe pour choisir le plus marquant des heures d'un bloc : l'orage (le plus fort niveau d'abord), puis la précipitation
// la plus forte, puis celle dont le genre vient du type de temps (une neige annoncée l'emporte sur la pluie que la seule quantité
// suppose), puis le brouillard le plus épais.
constexpr int poids(const sous_nuage::Signe &s, int code) noexcept {
    const bool genre_du_code = code != visuel::INCONNU && sous_nuage::par_code(code).precip != sous_nuage::Precip::Rien;
    return (s.orage ? 1000 + 1000 * s.niveau_orage : 0) + s.intensite * 100 + (genre_du_code ? 10 : 0) + s.brouillard;
}

// Le signe d'un bloc [debut, fin) de pluie moyenne `cent` : le plus marquant de ses heures (à égalité, la première), chacune classée
// avec son type de temps et la pluie du bloc. Au-delà de 72 h, le type de temps de Vigie suit le grain de sa source et se répète d'une
// heure à l'autre du même pas : le plus marquant ne dépend pas de l'alignement du bloc sur ce pas. `avec_code` faux (un bloc au grain du
// jour) : la pluie seule. L'orage, lui, suit la règle de la carte (sous_nuage::niveau_orage) : le plus fort niveau des heures du bloc.
constexpr sous_nuage::Signe signe_bloc(const visuel::Previsions &p, std::int64_t debut, std::int64_t fin, int cent,
                                       bool avec_code) noexcept {
    sous_nuage::Creneau c;
    c.pluie_cent_mm_h = cent;
    sous_nuage::Signe s = sous_nuage::classer(c);
    if (avec_code) {
        int meilleur = -1;
        for (std::int64_t t = debut; t < fin; t += 3600) {
            c.code =
                sous_nuage::code_heure(p, t); // la lecture partagée avec la fenêtre d'un jour (visuel_sous_nuage.hpp)
            const sous_nuage::Signe h = sous_nuage::avec_orage(sous_nuage::classer(c), sous_nuage::niveau_orage(p, t));
            const int w = poids(h, c.code);
            if (w > meilleur) {
                s = h;
                meilleur = w;
            }
        }
    }
    return sous_nuage::avec_orage(s, sous_nuage::niveau_orage_entre(p, debut, fin));
}

// Le signe d'une tranche fine (un pas du radar, ou le reste d'une heure qui a des tranches fines ; la carte : `hoursSky`) : ce qui tombe
// vient de la seule pluie de la tranche, quel que soit le code de son heure (des gouttes de son débit, de la bruine si le code de
// l'heure dit bruine), rien si elle est sèche ; le brouillard et l'éclair restent ceux de l'heure. La neige, la grêle et les autres
// signes du code gardent le signe de l'heure.
constexpr sous_nuage::Signe signe_de_tranche(const sous_nuage::Signe &heure, int cent, bool mouille) noexcept {
    using sous_nuage::Precip;
    if (heure.precip != Precip::Rien && heure.precip != Precip::Pluie && heure.precip != Precip::Bruine) {
        return heure;
    }
    sous_nuage::Signe s;
    s.orage = heure.orage;
    s.niveau_orage = heure.niveau_orage;
    s.brouillard = heure.brouillard;
    if (!mouille) {
        return s;
    }
    sous_nuage::Creneau c;
    c.code = heure.precip == Precip::Bruine
                 ? 53
                 : 61; // bruine modérée ; pluie faible : le niveau vient du débit (au moins 1)
    c.pluie_cent_mm_h = cent;
    const sous_nuage::Signe t = sous_nuage::classer(c);
    s.precip = t.precip;
    s.intensite = t.intensite;
    s.goutte = t.goutte;
    s.palier = t.palier;
    return s;
}

} // namespace detail

// Compose les frises. Sans prévisions, sans fuseau ou sans durée : un ciel vide (`ciel.nb == 0`).
constexpr void composer(const Entrees &e, Frises &f) noexcept {
    Ciel &c = f.ciel;
    c.nb = 0;
    c.nb_jours = 0;
    c.nb_pointes = 0;
    c.nuages_connus = false;
    c.couche_connue = false;
    c.perimee = false;
    c.temp_min_dix = visuel::INCONNU_DIX;
    c.temp_max_dix = visuel::INCONNU_DIX;
    c.nb_lune = 0;
    f.hauteurs.posee = false;
    f.nb_blocs = 0;
    f.quarts_debut_s = 0;
    f.quarts_fin_s = 0;
    f.radar_debut_s = 0;
    f.radar_fin_s = 0;
    f.tranches_fin_s = 0;
    if (e.previsions == nullptr || e.fuseau == nullptr || e.fin_s <= e.debut_s) {
        return;
    }
    const visuel::Previsions &p = *e.previsions;
    c.debut_s = detail::heure_utc_avant(e.debut_s);
    const std::int64_t nb = (e.fin_s - c.debut_s + 3599) / 3600;
    c.nb = static_cast<int>(nb < HEURES ? nb : HEURES);
    c.perimee = p.perimee;
    const double lat = soleil::detail::degres_depuis_e5(e.latitude_e5);
    const double lon = soleil::detail::degres_depuis_e5(e.longitude_e5);
    const int nb_heures = p.nb_heures < visuel::PREV_HEURES_MAX ? p.nb_heures : visuel::PREV_HEURES_MAX;
    const bool a_etages = visuel::a_des_etages_de_nuages(p, nb_heures);

    for (int i = 0; i < c.nb; ++i) {
        const std::int64_t t = c.debut_s + static_cast<std::int64_t>(i) * 3600;
        ciel72::HeureCiel &h = c.h[i];
        h = ciel72::HeureCiel{};
        const int ih = detail::indice_heures(p, t);
        const int is = detail::indice_serie(p, t);
        const int jd = ih < 0 && is < 0 ? detail::indice_jour(p, t) : -1;
        const int g = jd >= 0 ? GRAIN_JOUR : detail::grain_a(p, t);
        f.grain[i] = static_cast<std::uint8_t>(g);
        const int clair = visuel::ciel_clair_wm2(soleil::hauteur_deg(t + 1800, lat, lon));
        int lum = visuel::INCONNU;
        if (ih >= 0) {
            // L'heure des prévisions riches : tout ce qu'elle dit.
            const visuel::HeureFrise &s = p.heures[ih];
            const int v[ciel72::NB_ETAGES] = {s.nuages_hauts_pct, s.nuages_moyens_pct, s.nuages_bas_pct};
            for (int k = 0; k < ciel72::NB_ETAGES; ++k) {
                h.nuage[k] = static_cast<std::int8_t>(v[k] >= 0 && v[k] <= 100 ? v[k] : -1);
            }
            const int total = visuel::couche_de_nuages_pct(s, a_etages);
            h.couche = static_cast<std::int8_t>(total != visuel::INCONNU ? total : -1);
            lum = s.lumiere_wm2 >= 0 && s.lumiere_wm2 < 2000 ? s.lumiere_wm2 : visuel::INCONNU;
            if (visuel::connu(s.pluie_cent_mm) && s.pluie_cent_mm >= 0) {
                h.pluie_cent = static_cast<std::int16_t>(s.pluie_cent_mm < 30000 ? s.pluie_cent_mm : 30000);
            }
            h.temp_dix = static_cast<std::int16_t>(s.temp_dix);
        } else if (jd >= 0) {
            // Hors des séries horaires : le jour de la source. Sa part de soleil fait la couche de nuages et la lumière ; son cumul,
            // une pluie égale sur tout le jour.
            const int part = detail::part_soleil_jour_pm(p, jd, e.latitude_e5, e.longitude_e5);
            if (part >= 0) {
                h.couche = static_cast<std::int8_t>(100 - (part + 5) / 10);
                lum = clair * part / 1000;
            }
            const int cumul = p.jours[jd].pluie_dix_mm;
            const std::int64_t duree = detail::fin_jour(p, jd) - p.jours[jd].date_s;
            if (visuel::connu(cumul) && cumul >= 0 && duree > 0) {
                const std::int64_t r = static_cast<std::int64_t>(cumul) * 10 * 3600 / duree; // mm × 10 -> mm/h × 100
                h.pluie_cent = static_cast<std::int16_t>(r < 30000 ? r : 30000);
            }
        } else if (g == 1) {
            // Une heure de la série, à l'heure près.
            for (int k = 0; k < ciel72::NB_ETAGES; ++k) {
                h.nuage[k] = static_cast<std::int8_t>(detail::etage_serie(p, is, k));
            }
            if (is >= 0) {
                const int l = p.serie_lumiere_wm2[is];
                lum = l >= 0 && l < 2000 ? l : visuel::INCONNU;
                const int r = p.serie_pluie_cent_mm[is];
                if (visuel::connu(r) && r >= 0) {
                    h.pluie_cent = static_cast<std::int16_t>(r < 30000 ? r : 30000);
                }
                h.temp_dix = p.serie_temp_dix[is];
            }
        } else {
            // Au-delà de 72 h : les nuages d'une heure native à la suivante, la lumière et la pluie du bloc.
            const std::int64_t a0 = t - ((t / 3600) % g) * 3600;
            const std::int64_t a1 = a0 + static_cast<std::int64_t>(g) * 3600;
            const int i0 = detail::indice_serie(p, a0);
            const int i1 = detail::indice_serie(p, a1);
            const int pas = static_cast<int>((t - a0) / 3600);
            for (int k = 0; k < ciel72::NB_ETAGES; ++k) {
                const int v0 = detail::etage_serie(p, i0, k);
                const int v1 = detail::etage_serie(p, i1, k);
                const int v = v0 < 0 ? -1 : (v1 < 0 ? v0 : v0 + ((v1 - v0) * pas * 2 + (v1 >= v0 ? g : -g)) / (2 * g));
                h.nuage[k] = static_cast<std::int8_t>(v);
            }
            const std::int64_t b0 = detail::debut_bloc(p, t, g);
            int somme_lum = 0, somme_clair = 0, somme_pluie = 0, n_pluie = 0;
            for (std::int64_t tq = b0; tq < a1; tq += 3600) {
                const int iq = detail::indice_serie(p, tq);
                if (iq < 0 || detail::grain_a(p, tq) != g) {
                    continue;
                }
                const int l = p.serie_lumiere_wm2[iq];
                if (l >= 0 && l < 2000) {
                    somme_lum += l;
                    somme_clair += visuel::ciel_clair_wm2(soleil::hauteur_deg(tq + 1800, lat, lon));
                }
                const int r = p.serie_pluie_cent_mm[iq];
                if (visuel::connu(r) && r >= 0) {
                    somme_pluie += r;
                    ++n_pluie;
                }
            }
            if (somme_clair > 0) {
                const int part = somme_lum >= somme_clair ? 1000 : somme_lum * 1000 / somme_clair;
                lum = clair * part / 1000;
            } else if (is >= 0 && p.serie_lumiere_wm2[is] >= 0) {
                lum = 0; // la nuit, ou un soleil trop bas pour un ciel clair : pas de lumière
            }
            if (n_pluie > 0) {
                h.pluie_cent = static_cast<std::int16_t>(somme_pluie / n_pluie);
            }
            if (is >= 0) {
                h.temp_dix = p.serie_temp_dix[is];
            }
        }
        for (int k = 0; k < ciel72::NB_ETAGES; ++k) {
            c.nuages_connus = c.nuages_connus || h.nuage[k] >= 0;
        }
        c.couche_connue = c.couche_connue || h.couche >= 0;
        h.lumiere_wm2 = static_cast<std::int16_t>(lum);
        // La part de soleil : la lumière mesurée sur le ciel clair ; sans elle, les nuages moyens et bas (comme la page 72 heures).
        const int couv =
            h.nuage[ciel72::MOYEN] >= 0 || h.nuage[ciel72::BAS] >= 0
                ? (h.nuage[ciel72::MOYEN] > h.nuage[ciel72::BAS] ? h.nuage[ciel72::MOYEN] : h.nuage[ciel72::BAS])
                : h.couche;
        const int mesuree = visuel::part_ciel_clair_pm(lum, clair);
        if (mesuree != visuel::INCONNU) {
            h.soleil_pm = static_cast<std::int16_t>(mesuree);
        } else if (couv >= 0) {
            const int v = 1000 - couv * 85 / 10;
            h.soleil_pm = static_cast<std::int16_t>(v < 0 ? 0 : v);
        }
        const heure::HeureLocale l = heure::en_heure_locale(t, *e.fuseau);
        h.heure = static_cast<std::int8_t>(l.heure);
        h.minute = static_cast<std::int8_t>(l.minute);
    }

    // Les jours locaux touchés : le premier commence avec le ciel, les autres à minuit.
    std::int64_t debut = c.debut_s;
    const std::int64_t fin = c.debut_s + static_cast<std::int64_t>(c.nb) * 3600;
    while (debut < fin && c.nb_jours < JOURS) {
        ciel72::JourCiel &j = c.jours[c.nb_jours];
        j.debut_s = debut;
        const heure::HeureLocale l = heure::en_heure_locale(debut, *e.fuseau);
        j.jour_semaine = l.jour_semaine;
        j.jour_mois = l.jour;
        j.soleil = soleil::lever_coucher_e5(debut - ciel72::detail::seconde_du_jour(debut, *e.fuseau), e.latitude_e5,
                                            e.longitude_e5);
        ++c.nb_jours;
        debut = ciel72::detail::minuit_suivant(debut, *e.fuseau);
    }
    if (c.nb_jours > 0) {
        const std::int64_t minuit_1 =
            c.jours[0].debut_s - ciel72::detail::seconde_du_jour(c.jours[0].debut_s, *e.fuseau);
        const std::int64_t veille = minuit_1 - 12 * 3600;
        c.soleil_avant = soleil::lever_coucher_e5(veille - ciel72::detail::seconde_du_jour(veille, *e.fuseau),
                                                  e.latitude_e5, e.longitude_e5);
        c.soleil_apres = soleil::lever_coucher_e5(
            ciel72::detail::minuit_suivant(c.jours[c.nb_jours - 1].debut_s, *e.fuseau), e.latitude_e5, e.longitude_e5);
    }

    // Les quarts d'heure d'AROME-PI : [q0, q1), au pas de 15 minutes (un autre pas n'est pas lu).
    const int nq = p.nb_aromepi < visuel::PREV_AROMEPI_MAX ? p.nb_aromepi : visuel::PREV_AROMEPI_MAX;
    const std::int64_t q0 = nq > 0 && p.aromepi_pas_s == PAS_QUART_S ? p.aromepi_debut_s : 0;
    const std::int64_t q1 = q0 != 0 ? q0 + static_cast<std::int64_t>(nq) * PAS_QUART_S : 0;
    f.quarts_debut_s = q0;
    f.quarts_fin_s = q1;
    // Le radar par 5 minutes : [r0, r1) (la carte : `nowcastBars` ; une pluie proche d'un modèle n'est pas une tranche : AROME-PI la
    // donne déjà). AROME-PI commence où le radar finit (`qe`), l'heure où AROME-PI finit : chaque source à partir de la fin de la
    // précédente (la carte : `rainSlices`).
    const int nr = p.proche_source == visuel::SourcePluieProche::Radar && p.proche_pas_s == PAS_RADAR_S
                       ? (p.nb_proche < visuel::PREV_PROCHE_MAX ? p.nb_proche : visuel::PREV_PROCHE_MAX)
                       : 0;
    const std::int64_t r0 = nr > 0 ? p.proche_debut_s : 0;
    const std::int64_t r1 = nr > 0 ? r0 + static_cast<std::int64_t>(nr) * PAS_RADAR_S : 0;
    const std::int64_t qe = q0 != 0 && r1 > q0 ? (r1 < q1 ? r1 : q1) : q0;
    f.radar_debut_s = r0;
    f.radar_fin_s = r1;
    f.tranches_fin_s = p.nb_serie > 0 ? p.serie_debut_s + static_cast<std::int64_t>(p.nb_serie) * 3600 : 0;
    // Un bloc qui a quelque chose à dessiner : une pluie (`mouille`) ou un signe. `cent` : le débit tel quel, mm/h × 100.
    const auto poser = [&f](std::int64_t a, std::int64_t b, int cent, const sous_nuage::Signe &s, bool mouille) {
        if (b <= a || f.nb_blocs >= BLOCS_MAX || (!mouille && s.vide())) {
            return;
        }
        Bloc &bl = f.blocs[f.nb_blocs++];
        bl.debut_s = a;
        bl.fin_s = b;
        const int reel = mouille && cent > 0 ? (cent < 30000 ? cent : 30000) : 0;
        bl.cent_mm_h = mouille ? (reel > visuel::PLUIE_VISIBLE_CENT ? reel : visuel::PLUIE_VISIBLE_CENT) : 0;
        bl.cent_quantite = static_cast<std::int16_t>(reel);
        bl.mouille = mouille;
        bl.signe = s;
    };
    // Une tranche fine (un pas du radar, le reste d'une heure qui a des tranches fines) : la règle des tranches.
    const auto poser_tranche = [&](std::int64_t a, std::int64_t b, int cent, bool mouille,
                                   const sous_nuage::Signe &heure) {
        poser(a, b, cent, detail::signe_de_tranche(heure, cent, mouille), mouille);
    };
    // Un bloc, et à sa place les tranches fines qu'il contient : les pas du radar, puis les quarts d'heure d'AROME-PI. Une heure sans
    // tranche fine garde son signe (celui de son code, la carte : « une case entièrement à l'heure garde le signe de son code ») ; dans
    // une heure qui en a, ce qui reste suit la règle des tranches, et rien ne tombe avant la première tranche fine (la carte : les
    // tranches commencent maintenant, au pas du radar ou au quart d'heure en cours). Un pas inconnu laisse la place à la source suivante.
    const std::int64_t premiere_fine = nr > 0 ? r0 : (q1 > qe ? qe : 0);
    const auto poser_avec_tranches = [&](std::int64_t a, std::int64_t b, int cent, const sous_nuage::Signe &s) {
        const bool fine = (nr > 0 && a < r1 && b > r0) || (q1 > qe && a < q1 && b > qe);
        const bool mouille_heure = visuel::pluie_visible(cent);
        const auto reste = [&](std::int64_t x, std::int64_t y) {
            if (y <= x) {
                return;
            }
            if (fine) {
                poser_tranche(x, y, cent, mouille_heure && y > premiere_fine, s);
            } else {
                poser(x, y, cent, s, mouille_heure);
            }
        };
        std::int64_t t = a;
        for (int k = 0; k < nr; ++k) {
            const std::int64_t ra = r0 + static_cast<std::int64_t>(k) * PAS_RADAR_S;
            const std::int64_t rb = ra + PAS_RADAR_S;
            if (rb <= t || ra >= b) {
                continue;
            }
            const std::int64_t da = ra > t ? ra : t;
            const std::int64_t db = rb < b ? rb : b;
            reste(t, da);
            const int v = p.proche_cent_mm_h[k];
            if (visuel::connu(v)) {
                poser_tranche(da, db, v, v > 0, s);
            } else {
                reste(da, db);
            }
            t = db;
        }
        for (int k = 0; k < nq && q1 > qe; ++k) {
            const std::int64_t q_debut = q0 + static_cast<std::int64_t>(k) * PAS_QUART_S;
            const std::int64_t qa = q_debut > qe ? q_debut : qe;
            const std::int64_t qb = q_debut + PAS_QUART_S;
            if (qb <= qa || qb <= t || qa >= b) {
                continue;
            }
            const std::int64_t da = qa > t ? qa : t;
            const std::int64_t db = qb < b ? qb : b;
            reste(t, da);
            const visuel::PasAromePi &q = p.aromepi[k];
            if (q.pluie_cent_mm == visuel::INCONNU_DIX && q.genre == visuel::GenreAromePi::Inconnu) {
                reste(da, db);
            } else {
                // Un quart pleut si son genre n'est pas « none » ou s'il donne au moins 0,05 mm (la carte : `rainsAt`) ; sans genre
                // de précipitation, sa quantité tombe en pluie (en bruine si le code de l'heure le dit). Sec : rien ne tombe, son
                // brouillard et l'éclair de l'heure restent. Mouillé sans quantité : 0,1 mm/h.
                sous_nuage::Creneau cq = sous_nuage::creneau_de_quart(q, sous_nuage::code_heure(p, q_debut));
                const bool genre_mouille =
                    q.genre != visuel::GenreAromePi::Inconnu && q.genre != visuel::GenreAromePi::Aucun;
                const bool mouille = genre_mouille || (visuel::connu(q.pluie_cent_mm) && q.pluie_cent_mm >= 5);
                if (mouille && !genre_mouille) {
                    cq.genre = s.precip == sous_nuage::Precip::Bruine ? visuel::GenreAromePi::Bruine
                                                                      : visuel::GenreAromePi::Pluie;
                }
                if (!mouille) {
                    cq.genre = visuel::GenreAromePi::Aucun;
                    cq.pluie_cent_mm_h = 0;
                }
                const int debit = mouille && !visuel::connu(cq.pluie_cent_mm_h) ? visuel::PLUIE_VISIBLE_CENT
                                  : mouille                                     ? cq.pluie_cent_mm_h
                                                                                : 0;
                // Un quart qui pleut se classe à 0,1 mm/h au moins : il a ses gouttes même sous le seuil (`classer` n'en change pas :
                // la fenêtre d'un jour garde sa règle).
                if (mouille && debit < visuel::PLUIE_VISIBLE_CENT) {
                    cq.pluie_cent_mm_h = visuel::PLUIE_VISIBLE_CENT;
                }
                // L'éclair d'un quart d'heure est celui de son bloc (la règle de l'orage), pas celui du code de son heure.
                poser(da, db, debit, sous_nuage::avec_orage(sous_nuage::classer(cq), s.niveau_orage), mouille);
            }
            t = db;
        }
        reste(t, b);
    };

    // Les blocs : une heure, ou un bloc du grain (une fois, à son début) ; les quarts d'heure à la place de ce qu'ils couvrent.
    for (int i = 0; i < c.nb && f.nb_blocs < BLOCS_MAX; ++i) {
        const std::int64_t t = c.debut_s + static_cast<std::int64_t>(i) * 3600;
        const int g = f.grain[i];
        const int jd = g == GRAIN_JOUR ? detail::indice_jour(p, t) : -1;
        if (jd >= 0) {
            const std::int64_t debut_jour = p.jours[jd].date_s > c.debut_s ? p.jours[jd].date_s : c.debut_s;
            if (t != debut_jour && t - 3600 >= debut_jour && f.grain[i - 1] == GRAIN_JOUR) {
                continue; // déjà compté au début de son jour
            }
        } else if (g > 1 && g != GRAIN_JOUR && t != detail::debut_bloc(p, t, g) && i > 0) {
            continue; // déjà compté au début de son bloc
        }
        std::int64_t fin_bloc = t + 3600;
        if (jd >= 0) {
            fin_bloc = detail::fin_jour(p, jd);
        } else if (g > 1) {
            fin_bloc = t - ((t / 3600) % g) * 3600 + static_cast<std::int64_t>(g) * 3600;
        }
        // Un bloc s'arrête où la source change de grain (la fin de la série, le début des prévisions riches) : jamais deux blocs
        // l'un sur l'autre.
        for (int k = i + 1; k < c.nb; ++k) {
            const std::int64_t tk = c.debut_s + static_cast<std::int64_t>(k) * 3600;
            if (tk >= fin_bloc) {
                break;
            }
            if (f.grain[k] != g) {
                fin_bloc = tk;
                break;
            }
        }
        const int cent = c.h[i].pluie_cent;
        poser_avec_tranches(t, fin_bloc, cent, detail::signe_bloc(p, t, fin_bloc, cent, jd < 0));
    }
    ciel72::poser_lune(p, c); // la Lune (13/12/2026) : ses passages qui touchent les quatorze jours
    ciel_hauteurs::composer(c, e.latitude_e5, e.longitude_e5, *e.fuseau,
                            f.hauteurs); // leur hauteur réelle (15/12/2026)
}

// L'intensité d'une pluie pour le dessin, 0..1000 ‰ (échelle logarithmique de la barre, visuel_frises.hpp).
constexpr int intensite_pm(int cent_mm_h) noexcept { return visuel::hauteur_pluie_px(cent_mm_h, 1000); }

// Le premier bloc qui finit après `t` (`nb_blocs` s'il n'y en a pas).
constexpr int premier_bloc_apres(const Frises &f, std::int64_t t) noexcept {
    int a = 0, b = f.nb_blocs; // les blocs sont rangés et ne se recouvrent pas
    while (a < b) {
        const int m = (a + b) / 2;
        if (f.blocs[m].fin_s <= t) {
            a = m + 1;
        } else {
            b = m;
        }
    }
    return a;
}

// Le bloc qui contient `t`, -1 sans lui.
constexpr int bloc_a(const Frises &f, std::int64_t t) noexcept {
    const int a = premier_bloc_apres(f, t);
    return a < f.nb_blocs && f.blocs[a].debut_s <= t ? a : -1;
}

// La pluie tombée dans [a, b) d'après les tranches qui pleuvent, millièmes de mm (la carte : la quantité sous chaque case, somme
// des seules tranches mouillées, débit × durée dans la case).
constexpr int quantite_milli_mm(const Frises &f, std::int64_t a, std::int64_t b) noexcept {
    std::int64_t somme = 0; // mm/h × 100 × s
    for (int k = premier_bloc_apres(f, a); k < f.nb_blocs && f.blocs[k].debut_s < b; ++k) {
        const Bloc &bl = f.blocs[k];
        const std::int64_t da = bl.debut_s > a ? bl.debut_s : a;
        const std::int64_t db = bl.fin_s < b ? bl.fin_s : b;
        if (bl.mouille && db > da) {
            somme += static_cast<std::int64_t>(bl.cent_quantite) * (db - da);
        }
    }
    return static_cast<int>((somme * 10 + 1800) / 3600);
}

// La quantité écrite sous une case : dès 0,05 mm (la carte, comme sa tuile « Pluie à »).
inline constexpr int QUANTITE_ECRITE_MILLI = 50;

// Les tranches de la pluie dans [a, b), à partir de `depuis_s` (la carte : la barre des tranches au pied du ciel, `hoursSky`) : les pas
// de 5 minutes du radar, puis les quarts d'heure d'AROME-PI à partir de la fin du radar, puis les heures jusqu'à la fin de la série ;
// chacune coupée aux bords de [a, b). `fn(debut_s, fin_s, cent, mouille)` pour chacune : `cent` est le débit dessiné (0 si elle est
// sèche). Rien après `tranches_fin_s`, ni avant le premier pas connu.
template <class F>
constexpr void pour_chaque_tranche(const Frises &f, std::int64_t a, std::int64_t b, std::int64_t depuis_s,
                                   F &&fn) noexcept {
    const std::int64_t r0 = f.radar_debut_s;
    const std::int64_t r1 = f.radar_fin_s;
    const std::int64_t q0 = f.quarts_debut_s;
    const std::int64_t q1 = f.quarts_fin_s;
    const std::int64_t qe = q0 != 0 && r1 > q0 ? (r1 < q1 ? r1 : q1) : q0;
    const std::int64_t fin = f.tranches_fin_s > q1 ? f.tranches_fin_s : q1;
    std::int64_t t = a > depuis_s ? a : depuis_s;
    const std::int64_t debut_sources = r1 > r0 ? r0 : (q1 > qe ? qe : 0);
    if (debut_sources != 0 && t < debut_sources) {
        t = debut_sources < b ? debut_sources : b; // avant le radar (le passé de l'heure) : pas de tranche
    }
    while (t < b && t < fin) {
        std::int64_t e = 0;
        if (r1 > r0 && t >= r0 && t < r1) {
            e = r0 + ((t - r0) / PAS_RADAR_S + 1) * PAS_RADAR_S;
        } else if (q1 > qe && t >= qe && t < q1) {
            e = q0 + ((t - q0) / PAS_QUART_S + 1) * PAS_QUART_S;
        } else {
            e = t - (t % 3600 + 3600) % 3600 + 3600;
            if (t < qe && e > qe) {
                e = qe;
            }
        }
        if (e > b) {
            e = b;
        }
        if (e > fin) {
            e = fin;
        }
        if (e <= t) {
            break;
        }
        const int k = bloc_a(f, t + (e - t) / 2);
        const bool mouille = k >= 0 && f.blocs[k].mouille;
        fn(t, e, mouille ? f.blocs[k].cent_mm_h : 0, mouille);
        t = e;
    }
}

// Ce qu'on dessine sous le nuage, en trois parts posées chacune à sa place (ui_frises.cpp) : ce qui tombe, l'éclair, le brouillard.
constexpr sous_nuage::Signe ce_qui_tombe(const sous_nuage::Signe &s) noexcept {
    sous_nuage::Signe r;
    r.precip = s.precip;
    r.intensite = s.intensite;
    r.goutte = s.goutte;
    r.palier = s.palier;
    return r;
}
constexpr sous_nuage::Signe l_orage(const sous_nuage::Signe &s) noexcept {
    sous_nuage::Signe r;
    r.orage = s.orage;
    r.niveau_orage = s.niveau_orage;
    return r;
}
constexpr sous_nuage::Signe le_brouillard(const sous_nuage::Signe &s) noexcept {
    sous_nuage::Signe r;
    r.brouillard = s.brouillard;
    return r;
}

// Le plus marquant de ce que disent les blocs qui touchent [a, b) (la part `part` de leur signe ; à égalité, le premier) ; vide sans eux.
template <class Part>
constexpr sous_nuage::Signe signe_entre(const Frises &f, std::int64_t a, std::int64_t b, Part &&part) noexcept {
    sous_nuage::Signe s;
    int meilleur = 0;
    for (int k = premier_bloc_apres(f, a); k < f.nb_blocs && f.blocs[k].debut_s < b; ++k) {
        const sous_nuage::Signe x = part(f.blocs[k].signe);
        const int w = detail::poids(x, visuel::INCONNU);
        if (w > meilleur) {
            s = x;
            meilleur = w;
        }
    }
    return s;
}

// Les suites de ce qu'il faut dessiner dans une colonne de frise [t0, t1), lue par pas de `pas_s` secondes depuis t0 (le quart d'heure
// dans la frise des heures, l'heure dans celle des jours, où un quart d'heure n'a qu'un pixel et demi) : chaque pas prend le plus
// marquant de ses blocs, les pas voisins au même signe font UNE suite, et `fn(debut_s, fin_s, part)` est appelée pour chaque suite non
// vide. Rien avant `depuis_s` (le passé du jour). Une colonne ne dépend que d'elle : son dessin est le même dans la frise et dans les
// tranches de sa bande (ADR-0035). Des pas voisins font une zone : une heure de neige dans la frise des jours est trop étroite pour un
// flocon, six heures ne le sont pas ; un orage de quatre quarts d'heure de pluie différente n'a qu'un éclair.
template <class Part, class F>
constexpr void pour_chaque_suite(const Frises &f, std::int64_t t0, std::int64_t t1, std::int64_t pas_s,
                                 std::int64_t depuis_s, Part &&part, F &&fn) noexcept {
    if (pas_s <= 0) {
        return;
    }
    bool ouverte = false;
    std::int64_t debut = 0;
    sous_nuage::Signe courant;
    for (std::int64_t a = t0; a < t1; a += pas_s) {
        const std::int64_t b = a + pas_s < t1 ? a + pas_s : t1;
        if (b <= depuis_s) {
            continue;
        }
        const std::int64_t a2 = a > depuis_s ? a : depuis_s;
        const sous_nuage::Signe s = signe_entre(f, a2, b, part);
        if (ouverte && sous_nuage::meme_dessin(s, courant)) {
            continue; // la suite continue
        }
        if (ouverte && !courant.vide()) {
            fn(debut, a2, courant);
        }
        ouverte = true;
        debut = a2;
        courant = s;
    }
    if (ouverte && !courant.vide()) {
        fn(debut, t1, courant);
    }
}

// L'éclair d'une colonne de la frise des jours [t0, t1) : un seul, à son heure la plus forte (la carte Vigie de Home Assistant :
// `stormPeakIn`, « un par jour : heure par heure, ils se serraient dans sa case étroite » ; Axel, le 20/12/2026). L'heure qui a le plus
// fort niveau d'orage de ses blocs (la première à égalité ; rien avant `depuis_s`, le passé du jour) ; son instant est le milieu de
// sa part dans la colonne. Niveau 0 : aucun éclair.
struct EclairColonne {
    std::int64_t instant_s = 0;
    int niveau = 0;
};
constexpr EclairColonne eclair_de_colonne(const Frises &f, std::int64_t t0, std::int64_t t1,
                                          std::int64_t depuis_s) noexcept {
    EclairColonne e;
    const std::int64_t a = t0 > depuis_s ? t0 : depuis_s;
    for (std::int64_t h = a - ((a % 3600) + 3600) % 3600; h < t1; h += 3600) {
        const std::int64_t ha = h > a ? h : a;
        const std::int64_t hb = h + 3600 < t1 ? h + 3600 : t1;
        if (hb <= ha) {
            continue;
        }
        const int n = signe_entre(f, ha, hb, l_orage).niveau_orage;
        if (n > e.niveau) {
            e.niveau = n;
            e.instant_s = ha + (hb - ha) / 2;
        }
    }
    return e;
}

// La plus forte rafale des quatre quarts d'heure d'AROME-PI de l'heure qui commence à `t`, km/h × 10 ; visuel::INCONNU_DIX si l'un
// d'eux manque : une heure qu'AROME-PI ne couvre qu'en partie garde la rafale de l'heure (jamais deux sources mêlées dans une heure).
constexpr int rafales_quarts_dix_kmh(const visuel::Previsions &p, std::int64_t t) noexcept {
    const int nq = p.nb_aromepi < visuel::PREV_AROMEPI_MAX ? p.nb_aromepi : visuel::PREV_AROMEPI_MAX;
    if (nq <= 0 || p.aromepi_pas_s != PAS_QUART_S || t < p.aromepi_debut_s ||
        (t - p.aromepi_debut_s) % PAS_QUART_S != 0) {
        return visuel::INCONNU_DIX;
    }
    const std::int64_t k0 = (t - p.aromepi_debut_s) / PAS_QUART_S;
    if (k0 + 4 > nq) {
        return visuel::INCONNU_DIX;
    }
    int plus_forte = -1;
    for (int k = 0; k < 4; ++k) {
        const int r = p.aromepi[k0 + k].rafales_kmh;
        if (r < 0) {
            return visuel::INCONNU_DIX;
        }
        plus_forte = r > plus_forte ? r : plus_forte;
    }
    return plus_forte * 10;
}

// ---- la pluie au pied du ciel (13/12/2026 : la carte Vigie de Home Assistant, vigie-api#273, `rainCurtain`) --------------------
// Un voile lissé par le milieu de chaque bloc de pluie, aussi haut qu'en étaient les barres (visuel::hauteur_pluie_px), à la couleur de
// chaque bloc (`Palette::pluie_ciel`), plus opaque en haut, bordé d'un trait. Une suite de blocs mouillés qui se touchent monte du début
// du premier et redescend à la fin du dernier. La courbe est celle de la carte (`smooth` : monotone, de Fritsch et Carlson), calculée sur
// le TEMPS : une colonne de la frise est une droite du temps, c'est la même courbe au pixel près.

namespace detail {

constexpr std::uint64_t racine64(std::uint64_t v) noexcept {
    std::uint64_t r = 0;
    for (std::uint64_t bit = std::uint64_t{1} << 62; bit != 0; bit >>= 2) {
        if (v >= r + bit) {
            v -= r + bit;
            r = (r >> 1) + bit;
        } else {
            r >>= 1;
        }
    }
    return r;
}

constexpr bool mouille(const Frises &f, int b) noexcept { return b >= 0 && b < f.nb_blocs && f.blocs[b].mouille; }

// Le bloc `b` commence-t-il où finit le précédent (la carte : à moins d'une seconde) ?
constexpr bool touche_precedent(const Frises &f, int b) noexcept {
    return b > 0 && f.blocs[b].debut_s - f.blocs[b - 1].fin_s < 1 && f.blocs[b - 1].fin_s - f.blocs[b].debut_s < 1;
}

// La hauteur du voile d'une pluie, 256es de pixel, dans `plein_px` pixels : l'échelle des barres, au moins 3 pixels.
constexpr int hauteur_rideau_q8(int cent, int plein_px) noexcept {
    if (!visuel::pluie_visible(cent) || plein_px <= 0) {
        return 0;
    }
    const int h = visuel::hauteur_pluie_px(cent, plein_px * 256);
    const int mini = (plein_px < 3 ? plein_px : 3) * 256;
    return h < mini ? mini : h;
}

struct PointRideau {
    std::int64_t t = 0;
    int h_q8 = 0;
    int cent = 0;
};

// Le point `q` de la suite de blocs mouillés [b0, b1] : 0, le début du premier ; 1 à n, le milieu de chacun ; n + 1, la fin du dernier.
constexpr PointRideau point_rideau(const Frises &f, int b0, int b1, int q, int plein_px) noexcept {
    if (q <= 0) {
        return {f.blocs[b0].debut_s, 0, f.blocs[b0].cent_mm_h};
    }
    if (q > b1 - b0 + 1) {
        return {f.blocs[b1].fin_s, 0, f.blocs[b1].cent_mm_h};
    }
    const Bloc &b = f.blocs[b0 + q - 1];
    return {b.debut_s + (b.fin_s - b.debut_s) / 2, hauteur_rideau_q8(b.cent_mm_h, plein_px), b.cent_mm_h};
}

// La pente du segment [q, q + 1], en 256es de pixel par seconde, multipliée par 2^20.
constexpr std::int64_t pente_rideau(const Frises &f, int b0, int b1, int q, int plein_px) noexcept {
    const PointRideau a = point_rideau(f, b0, b1, q, plein_px);
    const PointRideau b = point_rideau(f, b0, b1, q + 1, plein_px);
    return b.t > a.t ? static_cast<std::int64_t>(b.h_q8 - a.h_q8) * (std::int64_t{1} << 20) / (b.t - a.t) : 0;
}

// La tangente de départ au point `q` (`smooth`) : les bouts prennent la pente de leur segment ; un point entre deux pentes de signes
// contraires (ou une nulle) est plat ; les autres, la moyenne des deux.
constexpr std::int64_t tangente_rideau(const Frises &f, int b0, int b1, int q, int plein_px) noexcept {
    const int n = b1 - b0 + 1;
    if (q <= 0) {
        return pente_rideau(f, b0, b1, 0, plein_px);
    }
    if (q > n) {
        return pente_rideau(f, b0, b1, n, plein_px);
    }
    const std::int64_t m0 = pente_rideau(f, b0, b1, q - 1, plein_px);
    const std::int64_t m1 = pente_rideau(f, b0, b1, q, plein_px);
    return (m0 > 0 && m1 > 0) || (m0 < 0 && m1 < 0) ? (m0 + m1) / 2 : 0;
}

// La retenue de Fritsch et Carlson sur un segment de pente `m` : ses deux tangentes, plates si le segment l'est, sinon ramenées dans
// le cercle de rayon 3 (en multiples de la pente). La courbe ne dépasse jamais ses points.
constexpr void retenir_rideau(std::int64_t m, std::int64_t &ta, std::int64_t &tb) noexcept {
    if (m == 0) {
        ta = 0;
        tb = 0;
        return;
    }
    const std::int64_t m_abs = m < 0 ? -m : m;
    const std::uint64_t s2 = static_cast<std::uint64_t>(ta * ta + tb * tb);
    if (s2 > static_cast<std::uint64_t>(9 * m * m)) {
        const std::int64_t r = static_cast<std::int64_t>(racine64(s2));
        ta = r > 0 ? ta * 3 * m_abs / r : 0;
        tb = r > 0 ? tb * 3 * m_abs / r : 0;
    }
}

} // namespace detail

// La pluie au pied du ciel à l'instant `t` : sa hauteur, la plus haute de sa suite (le haut de son dégradé), sa couleur.
struct Rideau {
    bool dedans = false;
    int h_q8 = 0;
    int haut_q8 = 0;
    std::uint32_t couleur = 0;
};

constexpr Rideau rideau_a(const Frises &f, const Palette &pal, std::int64_t t, int plein_px) noexcept {
    Rideau r;
    const int b = bloc_a(f, t);
    if (!detail::mouille(f, b) || plein_px <= 0) {
        return r;
    }
    int b0 = b;
    int b1 = b;
    while (detail::mouille(f, b0 - 1) && detail::touche_precedent(f, b0)) {
        --b0;
    }
    while (detail::mouille(f, b1 + 1) && detail::touche_precedent(f, b1 + 1)) {
        ++b1;
    }
    const int n = b1 - b0 + 1;
    const Bloc &bl = f.blocs[b];
    const int k = b - b0 + 1; // le point du milieu de `b`
    const int q = t < bl.debut_s + (bl.fin_s - bl.debut_s) / 2 ? k - 1 : k;
    // les tangentes du segment [q, q + 1], retenues par ses voisins dans l'ordre de la carte
    std::int64_t t_avant = q >= 1 ? detail::tangente_rideau(f, b0, b1, q - 1, plein_px) : 0;
    std::int64_t ta = detail::tangente_rideau(f, b0, b1, q, plein_px);
    std::int64_t tb = detail::tangente_rideau(f, b0, b1, q + 1, plein_px);
    std::int64_t t_apres = q + 2 <= n + 1 ? detail::tangente_rideau(f, b0, b1, q + 2, plein_px) : 0;
    if (q >= 1) {
        detail::retenir_rideau(detail::pente_rideau(f, b0, b1, q - 1, plein_px), t_avant, ta);
    }
    detail::retenir_rideau(detail::pente_rideau(f, b0, b1, q, plein_px), ta, tb);
    if (q + 1 <= n) {
        detail::retenir_rideau(detail::pente_rideau(f, b0, b1, q + 1, plein_px), tb, t_apres);
    }
    // la courbe d'Hermite entre les deux points
    const detail::PointRideau a = detail::point_rideau(f, b0, b1, q, plein_px);
    const detail::PointRideau c = detail::point_rideau(f, b0, b1, q + 1, plein_px);
    const std::int64_t d = c.t > a.t ? c.t - a.t : 1;
    std::int64_t s = (t - a.t) * 65536 / d;
    s = s < 0 ? 0 : (s > 65536 ? 65536 : s);
    const std::int64_t s2 = s * s >> 16;
    const std::int64_t s3 = s2 * s >> 16;
    const std::int64_t h00 = 2 * s3 - 3 * s2 + 65536;
    const std::int64_t h10 = s3 - 2 * s2 + s;
    const std::int64_t h01 = -2 * s3 + 3 * s2;
    const std::int64_t h11 = s3 - s2;
    const std::int64_t dm0 = ta * d >> 20;
    const std::int64_t dm1 = tb * d >> 20;
    const std::int64_t h = (h00 * a.h_q8 + h10 * dm0 + h01 * c.h_q8 + h11 * dm1) >> 16;
    r.h_q8 = static_cast<int>(h < 0 ? 0 : h);
    for (int i = b0; i <= b1; ++i) {
        const int hi = detail::hauteur_rideau_q8(f.blocs[i].cent_mm_h, plein_px);
        r.haut_q8 = hi > r.haut_q8 ? hi : r.haut_q8;
    }
    // la couleur : de celle d'un point à celle du suivant
    const ciel72::detail::Rvb m = ciel72::detail::entre(
        ciel72::detail::rvb(pal.pluie_ciel[visuel::indice_radar(a.cent)]),
        ciel72::detail::rvb(pal.pluie_ciel[visuel::indice_radar(c.cent)]), static_cast<int>(s * 256 / 65536));
    r.couleur = (static_cast<std::uint32_t>(m.r) << 16) | (static_cast<std::uint32_t>(m.v) << 8) |
                static_cast<std::uint32_t>(m.b);
    r.dedans = true;
    return r;
}

// Ce que la trame du ciel ajoute dans chaque colonne d'une frise. Les lignes sont celles du tampon (0 : le haut du ciel).
struct Supplement {
    const Frises *f = nullptr;
    Palette pal = kPalette;
    int voile_haut = -1; // la ligne où commence le voile de la pluie (le milieu de la nappe basse) ; < 0 : pas de voile
    bool horizon = true; // le trait de l'horizon (sur la première ligne sous le ciel)
    std::int64_t passe_avant_s = 0; // le passé, éteint, avant cet instant (0 : rien)
    std::uint8_t opa_passe = 108;   // opacité du voile du passé (0..255 ; défaut 42 %)
    int rideau_plein =
        0; // la pluie au pied du ciel en voile (`rideau_a`), haute d'autant de pixels au plus ; 0 : pas de voile

    // La pluie au pied du ciel, sous la courbe du soleil : 90 % de sa couleur en haut de sa suite, 35 % sur l'horizon, un trait de
    // 1,6 pixel sur son bord.
    constexpr void sous_courbe(int, std::int64_t t, std::int64_t dt, std::uint8_t *cr, std::uint8_t *cv,
                               std::uint8_t *cb, int h_ciel, int) const noexcept {
        using namespace ciel72::detail;
        if (f == nullptr || rideau_plein <= 0) {
            return;
        }
        const Rideau r = rideau_a(*f, pal, t, rideau_plein);
        if (!r.dedans || r.h_q8 <= 0 || r.haut_q8 <= 0) {
            return;
        }
        const Rvb c = rvb(r.couleur);
        const int y_q8 = h_ciel * 256 - r.h_q8;
        const int haut_q8 = h_ciel * 256 - r.haut_q8;
        for (int y = y_q8 / 256; y < h_ciel; ++y) {
            if (y < 0) {
                continue;
            }
            const int couvre = borne((y + 1) * 256 - y_q8, 0, 256);
            const int fr = borne((y * 256 + 128 - haut_q8) * 1000 / r.haut_q8, 0, 1000);
            poser(cr, cv, cb, y, c, (900 - 550 * fr / 1000) * 256 / 1000 * couvre / 256);
        }
        const int pente_q8 = borne(
            rideau_a(*f, pal, t + dt, rideau_plein).h_q8 - rideau_a(*f, pal, t - dt, rideau_plein).h_q8, -4000, 4000);
        const int longueur_q8 =
            static_cast<int>(racine_entiere(static_cast<std::uint32_t>(65536 + pente_q8 * pente_q8)));
        const int demi_q8 = 205 * longueur_q8 / 256;
        for (int y = (y_q8 - demi_q8) / 256 - 1; y <= (y_q8 + demi_q8) / 256 + 1; ++y) {
            if (y < 0 || y >= h_ciel) {
                continue;
            }
            poser(cr, cv, cb, y, c, borne(demi_q8 + 128 - absolu(y * 256 + 128 - y_q8), 0, 256));
        }
    }

    constexpr void avant_nappes(int, std::int64_t t, std::uint8_t *cr, std::uint8_t *cv, std::uint8_t *cb, int h_ciel,
                                int) const noexcept {
        using namespace ciel72::detail;
        if (f == nullptr || voile_haut < 0 || voile_haut >= h_ciel) {
            return;
        }
        const int b = bloc_a(*f, t);
        if (b < 0 || !f->blocs[b].mouille) {
            return; // pas de bloc, ou un bloc sans pluie visible (un brouillard sec)
        }
        // Le voile de la pluie, du nuage bas à l'horizon : 15 % en haut, plein au tiers, 55 % en bas ; 13 % à 40 % selon la force.
        // Bleu le jour, l'ombre du ciel la nuit, mêlés à l'aube et au crépuscule (au milieu du bloc) : une nuit pluvieuse reste sombre.
        const Bloc &bl = f->blocs[b];
        const int force = 33 + 69 * intensite_pm(bl.cent_mm_h) / 1000; // (0,13 + 0,27 k) sur 256
        const Rvb c =
            rvb(ciel72::teinte_voile_pluie(f->ciel, bl.debut_s, bl.fin_s, pal.voile_pluie, pal.voile_pluie_nuit));
        const int n = h_ciel - voile_haut;
        for (int y = voile_haut; y < h_ciel; ++y) {
            const int fr = (2 * (y - voile_haut) + 1) * 500 / n; // 0..1000
            const int a = fr < 350 ? 150 + 850 * fr / 350 : 1000 - 450 * (fr - 350) / 650;
            poser(cr, cv, cb, y, c, a * force / 1000);
        }
    }

    constexpr void apres(int, std::int64_t t, std::uint8_t *cr, std::uint8_t *cv, std::uint8_t *cb, int h_ciel,
                         int h_tout) const noexcept {
        using namespace ciel72::detail;
        if (f == nullptr) {
            return;
        }
        // L'horizon : un trait d'or à 45 %.
        if (horizon && h_ciel < h_tout) {
            poser(cr, cv, cb, h_ciel, rvb(pal.horizon), 115);
        }
        // Le passé du jour : éteint (opa_passe, 42 % par défaut).
        if (passe_avant_s != 0 && t < passe_avant_s) {
            const Rvb c = rvb(pal.passe);
            for (int y = 0; y < h_tout; ++y) {
                poser(cr, cv, cb, y, c, opa_passe);
            }
        }
    }
};

} // namespace ecran::ciel_frises
