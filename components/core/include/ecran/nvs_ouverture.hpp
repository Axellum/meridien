// Noyau pur : OUVRIR LA MÉMOIRE DES RÉGLAGES (NVS) SANS LES PERDRE.
//
// `nvs_flash_init()` peut échouer pour une raison passagère (mémoire vive, lecture de la flash) : effacer alors ferait perdre le Wi-Fi,
// le lieu et les clés pour rien. ESP-IDF ne demande de reformater que dans deux cas : plus aucune page libre, ou une partition écrite
// dans un autre format (documentation de `nvs_flash_init`). Une partition vierge s'ouvre sans erreur, il n'y a rien à reformater.
//
// Règle : un des deux cas prévus, vu DEUX fois de suite : reformater, une seule fois. Toute autre erreur : réessayer, puis démarrer sans
// réglages et le dire à l'écran (ui_reglages.h, ui_memoire_illisible_creer), sans rien effacer.
//
// La puce est derrière `Plateforme` (main/boot_info.cpp) : init() -> Etat, effacer() -> bool, attendre(ms). C++17 standard, aucun
// include ESP-IDF.
#pragma once

#include <cstdint>

namespace ecran::nvs_ouverture {

enum class Etat : std::uint8_t {
    Ouverte,
    PagesPleines, // ESP_ERR_NVS_NO_FREE_PAGES
    AutreFormat,  // ESP_ERR_NVS_NEW_VERSION_FOUND
    ErreurAutre,  // tout le reste : jamais une raison d'effacer
};

inline constexpr int ESSAIS_MAX = 5;
inline constexpr std::uint32_t ATTENTE_MS = 100; // entre deux essais : 0,4 s au plus sur un démarrage raté

struct Resultat {
    bool lisible = false;
    bool reformatee = false; // les réglages sont repartis de zéro
    int essais = 0;          // appels à init()
};

constexpr bool reformatage_prevu(Etat e) noexcept { return e == Etat::PagesPleines || e == Etat::AutreFormat; }

template <typename Plateforme> constexpr Resultat ouvrir(Plateforme &p) {
    Resultat r;
    Etat precedent = Etat::Ouverte;
    while (r.essais < ESSAIS_MAX) {
        if (r.essais > 0) {
            p.attendre(ATTENTE_MS);
        }
        const Etat e = p.init();
        ++r.essais;
        if (e == Etat::Ouverte) {
            r.lisible = true;
            return r;
        }
        if (!r.reformatee && reformatage_prevu(e) && e == precedent) {
            r.reformatee = p.effacer();
        }
        precedent = e;
    }
    return r;
}

} // namespace ecran::nvs_ouverture
