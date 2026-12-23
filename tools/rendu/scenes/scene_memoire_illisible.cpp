// Scène « memoire_illisible » : la mémoire des réglages ne s'ouvre pas au démarrage (main/ui_memoire_illisible.cpp), compilée telle quelle.
//
// Directives lues par tools/rendu/rendre.py (une scène = ce seul fichier ; voir docs/outils.md) :
// rendu-sources: main/ui_memoire_illisible.cpp main/ui_installation.cpp main/ui_reglages.cpp main/ui_reglages_mer.cpp main/ui_clavier.cpp main/ui_commun.cpp main/hote_memoire.cpp
// rendu-langues: toutes
// rendu-langues-defaut: fr de tr
// rendu-tailles: 1280x720 1024x600 720x1280
// rendu-sequence: memoire_illisible
#include "banc.h"
#include "hote_memoire.h"
#include "ui_reglages.h"

extern const uint8_t roboto_700_start[] asm("_binary_roboto_700_ttf_start");
extern const uint8_t roboto_700_end[] asm("_binary_roboto_700_ttf_end");

namespace {

ecran::HoteMemoire g_hote;

void afficher(const banc::Contexte &ctx) {
    lv_obj_t *racine = lv_obj_create(lv_screen_active());
    lv_obj_remove_style_all(racine);
    lv_obj_set_size(racine, ctx.largeur, ctx.hauteur);
    ecran::ContexteReglages c;
    c.racine = racine;
    c.ttf = roboto_700_start;
    c.ttf_taille = static_cast<std::size_t>(roboto_700_end - roboto_700_start);
    c.largeur = ctx.largeur;
    c.hauteur = ctx.hauteur;
    c.hote = &g_hote;
    ecran::ui_memoire_illisible_creer(c, false, nullptr);
}

} // namespace

namespace banc {

const Scene kScenes[] = {{"message", "Réglages illisibles au démarrage", afficher}};
const std::size_t kNombreScenes = sizeof(kScenes) / sizeof(kScenes[0]);

} // namespace banc
