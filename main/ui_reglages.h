// Écrans de réglages et installation guidée (ADR-0007) : ce que l'extérieur appelle. Le détail (pile d'écrans, rangées, éditeurs) est
// dans ui_reglages_interne.h et reste privé. LVGL pur : le rendu PC (tools/rendu) compile ces fichiers tels quels.
#pragma once

#include <cstddef>
#include <cstdint>

#include "lvgl.h"

#include "ecran/hote_reglages.hpp"

namespace ecran {

// Tout ce qu'il faut pour dessiner : le conteneur plein écran qui reçoit les écrans, la police, la taille LOGIQUE de l'écran
// (rotation comprise : 1280x720, 720x1280, 1024x600...), l'hôte (mémoire permanente, Wi-Fi, lieu) et ce qu'il faut faire quand la
// personne quitte l'interface par « Retour » sur le premier écran.
struct ContexteReglages {
    lv_obj_t *racine = nullptr;   // conteneur sans disposition (ni flex ni grille), de la taille de l'écran
    const uint8_t *ttf = nullptr; // Roboto Bold embarquée (main/assets/roboto_700.ttf)
    std::size_t ttf_taille = 0;
    int32_t largeur = 0;
    int32_t hauteur = 0;
    HoteReglages *hote = nullptr;
    void (*fermer)() = nullptr; // rend la main à l'écran principal ; peut être nul (rendu PC)
    // Réglages > Appareil > « Diagnostic » : charge l'écran de diagnostic existant (ecran_principal_ouvrir_diagnostic). Nul : la ligne est
    // dessinée mais ne fait rien (rendu PC, installation guidée).
    void (*ouvrir_diagnostic)() = nullptr;
};

// La liste des réglages (six sections). Efface ce que l'interface avait dessiné avant.
void ui_reglages_creer(const ContexteReglages &ctx);

// L'installation guidée (six étapes, sept si l'assistant est déjà réglé), à l'étape que `hote->progression()` donne (carte neuve : la langue). Chaque « Continuer »
// écrit la progression auprès de l'hôte, un redémarrage au milieu reprend donc au même endroit.
void ui_installation_creer(const ContexteReglages &ctx);

// La mémoire des réglages ne s'ouvre pas (BootInfo::reglages_lisibles) : le dit, et que rien n'est effacé (sauf si `effaces`), avec « Redémarrer » et
// « Continuer » (`ctx.fermer`, sans réglages). `redemarrer` peut être nul (rendu PC).
void ui_memoire_illisible_creer(const ContexteReglages &ctx, bool effaces, void (*redemarrer)());

// Ouvre un écran précis (essais et rendu PC ; l'appareil n'en a pas besoin). Un chemin = une base, puis éventuellement « / » et un
// écran ouvert par-dessus :
//   bases : « liste », « section:<n>[:<onglet>] » (n = 0 à 5), « etape:<n> » (installation, n = 1 à 7) ;
//   par-dessus : « wifi », « wifi-mdp:<ssid> », « connexion:<ssid>[:<mot de passe>] », « ville », « spot » (ajouter un spot de mer :
//   la liste de Vigie et sa recherche), « editeur:<identifiant du réglage> ».
// Exemples : « section:4:1 », « etape:2/wifi », « section:0/connexion:Maison:secret123 », « section:1:2/spot ».
void ui_aller(const char *chemin);

// Comme si la personne venait de toucher sa langue à la première étape (« Continuer » devient possible). Rendu PC et essais.
void ui_simuler_langue_choisie();

// Pose `texte` dans le champ de l'éditeur affiché, comme si on l'avait tapé ; `valider` touche ensuite « OK » (rendu PC et essais).
void ui_simuler_saisie(const char *texte, bool valider = false);

} // namespace ecran

namespace ecran {

// Supprime ce que l'interface a construit (pile d'écrans, champs, minuteries). À appeler quand `ContexteReglages::fermer` est
// appelé et AVANT de supprimer la racine : sinon la prochaine ouverture toucherait des objets déjà supprimés.
void ui_reglages_liberer();

} // namespace ecran

// Appelé par la roue d'appui long de l'écran principal (entrée « Réglages », ADR-0021) : ouvre la liste des réglages sur un écran à part, l'écran principal reste
// dessous, intact. Défini dans ui_reglages_ouvrir.cpp (colle du firmware : afficheur de la carte, hôte, police), jamais compilé
// par le rendu PC. À appeler dans la tâche LVGL, verrou pris.
void ui_reglages_ouvrir();

// À appeler UNE fois après le chargement de l'écran principal : ouvre l'installation guidée si l'hôte dit qu'elle n'est pas terminée
// (carte neuve, ou redémarrage au milieu : elle reprend à l'étape où elle était). Sans effet si elle est terminée.
void ui_installation_ouvrir_si_necessaire();

// Au démarrage, à la place de l'installation, quand la mémoire des réglages ne s'ouvre pas.
void ui_memoire_illisible_ouvrir(bool effaces);
