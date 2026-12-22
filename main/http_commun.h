// Client HTTPS commun : un aller-retour GET qui rend le corps de la réponse, décompressé s'il est en gzip.
//
// C'est le SEUL chemin HTTPS du firmware vers Internet : la météo (main/meteo_client.cpp), les alertes de Vigie
// (main/vigie_client.cpp), la mer (main/mer_client.cpp), la liste des spots (main/mer_liste_client.cpp) et la recherche de ville
// (main/geocodage.cpp) l'appellent ; aucun autre fichier n'appelle `esp_http_client_init`. Ce module ne connaît aucun serveur :
// l'appelant donne l'adresse, le User-Agent et l'en-tête Accept, et reçoit le texte.
// Ce qu'il fait pour l'appelant :
//   - envoie `Accept-Encoding: gzip` et, si le serveur répond en gzip, rend le texte DÉCOMPRESSÉ (la réponse d'Open-Meteo passe de
//     4,4 Ko à 1,5 Ko sur le fil) ; une réponse non compressée reste acceptée telle quelle ;
//   - décompresse avec `tinfl_decompress` de la ROM de l'ESP32-P4 (aucun code de décompression de plus dans la flash) et vérifie le
//     CRC32 et la taille écrits dans le pied du fichier gzip (noyau pur : components/core/include/ecran/gzip.hpp, testé sur le PC) ;
//   - refuse toute redirection (HTTP 301, 302, 303, 307, 308 : issue `Http`, statut au journal). ESP-IDF 5.5.5 les suit par défaut
//     (dix au plus, vers n'importe quel hôte https dont le certificat est valide) ; aucune adresse que construit l'appareil n'est
//     redirigée (relevé du 11/11/2026 : Open-Meteo, MET Norway, NWS à quatre décimales, Vigie, géocodage ; le NWS à deux décimales le 21/12/2026), et une redirection
//     emmènerait la position de l'appareil chez un hôte que personne n'a choisi ;
//   - prend le verrou TLS commun (verrou_tls.h) autour de la connexion : de `esp_http_client_init` à `esp_http_client_cleanup`, et
//     pas pendant la décompression ;
//   - garde les tampons (réponse reçue, texte décompressé, décompresseur de 11 Ko) en PSRAM, jamais sur la pile de 12 Ko de la
//     tâche (la prise de contact TLS en demande plusieurs Ko), et les rend avant de sortir ;
//   - ne met JAMAIS l'adresse au journal (elle contient la position de l'appareil) : seulement les tailles et le statut ;
//   - lit les en-têtes `Expires` et `Last-Modified` (dates HTTP, ecran/iso8601.hpp) et les rend en secondes UNIX : MET Norway et le
//     NWS demandent de ne pas redemander avant `Expires` (ecran/meteo_rythme_natif.hpp). Une date absente ou illisible vaut 0.
// Une réponse de serveur n'est jamais crue : trop grande, gzip qui gonfle au-delà du tampon, flux ou pied faux, `Content-Encoding`
// inconnu ou menteur : refusée avec une issue précise, jamais lue à moitié.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ecran::client_http {

// Taille par défaut du tampon de réception ET du tampon de texte décompressé : 64 Ko chacun, en PSRAM, rendus après chaque essai.
// Pourquoi 64 Ko par défaut : la réponse d'Open-Meteo, seule connue quand ce client a été écrit, y tient largement. Relevé du
// 07/11/2026 (test/host/donnees/) : Open-Meteo, réponse riche (courant, 24 heures, 7 jours, quarts d'heure) 4 427 à 4 685 octets
// bruts, 1 300 à 1 600 octets gzippés environ (mesuré ici : Lyon 1 498 → 4 443, Sydney 1 626 → 4 575). Les réponses de MET Norway
// (jusqu'à 90 783 octets, mesuré) et du NWS (jusqu'à 240 402 octets, mesuré) NE TIENNENT PAS dans 64 Ko : elles demandent leur propre
// borne par requête (`Requete::taille_max`, ecran/meteo_requete_fournisseurs.hpp ; ce commentaire disait, d'après un chiffre de la
// mission non remesuré, 40 712 octets pour MET Norway : c'était faux). Une réponse plus grande que la borne est REFUSÉE
// (`Issue::TropGrand`), jamais lue à moitié. La borne est aussi celle d'une « bombe » gzip : un flux de quelques centaines d'octets
// qui gonfle de plusieurs mégaoctets s'arrête au tampon. Pourquoi en PSRAM : un tampon de plusieurs Ko en RAM interne mangerait le
// budget de la prise de contact TLS (docs/mesures/memoire-interne.md).
inline constexpr size_t kTailleTampon = 64 * 1024;
// La plus grande taille qu'une requête peut demander pour ses tampons (`Requete::taille_max`) : au-delà, la requête n'est pas envoyée.
// Les fournisseurs lus directement ont de plus grandes réponses (MET Norway jusqu'à 91 Ko, la grille du NWS jusqu'à 240 Ko, mesurés
// le 07/11/2026) : chacun donne sa borne (ecran/meteo_requete_fournisseurs.hpp).
inline constexpr size_t kTailleMaxAbsolue = 1024 * 1024;

enum class Issue : uint8_t {
    Ok,
    Memoire,        // pas de place en PSRAM pour un tampon
    Requete,        // adresse, User-Agent ou Accept absents (ou fonction de lecture absente) : rien n'est envoyé
    Reseau,         // DNS, connexion, TLS, délai dépassé ou verrou TLS occupé trop longtemps
    Http,           // le serveur a répondu autre chose que 200 (redirection comprise : jamais suivie)
    TropDeRequetes, // HTTP 429
    TropGrand,      // réponse (ou texte décompressé) au-delà du tampon
    Illisible, // 200, mais la réponse n'est pas celle qu'on attend : gzip faux, Content-Encoding inconnu, lecture refusée
};

// Mémoire libre à un instant : l'appelant la journalise autour de la requête (la prise de contact TLS est le pic de RAM interne).
struct Memoire {
    size_t interne = 0;      // octets libres en RAM interne
    size_t interne_bloc = 0; // plus grand bloc libre en RAM interne
    size_t interne_min = 0;  // minimum de RAM interne libre depuis le démarrage
    size_t psram = 0;        // octets libres en PSRAM
    // Pas de « plus grand bloc libre en PSRAM » : ESP-IDF le trouve en parcourant tout le tas, interruptions coupées, des milliers de
    // blocs avec l'interface de LVGL : jusqu'à 1,4 ms mesurée sur la 7B, dont la dalle n'attend pas (docs/mesures/flash-blanc-7b.md).
};

Memoire mesurer_memoire();

struct Requete {
    // Les trois premiers champs sont OBLIGATOIRES (texte non vide, vivant pendant l'appel) : sans eux la requête n'est pas envoyée
    // (`Issue::Requete`). Un fournisseur peut refuser une requête sans identité (MET Norway exige un User-Agent qui l'identifie).
    const char *adresse = nullptr; // « https://… »
    const char *user_agent =
        nullptr;                  // qui parle : nom de l'appareil et, si le fournisseur l'exige, un moyen de le joindre
    const char *accept = nullptr; // type de réponse attendu, par exemple « application/json »
    int delai_ms = 15000;         // connexion, TLS et lecture : au-delà, l'essai est un échec
    // Plus grande réponse acceptée, en octets : la même borne pour ce qui arrive sur le fil ET pour le texte décompressé, deux tampons
    // en PSRAM le temps de la requête. 0 ou au-delà de `kTailleMaxAbsolue` : la requête n'est pas envoyée (`Issue::Requete`).
    size_t taille_max = kTailleTampon;
    uint32_t attente_verrou_tls_ms = 40000; // une recherche de ville tient le verrou 8 s au plus (geocodage.cpp)
    // Tampon d'envoi d'esp_http_client (`buffer_size_tx`) : la ligne de requête et le premier en-tête doivent y tenir. 1024 suffit à
    // la plus longue ligne de requête d'Open-Meteo (879 octets) ; la recherche de ville en demande 1536 (80 caractères accentués encodés).
    int taille_envoi = 1024;
};

struct Reponse {
    Issue issue = Issue::Reseau;
    int statut_http = 0;
    size_t octets_fil = 0;          // octets reçus sur le fil (compressés ou non)
    size_t octets = 0;              // octets du texte rendu à l'appelant (décompressé)
    bool gzip = false;              // la réponse était compressée
    int duree_ms = 0;               // l'aller-retour réseau seulement (la décompression n'y est pas)
    int duree_decompression_us = 0; // décompression gzip (0 : réponse non compressée)
    bool connecte = false;          // la connexion TLS a été établie
    int64_t expires_s = 0;  // en-tête `Expires` de la réponse finale, en secondes UNIX ; 0 : absent ou illisible
    int64_t modifiee_s = 0; // en-tête `Last-Modified`, en secondes UNIX ; 0 : absent ou illisible
    Memoire
        apres_connexion{}; // mémoire mesurée une fois la connexion TLS établie : là où la RAM interne est la plus sollicitée
};

// Reçoit le texte décompressé. `corps` n'existe que pendant l'appel : le copier ou en extraire ce qu'il faut avant de rendre la
// main. Rend faux si la réponse n'est pas celle qu'on attend (l'issue est alors `Issue::Illisible`).
using LireCorps = bool (*)(std::string_view corps, void *utilisateur);

// Un GET complet. Les tampons sont pris en PSRAM et rendus avant de sortir ; `lire` est appelée une seule fois, seulement pour une
// réponse 200 complète et valide, hors du verrou TLS (la connexion est déjà fermée). L'issue `Ok` veut dire que `lire` a rendu vrai.
Reponse obtenir(const Requete &requete, LireCorps lire, void *utilisateur);

} // namespace ecran::client_http
