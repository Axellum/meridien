// La trace du dernier plantage (ADR-0051) : prise pendant le plantage dans une mémoire que le redémarrage n'efface pas, rangée en
// mémoire permanente au démarrage suivant, puis lisible au journal série, par la commande série « plantage » et par GET /api/system.
#pragma once

#include <cstddef>

#include "boot_info.h"
#include "ecran/trace_plantage.hpp" // LIGNE_MAX : la place de la ligne

namespace ecran {

// À appeler une fois au démarrage, juste après boot_info_load() (la NVS doit être ouverte). Range la trace d'un plantage qui vient
// d'avoir lieu et écrit la dernière connue au journal.
void trace_plantage_demarrer(const BootInfo &boot);

// Écrit la dernière trace connue en une ligne ; faux (et texte vide) s'il n'y en a aucune. Sûre depuis n'importe quelle tâche après
// trace_plantage_demarrer().
bool trace_plantage_texte(char *sortie, std::size_t capacite);

} // namespace ecran
