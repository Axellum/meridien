// Liaison entre les trois fichiers météo de l'appareil : l'état (meteo_etat.cpp), la zone (meteo_zone.cpp) et le client
// Open-Meteo (meteo_client.cpp). PAS pour l'interface ni la page de réglages : elles ne voient que meteo_etat.h et
// meteo_zone.h (contrats), qui ne changent pas. Exception (ADR-0014) : la colle de l'appareil qui nomme le service sous la météo
// (hote_appareil_esp.cpp pour l'écran, serveur_web.cpp pour la page) lit `meteo_etat_origine()` ; l'interface, elle, reçoit le nom
// par l'hôte (`ApercuMeteo::origine`, `MeteoVue::origine`).
#pragma once

#include <cstddef>
#include <cstdint>

#include "ecran/fournisseurs_meteo.hpp"
#include "ecran/meteo_riche.hpp"
#include "ecran/visuel_previsions.hpp"
#include "meteo_zone.h"

namespace ecran {

// ---- état (meteo_etat.cpp), écrit par le client --------------------------------------------------------------------

// Une réponse reçue, ou relue du cache : devient la météo courante, remet le compteur d'échecs à zéro et change le numéro de
// version (`MeteoDetail::version`). Rend faux, sans rien publier, si l'état n'a pas pu être alloué (ni PSRAM ni RAM interne).
// `origine` : le service qui a RÉELLEMENT donné cette météo. Ce n'est pas la source choisie : quand un service lu directement
// (MET Norway, NWS) échoue, la météo vient d'Open-Meteo (repli) et l'écran doit le dire (ADR-0014).
// `previsions` : les prévisions riches lues chez Vigie (ADR-0031), recopiées telles quelles ; nul : elles sont tirées de `meteo`
// (ecran/previsions_repli.hpp). `fournisseur` : pour une météo de Vigie sans `previsions` (relue du cache), le service qu'elle
// relayait ; ignoré sinon (avec `previsions`, c'est leur `source_texte`). `nuages_satellite_an` : de même, l'année du crédit d'EUMETSAT.
bool meteo_etat_publier(const meteo::Meteo &meteo,
                        meteo::fournisseurs::Famille origine = meteo::fournisseurs::Famille::OpenMeteo,
                        const visuel::Previsions *previsions = nullptr, const char *fournisseur = nullptr,
                        int nuages_satellite_an = 0);
// Le service qui a donné la météo publiée. `Famille::OpenMeteo` quand aucune météo n'est connue.
meteo::fournisseurs::Famille meteo_etat_origine();
// Le service que Vigie relaie pour la météo publiée (« Météo-France (AROME, ARPEGE) »), à créditer à sa place ; chaîne vide si la
// météo ne vient pas de Vigie ou qu'aucune n'est connue. Toujours terminé par un zéro (tronqué à `taille`, jamais au milieu d'un
// caractère : il vient de `Previsions::source_texte`, déjà coupé proprement, et `taille` vaut au moins visuel::PREV_SOURCE_MAX).
void meteo_etat_fournisseur(char *sortie, std::size_t taille);
// L'année du crédit d'EUMETSAT quand une image de Meteosat a servi aux nuages de la météo publiée ; 0 sinon (visuel_previsions.hpp).
int meteo_etat_nuages_satellite_an();
// Un essai raté de plus (réseau, HTTP, réponse illisible). Sans effet sur la météo déjà connue, qui reste lisible.
void meteo_etat_compter_echec();
// Le réseau est-il là pour demander la météo ? Sans lui, elle devient périmée à 30 minutes comme après trois échecs, mais aucun échec
// n'est compté (meteo::AttenteReseau). `monotone_s` : horloge esp_timer, en secondes ; `essai_du` : une requête attend le réseau.
void meteo_etat_reseau(bool present, std::int64_t monotone_s, bool essai_du);
// La zone a changé : la météo de l'ancien lieu ne s'affiche plus (`valide` repasse à faux, `meteo_detail_version()` à 0) jusqu'à
// la prochaine réponse.
void meteo_etat_oublier();
// Nombre d'essais ratés de suite depuis la dernière réponse.
int meteo_etat_echecs();
// Copie du relevé complet (prévisions des jours, lever et coucher du soleil, vent, pression...) pour l'écran principal, qui
// montre plus que MeteoEtat. Rend faux, sans rien écrire, s'il n'y a pas de relevé. `echecs` (peut être nul) : ce qu'attend
// meteo::est_perime (les essais ratés de suite, et l'absence de réseau).
// Ajout de la session ecran-visuel (le contrat meteo_etat.h, lui, ne change pas).
bool meteo_etat_lire_releve(meteo::Releve *sortie, int *echecs);

// ---- zone (meteo_zone.cpp), lue par le client ---------------------------------------------------------------------

struct PositionE5 {
    int32_t latitude_e5;
    int32_t longitude_e5;
    bool operator==(const PositionE5 &autre) const {
        return latitude_e5 == autre.latitude_e5 && longitude_e5 == autre.longitude_e5;
    }
};

// Zone courante et sa position exacte en e5 (centièmes de millième de degré) ; les requêtes en envoient une arrondie (ADR-0047).
void zone_lire_e5(ZoneMeteo *zone, PositionE5 *position);

// ---- client (meteo_client.cpp), appelé quand la zone enregistrée change de position --------------------------------

// Efface la météo de l'ancien lieu et réveille la tâche pour une requête immédiate.
void meteo_client_zone_changee();

// Même chose quand la SOURCE change (main/reglages.cpp) : efface en plus le relevé gardé en NVS (il est indexé par la position
// seulement : il montrerait la météo de l'ancienne source jusqu'à la prochaine réponse) et réveille la tâche.
void meteo_client_source_changee();

} // namespace ecran
