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
// Au plus : 72 heures, 24 blocs de 3 h, 32 de 6 h, les 24 quarts d'heure d'AROME-PI et les bouts d'heure qui les bordent, quelques
// jours au-delà de la série (test `les_blocs_tiennent_dans_la_place`).
inline constexpr int BLOCS_MAX = 192;
inline constexpr int PAS_QUART_S = 900; // le pas d'AROME-PI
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
    std::uint32_t verre_vent = 0x22304A; // les pastilles de verre du vent (la carte : `SKY.glass`)
    // Les gouttes graduées sous le nuage (13/12/2026, la carte : `DROP_RIM`, `DRIZZLE`) : leur liseré sombre, leur reflet, la bruine.
    std::uint32_t goutte_bord = 0x0B1426;
    std::uint32_t goutte_reflet = 0xFFFFFF;
    std::uint32_t bruine = 0xBFE0FF;
};

inline constexpr int PALIERS_VENT_KMH[8] = {0, 10, 20, 30, 40, 50, 60, 80};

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

// La rafale se dit après la vitesse dès qu'elle la dépasse de 5 km/h (la carte).
constexpr bool rafale_a_dire(int vent_dix_kmh, int rafales_dix_kmh) noexcept {
    return visuel::connu(vent_dix_kmh) && visuel::connu(rafales_dix_kmh) && vent_dix_kmh >= 0 &&
           rafales_dix_kmh >= vent_dix_kmh + 50;
}
inline constexpr Palette kPalette = {0x4FA8FF, visuel::kThemeCiel.lueur_soleil, 0x0D131D, 0x7E8CA6,
                                     ciel72::kPalette.ombre};

// Le temps qu'il fait au grain de sa source : [debut_s, fin_s), son intensité de pluie moyenne et ce que l'on dessine sous le nuage. Un
// bloc existe si sa pluie est visible (au moins 0,1 mm/h) OU si son signe n'est pas vide (un brouillard sec, une neige que le code
// annonce sans quantité).
struct Bloc {
    std::int64_t debut_s = 0;
    std::int64_t fin_s = 0;
    int cent_mm_h = 0;       // mm/h × 100 ; visuel::INCONNU_DIX si inconnue
    sous_nuage::Signe signe; // 6 octets depuis les gouttes graduées (13/12/2026) : sizeof(Bloc) passe de 24 à 32
};
static_assert(sizeof(Bloc) == 32, "Bloc : 32 octets (192 blocs, 6 Ko en PSRAM)");

// Ce que les frises dessinent du temps qu'il fait, heure par heure de `ciel.debut_s` à `ciel.debut_s + 3600 × ciel.nb`.
struct Frises {
    Ciel ciel;                       // la lumière de chaque heure, au grain de la source : `ciel.h[i].lumiere_wm2`
    std::uint8_t grain[HEURES] = {}; // le grain de la source à cette heure (1, 3, 6 ou GRAIN_JOUR)
    int nb_blocs = 0;
    Bloc blocs[BLOCS_MAX] = {};
    // AROME-PI donne le temps au quart d'heure dans [quarts_debut_s, quarts_fin_s) ; vide (0, 0) hors de France.
    std::int64_t quarts_debut_s = 0;
    std::int64_t quarts_fin_s = 0;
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

// Le poids d'un signe pour choisir le plus marquant des heures d'un bloc : l'orage, puis la précipitation la plus forte, puis celle dont
// le genre vient du type de temps (une neige annoncée l'emporte sur la pluie que la seule quantité suppose), puis le brouillard le plus
// épais.
constexpr int poids(const sous_nuage::Signe &s, int code) noexcept {
    const bool genre_du_code = code != visuel::INCONNU && sous_nuage::par_code(code).precip != sous_nuage::Precip::Rien;
    return (s.orage ? 1000 : 0) + s.intensite * 100 + (genre_du_code ? 10 : 0) + s.brouillard;
}

// Le signe d'un bloc [debut, fin) de pluie moyenne `cent` : le plus marquant de ses heures (à égalité, la première), chacune classée
// avec son type de temps et la pluie du bloc. Au-delà de 72 h, le type de temps de Vigie suit le grain de sa source et se répète d'une
// heure à l'autre du même pas : le plus marquant ne dépend pas de l'alignement du bloc sur ce pas. `avec_code` faux (un bloc au grain du
// jour) : la pluie seule.
constexpr sous_nuage::Signe signe_bloc(const visuel::Previsions &p, std::int64_t debut, std::int64_t fin, int cent,
                                       bool avec_code) noexcept {
    sous_nuage::Creneau c;
    c.pluie_cent_mm_h = cent;
    sous_nuage::Signe s = sous_nuage::classer(c);
    if (!avec_code) {
        return s;
    }
    int meilleur = -1;
    for (std::int64_t t = debut; t < fin; t += 3600) {
        c.code = sous_nuage::code_heure(p, t); // la lecture partagée avec la fenêtre d'un jour (visuel_sous_nuage.hpp)
        const sous_nuage::Signe h = sous_nuage::classer(c);
        const int w = poids(h, c.code);
        if (w > meilleur) {
            s = h;
            meilleur = w;
        }
    }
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
    f.nb_blocs = 0;
    f.quarts_debut_s = 0;
    f.quarts_fin_s = 0;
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
    // Un bloc qui a quelque chose à dessiner : une pluie visible ou un signe.
    const auto poser = [&f](std::int64_t a, std::int64_t b, int cent, const sous_nuage::Signe &s) {
        if (b <= a || f.nb_blocs >= BLOCS_MAX || (!visuel::pluie_visible(cent) && s.vide())) {
            return;
        }
        Bloc &bl = f.blocs[f.nb_blocs++];
        bl.debut_s = a;
        bl.fin_s = b;
        bl.cent_mm_h = cent;
        bl.signe = s;
    };
    // Un bloc, et à sa place les quarts d'heure d'AROME-PI qu'il contient. Un quart dont ni la pluie ni le genre ne sont connus garde
    // ce que dit le bloc (jamais un trou inventé dans une pluie connue).
    const auto poser_avec_quarts = [&](std::int64_t a, std::int64_t b, int cent, const sous_nuage::Signe &s) {
        if (b <= q0 || a >= q1) {
            poser(a, b, cent, s);
            return;
        }
        poser(a, q0, cent, s);
        for (int k = 0; k < nq; ++k) {
            const std::int64_t qa = q0 + static_cast<std::int64_t>(k) * PAS_QUART_S;
            const std::int64_t qb = qa + PAS_QUART_S;
            if (qb <= a || qa >= b) {
                continue;
            }
            const std::int64_t da = qa > a ? qa : a;
            const std::int64_t db = qb < b ? qb : b;
            const visuel::PasAromePi &q = p.aromepi[k];
            if (q.pluie_cent_mm == visuel::INCONNU_DIX && q.genre == visuel::GenreAromePi::Inconnu) {
                poser(da, db, cent, s);
                continue;
            }
            const sous_nuage::Creneau cq = sous_nuage::creneau_de_quart(q, sous_nuage::code_heure(p, qa));
            poser(da, db, cq.pluie_cent_mm_h, sous_nuage::classer(cq));
        }
        poser(q1, b, cent, s);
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
        poser_avec_quarts(t, fin_bloc, cent, detail::signe_bloc(p, t, fin_bloc, cent, jd < 0));
    }
    ciel72::poser_lune(p, c); // la Lune (13/12/2026) : ses passages qui touchent les quatorze jours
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

// Ce qu'on dessine sous le nuage, en trois parts posées chacune à sa place (ui_frises.cpp) : ce qui tombe, l'éclair, le brouillard.
constexpr sous_nuage::Signe ce_qui_tombe(const sous_nuage::Signe &s) noexcept {
    sous_nuage::Signe r;
    r.precip = s.precip;
    r.intensite = s.intensite;
    return r;
}
constexpr sous_nuage::Signe l_orage(const sous_nuage::Signe &s) noexcept {
    sous_nuage::Signe r;
    r.orage = s.orage;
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

constexpr bool mouille(const Frises &f, int b) noexcept {
    return b >= 0 && b < f.nb_blocs && visuel::pluie_visible(f.blocs[b].cent_mm_h);
}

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
        if (b < 0 || !visuel::pluie_visible(f->blocs[b].cent_mm_h)) {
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
        // Le passé du jour : éteint (42 %).
        if (passe_avant_s != 0 && t < passe_avant_s) {
            const Rvb c = rvb(pal.passe);
            for (int y = 0; y < h_tout; ++y) {
                poser(cr, cv, cb, y, c, 108);
            }
        }
    }
};

} // namespace ecran::ciel_frises
