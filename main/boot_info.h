// Compteur de démarrages (NVS) et cause du dernier redémarrage.
#pragma once

#include <cstdint>

namespace ecran {

struct BootInfo {
    uint32_t boot_count;      // numéro de ce démarrage (1 au premier), gardé en NVS
    bool counter_persistent;  // faux si la NVS était illisible ou n'a pas pu écrire
    bool reglages_lisibles;   // faux : la NVS ne s'ouvre pas, on démarre sans réglages et l'écran le dit
    bool effacement_tente;    // la NVS vient d'être effacée, ou l'effacement a échoué en route
    const char *reset_reason; // cause du redémarrage, en français
};

// Ouvre la NVS (quand la reformater ou non : ecran/nvs_ouverture.hpp), incrémente et enregistre le compteur, lit la cause du
// redémarrage. À appeler une fois, au début.
BootInfo boot_info_load();

} // namespace ecran
