// Quand un long calcul doit-il rendre la main ? Noyau pur, testé sur PC.
//
// La mise à jour de l'accueil, qui refait ses ciels, prenait 4,5 à 4,8 s d'une traite sur la 7B. Au-delà de 5 s sans que la tâche
// d'inactivité du cœur 0 ait tourné, le chien de garde écrit un rapport depuis une interruption : 10 ms pendant lesquelles l'image de
// la 7B n'est plus relancée (docs/mesures/flash-blanc-7b.md). Le calcul se coupe donc de lui-même, bien avant.
#pragma once

#include <cstdint>

namespace ecran::souffle {

inline constexpr std::uint32_t PERIODE_MS = 200; // une pause au plus tous les 200 ms de calcul : 1 % du temps

struct Souffle {
    std::uint32_t dernier_ms = 0;

    // Faut-il une pause à l'instant `maintenant_ms` (compteur de millisecondes de 32 bits, qui repasse par zéro tous les 49 jours) ?
    // Oui note l'instant.
    constexpr bool il_est_temps(std::uint32_t maintenant_ms) noexcept {
        if (maintenant_ms - dernier_ms < PERIODE_MS) {
            return false;
        }
        dernier_ms = maintenant_ms;
        return true;
    }
};

} // namespace ecran::souffle
