// Noyau pur : la requête de la MÉTÉO à Vigie (`GET /v1/point`) et son rythme. C++17 standard, aucun include ESP-IDF, pas de flottant,
// aucune horloge ni aléa (l'appelant injecte l'heure et un octet aléatoire). Décision et mesures : ADR-0031, docs/mesures/vigie-meteo.md.
//
// Route : GET <adresse>/v1/point?lat=…&lon=…&cell=0.05&compact=false, la même que l'appli Android de Vigie pour son accueil
// (vigie_web/android, VigieRepository.loadProgressive). `compact=false` ajoute les 72 heures (`hourly`), les séries de 14 jours
// (`rain_hourly`, `sky_hourly`) et la qualité de l'air heure par heure ; sans lui la réponse tient sous 16 Ko mais n'a pas d'heures.
// Les coordonnées partent au NŒUD de 0,05 ° le plus proche, avec `cell=0.05`, comme pour les alertes et les normales (ADR-0047,
// position_envoyee.hpp ; ADR 0092 de vigie-api : avec `cell`, l'API refuse une position qui n'est pas un nœud). La prévision de Vigie
// est celle de cette maille de toute façon ; le radar de l'heure, le court terme, l'air et les dangers sont alors ceux du nœud.
// Aucun autre paramètre : `device_type` ne change que le nombre de dangers lointains listés (vigie_api, aggregator.py), `lang`
// n'existe pas sur cette route.
//
// L'adresse de base est celle des alertes (ADR-0009, réglage « adresse de Vigie ») : `vigie::normaliser_adresse` la nettoie et refuse
// tout ce qui n'est pas https://.
//
// Rythme (ADR-0031). La route `/v1/point` est la seule que l'instance publique limite par adresse IP : 10 requêtes par minute
// (vigie_web/android, PointGate.kt). Sa réponse porte `Cache-Control: public, max-age=450, s-maxage=900` (relevé le 09/12/2026) :
//   - après une réponse lue : 10 minutes, plus un dixième au plus d'aléa. Assez souvent pour que la pluie du radar (PIAF, refaite
//     toutes les 5 minutes, une heure devant) couvre toujours au moins 50 minutes à venir ; jamais avant que la réponse précédente ait
//     dépassé son `max-age` de 7 min 30 ; six requêtes par heure, soit 1 % de ce que l'instance accepte d'une adresse ;
//   - après un échec : la météo vient tout de suite de la source de repli (Open-Meteo, MET Norway ou le NWS, ADR-0014), et Vigie
//     n'est pas redemandé avant 5, 10, 20 puis 30 minutes au plus ; après un HTTP 429 ou 503 (« ralentissez ») : 30 minutes au moins.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "ecran/vigie_requete.hpp"

namespace ecran::vigie_point {

inline constexpr std::string_view REQUETE_DEBUT = "/v1/point?lat=";
inline constexpr std::string_view REQUETE_MILIEU = "&lon=";
inline constexpr std::string_view REQUETE_CELLULE = "&cell=";
inline constexpr std::string_view REQUETE_FIN = "&compact=false";

// Plus grand tampon nécessaire, zéro final compris : adresse de base + chemin + « -90.00 » + « &lon= » + « -180.00 » + « &cell=0.05 »
// + la fin.
inline constexpr std::size_t TAILLE_REQUETE_MAX = vigie::ADRESSE_MAX + REQUETE_DEBUT.size() +
                                                  position_envoyee::LATITUDE_TEXTE_MAX + REQUETE_MILIEU.size() +
                                                  position_envoyee::LONGITUDE_TEXTE_MAX + REQUETE_CELLULE.size() +
                                                  position_envoyee::CELLULE_VIGIE.size() + REQUETE_FIN.size() + 1;

// Plus grande réponse acceptée (sur le fil comme décompressée), deux tampons en PSRAM le temps de la requête. Les réponses réelles du
// 09/12/2026 font 30,8 Ko (Fort-de-France, 35 heures) à 62,8 Ko (Lorient) décompressées, 5,5 à 11,4 Ko en gzip sur le fil
// (test/host/donnees/vigie_point_captures.json) ; près de la moitié est faite de blocs que l'écran ne lit pas (qualité de l'air heure
// par heure, orages, probabilités, dangers lointains, sécheresse) et qui grossissent avec l'actualité. 160 Ko laissent cette marge ;
// au-delà la réponse est REFUSÉE, jamais lue à moitié.
inline constexpr std::size_t TAILLE_REPONSE_MAX = 160 * 1024;

// Écrit l'adresse complète dans `sortie` (zéro final compris) et rend sa longueur sans le zéro. `adresse` doit être celle que
// `vigie::normaliser_adresse` a rendue. Rend 0, sans rien garantir sur `sortie`, si une coordonnée sort de -90..90 / -180..180 degrés,
// si l'adresse est vide ou trop longue, ou si `capacite` est trop petite.
constexpr std::size_t construire_requete(std::string_view adresse, std::int32_t latitude_e5, std::int32_t longitude_e5,
                                         char *sortie, std::size_t capacite) noexcept {
    if (sortie == nullptr || capacite == 0 || adresse.empty() || adresse.size() > vigie::ADRESSE_MAX)
        return 0;
    if (latitude_e5 < -vigie::LATITUDE_E5_MAX || latitude_e5 > vigie::LATITUDE_E5_MAX)
        return 0;
    if (longitude_e5 < -vigie::LONGITUDE_E5_MAX || longitude_e5 > vigie::LONGITUDE_E5_MAX)
        return 0;
    vigie::detail::Sortie s{sortie, capacite};
    s.texte(adresse);
    s.texte(REQUETE_DEBUT);
    position_envoyee::ecrire_centiemes(s, position_envoyee::noeud_vigie_e5(latitude_e5));
    s.texte(REQUETE_MILIEU);
    position_envoyee::ecrire_centiemes(s, position_envoyee::noeud_vigie_e5(longitude_e5));
    s.texte(REQUETE_CELLULE);
    s.texte(position_envoyee::CELLULE_VIGIE);
    s.texte(REQUETE_FIN);
    if (s.trop)
        return 0;
    sortie[s.n] = '\0';
    return s.n;
}

// ---- rythme --------------------------------------------------------------------------------------------------------------

inline constexpr std::int64_t PERIODE_S = 10 * 60;
inline constexpr std::int64_t PREMIER_REESSAI_S = 5 * 60;
inline constexpr std::int64_t PLAFOND_REESSAI_S = 30 * 60;
inline constexpr std::int64_t PAUSE_TROP_DE_REQUETES_S = 30 * 60;

// Secondes avant la prochaine requête à Vigie. `echecs_consecutifs` : 0 après une réponse lue. `trop_de_requetes` : le dernier échec
// était un HTTP 429 ou 503. `alea` : octet aléatoire fourni par l'appelant (un dixième de décalage au plus, pour que plusieurs écrans
// derrière la même adresse ne frappent pas à la même seconde).
constexpr std::int64_t delai_avant_essai_s(int echecs_consecutifs, bool trop_de_requetes, std::uint8_t alea) noexcept {
    std::int64_t base = PERIODE_S;
    if (echecs_consecutifs > 0) {
        base = PREMIER_REESSAI_S;
        for (int i = 1; i < echecs_consecutifs && base < PLAFOND_REESSAI_S; ++i)
            base *= 2; // s'arrête dès le plafond : pas de dépassement pour un très grand nombre d'échecs
        if (base > PLAFOND_REESSAI_S)
            base = PLAFOND_REESSAI_S;
    }
    if (trop_de_requetes && base < PAUSE_TROP_DE_REQUETES_S)
        base = PAUSE_TROP_DE_REQUETES_S;
    return base + (base / 10) * static_cast<std::int64_t>(alea) / 255;
}

} // namespace ecran::vigie_point
