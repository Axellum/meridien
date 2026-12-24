// Noyau pur : la GARDE DU WI-FI, le filet qui relance une connexion restée muette.
//
// Pourquoi : une coupure franche (box éteinte, réseau hors de portée) se répare déjà toute seule, chaque échec donnant un événement
// qui réarme une tentative (main/reseau.cpp). Et une box dont le service d'adresses revient tard donne une adresse sans aide : lwIP la
// redemande sans fin, toutes les 4 s au plus. Restent deux situations muettes, où rien ne quittait le réseau pour s'y relier de
// nouveau (lues dans le code, jamais observées sur une carte) :
//  - associé au point d'accès de notre côté, mais plus du sien : aucune demande d'adresse n'aboutit ;
//  - une tentative acceptée par la radio, puis plus rien (le C6 n'annonce ni réussite ni échec).
//
// La garde regarde l'état toutes les PERIODE_MS et, après un silence de SILENCE_MS sans adresse, demande une fois de quitter le réseau
// et de s'y reconnecter. L'attente double à chaque relance sans effet, jusqu'à SILENCE_MAX_MS. Elle ne redémarre JAMAIS l'écran.
//
// Elle ne fait que DÉCIDER ; l'exécution (esp_wifi_disconnect, minuteurs) est dans main/reseau.cpp, essayée seulement sur la carte.
// Un seul contexte l'appelle (la boucle d'événements du système) : aucun verrou.
#pragma once

#include <cstdint>

namespace ecran::wifi {

inline constexpr std::int64_t PERIODE_GARDE_MS = 15000;
// Large devant les demandes d'adresse de lwIP (4 s d'écart au plus) : une box seulement lente a répondu bien avant.
inline constexpr std::int64_t SILENCE_MS = 90000;
inline constexpr std::int64_t SILENCE_MAX_MS = 600000;

// Ce que la garde voit à chaque passage.
struct VueGarde {
    bool reseau_connu = false;  // un réseau est à retrouver
    bool occupe = false;        // un essai de nouveau réseau ou une recherche est en cours : ne pas s'en mêler
    bool adresse = false;       // une adresse IP est tenue
    bool associe = false;       // associé au point d'accès
    std::uint32_t coupures = 0; // compteur de coupures : il avance à chaque tentative ratée, donc la boucle normale vit
};

struct Garde {
    bool en_attente = false; // hors ligne : depuis_ms, associe et coupures sont valables
    bool associe = false;
    std::uint32_t coupures = 0;
    std::int64_t depuis_ms = 0; // dernier signe de vie (ou dernière relance)
    std::int64_t silence_ms = SILENCE_MS;
};

struct SortieGarde {
    Garde etat;
    bool relancer = false; // quitter le réseau et s'y reconnecter
};

constexpr SortieGarde garde_passage(Garde g, const VueGarde &v, std::int64_t maintenant_ms) noexcept {
    SortieGarde s;
    if (!v.reseau_connu || v.occupe || v.adresse) {
        return s; // tout va bien, ou quelqu'un d'autre s'en occupe : la garde repart de zéro
    }
    const bool signe = !g.en_attente || g.associe != v.associe || g.coupures != v.coupures;
    if (signe) {
        // L'attente déjà doublée est gardée : seule une adresse IP prouve que la relance a servi.
        g.en_attente = true;
        g.associe = v.associe;
        g.coupures = v.coupures;
        g.depuis_ms = maintenant_ms;
    } else if (maintenant_ms - g.depuis_ms >= g.silence_ms) {
        s.relancer = true;
        g.depuis_ms = maintenant_ms;
        g.silence_ms = g.silence_ms * 2 < SILENCE_MAX_MS ? g.silence_ms * 2 : SILENCE_MAX_MS;
    }
    s.etat = g;
    return s;
}

} // namespace ecran::wifi
