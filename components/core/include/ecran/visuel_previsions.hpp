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
// Taille : voir le static_assert en bas (la couverture totale par heure du 09/12/2026 n'y change rien, la série des températures
// du 10/12/2026 ajoute 672 octets, les pas d'AROME-PI et la série des types de temps du 10/12/2026 : ADR-0037). JAMAIS sur une pile ni en variable statique de RAM interne : en PSRAM, remplie et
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
inline constexpr int PREV_AROMEPI_MAX =
    24; // `short_term.steps` : 6 h de pas de 15 min au plus (19 à 22 vus sur les captures)
inline constexpr int PREV_ORAGE_MAX =
    48; // `storms.hours` : l'orage d'AROME, 46 heures vues le 20/12/2026 ; au-delà, ignorées
inline constexpr int PREV_LUNE_MAX = 18; // `moon.passes` : 16 passages (de la veille à J+15) ; au-delà, ignorés
inline constexpr std::uint8_t PCT_INCONNU = 255;
inline constexpr std::uint8_t CODE_INCONNU =
    255; // `serie_code` : un code WMO va de 0 à 99, et 0 est « ciel clair » : jamais l'inconnu
inline constexpr std::size_t PREV_SOURCE_MAX = 48; // octets, zéro final compris

// D'où viennent les séries (la page « Sources » le dit ; l'accueil peut dire « radar » plutôt que « modèle » pour la pluie proche).
enum class SourcePrevisions : std::uint8_t { Aucune = 0, Vigie = 1, OpenMeteo = 2, MetNo = 3, Nws = 4, Exemple = 5 };
enum class SourcePluieProche : std::uint8_t { Aucune = 0, Radar = 1, Modele = 2 };

// Le GRAIN RÉEL des sources au-delà de la première heure (ADR-0037). Une prévision qui vient d'un modèle en pas de 3 h ou de 6 h
// n'est pas une prévision horaire, même si Vigie rend une valeur par heure (les nuages y sont interpolés, la pluie répartie à parts
// égales sur le pas) : un écran qui la dessinerait comme si elle l'était mentirait sur sa précision. Mesuré le 10/12/2026 sur les
// captures de Vigie (test/host/donnees/vigie_point_*.json, Lorient, Strasbourg, Oslo ; Adélaïde ne permet pas de conclure, Fort-de-France
// n'a que 38 heures) : nuages, lumière, pluie et type de temps vraiment horaires jusqu'à ≈ +72 h après le début de la série ; ensuite
// par pas de 3 h ; puis par pas de 6 h (la pluie en plateaux de 6 h alignés sur 0, 6, 12, 18 h UTC, les nuages en courbe lisse). Le
// passage au pas de 6 h se voit entre +132 h et +144 h selon l'âge du calcul du modèle (les nuages sont lisses dès +132 h à Lorient,
// +126 h à Strasbourg ; des plateaux de pluie de 3 h encore à +131 h) : on prend +144 h, la borne du modèle ; entre +132 h et
// +144 h, la source est donc un peu plus grossière (6 h) que ce que la règle dit (3 h). Le passage au pas de 3 h se voit vers
// +78 h à +84 h (le modèle est horaire jusqu'à +90 h de SON calcul, qui date de quelques heures) : on prend +72 h, du côté prudent.
inline constexpr int GRAIN_1H_JUSQU_A_H = 72;  // heures depuis le début de la série : [0, 72) est horaire
inline constexpr int GRAIN_3H_JUSQU_A_H = 144; // [72, 144) par pas de 3 h, [144, ...) par pas de 6 h

// Le pas (1, 3 ou 6 heures) de la source de l'heure qui commence `heures_depuis_debut` heures après le début de la série
// (`serie_debut_s`, l'heure en cours à la réception). Avant le début : 1 (on n'invente pas un grain plus grossier).
constexpr int grain_source_h(int heures_depuis_debut) noexcept {
    return heures_depuis_debut < GRAIN_1H_JUSQU_A_H ? 1 : (heures_depuis_debut < GRAIN_3H_JUSQU_A_H ? 3 : 6);
}

// Le genre de précipitation d'un pas de 15 min d'AROME-PI (`short_term.steps[].precipitation` de Vigie, vigie-api
// app/collectors/meteofrance_shortterm.py : la table du diagnostic de type de précipitation de Météo-France). `Inconnu` vaut 0 : une
// structure remise à zéro ne dit pas « il ne pleut pas », et une valeur que Vigie écrirait un jour sans que cette liste la connaisse
// reste `Inconnu` (jamais devinée).
enum class GenreAromePi : std::uint8_t {
    Inconnu = 0,
    Aucun,         // "none" : il ne précipite pas (une mesure, pas un inconnu)
    Pluie,         // "rain"
    Bruine,        // "drizzle"
    Verglacante,   // "freezing" : pluie ou bruine verglaçante
    Neige,         // "snow"
    NeigeFondue,   // "wet_snow" : neige mouillée
    PluieNeige,    // "rain_snow" : pluie et neige mêlées
    GlaceGranules, // "ice_pellets" : granules de glace
    NeigeRoulee,   // "snow_pellets" : neige roulée
    Grele,         // "hail"
};

// Un pas de 15 min d'AROME-PI : ce que le modèle prévoit pour les 15 minutes [début, début + 15 min). Hors de France : aucun pas.
struct PasAromePi {
    int visibilite_m =
        INCONNU; // la plus basse du pas, m ; 20000 = le plafond du modèle ; INCONNU si Vigie ne la donne pas
    std::int16_t pluie_cent_mm =
        static_cast<std::int16_t>(INCONNU_DIX); // cumul des 15 min, mm × 100 (moyenne du bloc), INCONNU_DIX si nul
    std::int16_t rafales_kmh =
        static_cast<std::int16_t>(INCONNU); // la plus forte rafale du pas, km/h ; INCONNU si absente
    std::int16_t grele_dix_kg_m2 = static_cast<std::int16_t>(
        INCONNU_DIX); // diagnostic de grêle d'AROME, kg/m² × 10 ; 80 = petite grêle, 160 = grêle
    GenreAromePi genre = GenreAromePi::Inconnu;
};

// Le type de temps de chaque heure de `serie_code` vient de : rien / du code de chaque heure de `hourly` puis, au-delà, du code du JOUR
// (le repli, une Vigie sans `code_hourly`) / de `code_hourly` de Vigie (code de chaque heure sur 14 jours, au grain des sources).
enum class SourceSerieCode : std::uint8_t { Aucune = 0, HeuresPuisJour = 1, CodeHourly = 2 };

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
    // D'où vient le vent du jour (0 nord, 90 est) : `daily[].wind_deg` de Vigie (vigie-api#277, 13/12/2026 : moyenne des directions de
    // ses heures pondérée par la vitesse) ; une Vigie plus ancienne ne la donne pas : déduite alors des heures connues, sinon INCONNU.
    int direction_deg = INCONNU;
    int uv_dix = INCONNU_DIX; // UV maximal × 10
    int neige_dix_cm = INCONNU_DIX;
    // Ajouté le 13/12/2026 : la plus forte rafale du jour (`daily[].gust_max` de Vigie, vigie-api#277), km/h × 10 ; INCONNU_DIX si Vigie ne
    // la donne pas (une Vigie plus ancienne, MET Norway, les jours d'outre-mer au-delà du modèle). Au-delà de ≈ +72 h, elle a le grain des
    // heures de la source (3 h puis 6 h).
    int rafales_max_dix_kmh = INCONNU_DIX;
    // Ajouté le 27/12/2026 : l'heure de la plus basse température de la nuit qui finit ce matin-là et de la plus haute de la journée
    // (`daily[].night_low` et `day_high` de Vigie, son ADR-0142) ; 0 si elles sont passées ou si Vigie ne les donne pas.
    std::int64_t nuit_basse_s = 0;
    std::int64_t jour_haute_s = 0;
};

// Un passage de la Lune au-dessus du lieu (`moon.passes` de Vigie, vigie-api#279, 13/12/2026 : calcul d'astronomy-engine sur le serveur,
// aucune source météo) : son lever, sa culmination (le plus haut) et son coucher, en secondes UNIX UTC. Seuls les passages qui ont les
// trois sont gardés (au-delà des cercles polaires, une Lune qui ne se lève ou ne se couche pas n'est pas dessinée, comme la carte de
// Home Assistant). `limbe_deg` : le côté éclairé du disque VU DU LIEU, en degrés dans le sens des aiguilles d'une montre depuis le haut
// du disque (≈ 90, à droite, pour une Lune croissante vue de France ; ≈ 270 vue de Nouméa).
struct PassageLune {
    std::int64_t lever_s = 0;
    std::int64_t culmination_s = 0;
    std::int64_t coucher_s = 0;
    std::int16_t hauteur_dix_deg = static_cast<std::int16_t>(INCONNU_DIX); // hauteur à la culmination, degrés × 10
    std::int16_t eclairee_pm = 0;                                          // part éclairée du disque, 0..1000
    std::int16_t limbe_deg = 90;                                           // 0..359
    bool croissante = false;
};

struct Previsions {
    // Augmente à chaque nouvelle réponse publiée ; 0 = rien. L'écran ne recalcule ses frises que s'il change.
    std::uint32_t version = 0;
    SourcePrevisions source = SourcePrevisions::Aucune;
    char source_texte[PREV_SOURCE_MAX] = {}; // crédit court tel que la source le donne (« Météo-France »), UTF-8
    std::int64_t recu_s = 0;                 // de quand datent les données, UTC (la réponse ; 0 : inconnu)
    bool perimee = false;                    // même règle que VueMeteo::perimee
    // Les nuages viennent aussi d'une image de Meteosat : l'année que son crédit doit dire (EUMETSAT) ; 0 : pas d'image.
    std::int16_t nuages_satellite_an = 0;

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

    // Ajouté le 10/12/2026 (frises sans icônes, ADR-0037) : le TYPE DE TEMPS (code WMO) de chaque heure, pour dessiner sous le nuage
    // ce qui tombe (gouttes, flocons, brouillard, éclair : visuel_sous_nuage.hpp). L'heure i est [serie_code_debut_s + 3600 i, + 3600).
    // `serie_code_debut_s` est `serie_debut_s` quand une série existe (nuages, pluie, température) ; sinon la première heure de
    // `heures`. Un code vaut 0..99 ou CODE_INCONNU (une heure que rien ne donne : jamais 0, qui est « ciel clair »).
    //   - `CodeHourly` : `code_hourly` de Vigie, tel quel (336 heures au plus). Son grain réel est celui des autres séries au-delà de
    //     +72 h (`grain_source_h`) : les heures voisines d'un même pas se répètent.
    //   - `HeuresPuisJour` (Vigie sans `code_hourly`) : le code de chaque heure de `hourly` (72 h) puis, pour chaque heure d'un jour
    //     plus loin, le code de ce JOUR (`daily[].code`) : pas un code horaire, et il ne se dessine pas comme tel.
    // `serie_code_horaire_nb` : les premières heures de la série dont le code est vraiment celui de l'heure (jamais le code d'un
    // jour, jamais au-delà du grain horaire de la source) ; au-delà, `grain_source_h` dit le pas, ou le code est celui du jour.
    int serie_code_nb =
        0; // 0..PREV_SERIE_MAX : heures de la série qui portent un code (les suivantes sont CODE_INCONNU)
    std::int64_t serie_code_debut_s = 0;
    SourceSerieCode serie_code_source = SourceSerieCode::Aucune;
    int serie_code_horaire_nb = 0;
    std::uint8_t serie_code[PREV_SERIE_MAX] = {};

    // Ajouté le 10/12/2026 (ADR-0037) : les pas de 15 min d'AROME-PI (`short_term` de Vigie, France seulement ; ailleurs 0 pas). Le
    // pas k est [aromepi_debut_s + 900 k, + 900) ; Vigie écrit la FIN de chaque pas (`time_utc`), le début est lu une fois en moins.
    int nb_aromepi = 0; // 0..PREV_AROMEPI_MAX
    std::int64_t aromepi_debut_s = 0;
    int aromepi_pas_s = 0; // 900
    PasAromePi aromepi[PREV_AROMEPI_MAX] = {};

    // Pluie proche : pas de `proche_pas_s` secondes (300 radar PIAF, 900 modèles) à partir de `proche_debut_s`. Toujours une
    // INTENSITÉ (mm/h × 100), pour que les bâtonnets aient la même échelle quelle que soit la source : un cumul de 15 min est
    // multiplié par 4. Le lot « données » recale le premier pas sur ce que la source dit (voir `RainNowcast` de vigie_api).
    int nb_proche = 0; // 0..PREV_PROCHE_MAX
    std::int64_t proche_debut_s = 0;
    int proche_pas_s = 0;
    SourcePluieProche proche_source = SourcePluieProche::Aucune;
    std::int16_t proche_cent_mm_h[PREV_PROCHE_MAX] = {}; // INCONNU_DIX si inconnue

    // Ajouté le 13/12/2026 (le trajet de la lune dans le ciel dessiné, comme la carte de Home Assistant) : les passages de la Lune, dans
    // l'ordre du temps. 0 passage : une Vigie sans le bloc `moon` (avant vigie-api#279) ou un autre fournisseur ; rien n'est alors dessiné.
    int nb_lune = 0; // 0..PREV_LUNE_MAX
    PassageLune lune[PREV_LUNE_MAX] = {};

    // Ajouté le 20/12/2026 (l'orage dans les trois styles de la carte Vigie de Home Assistant, vigie-api#401) : l'orage d'AROME
    // (`storms.hours`, France seulement), heure UTC par heure depuis `orage_debut_s` : -1 une heure qu'AROME ne couvre pas, 0 aucun,
    // 1 possible, 2 probable, 3 fort. 0 heure : une réponse sans `storms` (hors de France, un autre fournisseur) ; l'orage vient alors
    // du code de l'heure (sous_nuage::niveau_orage).
    int nb_orage = 0; // 0..PREV_ORAGE_MAX
    std::int64_t orage_debut_s = 0;
    std::int8_t orage_niveau[PREV_ORAGE_MAX] = {};

    // Ajouté le 20/12/2026 (« il pleut » mesuré, la carte Vigie de Home Assistant, vigie-api#408, ADR 0100 de vigie-api) : ce que le
    // radar mesure au lieu (`rain_nowcast.wet_now`, quand `wet_now_source` vaut « radar ») et l'heure de son image (`radar_utc`).
    // -1 : pas de mesure (une autre source, un autre fournisseur, une Vigie plus ancienne) ; 0 sec ; 1 il pleut. Son débit, mm/h × 100
    // (`radar_mm_h`, ou s'il est nul le plus fort à moins d'un kilomètre, `radar_near_mm_h`) : INCONNU_DIX s'il n'est pas lu.
    std::int8_t pluie_mesuree = -1;
    std::int64_t radar_s = 0;
    int radar_cent_mm_h = INCONNU_DIX;

    // Ajouté le 26/12/2026 (le brouillard mesuré, ADR-0053 ; `measured_fog` de Vigie, vigie-api ADR 0123) : l'heure où une station du sol
    // proche a mesuré du brouillard, sa position et l'âge jusqu'auquel la mesure se dit. 0 : aucun brouillard mesuré (ou pas de mesure,
    // hors de France, un autre fournisseur, une Vigie plus ancienne).
    std::int64_t brouillard_s = 0;
    std::int32_t brouillard_lat_e5 = 0;
    std::int32_t brouillard_lon_e5 = 0;
    std::int32_t brouillard_valable_s = 0;
};

static_assert(grain_source_h(0) == 1 && grain_source_h(71) == 1 && grain_source_h(72) == 3 &&
                  grain_source_h(143) == 3 && grain_source_h(144) == 6 && grain_source_h(335) == 6 &&
                  grain_source_h(-5) == 1,
              "le grain réel des sources : 1 h, puis 3 h dès +72 h, puis 6 h dès +144 h");

static_assert(sizeof(Previsions) < 12 * 1024,
              "Previsions doit rester petite : relire le commentaire de taille en tête");

} // namespace ecran::visuel
