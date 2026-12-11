// Noyau pur : le CIEL DESSINÉ des deux frises de l'accueil B (ADR-0039), sans icône météo. Le ciel est celui de la page « 72 heures »
// (visuel_ciel72_trame.hpp : fond jour ou nuit, étoiles, lueurs, courbe du soleil, trois nappes de nuages, teinte qui descend jusqu'en
// bas) sur un ciel plus long, de minuit à minuit sur quatorze jours, que ce fichier COMPOSE une fois par réponse de Vigie. Les deux frises,
// et la colonne « maintenant », en dessinent chacune une fenêtre sur leur propre axe du temps (`ciel72::Axe`).
//
// Ce que la trame du ciel ne sait pas et qu'ajoute `Supplement`, colonne par colonne : le voile bleu de la pluie sous le nuage, l'horizon,
// l'aire dorée de la lumière (ce qui arrive, plein, sous ce qui arriverait par ciel clair, pointillé) et le passé du jour, éteint.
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
// ciel composé (`Frises`, 15 Ko) vit dans la PSRAM de l'appelant ; `composer` n'a presque rien sur la pile.
#pragma once

#include <cstdint>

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
    std::uint32_t voile_pluie; // le voile sous le nuage qui pleut
    std::uint32_t horizon;     // le trait de l'horizon (l'or du soleil)
    std::uint32_t lumiere;     // l'aire de la lumière, en haut, et son trait
    std::uint32_t lumiere_bas; // l'aire de la lumière, en bas
    std::uint32_t potentiel;   // le pointillé du ciel clair
    std::uint32_t passe;       // le voile du passé du jour
    std::uint32_t nappe_nuit;  // les nappes de nuages la nuit : ardoise (le jour, celles de la page « 72 heures »)
};
inline constexpr Palette kPalette = {
    0x4FA8FF, visuel::kThemeCiel.lueur_soleil, visuel::kThemeCiel.lueur_soleil, 0xFFB03A, 0xFFE3A0, 0x0D131D, 0x7E8CA6};

// Le temps qu'il fait au grain de sa source : [debut_s, fin_s), son intensité de pluie moyenne et ce que l'on dessine sous le nuage. Un
// bloc existe si sa pluie est visible (au moins 0,1 mm/h) OU si son signe n'est pas vide (un brouillard sec, une neige que le code
// annonce sans quantité).
struct Bloc {
    std::int64_t debut_s = 0;
    std::int64_t fin_s = 0;
    int cent_mm_h = 0;       // mm/h × 100 ; visuel::INCONNU_DIX si inconnue
    sous_nuage::Signe signe; // 4 octets, dans le remplissage : sizeof(Bloc) reste 24
};
static_assert(sizeof(Bloc) == 24, "Bloc : 24 octets, le signe tient dans le remplissage");

// Ce que les frises dessinent du temps qu'il fait, heure par heure de `ciel.debut_s` à `ciel.debut_s + 3600 × ciel.nb`.
struct Frises {
    Ciel ciel;
    std::int16_t lumiere_wm2[HEURES] = {}; // la lumière au grain de la source ; visuel::INCONNU si inconnue
    std::int16_t clair_wm2[HEURES] = {};   // le ciel clair au lieu, au milieu de l'heure (0 la nuit)
    std::uint8_t grain[HEURES] = {};       // le grain de la source à cette heure (1, 3, 6 ou GRAIN_JOUR)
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
        f.clair_wm2[i] = static_cast<std::int16_t>(clair);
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
        f.lumiere_wm2[i] = static_cast<std::int16_t>(lum);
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
        if (ouverte && s == courant) {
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

// La lumière et le ciel clair à l'instant `t` (W/m²), de droite en droite entre les milieux des heures ; -1 : inconnue.
struct Lumiere {
    int wm2 = -1;
    int clair = 0;
};
constexpr Lumiere lumiere_a(const Frises &f, std::int64_t t) noexcept {
    const Ciel &c = f.ciel;
    if (c.nb <= 0) {
        return {};
    }
    const std::int64_t u = t - c.debut_s - 1800;
    int i0 = 0, i1 = 0, fr = 0;
    if (u > 0) {
        i0 = static_cast<int>(u / 3600);
        if (i0 >= c.nb - 1) {
            i0 = i1 = c.nb - 1;
        } else {
            i1 = i0 + 1;
            fr = static_cast<int>(u % 3600 * 1000 / 3600);
        }
    }
    Lumiere l;
    l.clair = f.clair_wm2[i0] + (f.clair_wm2[i1] - f.clair_wm2[i0]) * fr / 1000;
    const int a = f.lumiere_wm2[i0];
    const int b = f.lumiere_wm2[i1];
    if (a >= 0 && b >= 0) {
        l.wm2 = a + (b - a) * fr / 1000;
    } else if (a >= 0 && fr < 500) {
        l.wm2 = a;
    } else if (b >= 0 && fr >= 500) {
        l.wm2 = b;
    }
    return l;
}

// Ce que la trame du ciel ajoute dans chaque colonne d'une frise. Les lignes sont celles du tampon (0 : le haut du ciel) ; une hauteur
// nulle n'ajoute rien.
struct Supplement {
    const Frises *f = nullptr;
    Palette pal = kPalette;
    int echelle_pm = 1000;
    int voile_haut = -1; // la ligne où commence le voile de la pluie (le milieu de la nappe basse) ; < 0 : pas de voile
    bool horizon = true; // le trait de l'horizon (sur la première ligne sous le ciel)
    int lumiere_base = 0;     // la ligne de base de l'aire de la lumière
    int lumiere_hauteur = 0;  // sa hauteur au sommet de l'échelle, pixels
    int lumiere_sommet = 300; // le sommet de l'échelle, W/m²
    int secondes_par_px =
        0; // la durée d'une colonne de pixels (la pente du trait de la lumière) ; 0 : trait sans pente
    std::int64_t lumiere_depuis_s = 0; // pas de lumière avant cet instant (le passé du jour)
    std::int64_t passe_avant_s = 0;    // le passé, éteint, avant cet instant (0 : rien)
    bool potentiel = true;             // le pointillé de la lumière par ciel clair

    // L'ordonnée de `wm2` dans l'aire de la lumière, en 256es de pixel.
    constexpr int y_lumiere_q8(int wm2) const noexcept {
        const int part = ciel72::detail::borne(wm2 * 1000 / (lumiere_sommet > 0 ? lumiere_sommet : 1), 0, 1050);
        return lumiere_base * 256 - part * lumiere_hauteur * 256 / 1000;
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
        const int force = 33 + 69 * intensite_pm(f->blocs[b].cent_mm_h) / 1000; // (0,13 + 0,27 k) sur 256
        const Rvb c = rvb(pal.voile_pluie);
        const int n = h_ciel - voile_haut;
        for (int y = voile_haut; y < h_ciel; ++y) {
            const int fr = (2 * (y - voile_haut) + 1) * 500 / n; // 0..1000
            const int a = fr < 350 ? 150 + 850 * fr / 350 : 1000 - 450 * (fr - 350) / 650;
            poser(cr, cv, cb, y, c, a * force / 1000);
        }
    }

    constexpr void apres(int x, std::int64_t t, std::uint8_t *cr, std::uint8_t *cv, std::uint8_t *cb, int h_ciel,
                         int h_tout) const noexcept {
        using namespace ciel72::detail;
        if (f == nullptr) {
            return;
        }
        // L'horizon : un trait d'or à 45 %.
        if (horizon && h_ciel < h_tout) {
            poser(cr, cv, cb, h_ciel, rvb(pal.horizon), 115);
        }
        // La lumière : l'aire dorée (85 % en haut de l'échelle, 25 % sur la base), le trait de ce qui arrive, le pointillé du ciel
        // clair, la base.
        if (lumiere_hauteur > 0 && t >= lumiere_depuis_s) {
            const Lumiere l = lumiere_a(*f, t);
            const int y_base = lumiere_base;
            if (y_base >= 0 && y_base < h_tout) {
                poser(cr, cv, cb, y_base, rvb(pal.lumiere), 64);
            }
            if (l.wm2 > 0) {
                const int yq = y_lumiere_q8(l.wm2);
                const Rvb haut = rvb(pal.lumiere), bas = rvb(pal.lumiere_bas);
                for (int y = yq / 256; y < y_base && y < h_tout; ++y) {
                    if (y < 0) {
                        continue;
                    }
                    const int couvre = borne((y + 1) * 256 - yq, 0, 256); // la part du pixel sous la courbe
                    const int g = borne(
                        (y - (y_base - lumiere_hauteur)) * 256 / (lumiere_hauteur > 0 ? lumiere_hauteur : 1), 0, 256);
                    poser(cr, cv, cb, y, entre(haut, bas, g), (218 - 154 * g / 256) * couvre / 256);
                }
                // le trait, 1,8 pixel : sa coupe verticale mesure l'épaisseur x sqrt(1 + pente^2)
                const Lumiere la = lumiere_a(*f, t - secondes_par_px);
                const Lumiere lb = lumiere_a(*f, t + secondes_par_px);
                const int pente_q8 = la.wm2 >= 0 && lb.wm2 >= 0
                                         ? borne((y_lumiere_q8(lb.wm2) - y_lumiere_q8(la.wm2)) / 2, -4000, 4000)
                                         : 0;
                const int longueur_q8 =
                    static_cast<int>(racine_entiere(static_cast<std::uint32_t>(65536 + pente_q8 * pente_q8)));
                const int demi_q8 = 230 * echelle_pm / 1000 * longueur_q8 / 256;
                for (int y = (yq - demi_q8) / 256 - 1; y <= (yq + demi_q8) / 256 + 1; ++y) {
                    if (y < 0 || y >= h_tout) {
                        continue;
                    }
                    poser(cr, cv, cb, y, rvb(pal.lumiere), borne(demi_q8 + 128 - absolu(y * 256 + 128 - yq), 0, 256));
                }
            }
            // le pointillé du ciel clair : 2 pixels sur 5, à 50 %
            const int pas = 5 * echelle_pm / 1000 > 2 ? 5 * echelle_pm / 1000 : 3;
            if (potentiel && l.clair > 1 && x % pas < (pas * 2 + 2) / 5) {
                const int yq = y_lumiere_q8(l.clair);
                const int demi_q8 = 166 * echelle_pm / 1000;
                for (int y = (yq - demi_q8) / 256 - 1; y <= (yq + demi_q8) / 256 + 1; ++y) {
                    if (y < 0 || y >= h_tout) {
                        continue;
                    }
                    poser(cr, cv, cb, y, rvb(pal.potentiel),
                          borne(demi_q8 + 128 - absolu(y * 256 + 128 - yq), 0, 256) / 2);
                }
            }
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
