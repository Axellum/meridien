// Noyau pur : la réponse de Vigie `GET /v1/point?lat=…&lon=…&compact=false` (vigie_point_requete.hpp) -> la météo du noyau
// (`meteo::Meteo`, ce que l'accueil actuel montre : courant, 24 heures, 7 jours, quarts d'heure de pluie) ET les prévisions riches
// du nouvel accueil (`visuel::Previsions` : 72 heures, 14 jours, séries de 14 jours, pluie proche). C++17 standard, aucun include
// ESP-IDF ; ENTIERS seulement dans la lecture (dixièmes, centièmes). Le calcul du soleil (soleil.hpp) et la table des sinus,
// calculée à la compilation, emploient des `double` hors de la lecture. Décision : ADR-0031 ; mesures : docs/mesures/vigie-meteo.md.
//
// TOLÉRANT SECTION PAR SECTION, comme meteo_riche.hpp : seul le courant (`server_utc`, `current.temp_c`, `current.weather_code`)
// est exigé. Chaque autre section (heures, jours, quarts d'heure, pluie proche, pluie sur 14 jours, ciel sur 14 jours, qualité de
// l'air) absente, illisible ou invraisemblable est VIDÉE et dit pourquoi dans son diagnostic ; les autres restent. Un `null` de
// Vigie est « inconnu » (INCONNU_DIX, INCONNU, PCT_INCONNU), jamais 0 : un 0 est toujours une valeur donnée.
//
// CONVENTIONS DE VIGIE (ADR 0080 de vigie_api, vigie-api f785b5b, en service sur l'instance publique depuis le 09/12/2026 ;
// vérifiées sur les captures réelles du 09/12/2026 à 16:40 UTC, test/host/donnees/vigie_point_*.json) :
//   - `hourly[i].time_utc` est le début d'une heure, quel que soit le service relayé (`weather_provider`) : les valeurs
//     instantanées (température, vent, direction, nuages, `is_day`) sont celles de cet instant, celles de l'heure (pluie,
//     probabilité, rafale, UV, lumière, code du temps) portent sur l'heure [t, t + 1 h). Tout est lu tel quel, rien n'est recalé.
//     La dernière heure d'une réponse peut n'avoir aucune valeur de l'heure (`null`, outre-mer) : elles y restent inconnues.
//     Aucun champ ne dit la convention d'une instance : une Vigie d'avant f785b5b, qui les datait par la fin de l'heure, serait
//     montrée une heure en retard.
//   - `rain_hourly.mm_per_step` suit la convention de `hourly` (ses premières valeurs sont celles de `hourly`), avec le nombre de
//     pas que Vigie donne (335 pour les quatorze jours d'Open-Meteo, qui perdent leur dernière heure) : lu tel quel.
//   - `sky_hourly` : rayonnement de l'heure qui commence à t, nuages à l'instant t : lu tel quel.
//   - `temp_hourly` (vigie-api, 10/12/2026) : température à l'instant t, début de l'heure, comme `hourly` : lue telle quelle. Une
//     Vigie plus ancienne ne la donne pas : la série reste inconnue (diagnostic ChampAbsent) et l'écran fait sans.
//   - `code_hourly` (vigie-api, 10/12/2026) : le code WMO de chaque heure sur 14 jours, mêmes heures et mêmes sources que
//     `temp_hourly` ; chaque pas est le code de l'heure qui commence à son instant (comme `weather_code` d'une heure de `hourly`). Au-delà
//     de +72 h il a le grain des sources (visuel::grain_source_h : 3 h puis 6 h) : les pas voisins se répètent. Une Vigie plus ancienne
//     ne la donne pas : le lecteur prend alors le code de chaque heure de `hourly` (72 h) puis, plus loin, le code du JOUR (`daily`) pour
//     chaque heure de ce jour (`serie_code_source` le dit, `serie_code_horaire_nb` dit jusqu'où le code est celui de l'heure).
//   - `short_term` (vigie-api, AROME-PI de Météo-France, France seulement : `null` ailleurs) : des pas de 15 min, `time_utc` est la FIN
//     du pas (le début est lu une fois en moins) ; chaque pas donne la rafale, le diagnostic de grêle, la visibilité, le genre de
//     précipitation (`precipitation`, texte : none, rain, drizzle, freezing, snow, wet_snow, rain_snow, ice_pellets, snow_pellets,
//     hail, unknown) et le cumul des 15 min (`rain_mm`, peut être `null`). Un genre que cette liste ne connaît pas reste `Inconnu`.
//   - `rain_nowcast.start_utc` est déjà le début du premier pas (radar PIAF : douze intensités de 5 min ; radar des Antilles : six ;
//     sinon quatre cumuls de 15 min d'Open-Meteo dont le premier est déjà écoulé) : lu tel quel, rien n'est retiré.
//   - `daily[i].date` est un jour du calendrier LOCAL du lieu ; `daily[0]` doit être le jour de la réception. Depuis vigie-api#277
//     (13/12/2026), chaque jour donne aussi `wind_deg` (d'où vient le vent, moyenne de ses heures pondérée par la vitesse) et
//     `gust_max` (la plus forte rafale de ses heures), `null` quand moins de 18 heures du jour sont connues.
//   - `moon.passes` (vigie-api#279, 13/12/2026, réponse complète seulement) : les passages de la Lune de la veille à J+15, lever,
//     culmination et coucher en secondes UNIX, part éclairée, côté éclairé vu du lieu (`bright_limb_deg`). Lu dans `Previsions::lune`.
//   - `current` n'a ni instant (c'est `server_utc`), ni nuages, ni `is_day` : les nuages du moment sont ceux de l'heure en cours de
//     `hourly`, le jour ou la nuit vient du calcul du soleil de l'appareil (comme pour MET Norway).
//
// CE QUE VIGIE NE DONNE PAS (inconnu, jamais deviné) : l'humidité heure par heure, la ressentie min et max d'un jour, les rafales
// maximales d'un jour avant vigie-api#277 et le nombre d'heures de pluie d'un jour. Le lever et le coucher du soleil sont calculés ici
// (soleil.hpp). Sans `daily[].wind_deg` (une Vigie plus ancienne), la direction dominante du vent d'un jour est DÉDUITE des heures de
// `hourly` (moyenne des vecteurs vent, pondérée par la vitesse) quand au moins DIRECTION_HEURES_MIN heures de ce jour la donnent ;
// sinon inconnue.
//
// MÉMOIRE : rien de gros sur la pile (la tâche réseau de l'appareil n'a que 12 Ko). Le texte, `Travail`, la `Meteo` et les
// `Previsions` sont fournis par l'appelant (en PSRAM sur l'appareil) et remplis sur place.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "ecran/fuseaux.hpp"
#include "ecran/heure_fr.hpp"
#include "ecran/iso8601.hpp"
#include "ecran/json_mini.hpp"
#include "ecran/meteo_natif_commun.hpp"
#include "ecran/meteo_riche.hpp"
#include "ecran/parcours_json.hpp"
#include "ecran/previsions_repli.hpp"
#include "ecran/soleil.hpp"
#include "ecran/visuel_previsions.hpp"

namespace ecran::vigie_point {

using meteo::Diagnostic;
using meteo::Erreur;

inline constexpr std::size_t HEURES_LUES_MAX = 80; // `hourly` : 72 attendues ; au-delà, ignorées
inline constexpr std::size_t JOURS_LUS_MAX = 16;   // `daily` : 14 attendus ; au-delà, ignorés
inline constexpr int DIRECTION_HEURES_MIN = 12;    // heures connues d'un jour pour en déduire le vent dominant
inline constexpr std::int64_t PAS_HEURE_S = 3600;

// La position et le fuseau de la ville choisie : la réponse ne donne qu'un décalage (`utc_offset_s`), pas les changements d'heure.
// Un nom IANA inconnu de fuseaux.hpp n'est pas un refus : les jours se découpent alors avec ce décalage fixe.
struct Lieu {
    std::int32_t latitude_e5 = 0;
    std::int32_t longitude_e5 = 0;
    std::string_view iana{};
};

// Une heure de `hourly`, telle que Vigie l'écrit. Inconnu : INCONNU_DIX (dixièmes, centièmes) ou -1 (entiers). « cumul » : une
// valeur de l'heure qui commence à t (ADR 0080 de vigie_api), les autres sont celles de l'instant t.
struct HeureLue {
    std::int64_t t = 0;
    std::int16_t temp_dix = meteo::INCONNU_DIX;
    std::int16_t ressentie_dix = meteo::INCONNU_DIX;
    std::int16_t pluie_dix = meteo::INCONNU_DIX;  // cumul
    std::int16_t pluie_cent = meteo::INCONNU_DIX; // le même, en centièmes
    std::int16_t proba_pct = meteo::INCONNU_ENTIER;
    std::int16_t vent_dix = meteo::INCONNU_DIX;
    std::int16_t rafales_dix = meteo::INCONNU_DIX;
    std::int16_t direction_deg = meteo::INCONNU_ENTIER;
    std::int16_t nuages_pct = meteo::INCONNU_ENTIER;
    std::int16_t bas_pct = meteo::INCONNU_ENTIER;
    std::int16_t moyens_pct = meteo::INCONNU_ENTIER;
    std::int16_t hauts_pct = meteo::INCONNU_ENTIER;
    std::int16_t uv_dix = meteo::INCONNU_DIX;         // cumul
    std::int16_t lumiere_wm2 = meteo::INCONNU_ENTIER; // cumul
    std::int16_t code = meteo::INCONNU_ENTIER;
    std::int8_t jour = -1; // `is_day` : 1, 0, -1 inconnu
};

// Un jour de `daily`.
struct JourLu {
    std::int64_t jours = 0; // jours depuis le 1970-01-01 du calendrier local
    std::int16_t code = meteo::INCONNU_ENTIER;
    std::int16_t min_dix = meteo::INCONNU_DIX;
    std::int16_t max_dix = meteo::INCONNU_DIX;
    std::int16_t pluie_dix = meteo::INCONNU_DIX;
    std::int16_t proba_pct = meteo::INCONNU_ENTIER;
    std::int16_t vent_max_dix = meteo::INCONNU_DIX;
    std::int16_t uv_dix = meteo::INCONNU_DIX;
    std::int16_t soleil_min = meteo::INCONNU_ENTIER;
    std::int16_t neige_dix = meteo::INCONNU_DIX;
    std::int16_t vent_deg = meteo::INCONNU_ENTIER;     // `wind_deg` (vigie-api#277) : d'où vient le vent du jour
    std::int16_t rafales_max_dix = meteo::INCONNU_DIX; // `gust_max` (vigie-api#277) : la plus forte rafale du jour
    std::int64_t nuit_basse_s =
        0; // `night_low.time_utc` : l'heure de la basse de la nuit qui finit ce matin-là ; 0 inconnue
    std::int64_t jour_haute_s = 0; // `day_high.time_utc` : l'heure de la haute de sa journée, du lever au coucher
};

// Mémoire de travail de l'analyse (≈ 3,7 Ko) : fournie par l'appelant, jamais sur la pile de l'appareil.
struct Travail {
    std::size_t nb_heures = 0;
    HeureLue heures[HEURES_LUES_MAX] = {};
    std::size_t nb_jours = 0;
    JourLu jours[JOURS_LUS_MAX] = {};
};

// Le résultat : `diag` dit si le courant est utilisable (sinon la `Meteo` et les `Previsions` sont vides) ; chaque autre
// diagnostic dit pourquoi sa section est vide (Aucune : elle est remplie).
struct Lecture {
    Diagnostic diag{};              // base : `server_utc` et `current`
    Diagnostic diag_heures{};       // Meteo : 24 heures
    Diagnostic diag_jours{};        // Meteo : 7 jours
    Diagnostic diag_quarts{};       // Meteo : quarts d'heure de pluie
    Diagnostic diag_frise_heures{}; // Previsions : 72 heures
    Diagnostic diag_frise_jours{};  // Previsions : 14 jours
    Diagnostic diag_proche{};       // Previsions : pluie proche
    Diagnostic diag_pluie_14j{};    // Previsions : série de pluie
    Diagnostic diag_ciel_14j{};     // Previsions : séries de nuages et de lumière
    Diagnostic diag_temp_14j{};     // Previsions : série des températures
    Diagnostic
        diag_code_14j{}; // Previsions : série des codes (`code_hourly`) ; sinon le repli par `hourly` puis `daily` (source)
    Diagnostic diag_aromepi{}; // Previsions : pas de 15 min d'AROME-PI (`short_term`)
    Diagnostic diag_lune{};    // Previsions : passages de la Lune (`moon.passes`)
    Diagnostic diag_air{};     // Previsions : qualité de l'air
    constexpr bool ok() const noexcept { return diag.ok(); }
};

namespace detail {

using meteo::INCONNU_DIX;
using meteo::INCONNU_ENTIER;
using meteo::detail::echec;
using meteo::natif::entier_ou_inconnu;
using meteo::natif::fixe_ou_inconnu;
using meteo::natif::pourcentage_ou_inconnu;
using meteo::natif::signaler;

constexpr bool dans(std::int64_t v, std::int64_t bas, std::int64_t haut) noexcept { return v >= bas && v <= haut; }
constexpr bool dix_ou_inconnu(std::int64_t v, std::int64_t bas, std::int64_t haut) noexcept {
    return v == INCONNU_DIX || dans(v, bas, haut);
}
constexpr bool entier_connu_ou_non(std::int64_t v, std::int64_t bas, std::int64_t haut) noexcept {
    return v == INCONNU_ENTIER || dans(v, bas, haut);
}

// ---- sinus et cosinus au degré près, en dix-millièmes (table calculée à la compilation : la lecture reste en entiers) ----------

struct TableSinus {
    std::int16_t v[91] = {};
};

constexpr TableSinus fabriquer_sinus() noexcept {
    TableSinus t;
    for (int d = 0; d <= 90; ++d) {
        const double s = soleil::detail::sinus(static_cast<double>(d) * soleil::detail::RAD) * 10000.0;
        t.v[d] = static_cast<std::int16_t>(s + 0.5);
    }
    t.v[0] = 0;
    t.v[90] = 10000;
    return t;
}

inline constexpr TableSinus SINUS = fabriquer_sinus();

constexpr std::int64_t sinus_e4(int degres) noexcept {
    int d = degres % 360;
    if (d < 0)
        d += 360;
    if (d <= 90)
        return SINUS.v[d];
    if (d <= 180)
        return SINUS.v[180 - d];
    if (d <= 270)
        return -SINUS.v[d - 180];
    return -SINUS.v[360 - d];
}
constexpr std::int64_t cosinus_e4(int degres) noexcept { return sinus_e4(degres + 90); }

// Direction (0..359) de la somme des vecteurs (vitesse, direction) des heures de [debut, fin), ou INCONNU_ENTIER si moins de
// DIRECTION_HEURES_MIN heures la donnent ou si la somme est nulle. La direction est celle d'où vient le vent, comme chaque heure.
constexpr std::int16_t direction_dominante(const Travail &w, std::int64_t debut, std::int64_t fin) noexcept {
    std::int64_t x = 0;
    std::int64_t y = 0;
    int n = 0;
    for (std::size_t i = 0; i < w.nb_heures; ++i) {
        const HeureLue &h = w.heures[i];
        if (h.t < debut || h.t >= fin || h.direction_deg == INCONNU_ENTIER || h.vent_dix == INCONNU_DIX)
            continue;
        ++n;
        x += h.vent_dix * sinus_e4(h.direction_deg);
        y += h.vent_dix * cosinus_e4(h.direction_deg);
    }
    if (n < DIRECTION_HEURES_MIN || (x == 0 && y == 0))
        return INCONNU_ENTIER;
    // Le degré dont le vecteur unité a le plus grand produit scalaire avec la somme : l'angle de la somme, au degré près.
    int meilleur = 0;
    std::int64_t max = x * sinus_e4(0) + y * cosinus_e4(0);
    for (int d = 1; d < 360; ++d) {
        const std::int64_t p = x * sinus_e4(d) + y * cosinus_e4(d);
        if (p > max) {
            max = p;
            meilleur = d;
        }
    }
    return static_cast<std::int16_t>(meilleur);
}

// ---- lectures ---------------------------------------------------------------------------------------------------------------

// Entier exigé (« 1796806653 », pas « 1796806653.0 ») ; absent, nul ou autre chose : faux, et le diagnostic le dit.
constexpr bool entier_exige(const json::Valeur &v, std::string_view nom, Diagnostic &diag,
                            std::int64_t &sortie) noexcept {
    if (!v.existe() || v.est_nul()) {
        signaler(diag, Erreur::ChampAbsent, nom);
        return false;
    }
    if (v.genre() != json::Genre::Nombre || !v.en_entier(sortie)) {
        signaler(diag, Erreur::MauvaisType, nom);
        return false;
    }
    return true;
}

// `is_day` : vrai, faux, ou nul (inconnu : -1). Autre chose : refusé.
constexpr std::int8_t booleen_ou_inconnu(const json::Valeur &v, std::string_view nom, Diagnostic &diag) noexcept {
    if (!v.existe() || v.est_nul())
        return -1;
    bool b = false;
    if (v.genre() != json::Genre::Booleen || !v.en_booleen(b)) {
        signaler(diag, Erreur::MauvaisType, nom);
        return -1;
    }
    return b ? 1 : 0;
}

// Le bloc lui-même : absent ou nul -> ChampAbsent ; pas du genre attendu -> MauvaisType.
constexpr Diagnostic bloc(const json::Valeur &v, json::Genre genre, std::string_view nom) noexcept {
    if (!v.existe() || v.est_nul())
        return echec(Erreur::ChampAbsent, nom);
    if (v.genre() != genre)
        return echec(Erreur::MauvaisType, nom);
    return Diagnostic{};
}

// « 2026-12-09 » -> jours depuis le 1970-01-01 ; faux si la forme ou la date est fausse.
constexpr bool date_iso(const json::Valeur &v, std::int64_t &jours) noexcept {
    if (v.genre() != json::Genre::Chaine)
        return false;
    const std::string_view b = v.brut();
    if (b.size() != 12 || b[0] != '"' || b[11] != '"')
        return false;
    const std::string_view t = b.substr(1, 10);
    int an = 0, mois = 0, jour = 0;
    if (t[4] != '-' || t[7] != '-' || !iso::detail::chiffres(t, 0, 4, an) || !iso::detail::chiffres(t, 5, 2, mois) ||
        !iso::detail::chiffres(t, 8, 2, jour))
        return false;
    if (mois < 1 || mois > 12 || jour < 1 || jour > heure::detail::jours_du_mois(an, mois))
        return false;
    jours = heure::detail::jours_depuis_epoch(an, mois, jour);
    return true;
}

// Une heure vraisemblable ? (les pourcentages sont déjà bornés à 0..100 à la lecture)
constexpr Diagnostic verifier_heure(const HeureLue &h) noexcept {
    if (!dans(h.t, meteo::detail::INSTANT_MIN, meteo::detail::INSTANT_MAX))
        return echec(Erreur::HorsPlage, "hourly.time_utc");
    if (!dix_ou_inconnu(h.temp_dix, -900, 600))
        return echec(Erreur::HorsPlage, "hourly.temp_c");
    if (!dix_ou_inconnu(h.ressentie_dix, -1200, 800))
        return echec(Erreur::HorsPlage, "hourly.feels_like_c");
    if (!dix_ou_inconnu(h.pluie_dix, 0, 2000) || !dix_ou_inconnu(h.pluie_cent, 0, 20000))
        return echec(Erreur::HorsPlage, "hourly.precipitation_mm");
    if (!dix_ou_inconnu(h.vent_dix, 0, 5000))
        return echec(Erreur::HorsPlage, "hourly.wind_kmh");
    if (!dix_ou_inconnu(h.rafales_dix, 0, 5000))
        return echec(Erreur::HorsPlage, "hourly.wind_gust_kmh");
    if (!entier_connu_ou_non(h.direction_deg, 0, 360))
        return echec(Erreur::HorsPlage, "hourly.wind_deg");
    if (!dix_ou_inconnu(h.uv_dix, 0, 250))
        return echec(Erreur::HorsPlage, "hourly.uv_index");
    if (!entier_connu_ou_non(h.lumiere_wm2, 0, 1500))
        return echec(Erreur::HorsPlage, "hourly.shortwave_wm2");
    if (!entier_connu_ou_non(h.code, 0, 99))
        return echec(Erreur::HorsPlage, "hourly.weather_code");
    return Diagnostic{};
}

// `hourly` -> w.heures. Faux (et `diag` dit pourquoi) si la section n'est pas utilisable : alors w.nb_heures = 0.
constexpr bool lire_heures(const json::Valeur &racine, Travail &w, Diagnostic &diag) noexcept {
    w.nb_heures = 0;
    const json::Valeur tableau = racine.champ("hourly");
    diag = bloc(tableau, json::Genre::Tableau, "hourly");
    if (!diag.ok())
        return false;
    json::Parcours p(tableau);
    json::Valeur e;
    std::size_t n = 0;
    while (n < HEURES_LUES_MAX && p.suivant(e)) {
        if (e.genre() != json::Genre::Objet) {
            diag = echec(Erreur::MauvaisType, "hourly");
            return false;
        }
        HeureLue &h = w.heures[n];
        h = HeureLue{};
        if (!entier_exige(e.champ("time_utc"), "hourly.time_utc", diag, h.t))
            return false;
        if (n > 0 && h.t - w.heures[n - 1].t != PAS_HEURE_S) {
            diag = echec(Erreur::TableauxIncoherents, "hourly.time_utc");
            return false;
        }
        h.temp_dix = fixe_ou_inconnu(e.champ("temp_c"), 1, "hourly.temp_c", diag);
        h.ressentie_dix = fixe_ou_inconnu(e.champ("feels_like_c"), 1, "hourly.feels_like_c", diag);
        const json::Valeur pluie = e.champ("precipitation_mm");
        h.pluie_dix = fixe_ou_inconnu(pluie, 1, "hourly.precipitation_mm", diag);
        h.pluie_cent = fixe_ou_inconnu(pluie, 2, "hourly.precipitation_mm", diag);
        h.proba_pct = pourcentage_ou_inconnu(e.champ("precipitation_probability_pct"),
                                             "hourly.precipitation_probability_pct", diag);
        h.vent_dix = fixe_ou_inconnu(e.champ("wind_kmh"), 1, "hourly.wind_kmh", diag);
        h.rafales_dix = fixe_ou_inconnu(e.champ("wind_gust_kmh"), 1, "hourly.wind_gust_kmh", diag);
        h.direction_deg = entier_ou_inconnu(e.champ("wind_deg"), "hourly.wind_deg", diag);
        h.nuages_pct = pourcentage_ou_inconnu(e.champ("cloud_cover_pct"), "hourly.cloud_cover_pct", diag);
        h.bas_pct = pourcentage_ou_inconnu(e.champ("cloud_low_pct"), "hourly.cloud_low_pct", diag);
        h.moyens_pct = pourcentage_ou_inconnu(e.champ("cloud_mid_pct"), "hourly.cloud_mid_pct", diag);
        h.hauts_pct = pourcentage_ou_inconnu(e.champ("cloud_high_pct"), "hourly.cloud_high_pct", diag);
        h.uv_dix = fixe_ou_inconnu(e.champ("uv_index"), 1, "hourly.uv_index", diag);
        h.lumiere_wm2 = entier_ou_inconnu(e.champ("shortwave_wm2"), "hourly.shortwave_wm2", diag);
        h.code = entier_ou_inconnu(e.champ("weather_code"), "hourly.weather_code", diag);
        h.jour = booleen_ou_inconnu(e.champ("is_day"), "hourly.is_day", diag);
        if (!diag.ok())
            return false;
        diag = verifier_heure(h);
        if (!diag.ok())
            return false;
        ++n;
    }
    if (n == 0) {
        diag = echec(Erreur::ChampAbsent, "hourly");
        return false;
    }
    w.nb_heures = n;
    return true;
}

// L'heure de `night_low` ou de `day_high` (vigie-api, ADR-0142 : une basse par nuit, une haute par jour). Ils ne servent qu'à placer
// une étiquette, dont la température est celle de la courbe à cette heure : absents, nuls ou illisibles, 0, sans refuser la réponse.
constexpr std::int64_t instant_ou_inconnu(const json::Valeur &v) noexcept {
    std::int64_t t = 0;
    if (!v.existe() || v.genre() != json::Genre::Objet)
        return 0;
    const json::Valeur heure = v.champ("time_utc");
    if (!heure.existe() || heure.genre() != json::Genre::Nombre || !heure.en_entier(t) ||
        !dans(t, meteo::detail::INSTANT_MIN, meteo::detail::INSTANT_MAX))
        return 0;
    return t;
}

constexpr Diagnostic verifier_jour(const JourLu &j) noexcept {
    if (!entier_connu_ou_non(j.code, 0, 99))
        return echec(Erreur::HorsPlage, "daily.code");
    if (!dix_ou_inconnu(j.min_dix, -900, 600))
        return echec(Erreur::HorsPlage, "daily.tmin");
    if (!dix_ou_inconnu(j.max_dix, -900, 600))
        return echec(Erreur::HorsPlage, "daily.tmax");
    if (j.min_dix != INCONNU_DIX && j.max_dix != INCONNU_DIX && j.min_dix > j.max_dix)
        return echec(Erreur::HorsPlage, "daily.tmin");
    if (!dix_ou_inconnu(j.pluie_dix, 0, 10000))
        return echec(Erreur::HorsPlage, "daily.rain_mm");
    if (!dix_ou_inconnu(j.vent_max_dix, 0, 5000))
        return echec(Erreur::HorsPlage, "daily.wind_max");
    if (!dix_ou_inconnu(j.uv_dix, 0, 250))
        return echec(Erreur::HorsPlage, "daily.uv_max");
    if (!entier_connu_ou_non(j.soleil_min, 0, 1440))
        return echec(Erreur::HorsPlage, "daily.sunshine_h");
    if (!dix_ou_inconnu(j.neige_dix, 0, 10000))
        return echec(Erreur::HorsPlage, "daily.snowfall_cm");
    if (!entier_connu_ou_non(j.vent_deg, 0, 360))
        return echec(Erreur::HorsPlage, "daily.wind_deg");
    if (!dix_ou_inconnu(j.rafales_max_dix, 0, 5000))
        return echec(Erreur::HorsPlage, "daily.gust_max");
    return Diagnostic{};
}

// `daily` -> w.jours, à partir du jour local `aujourd_hui` (les jours précédents sont sautés ; le premier gardé doit être
// aujourd'hui). Faux (et `diag` dit pourquoi) si la section n'est pas utilisable : alors w.nb_jours = 0.
constexpr bool lire_jours(const json::Valeur &racine, std::int64_t aujourd_hui, Travail &w, Diagnostic &diag) noexcept {
    w.nb_jours = 0;
    const json::Valeur tableau = racine.champ("daily");
    diag = bloc(tableau, json::Genre::Tableau, "daily");
    if (!diag.ok())
        return false;
    json::Parcours p(tableau);
    json::Valeur e;
    std::size_t n = 0;
    while (n < JOURS_LUS_MAX && p.suivant(e)) {
        if (e.genre() != json::Genre::Objet) {
            diag = echec(Erreur::MauvaisType, "daily");
            return false;
        }
        JourLu j{};
        const json::Valeur date = e.champ("date");
        if (!date.existe() || date.est_nul()) {
            diag = echec(Erreur::ChampAbsent, "daily.date");
            return false;
        }
        if (!date_iso(date, j.jours)) {
            diag = echec(Erreur::MauvaisType, "daily.date");
            return false;
        }
        if (j.jours < aujourd_hui)
            continue; // un jour déjà passé (heure de l'appareil) : il n'a rien à montrer
        if (n == 0 ? j.jours != aujourd_hui : j.jours != w.jours[n - 1].jours + 1) {
            diag = echec(Erreur::TableauxIncoherents, "daily.date");
            return false;
        }
        j.code = entier_ou_inconnu(e.champ("code"), "daily.code", diag);
        j.min_dix = fixe_ou_inconnu(e.champ("tmin"), 1, "daily.tmin", diag);
        j.max_dix = fixe_ou_inconnu(e.champ("tmax"), 1, "daily.tmax", diag);
        j.pluie_dix = fixe_ou_inconnu(e.champ("rain_mm"), 1, "daily.rain_mm", diag);
        j.proba_pct = pourcentage_ou_inconnu(e.champ("rain_probability_pct"), "daily.rain_probability_pct", diag);
        j.vent_max_dix = fixe_ou_inconnu(e.champ("wind_max"), 1, "daily.wind_max", diag);
        j.uv_dix = fixe_ou_inconnu(e.champ("uv_max"), 1, "daily.uv_max", diag);
        j.neige_dix = fixe_ou_inconnu(e.champ("snowfall_cm"), 1, "daily.snowfall_cm", diag);
        j.vent_deg = entier_ou_inconnu(e.champ("wind_deg"), "daily.wind_deg", diag);
        j.rafales_max_dix = fixe_ou_inconnu(e.champ("gust_max"), 1, "daily.gust_max", diag);
        // Heures d'ensoleillement -> minutes : lues en dix-millièmes d'heure, puis arrondies à la minute la plus proche.
        std::int64_t e4 = 0;
        switch (meteo::natif::lire_fixe(e.champ("sunshine_h"), 4, e4)) {
        case meteo::natif::Lecture::Absente:
            break;
        case meteo::natif::Lecture::Invalide:
            signaler(diag, Erreur::MauvaisType, "daily.sunshine_h");
            break;
        case meteo::natif::Lecture::Valeur:
            if (e4 < 0 || e4 > 24 * 10000)
                signaler(diag, Erreur::HorsPlage, "daily.sunshine_h");
            else
                j.soleil_min = static_cast<std::int16_t>((e4 * 60 + 5000) / 10000);
            break;
        }
        j.nuit_basse_s = instant_ou_inconnu(e.champ("night_low"));
        j.jour_haute_s = instant_ou_inconnu(e.champ("day_high"));
        if (!diag.ok())
            return false;
        diag = verifier_jour(j);
        if (!diag.ok())
            return false;
        w.jours[n++] = j;
    }
    if (n == 0) {
        diag = echec(Erreur::ChampAbsent, "daily");
        return false;
    }
    w.nb_jours = n;
    return true;
}

// ---- remise à zéro sur place (pas de grosse valeur temporaire sur la pile) -------------------------------------------------

// Les prévisions vides : la même fonction que le repli (previsions_repli.hpp), une seule définition de « rien de connu ».
constexpr void vider(visuel::Previsions &p) noexcept { meteo::vider_previsions(p); }

constexpr void vider(meteo::Meteo &m) noexcept {
    m.releve.nb_jours = 0;
    m.releve.ancienne = false; // l'appareil relit dans la même place : une réponse à jour efface l'âge de la précédente
    m.releve.age_donne = false;
    m.releve.donnees_s = 0;
    m.riche.nb_heures = 0;
    m.riche.nb_jours = 0;
    m.riche.nb_quarts = 0;
}

// ---- sections des prévisions riches --------------------------------------------------------------------------------------

// `storms.hours` -> l'orage d'AROME heure par heure (Previsions::orage_niveau ; la carte Vigie de Home Assistant : `stormByHour`,
// vigie-api#401). Une heure compte si elle a sa fin (`to_utc`, une heure ronde) et son nombre d'éclairs (`lightning_per_100km2`), comme
// sur la carte ; son niveau vient de `level` (possible, likely, strong ; tout autre mot : aucun). Les heures sont rangées depuis la
// première lue : une heure avant elle ou au-delà de PREV_ORAGE_MAX heures est ignorée, une heure absente reste « non couverte » (-1).
// Un bloc absent ou d'une autre forme : aucune heure, l'orage vient du code de l'heure.
constexpr void lire_orage(const json::Valeur &racine, visuel::Previsions &p) noexcept {
    p.nb_orage = 0;
    p.orage_debut_s = 0;
    for (std::int8_t &n : p.orage_niveau)
        n = -1;
    const json::Valeur heures = racine.champ("storms").champ("hours");
    if (heures.genre() != json::Genre::Tableau)
        return;
    json::Parcours pc(heures);
    json::Valeur h;
    bool premiere = true;
    while (pc.suivant(h)) {
        std::int64_t fin = 0;
        double eclairs = 0;
        if (!h.champ("to_utc").en_entier(fin) || !h.champ("lightning_per_100km2").en_double(eclairs) ||
            !dans(fin, meteo::detail::INSTANT_MIN, meteo::detail::INSTANT_MAX) || fin % 3600 != 0)
            continue;
        const std::int64_t debut = fin - 3600;
        if (premiere) {
            p.orage_debut_s = debut;
            premiere = false;
        }
        if (debut < p.orage_debut_s ||
            debut - p.orage_debut_s >= static_cast<std::int64_t>(visuel::PREV_ORAGE_MAX) * 3600)
            continue;
        const int i = static_cast<int>((debut - p.orage_debut_s) / 3600);
        const json::Valeur niveau = h.champ("level");
        p.orage_niveau[i] = niveau.texte_egal("strong")     ? 3
                            : niveau.texte_egal("likely")   ? 2
                            : niveau.texte_egal("possible") ? 1
                                                            : 0;
        if (i + 1 > p.nb_orage)
            p.nb_orage = i + 1;
    }
}

// `rain_nowcast.wet_now` -> la pluie que le radar mesure au lieu (la carte Vigie de Home Assistant : `measuredNow`, ADR 0100 de
// vigie-api). Lue seulement si `wet_now_source` vaut « radar », `wet_now` est un booléen et `radar_utc` une date lisible ; sinon
// aucune mesure (-1), sans faire échouer la lecture. Le débit : `radar_mm_h` s'il n'est pas nul, sinon `radar_near_mm_h`.
constexpr void lire_mesure(const json::Valeur &racine, visuel::Previsions &p) noexcept {
    p.pluie_mesuree = -1;
    p.radar_s = 0;
    p.radar_cent_mm_h = visuel::INCONNU_DIX;
    const json::Valeur b = racine.champ("rain_nowcast");
    bool mouille = false;
    std::int64_t image = 0;
    if (!b.champ("wet_now_source").texte_egal("radar") || !b.champ("wet_now").en_booleen(mouille) ||
        !b.champ("radar_utc").en_entier(image) || !dans(image, meteo::detail::INSTANT_MIN, meteo::detail::INSTANT_MAX))
        return;
    p.pluie_mesuree = mouille ? 1 : 0;
    p.radar_s = image;
    double ici = 0;
    double pres = 0;
    const bool ici_lu = b.champ("radar_mm_h").en_double(ici) && ici >= 0 && ici <= 300;
    const bool pres_lu = b.champ("radar_near_mm_h").en_double(pres) && pres >= 0 && pres <= 300;
    if (ici_lu && (ici > 0 || !pres_lu))
        p.radar_cent_mm_h = static_cast<int>(ici * 100 + 0.5);
    else if (pres_lu)
        p.radar_cent_mm_h = static_cast<int>(pres * 100 + 0.5);
}

// `weather_attribution` -> l'année du crédit d'EUMETSAT, que Vigie n'écrit que si une image de Meteosat a servi aux nuages de cette
// réponse (vigie-api ADR 0134) : « Contains modified EUMETSAT Meteosat Cloud Mask 2026 ». Sans année lisible : 0, aucun crédit deviné.
constexpr void lire_nuages_satellite(const json::Valeur &racine, visuel::Previsions &p) noexcept {
    p.nuages_satellite_an = 0;
    constexpr std::string_view MENTION = "EUMETSAT Meteosat Cloud Mask ";
    const json::Valeur credit = racine.champ("weather_attribution");
    if (credit.genre() != json::Genre::Chaine)
        return;
    const std::string_view texte = credit.brut(); // la mention est en ASCII : rien à décoder
    const std::size_t debut = texte.find(MENTION);
    if (debut == std::string_view::npos)
        return;
    const std::string_view chiffres = texte.substr(debut + MENTION.size(), 4);
    int an = 0;
    for (const char c : chiffres) {
        if (c < '0' || c > '9')
            return;
        an = an * 10 + (c - '0');
    }
    if (an >= 2020 && an <= 2199)
        p.nuages_satellite_an = static_cast<std::int16_t>(an);
}

// `measured_fog` -> le brouillard qu'une station du sol proche mesure (ADR-0053 ; vigie-api ADR 0123). Lu seulement si `status` vaut
// « fog », avec la position de la station, l'heure de la mesure et l'âge jusqu'auquel elle se dit (`max_age_minutes`, 2 h au plus) ;
// tout autre état, un champ absent ou faux : aucun brouillard mesuré, sans faire échouer la lecture. `distance_km` n'est pas lue : elle
// part du nœud de la grille demandé, pas du lieu (ADR-0047) ; l'écran la recalcule (frises::brouillard_de).
constexpr void lire_brouillard(const json::Valeur &racine, visuel::Previsions &p) noexcept {
    p.brouillard_s = 0;
    p.brouillard_lat_e5 = 0;
    p.brouillard_lon_e5 = 0;
    p.brouillard_valable_s = 0;
    const json::Valeur b = racine.champ("measured_fog");
    std::int64_t mesure = 0;
    std::int64_t age_max_min = 0;
    double lat = 0;
    double lon = 0;
    if (!b.champ("status").texte_egal("fog") || !b.champ("measured_utc").en_entier(mesure) ||
        !dans(mesure, meteo::detail::INSTANT_MIN, meteo::detail::INSTANT_MAX) ||
        !b.champ("max_age_minutes").en_entier(age_max_min) || !dans(age_max_min, 1, 120) ||
        !b.champ("station_lat").en_double(lat) || !(lat >= -90 && lat <= 90) ||
        !b.champ("station_lon").en_double(lon) || !(lon >= -180 && lon <= 180))
        return;
    p.brouillard_s = mesure;
    p.brouillard_lat_e5 = static_cast<std::int32_t>(lat * 1e5 + (lat < 0 ? -0.5 : 0.5));
    p.brouillard_lon_e5 = static_cast<std::int32_t>(lon * 1e5 + (lon < 0 ? -0.5 : 0.5));
    p.brouillard_valable_s = static_cast<std::int32_t>(age_max_min * 60);
}

// `rain_nowcast` -> la pluie proche des prévisions (intensités) ET les quarts d'heure de l'écran actuel (cumuls de 15 min).
constexpr void lire_proche(const json::Valeur &racine, meteo::Riche &q, visuel::Previsions &p, Diagnostic &diag_quarts,
                           Diagnostic &diag_proche) noexcept {
    const json::Valeur b = racine.champ("rain_nowcast");
    diag_proche = bloc(b, json::Genre::Objet, "rain_nowcast");
    std::int64_t debut = 0;
    if (diag_proche.ok() && entier_exige(b.champ("start_utc"), "rain_nowcast.start_utc", diag_proche, debut) &&
        !dans(debut, meteo::detail::INSTANT_MIN, meteo::detail::INSTANT_MAX))
        diag_proche = echec(Erreur::HorsPlage, "rain_nowcast.start_utc");
    diag_quarts = diag_proche;
    if (!diag_proche.ok())
        return;
    const json::Valeur cumuls = b.champ("mm_per_step");
    const json::Valeur intensites = b.champ("rate_5m_mm_h");
    std::int64_t intervalle_min = 0;
    Diagnostic diag_intervalle{};
    const bool intervalle_lu =
        entier_exige(b.champ("interval_minutes"), "rain_nowcast.interval_minutes", diag_intervalle, intervalle_min);

    // -- les quarts d'heure de l'écran actuel : des cumuls de 15 min (quatre, deux aux Antilles), tous connus --
    diag_quarts = diag_intervalle;
    if (diag_quarts.ok() && intervalle_min != 15)
        diag_quarts = echec(Erreur::HorsPlage, "rain_nowcast.interval_minutes");
    if (diag_quarts.ok())
        diag_quarts = bloc(cumuls, json::Genre::Tableau, "rain_nowcast.mm_per_step");
    if (diag_quarts.ok()) {
        json::Parcours pc(cumuls);
        json::Valeur v;
        std::size_t n = 0;
        while (n < static_cast<std::size_t>(meteo::QUARTS_MAX) && pc.suivant(v)) {
            const std::int16_t d = fixe_ou_inconnu(v, 1, "rain_nowcast.mm_per_step", diag_quarts);
            if (diag_quarts.ok() && d == INCONNU_DIX)
                diag_quarts = echec(Erreur::ChampAbsent, "rain_nowcast.mm_per_step");
            if (!diag_quarts.ok())
                break;
            q.quarts_dixiemes[n++] = d;
        }
        if (diag_quarts.ok() && n == 0)
            diag_quarts = echec(Erreur::ChampAbsent, "rain_nowcast.mm_per_step");
        if (diag_quarts.ok()) {
            q.nb_quarts = static_cast<std::uint8_t>(n);
            q.quarts_debut_s = debut;
            diag_quarts = meteo::detail::verifier_quarts_riche(q);
        }
        if (!diag_quarts.ok())
            q.nb_quarts = 0;
    }

    // -- la pluie proche des prévisions : des intensités en mm/h × 100 (radar : pas de 5 min ; sinon cumul × 60 / pas) --
    const bool radar = intensites.existe() && !intensites.est_nul();
    const json::Valeur serie = radar ? intensites : cumuls;
    const std::string_view nom = radar ? "rain_nowcast.rate_5m_mm_h" : "rain_nowcast.mm_per_step";
    std::int64_t facteur = 1;
    int pas_s = 300;
    if (!radar) {
        if (!intervalle_lu) {
            diag_proche = diag_intervalle;
            return;
        }
        if (intervalle_min < 1 || intervalle_min > 60 || 60 % intervalle_min != 0) {
            diag_proche = echec(Erreur::HorsPlage, "rain_nowcast.interval_minutes");
            return;
        }
        facteur = 60 / intervalle_min; // un cumul de 15 min × 4 = une intensité
        pas_s = static_cast<int>(intervalle_min * 60);
    }
    diag_proche = bloc(serie, json::Genre::Tableau, nom);
    if (!diag_proche.ok())
        return;
    json::Parcours pc(serie);
    json::Valeur v;
    int n = 0;
    while (n < visuel::PREV_PROCHE_MAX && pc.suivant(v)) {
        std::int64_t e4 = 0;
        std::int16_t cent = static_cast<std::int16_t>(visuel::INCONNU_DIX);
        switch (meteo::natif::lire_fixe(v, 4, e4)) {
        case meteo::natif::Lecture::Absente:
            break;
        case meteo::natif::Lecture::Invalide:
            diag_proche = echec(Erreur::MauvaisType, nom);
            break;
        case meteo::natif::Lecture::Valeur: {
            const std::int64_t c = (e4 * facteur + 50) / 100; // dix-millièmes de mm (ou de mm/h) -> centièmes de mm/h
            if (e4 < 0 || c > 30000)
                diag_proche = echec(Erreur::HorsPlage, nom);
            else
                cent = static_cast<std::int16_t>(c);
            break;
        }
        }
        if (!diag_proche.ok())
            break;
        p.proche_cent_mm_h[n++] = cent;
    }
    if (diag_proche.ok() && n == 0)
        diag_proche = echec(Erreur::ChampAbsent, nom);
    if (!diag_proche.ok()) {
        for (std::int16_t &c : p.proche_cent_mm_h)
            c = static_cast<std::int16_t>(visuel::INCONNU_DIX);
        return;
    }
    p.nb_proche = n;
    p.proche_debut_s = debut;
    p.proche_pas_s = pas_s;
    p.proche_source = radar ? visuel::SourcePluieProche::Radar : visuel::SourcePluieProche::Modele;
}

// `rain_hourly` -> serie_pluie_cent_mm : la valeur k de la réponse est l'heure k de la série, qui commence à `start_utc` (rien
// n'est recalé). Rend le nombre d'heures remplies, autant que Vigie en donne (0 : section refusée).
constexpr int lire_pluie_14j(const json::Valeur &racine, visuel::Previsions &p, Diagnostic &diag) noexcept {
    const json::Valeur b = racine.champ("rain_hourly");
    diag = bloc(b, json::Genre::Objet, "rain_hourly");
    if (!diag.ok())
        return 0;
    std::int64_t debut = 0;
    std::int64_t intervalle = 0;
    if (!entier_exige(b.champ("start_utc"), "rain_hourly.start_utc", diag, debut) ||
        !entier_exige(b.champ("interval_minutes"), "rain_hourly.interval_minutes", diag, intervalle))
        return 0;
    if (!dans(debut, meteo::detail::INSTANT_MIN, meteo::detail::INSTANT_MAX)) {
        diag = echec(Erreur::HorsPlage, "rain_hourly.start_utc");
        return 0;
    }
    if (intervalle != 60) {
        diag = echec(Erreur::HorsPlage, "rain_hourly.interval_minutes");
        return 0;
    }
    const json::Valeur valeurs = b.champ("mm_per_step");
    diag = bloc(valeurs, json::Genre::Tableau, "rain_hourly.mm_per_step");
    if (!diag.ok())
        return 0;
    json::Parcours pc(valeurs);
    json::Valeur v;
    int k = 0;
    while (k < visuel::PREV_SERIE_MAX && pc.suivant(v)) {
        const std::int16_t c = fixe_ou_inconnu(v, 2, "rain_hourly.mm_per_step", diag);
        if (!diag.ok())
            break;
        if (c != INCONNU_DIX && !dans(c, 0, 20000)) {
            diag = echec(Erreur::HorsPlage, "rain_hourly.mm_per_step");
            break;
        }
        p.serie_pluie_cent_mm[k] = c;
        ++k;
    }
    if (diag.ok() && k == 0)
        diag = echec(Erreur::ChampAbsent, "rain_hourly.mm_per_step");
    if (!diag.ok()) {
        for (std::int16_t &c : p.serie_pluie_cent_mm)
            c = static_cast<std::int16_t>(visuel::INCONNU_DIX);
        return 0;
    }
    p.serie_debut_s = debut;
    return k;
}

// `sky_hourly` -> les séries de nuages et de lumière, placées sur `p.serie_debut_s` (posé par la pluie, sinon ici). Rend le
// nombre d'heures de la série qu'elle atteint (0 : section refusée).
constexpr int lire_ciel_14j(const json::Valeur &racine, bool debut_pose, visuel::Previsions &p,
                            Diagnostic &diag) noexcept {
    const json::Valeur b = racine.champ("sky_hourly");
    diag = bloc(b, json::Genre::Objet, "sky_hourly");
    if (!diag.ok())
        return 0;
    std::int64_t debut = 0;
    std::int64_t intervalle = 0;
    if (!entier_exige(b.champ("start_utc"), "sky_hourly.start_utc", diag, debut) ||
        !entier_exige(b.champ("interval_minutes"), "sky_hourly.interval_minutes", diag, intervalle))
        return 0;
    if (!dans(debut, meteo::detail::INSTANT_MIN, meteo::detail::INSTANT_MAX)) {
        diag = echec(Erreur::HorsPlage, "sky_hourly.start_utc");
        return 0;
    }
    if (intervalle != 60) {
        diag = echec(Erreur::HorsPlage, "sky_hourly.interval_minutes");
        return 0;
    }
    if (debut_pose && (debut - p.serie_debut_s) % PAS_HEURE_S != 0) {
        diag = echec(Erreur::TableauxIncoherents, "sky_hourly.start_utc");
        return 0;
    }
    const json::Valeur bas = b.champ("cloud_low_pct");
    const json::Valeur moyens = b.champ("cloud_mid_pct");
    const json::Valeur hauts = b.champ("cloud_high_pct");
    const json::Valeur lumiere = b.champ("shortwave_wm2");
    diag = bloc(bas, json::Genre::Tableau, "sky_hourly.cloud_low_pct");
    if (diag.ok())
        diag = bloc(moyens, json::Genre::Tableau, "sky_hourly.cloud_mid_pct");
    if (diag.ok())
        diag = bloc(hauts, json::Genre::Tableau, "sky_hourly.cloud_high_pct");
    if (diag.ok())
        diag = bloc(lumiere, json::Genre::Tableau, "sky_hourly.shortwave_wm2");
    if (!diag.ok())
        return 0;
    const std::size_t n = bas.taille();
    if (moyens.taille() != n || hauts.taille() != n || lumiere.taille() != n) {
        diag = echec(Erreur::TableauxIncoherents, "sky_hourly");
        return 0;
    }
    if (n == 0) {
        diag = echec(Erreur::ChampAbsent, "sky_hourly");
        return 0;
    }
    const std::int64_t origine = debut_pose ? p.serie_debut_s : debut;
    const std::int64_t decalage = (debut - origine) / PAS_HEURE_S; // rang de la série de la première valeur
    json::Parcours pb(bas), pm(moyens), ph(hauts), pl(lumiere);
    json::Valeur vb, vm, vh, vl;
    int fin = 0;
    for (std::int64_t k = 0; pb.suivant(vb) && pm.suivant(vm) && ph.suivant(vh) && pl.suivant(vl); ++k) {
        const std::int16_t cb = pourcentage_ou_inconnu(vb, "sky_hourly.cloud_low_pct", diag);
        const std::int16_t cm = pourcentage_ou_inconnu(vm, "sky_hourly.cloud_mid_pct", diag);
        const std::int16_t ch = pourcentage_ou_inconnu(vh, "sky_hourly.cloud_high_pct", diag);
        const std::int16_t l = entier_ou_inconnu(vl, "sky_hourly.shortwave_wm2", diag);
        if (diag.ok() && !entier_connu_ou_non(l, 0, 1500))
            diag = echec(Erreur::HorsPlage, "sky_hourly.shortwave_wm2");
        if (!diag.ok())
            break;
        const std::int64_t i = decalage + k;
        if (i < 0)
            continue;
        if (i >= visuel::PREV_SERIE_MAX)
            break;
        const auto octet = [](std::int16_t pct) {
            return pct == INCONNU_ENTIER ? visuel::PCT_INCONNU : static_cast<std::uint8_t>(pct);
        };
        p.serie_nuages_bas_pct[i] = octet(cb);
        p.serie_nuages_moyens_pct[i] = octet(cm);
        p.serie_nuages_hauts_pct[i] = octet(ch);
        p.serie_lumiere_wm2[i] = l;
        fin = static_cast<int>(i) + 1;
    }
    if (diag.ok() && fin == 0)
        diag = echec(Erreur::TableauxIncoherents, "sky_hourly.start_utc");
    if (!diag.ok()) {
        for (int i = 0; i < visuel::PREV_SERIE_MAX; ++i) {
            p.serie_nuages_bas_pct[i] = visuel::PCT_INCONNU;
            p.serie_nuages_moyens_pct[i] = visuel::PCT_INCONNU;
            p.serie_nuages_hauts_pct[i] = visuel::PCT_INCONNU;
            p.serie_lumiere_wm2[i] = static_cast<std::int16_t>(visuel::INCONNU);
        }
        return 0;
    }
    if (!debut_pose)
        p.serie_debut_s = debut;
    return fin;
}

// `temp_hourly` -> serie_temp_dix, placée sur `p.serie_debut_s` (posé par la pluie ou le ciel, sinon ici), comme le ciel. Rend
// le nombre d'heures de la série qu'elle atteint (0 : section refusée, la série reste inconnue).
constexpr int lire_temp_14j(const json::Valeur &racine, bool debut_pose, visuel::Previsions &p,
                            Diagnostic &diag) noexcept {
    const json::Valeur b = racine.champ("temp_hourly");
    diag = bloc(b, json::Genre::Objet, "temp_hourly");
    if (!diag.ok())
        return 0;
    std::int64_t debut = 0;
    std::int64_t intervalle = 0;
    if (!entier_exige(b.champ("start_utc"), "temp_hourly.start_utc", diag, debut) ||
        !entier_exige(b.champ("interval_minutes"), "temp_hourly.interval_minutes", diag, intervalle))
        return 0;
    if (!dans(debut, meteo::detail::INSTANT_MIN, meteo::detail::INSTANT_MAX)) {
        diag = echec(Erreur::HorsPlage, "temp_hourly.start_utc");
        return 0;
    }
    if (intervalle != 60) {
        diag = echec(Erreur::HorsPlage, "temp_hourly.interval_minutes");
        return 0;
    }
    if (debut_pose && (debut - p.serie_debut_s) % PAS_HEURE_S != 0) {
        diag = echec(Erreur::TableauxIncoherents, "temp_hourly.start_utc");
        return 0;
    }
    const json::Valeur valeurs = b.champ("temp_c");
    diag = bloc(valeurs, json::Genre::Tableau, "temp_hourly.temp_c");
    if (!diag.ok())
        return 0;
    const std::int64_t origine = debut_pose ? p.serie_debut_s : debut;
    const std::int64_t decalage = (debut - origine) / PAS_HEURE_S; // rang de la série de la première valeur
    json::Parcours pc(valeurs);
    json::Valeur v;
    int fin = 0;
    bool une_connue = false;
    for (std::int64_t k = 0; pc.suivant(v); ++k) {
        const std::int16_t t = fixe_ou_inconnu(v, 1, "temp_hourly.temp_c", diag);
        if (diag.ok() && t != INCONNU_DIX && !dans(t, -900, 600))
            diag = echec(Erreur::HorsPlage, "temp_hourly.temp_c");
        if (!diag.ok())
            break;
        const std::int64_t i = decalage + k;
        if (i < 0)
            continue;
        if (i >= visuel::PREV_SERIE_MAX)
            break;
        p.serie_temp_dix[i] = t;
        une_connue = une_connue || t != INCONNU_DIX;
        fin = static_cast<int>(i) + 1;
    }
    if (diag.ok() && !une_connue)
        diag = echec(fin == 0 ? Erreur::TableauxIncoherents : Erreur::ChampAbsent,
                     fin == 0 ? "temp_hourly.start_utc" : "temp_hourly.temp_c");
    if (!diag.ok()) {
        for (std::int16_t &t : p.serie_temp_dix)
            t = static_cast<std::int16_t>(visuel::INCONNU_DIX);
        return 0;
    }
    if (!debut_pose)
        p.serie_debut_s = debut;
    return fin;
}

// `code_hourly` -> serie_code, placée sur `p.serie_debut_s` (posé par la pluie, le ciel ou la température), sinon sur son propre début
// (`p.serie_code_debut_s`). Ne touche ni `nb_serie` ni `serie_debut_s` : un code ne rend pas les autres séries plus longues. Rend le
// nombre d'heures de la série qu'elle atteint (0 : section refusée, la série reste inconnue).
constexpr int lire_code_14j(const json::Valeur &racine, bool debut_pose, visuel::Previsions &p,
                            Diagnostic &diag) noexcept {
    const json::Valeur b = racine.champ("code_hourly");
    diag = bloc(b, json::Genre::Objet, "code_hourly");
    if (!diag.ok())
        return 0;
    std::int64_t debut = 0;
    std::int64_t intervalle = 0;
    if (!entier_exige(b.champ("start_utc"), "code_hourly.start_utc", diag, debut) ||
        !entier_exige(b.champ("interval_minutes"), "code_hourly.interval_minutes", diag, intervalle))
        return 0;
    if (!dans(debut, meteo::detail::INSTANT_MIN, meteo::detail::INSTANT_MAX)) {
        diag = echec(Erreur::HorsPlage, "code_hourly.start_utc");
        return 0;
    }
    if (intervalle != 60) {
        diag = echec(Erreur::HorsPlage, "code_hourly.interval_minutes");
        return 0;
    }
    if (debut_pose && (debut - p.serie_debut_s) % PAS_HEURE_S != 0) {
        diag = echec(Erreur::TableauxIncoherents, "code_hourly.start_utc");
        return 0;
    }
    const json::Valeur valeurs = b.champ("code");
    diag = bloc(valeurs, json::Genre::Tableau, "code_hourly.code");
    if (!diag.ok())
        return 0;
    const std::int64_t origine = debut_pose ? p.serie_debut_s : debut;
    const std::int64_t decalage = (debut - origine) / PAS_HEURE_S; // rang de la série de la première valeur
    json::Parcours pc(valeurs);
    json::Valeur v;
    int fin = 0;    // une après la dernière heure dont le code est connu (une fin de tableau nulle ne compte pas)
    int posees = 0; // valeurs posées dans la série, nulles comprises
    bool un_connu = false;
    for (std::int64_t k = 0; pc.suivant(v); ++k) {
        const std::int16_t c = entier_ou_inconnu(v, "code_hourly.code", diag);
        if (diag.ok() && c != INCONNU_ENTIER && c > 99) // un code WMO va de 0 à 99
            diag = echec(Erreur::HorsPlage, "code_hourly.code");
        if (!diag.ok())
            break;
        const std::int64_t i = decalage + k;
        if (i < 0)
            continue;
        if (i >= visuel::PREV_SERIE_MAX)
            break;
        p.serie_code[i] = c == INCONNU_ENTIER ? visuel::CODE_INCONNU : static_cast<std::uint8_t>(c);
        un_connu = un_connu || c != INCONNU_ENTIER;
        ++posees;
        if (c != INCONNU_ENTIER)
            fin = static_cast<int>(i) + 1;
    }
    if (diag.ok() && !un_connu)
        diag = echec(posees == 0 ? Erreur::TableauxIncoherents : Erreur::ChampAbsent,
                     posees == 0 ? "code_hourly.start_utc" : "code_hourly.code");
    if (!diag.ok()) {
        for (std::uint8_t &c : p.serie_code)
            c = visuel::CODE_INCONNU;
        return 0;
    }
    p.serie_code_debut_s = origine;
    return fin;
}

// Le genre de précipitation d'AROME-PI, tel que Vigie l'écrit. Une valeur que la liste ne connaît pas : `Inconnu`, jamais devinée.
constexpr visuel::GenreAromePi genre_aromepi(const json::Valeur &v) noexcept {
    using G = visuel::GenreAromePi;
    if (v.genre() != json::Genre::Chaine)
        return G::Inconnu;
    constexpr struct {
        std::string_view nom;
        G genre;
    } TABLE[] = {{"none", G::Aucun},
                 {"rain", G::Pluie},
                 {"drizzle", G::Bruine},
                 {"freezing", G::Verglacante},
                 {"snow", G::Neige},
                 {"wet_snow", G::NeigeFondue},
                 {"rain_snow", G::PluieNeige},
                 {"ice_pellets", G::GlaceGranules},
                 {"snow_pellets", G::NeigeRoulee},
                 {"hail", G::Grele}};
    for (const auto &e : TABLE)
        if (v.texte_egal(e.nom))
            return e.genre;
    return G::Inconnu;
}

// `short_term` -> les pas de 15 min d'AROME-PI. `null` (hors de France, ou Vigie sans passerelle) : ChampAbsent. Les pas se suivent de
// 900 s sans trou, sinon la section est refusée (on ne décale pas un pas à la place d'un autre). Au plus PREV_AROMEPI_MAX pas.
constexpr void lire_aromepi(const json::Valeur &racine, visuel::Previsions &p, Diagnostic &diag) noexcept {
    const json::Valeur b = racine.champ("short_term");
    diag = bloc(b, json::Genre::Objet, "short_term");
    if (!diag.ok())
        return;
    std::int64_t intervalle = 0;
    if (!entier_exige(b.champ("interval_minutes"), "short_term.interval_minutes", diag, intervalle))
        return;
    if (intervalle != 15) {
        diag = echec(Erreur::HorsPlage, "short_term.interval_minutes");
        return;
    }
    const json::Valeur pas = b.champ("steps");
    diag = bloc(pas, json::Genre::Tableau, "short_term.steps");
    if (!diag.ok())
        return;
    json::Parcours pc(pas);
    json::Valeur e;
    int n = 0;
    std::int64_t premiere_fin = 0;
    std::int64_t fin_precedente = 0;
    while (n < visuel::PREV_AROMEPI_MAX && pc.suivant(e)) {
        if (e.genre() != json::Genre::Objet) {
            diag = echec(Erreur::MauvaisType, "short_term.steps");
            break;
        }
        std::int64_t fin = 0;
        if (!entier_exige(e.champ("time_utc"), "short_term.steps.time_utc", diag, fin))
            break;
        if (!dans(fin, meteo::detail::INSTANT_MIN, meteo::detail::INSTANT_MAX)) {
            diag = echec(Erreur::HorsPlage, "short_term.steps.time_utc");
            break;
        }
        if (n > 0 && fin != fin_precedente + 900) {
            diag = echec(Erreur::TableauxIncoherents, "short_term.steps.time_utc");
            break;
        }
        visuel::PasAromePi &q = p.aromepi[n];
        const std::int16_t rafales =
            entier_ou_inconnu(e.champ("wind_gust_kmh"), "short_term.steps.wind_gust_kmh", diag);
        const std::int16_t grele = fixe_ou_inconnu(e.champ("hail_kg_m2"), 1, "short_term.steps.hail_kg_m2", diag);
        const std::int16_t pluie = fixe_ou_inconnu(e.champ("rain_mm"), 2, "short_term.steps.rain_mm", diag);
        std::int64_t visibilite = 0;
        const meteo::natif::Lecture lue = meteo::natif::lire_fixe(e.champ("visibility_m"), 0, visibilite);
        if (diag.ok() && lue == meteo::natif::Lecture::Invalide)
            diag = echec(Erreur::MauvaisType, "short_term.steps.visibility_m");
        if (diag.ok() && (rafales > 400 || !dix_ou_inconnu(grele, 0, 10000) || !dix_ou_inconnu(pluie, 0, 50000) ||
                          (lue == meteo::natif::Lecture::Valeur && !dans(visibilite, 0, 100000))))
            diag = echec(Erreur::HorsPlage, "short_term.steps");
        if (!diag.ok())
            break;
        q.rafales_kmh = rafales;
        q.grele_dix_kg_m2 = grele;
        q.pluie_cent_mm = pluie;
        q.visibilite_m = lue == meteo::natif::Lecture::Valeur ? static_cast<int>(visibilite) : visuel::INCONNU;
        q.genre = genre_aromepi(e.champ("precipitation"));
        if (n == 0)
            premiere_fin = fin;
        fin_precedente = fin;
        ++n;
    }
    if (diag.ok() && n == 0)
        diag = echec(Erreur::ChampAbsent, "short_term.steps");
    if (!diag.ok()) {
        for (visuel::PasAromePi &q : p.aromepi)
            q = visuel::PasAromePi{};
        return;
    }
    p.nb_aromepi = n;
    p.aromepi_debut_s = premiere_fin - 900;
    p.aromepi_pas_s = 900;
}

// Un instant d'un passage de la Lune : un entier de la plage des instants, ou nul (une Lune qui ne se lève ou ne se couche pas dans
// les 0,7 jour qui entourent sa culmination, au-delà des cercles polaires) : 0. Autre chose : refusé.
constexpr std::int64_t instant_ou_nul(const json::Valeur &v, std::string_view nom, Diagnostic &diag) noexcept {
    if (!v.existe() || v.est_nul())
        return 0;
    std::int64_t t = 0;
    if (v.genre() != json::Genre::Nombre || !v.en_entier(t)) {
        signaler(diag, Erreur::MauvaisType, nom);
        return 0;
    }
    if (!dans(t, meteo::detail::INSTANT_MIN, meteo::detail::INSTANT_MAX)) {
        signaler(diag, Erreur::HorsPlage, nom);
        return 0;
    }
    return t;
}

// `moon.passes` -> p.lune (vigie-api#279, dans la réponse complète seulement : `compact=false`, celle que lit l'écran). Un passage sans
// lever ou sans coucher est sauté (rien à dessiner, comme la carte de Home Assistant) ; une valeur mal formée vide la section (les
// autres restent lues). Le côté éclairé absent (une Vigie qui ne le donnerait pas) : celui d'une Lune croissante ou décroissante vue de
// l'hémisphère du lieu (à droite pour une croissante au nord, à gauche au sud).
constexpr void lire_lune(const json::Valeur &racine, const Lieu &lieu, visuel::Previsions &p,
                         Diagnostic &diag) noexcept {
    p.nb_lune = 0;
    const json::Valeur b = racine.champ("moon");
    diag = bloc(b, json::Genre::Objet, "moon");
    if (!diag.ok())
        return;
    const json::Valeur passages = b.champ("passes");
    diag = bloc(passages, json::Genre::Tableau, "moon.passes");
    if (!diag.ok())
        return;
    json::Parcours pc(passages);
    json::Valeur e;
    int n = 0;
    while (n < visuel::PREV_LUNE_MAX && pc.suivant(e)) {
        if (e.genre() != json::Genre::Objet) {
            diag = echec(Erreur::MauvaisType, "moon.passes");
            break;
        }
        visuel::PassageLune l{};
        std::int64_t culmination = 0;
        if (!entier_exige(e.champ("transit_utc"), "moon.passes.transit_utc", diag, culmination))
            break;
        if (!dans(culmination, meteo::detail::INSTANT_MIN, meteo::detail::INSTANT_MAX)) {
            diag = echec(Erreur::HorsPlage, "moon.passes.transit_utc");
            break;
        }
        l.culmination_s = culmination;
        l.lever_s = instant_ou_nul(e.champ("rise_utc"), "moon.passes.rise_utc", diag);
        l.coucher_s = instant_ou_nul(e.champ("set_utc"), "moon.passes.set_utc", diag);
        l.hauteur_dix_deg = fixe_ou_inconnu(e.champ("altitude_deg"), 1, "moon.passes.altitude_deg", diag);
        const std::int16_t eclairee = fixe_ou_inconnu(e.champ("illuminated"), 3, "moon.passes.illuminated", diag);
        const std::int16_t limbe = entier_ou_inconnu(e.champ("bright_limb_deg"), "moon.passes.bright_limb_deg", diag);
        const std::int8_t croissante = booleen_ou_inconnu(e.champ("waxing"), "moon.passes.waxing", diag);
        if (diag.ok() && (eclairee == INCONNU_DIX || !dans(eclairee, 0, 1000) ||
                          !dix_ou_inconnu(l.hauteur_dix_deg, -900, 900) || !entier_connu_ou_non(limbe, 0, 360)))
            diag = echec(Erreur::HorsPlage, "moon.passes");
        if (!diag.ok())
            break;
        if (l.lever_s == 0 || l.coucher_s == 0 || l.lever_s >= culmination || culmination >= l.coucher_s)
            continue; // une Lune qui ne se lève ou ne se couche pas : rien à dessiner
        l.eclairee_pm = eclairee;
        l.croissante = croissante == 1;
        if (limbe != INCONNU_ENTIER)
            l.limbe_deg = static_cast<std::int16_t>(limbe % 360);
        else
            l.limbe_deg = static_cast<std::int16_t>((l.croissante == (lieu.latitude_e5 >= 0)) ? 90 : 270);
        if (n > 0 && culmination <= p.lune[n - 1].culmination_s) {
            diag = echec(Erreur::TableauxIncoherents, "moon.passes.transit_utc");
            break;
        }
        p.lune[n++] = l;
    }
    if (!diag.ok()) {
        p.nb_lune = 0;
        for (visuel::PassageLune &l : p.lune)
            l = visuel::PassageLune{};
        return;
    }
    p.nb_lune = n;
}

} // namespace detail

// Vigie sert une météo de cache périmé : le relevé est marqué `ancienne` et daté si la réponse le permet (ADR-0052).
//   - `current_age_s` (vigie-api#522, 25/12/2026) : l'âge du temps du moment, absent quand il est frais ; au-delà de 6 h, `current` est nul.
//   - `daily_age_s` : l'âge des jours seuls. Le moment est frais : les jours ne vieillissent l'écran que passé JOURS_VIEUX_S, et seulement si le
//     nom du service le dit aussi. Sans cette mention (France), ils ne viennent que pour une part de cette source : rien n'est grisé.
//   - une Vigie plus ancienne ne donne aucun âge, seulement « (stale cache) » dans le nom du service ; mais la pluie d'un modèle commence un
//     quart d'heure avant celui où la source a répondu (RainNowcast.start_utc de vigie_api, app/models/schemas.py ; jusqu'à 60 min avant la
//     réponse de Vigie, donc 45 pour le quart suivant). Un quart d'heure trop récent pour être périmé ne date que la pluie : c'est une autre
//     partie qui est vieille, et on ne sait pas de quand. La pluie du radar ne date rien.
constexpr std::int64_t AGE_NORMAL_D_UN_QUART_S = 45 * 60;
constexpr std::int64_t JOURS_VIEUX_S =
    6 * 3600; // un calcul complet de retard ; c'est aussi la limite de Vigie pour le moment
constexpr std::int64_t AGE_LISIBLE_MAX_S = 366 * 86400; // au-delà, le champ est faux : comme s'il manquait

constexpr bool lire_age(const json::Valeur &champ, std::int64_t &age_s) noexcept {
    return champ.en_entier(age_s) && age_s >= 0 && age_s <= AGE_LISIBLE_MAX_S;
}

constexpr void dater_les_donnees(const json::Valeur &racine, meteo::Releve &r, visuel::Previsions &p) noexcept {
    std::int64_t age = 0;
    if (lire_age(racine.champ("current_age_s"), age)) {
        r.ancienne = true;
        r.age_donne = true;
        r.donnees_s = r.recu_a_s - age;
        p.recu_s = r.donnees_s;
        return;
    }
    char nom[128] = {}; // plus long que `source_texte` : la mention est à la fin du nom
    const json::Valeur fournisseur = racine.champ("weather_provider");
    if (fournisseur.genre() != json::Genre::Chaine)
        return;
    const std::size_t n = fournisseur.copier_texte(nom, sizeof nom);
    if (!meteo::fournisseurs::vigie_dit_ancienne(std::string_view(nom, n)))
        return;
    const bool jours_dates = lire_age(racine.champ("daily_age_s"), age);
    if (jours_dates && age <= JOURS_VIEUX_S)
        return;
    r.ancienne = true;
    r.age_donne = jours_dates;
    r.donnees_s = jours_dates ? r.recu_a_s - age : 0;
    if (!jours_dates && p.proche_source == visuel::SourcePluieProche::Modele && p.nb_proche > 0) {
        const std::int64_t quart = p.proche_debut_s + p.proche_pas_s;
        if (r.recu_a_s - quart > AGE_NORMAL_D_UN_QUART_S)
            r.donnees_s = quart;
    }
    p.recu_s = r.donnees_s;
}

// Analyse la réponse. `recu_a_s` : heure (UNIX) de réception, lue sur l'horloge réglée de l'appareil. `lieu` : la ville choisie.
// Remplit `meteo` et `prev` sur place (version des prévisions à 0 : c'est la publication qui la pose).
constexpr Lecture analyser_point(std::string_view texte, std::int64_t recu_a_s, const Lieu &lieu, Travail &w,
                                 meteo::Meteo &sortie, visuel::Previsions &prev) noexcept {
    using meteo::INCONNU_DIX;
    using meteo::INCONNU_ENTIER;
    using meteo::detail::echec;
    namespace natif = meteo::natif;
    Lecture a;
    detail::vider(sortie);
    detail::vider(prev);
    w.nb_heures = 0;
    w.nb_jours = 0;
    meteo::Releve &r = sortie.releve;
    meteo::Riche &q = sortie.riche;

    const json::Resultat lu = json::lire(texte);
    if (!lu.ok() || lu.valeur.genre() != json::Genre::Objet) {
        a.diag = echec(Erreur::JsonInvalide, "json");
        return a;
    }
    const json::Valeur racine = lu.valeur;

    // ---- fuseau : celui de la ville ; sinon le décalage que donne la réponse, sans changement d'heure ----
    heure::Fuseau fuseau{};
    for (char &c : r.fuseau)
        c = '\0';
    const std::string_view posix = fuseaux::posix_pour(lieu.iana);
    // Un fuseau que l'appareil ne connaît pas donne une règle vide, refusée par analyser_tz (ErreurTz::Vide).
    const heure::AnalyseTz tz = heure::analyser_tz(posix);
    if (tz.ok() && natif::copier_fuseau(r, lieu.iana)) {
        fuseau = tz.fuseau;
    } else {
        std::int64_t decalage = 0;
        if (!detail::entier_exige(racine.champ("utc_offset_s"), "utc_offset_s", a.diag, decalage))
            return a;
        if (!detail::dans(decalage, -43200, 50400)) {
            a.diag = echec(Erreur::HorsPlage, "utc_offset_s");
            return a;
        }
        fuseau.decalage_std_s = static_cast<std::int32_t>(decalage);
        fuseau.decalage_ete_s = static_cast<std::int32_t>(decalage);
        fuseau.a_heure_ete = false;
    }

    // ---- le courant ----
    std::int64_t instant = 0;
    if (!detail::entier_exige(racine.champ("server_utc"), "server_utc", a.diag, instant))
        return a;
    const json::Valeur cur = racine.champ("current");
    a.diag = detail::bloc(cur, json::Genre::Objet, "current");
    if (!a.diag.ok())
        return a;
    r.recu_a_s = recu_a_s;
    r.instant_s = instant;
    r.decalage_utc_s = heure::en_heure_locale(recu_a_s, fuseau).decalage_s;
    r.temperature_dixiemes = natif::fixe_ou_inconnu(cur.champ("temp_c"), 1, "current.temp_c", a.diag);
    r.ressentie_dixiemes = natif::fixe_ou_inconnu(cur.champ("feels_like_c"), 1, "current.feels_like_c", a.diag);
    r.code_wmo = natif::entier_ou_inconnu(cur.champ("weather_code"), "current.weather_code", a.diag);
    r.vent_dixiemes_kmh = natif::fixe_ou_inconnu(cur.champ("wind_kmh"), 1, "current.wind_kmh", a.diag);
    r.rafales_dixiemes_kmh = natif::fixe_ou_inconnu(cur.champ("gust_kmh"), 1, "current.gust_kmh", a.diag);
    r.direction_vent_deg = natif::entier_ou_inconnu(cur.champ("wind_deg"), "current.wind_deg", a.diag);
    r.pression_dixiemes_hpa = natif::fixe_ou_inconnu(cur.champ("pressure_hpa"), 1, "current.pressure_hpa", a.diag);
    r.humidite_pct = static_cast<std::int8_t>(
        natif::pourcentage_ou_inconnu(cur.champ("humidity_pct"), "current.humidity_pct", a.diag));
    q.precip_courante_dixiemes = natif::fixe_ou_inconnu(cur.champ("rain_1h_mm"), 1, "current.rain_1h_mm", a.diag);
    if (!a.diag.ok())
        return a;
    if (r.temperature_dixiemes == INCONNU_DIX) {
        a.diag = echec(Erreur::ChampAbsent, "current.temp_c");
        return a;
    }
    if (r.code_wmo == INCONNU_ENTIER) {
        a.diag = echec(Erreur::ChampAbsent, "current.weather_code");
        return a;
    }
    r.jour = soleil::est_leve_e5(instant, lieu.latitude_e5, lieu.longitude_e5);
    r.proba_precip_pct = static_cast<std::int8_t>(meteo::PROBA_INCONNUE);
    q.nuages_pct = INCONNU_ENTIER;

    // ---- les heures lues (même source pour l'écran actuel et les prévisions) ----
    const bool heures_lues = detail::lire_heures(racine, w, a.diag_heures);
    a.diag_frise_heures = a.diag_heures;
    // La première heure gardée est celle en cours à la réception (les heures finies sont sautées).
    std::size_t i0 = 0;
    while (i0 < w.nb_heures && w.heures[i0].t + PAS_HEURE_S <= recu_a_s)
        ++i0;
    const bool heure_en_cours = i0 < w.nb_heures && w.heures[i0].t <= recu_a_s;
    if (heures_lues && heure_en_cours) {
        const HeureLue &h = w.heures[i0];
        q.nuages_pct = h.nuages_pct;
        r.proba_precip_pct = static_cast<std::int8_t>(h.proba_pct);
        prev.nuages_bas_pct = h.bas_pct;
        prev.nuages_moyens_pct = h.moyens_pct;
        prev.nuages_hauts_pct = h.hauts_pct;
        prev.nuages_total_pct = h.nuages_pct;
    }
    a.diag = meteo::verifier(r);
    if (a.diag.ok())
        a.diag = meteo::detail::verifier_courant_riche(q);
    if (!a.diag.ok()) {
        detail::vider(sortie);
        detail::vider(prev);
        return a;
    }

    // ---- qualité de l'air ----
    const std::int16_t aqi = natif::entier_ou_inconnu(cur.champ("aqi_eu"), "current.aqi_eu", a.diag_air);
    if (a.diag_air.ok() && aqi != INCONNU_ENTIER && aqi > 1000)
        a.diag_air = echec(Erreur::HorsPlage, "current.aqi_eu");
    if (a.diag_air.ok() && aqi == INCONNU_ENTIER)
        a.diag_air = echec(Erreur::ChampAbsent, "current.aqi_eu");
    prev.aqi_eu = a.diag_air.ok() ? aqi : visuel::INCONNU;

    // ---- 24 heures de l'écran actuel : des heures qui se suivent, chacune avec sa température et son code ----
    if (heures_lues) {
        std::size_t n = 0;
        while (n < static_cast<std::size_t>(meteo::HEURES_MAX) && i0 + n < w.nb_heures) {
            const HeureLue &h = w.heures[i0 + n];
            if (h.temp_dix == INCONNU_DIX || h.code == INCONNU_ENTIER)
                break;
            meteo::HeureRiche &c = q.heures[n];
            c.debut_s = h.t;
            c.temperature_dixiemes = h.temp_dix;
            c.ressentie_dixiemes = h.ressentie_dix;
            c.humidite_pct = INCONNU_ENTIER; // Vigie ne donne pas l'humidité heure par heure
            c.proba_pct = h.proba_pct;
            c.precip_dixiemes_mm = h.pluie_dix;
            c.code_wmo = h.code;
            c.nuages_pct = h.nuages_pct;
            c.vent_dixiemes_kmh = h.vent_dix;
            c.rafales_dixiemes_kmh = h.rafales_dix;
            c.direction_deg = h.direction_deg;
            c.uv_dixiemes = h.uv_dix;
            c.jour = h.jour >= 0 ? h.jour == 1 : soleil::est_leve_e5(h.t, lieu.latitude_e5, lieu.longitude_e5);
            ++n;
        }
        q.nb_heures = static_cast<std::uint8_t>(n);
        if (n == 0)
            a.diag_heures = echec(Erreur::ChampAbsent, i0 < w.nb_heures && w.heures[i0].temp_dix == INCONNU_DIX
                                                           ? "hourly.temp_c"
                                                           : "hourly.weather_code");
        else
            a.diag_heures = meteo::detail::verifier_heures_riche(q);
        if (!a.diag_heures.ok())
            q.nb_heures = 0;
    }

    // ---- jours : sept pour l'écran actuel, quatorze pour les prévisions ----
    const heure::HeureLocale maintenant = heure::en_heure_locale(recu_a_s, fuseau);
    const std::int64_t aujourd_hui = heure::detail::jours_depuis_epoch(maintenant.an, maintenant.mois, maintenant.jour);
    const bool jours_lus = detail::lire_jours(racine, aujourd_hui, w, a.diag_jours);
    a.diag_frise_jours = a.diag_jours;
    if (jours_lus) {
        std::size_t n = 0;
        while (n < static_cast<std::size_t>(meteo::JOURS_MAX) && n < w.nb_jours) {
            const JourLu &l = w.jours[n];
            if (l.code == INCONNU_ENTIER || l.min_dix == INCONNU_DIX || l.max_dix == INCONNU_DIX)
                break; // pas de jour de l'écran actuel sans code, minimum et maximum
            const std::int64_t d0 = natif::minuit_local(fuseau, l.jours);
            const std::int64_t d1 = natif::minuit_local(fuseau, l.jours + 1);
            meteo::Jour &j = r.jours[n];
            j.date_s = d0;
            j.code_wmo = l.code;
            j.min_dixiemes = l.min_dix;
            j.max_dixiemes = l.max_dix;
            natif::remplir_soleil(j, d1, lieu.latitude_e5, lieu.longitude_e5);
            j.uv_max_dixiemes = l.uv_dix;
            j.proba_precip_max = static_cast<std::int8_t>(l.proba_pct);
            meteo::JourRiche &c = q.jours[n];
            c.ressentie_min_dixiemes = INCONNU_DIX;
            c.ressentie_max_dixiemes = INCONNU_DIX;
            c.ensoleillement_min = l.soleil_min;
            c.precip_dixiemes_mm = l.pluie_dix;
            c.neige_dixiemes_cm = l.neige_dix;
            c.heures_precip = INCONNU_ENTIER;
            c.vent_max_dixiemes_kmh = l.vent_max_dix;
            c.rafales_max_dixiemes_kmh = INCONNU_DIX;
            c.direction_dominante_deg = detail::direction_dominante(w, d0, d1);
            ++n;
        }
        r.nb_jours = static_cast<std::uint8_t>(n);
        q.nb_jours = static_cast<std::uint8_t>(n);
        if (n == 0) {
            const JourLu &l = w.jours[0];
            a.diag_jours = echec(Erreur::ChampAbsent, l.code == INCONNU_ENTIER   ? "daily.code"
                                                      : l.min_dix == INCONNU_DIX ? "daily.tmin"
                                                                                 : "daily.tmax");
        } else {
            a.diag_jours = meteo::verifier(r);
            if (a.diag_jours.ok())
                a.diag_jours = meteo::detail::verifier_jours_riche(r, q);
        }
        if (!a.diag_jours.ok()) {
            r.nb_jours = 0;
            q.nb_jours = 0;
        }
    }

    // ---- prévisions riches : en-tête ----
    prev.source = visuel::SourcePrevisions::Vigie;
    prev.recu_s = recu_a_s;
    const json::Valeur fournisseur = racine.champ("weather_provider");
    // Le nom montré, sans les suffixes techniques de Vigie (« (fallback) », « (stale cache) ») : c'est lui qui va au crédit, au
    // cache de NVS et à l'accueil.
    std::size_t long_nom = fournisseur.genre() == json::Genre::Chaine
                               ? fournisseur.copier_texte(prev.source_texte, visuel::PREV_SOURCE_MAX)
                               : 0;
    long_nom = meteo::fournisseurs::nom_relaye_affiche(std::string_view(prev.source_texte, long_nom)).size();
    prev.source_texte[long_nom] = '\0';
    if (long_nom == 0) {
        constexpr std::string_view VIGIE = "Vigie";
        for (std::size_t i = 0; i < VIGIE.size(); ++i)
            prev.source_texte[i] = VIGIE[i];
        prev.source_texte[VIGIE.size()] = '\0';
    }

    // ---- séries de 14 jours (avant les heures : la lumière d'une heure vient de `sky_hourly` quand il la donne) ----
    const int nb_pluie = detail::lire_pluie_14j(racine, prev, a.diag_pluie_14j);
    const int nb_ciel = detail::lire_ciel_14j(racine, nb_pluie > 0, prev, a.diag_ciel_14j);
    const int nb_temp = detail::lire_temp_14j(racine, nb_pluie > 0 || nb_ciel > 0, prev, a.diag_temp_14j);
    prev.nb_serie = nb_pluie > nb_ciel ? nb_pluie : nb_ciel;
    if (nb_temp > prev.nb_serie)
        prev.nb_serie = nb_temp;
    if (prev.nb_serie > visuel::PREV_SERIE_MAX)
        prev.nb_serie = visuel::PREV_SERIE_MAX;
    if (prev.nb_serie == 0)
        prev.serie_debut_s = 0;
    const int nb_code =
        detail::lire_code_14j(racine, nb_pluie > 0 || nb_ciel > 0 || nb_temp > 0, prev, a.diag_code_14j);
    if (nb_code > 0) {
        prev.serie_code_nb = nb_code;
        prev.serie_code_source = visuel::SourceSerieCode::CodeHourly;
        // le grain réel : vraiment horaire jusqu'à +72 h, ensuite par pas de 3 h puis de 6 h (visuel::grain_source_h)
        prev.serie_code_horaire_nb = nb_code < visuel::GRAIN_1H_JUSQU_A_H ? nb_code : visuel::GRAIN_1H_JUSQU_A_H;
    }
    detail::lire_aromepi(racine, prev, a.diag_aromepi);
    detail::lire_lune(racine, lieu, prev, a.diag_lune);

    // ---- 72 heures ----
    if (heures_lues) {
        int n = 0;
        while (n < visuel::PREV_HEURES_MAX && i0 + static_cast<std::size_t>(n) < w.nb_heures) {
            const std::size_t i = i0 + static_cast<std::size_t>(n);
            const HeureLue &h = w.heures[i];
            visuel::HeureFrise &f = prev.heures[n];
            f.instant_s = h.t;
            f.temp_dix = h.temp_dix;
            f.code = h.code;
            f.jour = h.jour >= 0 ? h.jour : (soleil::est_leve_e5(h.t, lieu.latitude_e5, lieu.longitude_e5) ? 1 : 0);
            f.pluie_cent_mm = h.pluie_cent;
            f.proba_pct = h.proba_pct;
            f.vent_dix_kmh = h.vent_dix;
            f.rafales_dix_kmh = h.rafales_dix;
            f.direction_deg = h.direction_deg;
            f.nuages_bas_pct = h.bas_pct;
            f.nuages_moyens_pct = h.moyens_pct;
            f.nuages_hauts_pct = h.hauts_pct;
            f.nuages_total_pct =
                h.nuages_pct; // `cloud_cover_pct` : la seule couverture que donne AROME Outre-mer (ni étages ni lumière)
            f.lumiere_wm2 = h.lumiere_wm2;
            if (nb_ciel > 0 && h.t >= prev.serie_debut_s && (h.t - prev.serie_debut_s) % PAS_HEURE_S == 0) {
                const std::int64_t k = (h.t - prev.serie_debut_s) / PAS_HEURE_S;
                if (k < prev.nb_serie && prev.serie_lumiere_wm2[k] != visuel::INCONNU)
                    f.lumiere_wm2 = prev.serie_lumiere_wm2[k];
            }
            f.uv_dix = h.uv_dix;
            ++n;
        }
        prev.nb_heures = n;
        if (n == 0)
            a.diag_frise_heures = echec(Erreur::TableauxIncoherents, "hourly.time_utc"); // toutes finies
    }

    // ---- 14 jours ----
    if (jours_lus) {
        int n = 0;
        while (n < visuel::PREV_JOURS_MAX && static_cast<std::size_t>(n) < w.nb_jours) {
            const JourLu &l = w.jours[n];
            const std::int64_t d0 = natif::minuit_local(fuseau, l.jours);
            const std::int64_t d1 = natif::minuit_local(fuseau, l.jours + 1);
            visuel::JourFrise &f = prev.jours[n];
            f.date_s = d0;
            f.code = l.code;
            f.min_dix = l.min_dix;
            f.max_dix = l.max_dix;
            f.pluie_dix_mm = l.pluie_dix;
            f.proba_pct = l.proba_pct;
            f.ensoleillement_min = l.soleil_min;
            f.vent_max_dix_kmh = l.vent_max_dix;
            // la direction du jour donnée par Vigie (vigie-api#277), sinon celle des heures connues de ce jour
            f.direction_deg = l.vent_deg != INCONNU_ENTIER ? (l.vent_deg == 360 ? 0 : l.vent_deg)
                                                           : detail::direction_dominante(w, d0, d1);
            f.rafales_max_dix_kmh = l.rafales_max_dix;
            f.nuit_basse_s = l.nuit_basse_s;
            f.jour_haute_s = l.jour_haute_s;
            f.uv_dix = l.uv_dix;
            f.neige_dix_cm = l.neige_dix;
            ++n;
        }
        prev.nb_jours = n;
    }

    // ---- type de temps de chaque heure, sans `code_hourly` : le code de chaque heure de `hourly`, puis le code du jour ----
    if (nb_code == 0) {
        const std::int64_t origine =
            prev.nb_serie > 0 ? prev.serie_debut_s : (prev.nb_heures > 0 ? prev.heures[0].instant_s : 0);
        int fin = 0;
        int horaire = 0;
        if ((prev.nb_serie > 0 || prev.nb_heures > 0)) {
            for (int n = 0; n < prev.nb_heures; ++n) {
                const std::int64_t t = prev.heures[n].instant_s;
                if (t < origine || (t - origine) % PAS_HEURE_S != 0)
                    continue;
                const std::int64_t i = (t - origine) / PAS_HEURE_S;
                if (i >= visuel::PREV_SERIE_MAX)
                    break;
                horaire = static_cast<int>(i) + 1; // jusqu'où `hourly` va, qu'une heure y ait un code ou non
                if (prev.heures[n].code != visuel::INCONNU) {
                    prev.serie_code[i] = static_cast<std::uint8_t>(prev.heures[n].code);
                    fin = horaire;
                }
            }
            for (int j = 0; j < prev.nb_jours && static_cast<std::size_t>(j) < w.nb_jours; ++j) {
                if (w.jours[j].code == INCONNU_ENTIER)
                    continue;
                const std::int64_t d0 = natif::minuit_local(fuseau, w.jours[j].jours);
                const std::int64_t d1 = natif::minuit_local(fuseau, w.jours[j].jours + 1);
                for (int i = horaire; i < visuel::PREV_SERIE_MAX; ++i) { // les heures après `hourly` seulement
                    const std::int64_t t = origine + static_cast<std::int64_t>(i) * PAS_HEURE_S;
                    if (t >= d1)
                        break;
                    if (t >= d0) {
                        prev.serie_code[i] = static_cast<std::uint8_t>(w.jours[j].code);
                        if (i + 1 > fin)
                            fin = i + 1;
                    }
                }
            }
        }
        if (fin > 0) {
            prev.serie_code_nb = fin;
            prev.serie_code_debut_s = origine;
            prev.serie_code_source = visuel::SourceSerieCode::HeuresPuisJour;
            prev.serie_code_horaire_nb = horaire < fin ? horaire : fin;
        }
    }

    // ---- pluie proche (et quarts d'heure de l'écran actuel) ----
    detail::lire_proche(racine, q, prev, a.diag_quarts, a.diag_proche);
    dater_les_donnees(racine, r, prev);

    // ---- l'orage d'AROME ----
    detail::lire_orage(racine, prev);
    detail::lire_mesure(racine, prev);
    detail::lire_brouillard(racine, prev);
    detail::lire_nuages_satellite(racine, prev);
    return a;
}

} // namespace ecran::vigie_point
