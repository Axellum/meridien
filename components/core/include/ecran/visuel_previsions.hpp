// Noyau pur : CONTRAT des prévisions riches du nouvel accueil (« façon appli Vigie ») et de ses pages 72 heures / 14 jours. C++17
// standard, aucun include ESP-IDF ni LVGL, entiers seulement : évaluable à la compilation.
//
// Écrit le 09/12/2026 AVANT le code, pour que deux lots avancent en même temps sans se marcher dessus :
//   - le lot « données » REMPLIT cette structure (lecture de Vigie `GET /v1/point?…&compact=false`, repli sur les fournisseurs
//     d'Open-Meteo, MET Norway et NWS pour ce qu'ils savent donner) et la publie côté appareil (main/, ecran_principal.cpp) ;
//   - le lot « accueil » la DESSINE (main/ui_principal*.cpp, banc tools/rendu/ avec des valeurs d'exemple).
// On peut AJOUTER des champs ; on n'en retire pas et on ne change ni leur sens ni leur unité sans prévenir l'autre lot.
//
// Ce qui ne change pas : `VueMeteo` (visuel_vue.hpp) reste la météo du moment (température, code, vent, pression, humidité, UV,
// lever et coucher…) et les 24 heures / 7 jours de l'accueil actuel. `Previsions` AJOUTE les séries longues ; l'accueil lit les
// deux. `EntreesPrincipal::previsions` (main/ui_principal.h) pointe dessus ; nul = pas de prévisions riches (l'écran se rabat sur
// `VueMeteo` ou cache la frise, il n'invente rien).
//
// Valeurs inconnues (comme visuel_echelles.hpp) : un entier vaut INCONNU (-1), une valeur en dixièmes ou centièmes vaut
// INCONNU_DIX (-32768), un pourcentage d'une série vaut PCT_INCONNU (255). Jamais 0 : un 0 est toujours une mesure (« pas de
// pluie », « ciel clair », « nuit »). Instants : secondes UNIX UTC ; l'écran les passe en heure locale avec le fuseau du lieu.
//
// Taille : 8 472 octets sur le PC (static_assert en bas ; la couverture totale par heure du 09/12/2026 n'y change rien, la série
// des températures du 10/12/2026 ajoute 672 octets). JAMAIS sur une pile ni en variable statique de RAM interne : en PSRAM, remplie et
// lue dans la tâche LVGL (comme `MeteoDetail` dans ecran_principal.cpp), pas de copie par valeur.
#pragma once

#include <cstddef>
#include <cstdint>

#include "ecran/visuel_echelles.hpp"

namespace ecran::visuel {

inline constexpr int PREV_HEURES_MAX = 72; // `hourly` de Vigie : 72 heures à partir de l'heure en cours
inline constexpr int PREV_JOURS_MAX =
    14; // `daily` de Vigie : 14 jours, le premier est aujourd'hui (jour local du lieu)
inline constexpr int PREV_SERIE_MAX = 336; // `rain_hourly` / `sky_hourly` : 14 jours heure par heure
inline constexpr int PREV_PROCHE_MAX = 12; // `rain_nowcast` : 12 pas de 5 min (PIAF) ou 4 pas de 15 min (modèles)
inline constexpr std::uint8_t PCT_INCONNU = 255;
inline constexpr std::size_t PREV_SOURCE_MAX = 48; // octets, zéro final compris

// D'où viennent les séries (la page « Sources » le dit ; l'accueil peut dire « radar » plutôt que « modèle » pour la pluie proche).
enum class SourcePrevisions : std::uint8_t { Aucune = 0, Vigie = 1, OpenMeteo = 2, MetNo = 3, Nws = 4, Exemple = 5 };
enum class SourcePluieProche : std::uint8_t { Aucune = 0, Radar = 1, Modele = 2 };

// Une heure = [instant_s, instant_s + 3600). Valeurs instantanées au début de l'heure, cumuls (pluie) et moyennes (lumière, UV)
// sur l'heure entière, comme `hourly` de Vigie.
struct HeureFrise {
    std::int64_t instant_s = 0;
    int temp_dix = INCONNU_DIX;      // °C × 10
    int code = INCONNU;              // code WMO
    int jour = INCONNU;              // 1 jour, 0 nuit (`is_day`)
    int pluie_cent_mm = INCONNU_DIX; // mm × 100 sur l'heure (centièmes : les bâtonnets commencent à 0,05 mm/h)
    int proba_pct = INCONNU;
    int vent_dix_kmh = INCONNU_DIX;    // vent moyen à 10 m, km/h × 10
    int rafales_dix_kmh = INCONNU_DIX; // km/h × 10
    int direction_deg = INCONNU;       // d'où vient le vent : 0 nord, 90 est
    int nuages_bas_pct = INCONNU;      // 0..100, par étage (les trois rangées de traits)
    int nuages_moyens_pct = INCONNU;
    int nuages_hauts_pct = INCONNU;
    int lumiere_wm2 = INCONNU; // rayonnement solaire moyen de l'heure, W/m² (0 la nuit) : la ligne pointillée gris → or
    int uv_dix = INCONNU_DIX;  // indice UV × 10
    // Ajouté le 09/12/2026 (ADR-0033, point 12) : la couverture TOTALE de l'heure, 0..100, tous étages confondus (`cloud_cover_pct` de
    // Vigie). Certains modèles ne donnent que celle-là (AROME Outre-mer : ni étages ni lumière). Elle ne dit RIEN de la hauteur des
    // nuages : les écrans la dessinent comme une couche unique, jamais comme des nuages « bas », « moyens » ou « hauts »
    // (visuel_frises.hpp : `couche_de_nuages_pct`). Elle ne remplace pas les étages : quand la fenêtre en donne, ils parlent seuls.
    // Entier de 4 octets dans le remplissage de fin de structure : `sizeof(HeureFrise)` reste 64.
    int nuages_total_pct = INCONNU;
};
static_assert(sizeof(HeureFrise) == 64, "HeureFrise : 64 octets, le champ de couverture totale n'ajoute rien");

// Un jour local du lieu. `date_s` = minuit local du jour, en UTC (comme `JourPrevu`) ; un jour dure 23, 24 ou 25 h.
struct JourFrise {
    std::int64_t date_s = 0;
    int code = INCONNU;
    int min_dix = INCONNU_DIX;
    int max_dix = INCONNU_DIX;
    int pluie_dix_mm = INCONNU_DIX; // cumul du jour, mm × 10
    int proba_pct = INCONNU;
    int ensoleillement_min = INCONNU; // `sunshine_h` × 60
    int vent_max_dix_kmh = INCONNU_DIX;
    int direction_deg =
        INCONNU; // vent dominant ; Vigie ne la donne pas par jour : déduite des heures connues, sinon INCONNU
    int uv_dix = INCONNU_DIX; // UV maximal × 10
    int neige_dix_cm = INCONNU_DIX;
};

struct Previsions {
    // Augmente à chaque nouvelle réponse publiée ; 0 = rien. L'écran ne recalcule ses frises que s'il change.
    std::uint32_t version = 0;
    SourcePrevisions source = SourcePrevisions::Aucune;
    char source_texte[PREV_SOURCE_MAX] = {}; // crédit court tel que la source le donne (« Météo-France »), UTF-8
    std::int64_t recu_s = 0;                 // instant de la réponse, UTC
    bool perimee = false;                    // même règle que VueMeteo::perimee

    // Maintenant, en plus de VueMeteo : les trois étages de nuages (tuile « nuages ») et la qualité de l'air.
    int nuages_bas_pct = INCONNU;
    int nuages_moyens_pct = INCONNU;
    int nuages_hauts_pct = INCONNU;
    int nuages_total_pct = INCONNU;
    int aqi_eu = INCONNU; // indice européen de la qualité de l'air (EAQI)

    // Heure par heure : `heures[0]` = l'heure en cours à la réception ; les heures se suivent de 3600 s.
    int nb_heures = 0; // 0..PREV_HEURES_MAX
    HeureFrise heures[PREV_HEURES_MAX] = {};

    // Jour par jour : `jours[0]` = aujourd'hui.
    int nb_jours = 0; // 0..PREV_JOURS_MAX
    JourFrise jours[PREV_JOURS_MAX] = {};

    // Séries de 14 jours pour les colonnes des jours (bâtonnets de pluie, traits de nuages, lumière). Pas d'une heure :
    // l'indice i est l'heure [serie_debut_s + 3600 i, + 3600). Une heure qu'aucune source ne donne : inconnue, jamais 0.
    int nb_serie = 0; // 0..PREV_SERIE_MAX
    std::int64_t serie_debut_s = 0;
    std::int16_t serie_pluie_cent_mm[PREV_SERIE_MAX] = {};  // mm × 100, INCONNU_DIX si inconnue
    std::uint8_t serie_nuages_bas_pct[PREV_SERIE_MAX] = {}; // 0..100, PCT_INCONNU si inconnu
    std::uint8_t serie_nuages_moyens_pct[PREV_SERIE_MAX] = {};
    std::uint8_t serie_nuages_hauts_pct[PREV_SERIE_MAX] = {};
    std::int16_t serie_lumiere_wm2[PREV_SERIE_MAX] = {}; // W/m², INCONNU si inconnue
    // Ajouté le 10/12/2026 (courbe unique des jours, demande d'Axel) : la température à l'instant `serie_debut_s + 3600 i` (début
    // de l'heure i, comme `HeureFrise::temp_dix`), °C × 10, INCONNU_DIX si inconnue. `temp_hourly` de Vigie : les heures de
    // `hourly` puis celles d'Open-Meteo, jusqu'au 14e jour. Une seule courbe de température sur les jours, au lieu du maximum et
    // du minimum : on voit QUAND un jour est au plus chaud et au plus froid.
    std::int16_t serie_temp_dix[PREV_SERIE_MAX] = {};

    // Pluie proche : pas de `proche_pas_s` secondes (300 radar PIAF, 900 modèles) à partir de `proche_debut_s`. Toujours une
    // INTENSITÉ (mm/h × 100), pour que les bâtonnets aient la même échelle quelle que soit la source : un cumul de 15 min est
    // multiplié par 4. Le lot « données » recale le premier pas sur ce que la source dit (voir `RainNowcast` de vigie_api).
    int nb_proche = 0; // 0..PREV_PROCHE_MAX
    std::int64_t proche_debut_s = 0;
    int proche_pas_s = 0;
    SourcePluieProche proche_source = SourcePluieProche::Aucune;
    std::int16_t proche_cent_mm_h[PREV_PROCHE_MAX] = {}; // INCONNU_DIX si inconnue
};

static_assert(sizeof(Previsions) < 12 * 1024,
              "Previsions doit rester petite : relire le commentaire de taille en tête");

} // namespace ecran::visuel
