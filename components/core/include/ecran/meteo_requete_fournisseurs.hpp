// Noyau pur : adresses (URL) des requêtes MET Norway (Locationforecast) et NWS (api.weather.gov). C++17 standard, aucun include
// ESP-IDF, pas de flottant : les coordonnées arrivent en e5 (45,74906 ° = 4574906), comme pour Open-Meteo (meteo_requete.hpp).
//
// DEUX DÉCIMALES (environ 1 km), arrondies, comme vers tout tiers (ADR-0047, position_envoyee.hpp). MET Norway en accepte quatre au
// plus (https://api.met.no/doc/TermsOfService : « truncate the results to max 4 decimals to facilitate caching ») ; le NWS
// redirige (HTTP 301) une adresse qui en a plus de quatre (lu sur api.weather.gov/points le 07/11/2026,
// docs/mesures/fournisseurs-meteo.md) et répond sans redirection à deux, zéros finaux compris (`/points/39.70,-105.00` : HTTP 200,
// relevé le 21/12/2026).
//
// DEUX ÉTAPES POUR LE NWS. 1) `/points/{lat},{lon}` donne la maille (bureau, x, y) et le fuseau, ou HTTP 404 hors de la
// couverture ; 2) `/gridpoints/{bureau}/{x},{y}` donne les données. L'adresse de la seconde est RECONSTRUITE ici à partir de trois
// valeurs contrôlées (bureau = 3 lettres majuscules, x et y = entiers) et non copiée dans la réponse de la première : une réponse
// ne peut pas envoyer l'appareil ailleurs que sur api.weather.gov.
//
// L'identification est obligatoire chez les deux (MET : User-Agent propre à l'application avec un contact, sinon HTTP 403 ; NWS :
// en-tête User-Agent exigé). Le contact est l'adresse du dépôt, pas une adresse électronique ni une donnée personnelle.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "ecran/meteo_requete.hpp"
#include "ecran/position_envoyee.hpp"

namespace ecran::meteo::fournisseurs {

// Texte de l'en-tête `User-Agent` envoyé à MET Norway et au NWS. Le dépôt est privé tant que la publication n'est pas décidée
// (docs/publication.md) : le contact ne mène nulle part avant ce jour-là (docs/decisions/0014).
inline constexpr std::string_view USER_AGENT = "Meridien/ESP32-P4 github.com/Axellum/meridien";

namespace detail {

inline constexpr std::string_view METNO_DEBUT = "https://api.met.no/weatherapi/locationforecast/2.0/complete?lat=";
inline constexpr std::string_view METNO_MILIEU = "&lon=";
inline constexpr std::string_view NWS_POINTS_DEBUT = "https://api.weather.gov/points/";
inline constexpr std::string_view NWS_GRILLE_DEBUT = "https://api.weather.gov/gridpoints/";
// `Accept` demandé : la documentation des deux services donne ces types (GeoJSON pour le NWS).
inline constexpr std::string_view METNO_ACCEPT = "application/json";
inline constexpr std::string_view NWS_ACCEPT = "application/geo+json";

constexpr bool coordonnees_valides(std::int32_t latitude_e5, std::int32_t longitude_e5) noexcept {
    return latitude_e5 >= -LATITUDE_E5_MAX && latitude_e5 <= LATITUDE_E5_MAX && longitude_e5 >= -LONGITUDE_E5_MAX &&
           longitude_e5 <= LONGITUDE_E5_MAX;
}

constexpr void entier(ecran::meteo::detail::Sortie &s, std::int64_t v) noexcept {
    char chiffres[24] = {};
    int nb = 0;
    do {
        chiffres[nb++] = static_cast<char>('0' + v % 10);
        v /= 10;
    } while (v > 0);
    while (nb > 0)
        s.car(chiffres[--nb]);
}

} // namespace detail

// Plus grand tampon nécessaire, zéro final compris (« -90.00 » et « -180.00 »).
inline constexpr std::size_t TAILLE_REQUETE_METNO_MAX =
    detail::METNO_DEBUT.size() + position_envoyee::LATITUDE_TEXTE_MAX + detail::METNO_MILIEU.size() +
    position_envoyee::LONGITUDE_TEXTE_MAX + 1;
inline constexpr std::size_t TAILLE_REQUETE_NWS_POINTS_MAX = detail::NWS_POINTS_DEBUT.size() +
                                                             position_envoyee::LATITUDE_TEXTE_MAX + 1 +
                                                             position_envoyee::LONGITUDE_TEXTE_MAX + 1;
// x et y : 4 chiffres au plus, bureau : 3 lettres.
inline constexpr std::size_t TAILLE_REQUETE_NWS_GRILLE_MAX = detail::NWS_GRILLE_DEBUT.size() + 3 + 1 + 4 + 1 + 4 + 1;
// Les mêmes valeurs en texte terminé par un zéro, pour le client réseau (main/http_commun.h).
inline constexpr const char *ACCEPT_METNO = detail::METNO_ACCEPT.data();
inline constexpr const char *ACCEPT_NWS = detail::NWS_ACCEPT.data();

// Plus grande réponse acceptée, par requête (octets sur le fil ET octets décompressés : `client_http::Requete::taille_max`). Les
// plus grandes réponses RÉELLES du 07/11/2026 (test/host/donnees/) : MET Norway 90 783 octets (Tromsø, 91 pas de temps), grille du
// NWS 240 402 octets (San Juan), /points 3 937 octets. Marge d'environ 1,7 fois la plus grande ; une réponse plus grande est refusée
// (jamais lue à moitié) et l'appareil se replie sur Open-Meteo. Deux tampons de cette taille en PSRAM le temps de la requête.
inline constexpr std::size_t TAILLE_REPONSE_METNO_MAX = 160 * 1024;
inline constexpr std::size_t TAILLE_REPONSE_NWS_POINTS_MAX =
    64 * 1024; // 16 fois la réponse réelle ; la borne du client commun
inline constexpr std::size_t TAILLE_REPONSE_NWS_GRILLE_MAX = 384 * 1024;
inline constexpr std::size_t TAILLE_REQUETE_FOURNISSEURS_MAX =
    TAILLE_REQUETE_METNO_MAX > TAILLE_REQUETE_NWS_GRILLE_MAX ? TAILLE_REQUETE_METNO_MAX : TAILLE_REQUETE_NWS_GRILLE_MAX;

// Écrit l'adresse dans `sortie` (zéro final compris) et rend sa longueur sans le zéro. Rend 0 si une coordonnée sort de
// -90..90 / -180..180 degrés ou si `capacite` est trop petite.
constexpr std::size_t construire_requete_metno(std::int32_t latitude_e5, std::int32_t longitude_e5, char *sortie,
                                               std::size_t capacite) noexcept {
    if (sortie == nullptr || capacite == 0 || !detail::coordonnees_valides(latitude_e5, longitude_e5))
        return 0;
    ecran::meteo::detail::Sortie s{sortie, capacite};
    s.texte(detail::METNO_DEBUT);
    position_envoyee::ecrire_centiemes(s, latitude_e5);
    s.texte(detail::METNO_MILIEU);
    position_envoyee::ecrire_centiemes(s, longitude_e5);
    if (s.trop)
        return 0;
    sortie[s.n] = '\0';
    return s.n;
}

// Première étape du NWS : la maille de cette position.
constexpr std::size_t construire_requete_nws_points(std::int32_t latitude_e5, std::int32_t longitude_e5, char *sortie,
                                                    std::size_t capacite) noexcept {
    if (sortie == nullptr || capacite == 0 || !detail::coordonnees_valides(latitude_e5, longitude_e5))
        return 0;
    ecran::meteo::detail::Sortie s{sortie, capacite};
    s.texte(detail::NWS_POINTS_DEBUT);
    position_envoyee::ecrire_centiemes(s, latitude_e5);
    s.car(',');
    position_envoyee::ecrire_centiemes(s, longitude_e5);
    if (s.trop)
        return 0;
    sortie[s.n] = '\0';
    return s.n;
}

// Le bureau du NWS est un code de TROIS lettres majuscules (« OKX », « HFO »). Rien d'autre n'entre dans l'adresse.
constexpr bool bureau_nws_valide(std::string_view bureau) noexcept {
    if (bureau.size() != 3)
        return false;
    for (const char c : bureau) {
        if (c < 'A' || c > 'Z')
            return false;
    }
    return true;
}

inline constexpr int MAILLE_NWS_MAX = 9999; // x et y : quelques centaines dans la réalité ; quatre chiffres au plus ici

// Seconde étape du NWS : les données de la maille (bureau, x, y) rendue par la première. Rend 0 si le bureau n'est pas trois
// lettres majuscules ou si x ou y sort de 0..MAILLE_NWS_MAX.
constexpr std::size_t construire_requete_nws_grille(std::string_view bureau, int x, int y, char *sortie,
                                                    std::size_t capacite) noexcept {
    if (sortie == nullptr || capacite == 0 || !bureau_nws_valide(bureau) || x < 0 || x > MAILLE_NWS_MAX || y < 0 ||
        y > MAILLE_NWS_MAX)
        return 0;
    ecran::meteo::detail::Sortie s{sortie, capacite};
    s.texte(detail::NWS_GRILLE_DEBUT);
    s.texte(bureau);
    s.car('/');
    detail::entier(s, x);
    s.car(',');
    detail::entier(s, y);
    if (s.trop)
        return 0;
    sortie[s.n] = '\0';
    return s.n;
}

} // namespace ecran::meteo::fournisseurs
