// Scène « sous_nuage » : la planche des signes qu'on dessine SOUS LE NUAGE sur les frises sans icônes (ADR-0037), compilés tels quels
// (main/ui_sous_nuage.cpp). Une ligne par genre (pluie, bruine, neige, pluie et neige, grêle, brouillard, orage avec pluie), une colonne
// par intensité (faible, modérée, forte) ; le brouillard montre ses deux niveaux et l'orage seul. Fond de jour et fond de nuit, une
// taille plus grande pour juger les formes (flocon et goutte ne se confondent pas, rien n'est coupé), et un autre thème pour voir que
// les couleurs suivent le thème. Les cellules sont des créneaux INVENTÉS : ce n'est la prévision de personne.
//
// Directives lues par tools/rendu/rendre.py (une scène = ce seul fichier ; voir docs/outils.md) :
// rendu-sources: main/ui_sous_nuage.cpp
// rendu-langues: fr
// rendu-tailles: 1024x600
// rendu-sequence: sous_nuage
//
// La 7B (1024x600) n'a pas été essayée : le rendu à cette taille n'est qu'une simulation. Ce rendu n'est pas une photo de la carte.
#include <cstddef>
#include <cstdint>

#include "banc.h"
#include "ecran/visuel_sous_nuage.hpp"
#include "ecran/visuel_themes.hpp"
#include "lvgl.h"
#include "ui_meteo_dessin.h"
#include "ui_ressources.h"
#include "ui_sous_nuage.h"

// La police du firmware (symboles posés par le banc, comme EMBED_FILES dans main/CMakeLists.txt).
extern const uint8_t roboto_700_start[] asm("_binary_roboto_700_ttf_start");
extern const uint8_t roboto_700_end[] asm("_binary_roboto_700_ttf_end");

namespace {

namespace dz = ecran::dessin;
namespace sn = ecran::sous_nuage;
namespace vis = ecran::visuel;

struct Reglage {
    const vis::ThemePrincipal *theme;
    std::uint32_t fond;  // le fond de la frise de l'essai (une teinte de la planche, pas du firmware)
    std::uint32_t nuage; // la teinte du nuage au-dessus de chaque cellule
    std::uint32_t texte;
    int k_pm;            // taille des symboles
    int hauteur_cellule; // pixels
};

const Reglage *g_reglage = nullptr;

struct Ligne {
    const char *nom;
    sn::Signe cellule[3];
};

constexpr sn::Signe S(sn::Precip p, int i, int brouillard = 0, bool orage = false) {
    sn::Signe s;
    s.precip = p;
    s.intensite = static_cast<std::uint8_t>(i);
    s.brouillard = static_cast<std::uint8_t>(brouillard);
    s.orage = orage;
    return s;
}

const Ligne kLignes[] = {
    {"Pluie", {S(sn::Precip::Pluie, 1), S(sn::Precip::Pluie, 2), S(sn::Precip::Pluie, 3)}},
    {"Bruine", {S(sn::Precip::Bruine, 1), S(sn::Precip::Bruine, 2), S(sn::Precip::Bruine, 3)}},
    {"Neige", {S(sn::Precip::Neige, 1), S(sn::Precip::Neige, 2), S(sn::Precip::Neige, 3)}},
    {"Pluie et neige", {S(sn::Precip::PluieNeige, 1), S(sn::Precip::PluieNeige, 2), S(sn::Precip::PluieNeige, 3)}},
    {"Grêle", {S(sn::Precip::Grele, 1), S(sn::Precip::Grele, 2), S(sn::Precip::Grele, 3)}},
    {"Brouillard 1 et 2, orage seul",
     {S(sn::Precip::Rien, 0, 1), S(sn::Precip::Rien, 0, 2), S(sn::Precip::Rien, 0, 0, true)}},
    {"Orage avec pluie",
     {S(sn::Precip::Pluie, 1, 0, true), S(sn::Precip::Pluie, 2, 0, true), S(sn::Precip::Pluie, 3, 0, true)}},
};
constexpr int kNbLignes = sizeof(kLignes) / sizeof(kLignes[0]);
const char *const kColonnes[3] = {"faible", "modérée", "forte"};

void sur_dessin(lv_event_t *e) {
    lv_layer_t *couche = lv_event_get_layer(e);
    const Reglage &r = *g_reglage;
    const dz::Pinceau pc{couche, r.theme};
    lv_font_t *f =
        ecran::ressources::police(roboto_700_start, static_cast<std::size_t>(roboto_700_end - roboto_700_start), 17);
    const dz::Police police{f, 17};
    const int largeur = lv_obj_get_width(lv_event_get_target_obj(e));
    const int hauteur = lv_obj_get_height(lv_event_get_target_obj(e));
    dz::rect(pc, 0, 0, largeur, hauteur, 0, r.fond);

    const int x_nom = 16;
    const int x_cellules = 260;
    const int cell_l = (largeur - x_cellules - 16) / 3;
    const int y0 = 44;
    const int pas = (hauteur - y0 - 8) / kNbLignes;
    for (int c = 0; c < 3; ++c)
        dz::texte(pc, police, kColonnes[c], x_cellules + c * cell_l, 12, cell_l, LV_TEXT_ALIGN_CENTER, r.texte);
    for (int i = 0; i < kNbLignes; ++i) {
        const int y = y0 + i * pas;
        dz::texte(pc, police, kLignes[i].nom, x_nom, y + pas / 2 - dz::hauteur_ligne(police) / 2,
                  x_cellules - x_nom - 8, LV_TEXT_ALIGN_LEFT, r.texte);
        for (int c = 0; c < 3; ++c) {
            const int x = x_cellules + c * cell_l + 6;
            const int w = cell_l - 12;
            // le nuage, puis la zone qui est dessous : celle d'une colonne de la frise
            dz::rect(pc, x, y, w, 14, 7, r.nuage);
            ecran::sous_nuage_ui::dessiner(pc, kLignes[i].cellule[c], x, y + 18, w, r.hauteur_cellule, r.k_pm,
                                           static_cast<std::uint32_t>(i * 7 + c + 1));
        }
    }
}

void montrer(const banc::Contexte &c, const Reglage &r) {
    g_reglage = &r;
    lv_obj_t *racine = lv_obj_create(nullptr);
    lv_obj_remove_style_all(racine);
    lv_obj_set_size(racine, c.largeur, c.hauteur);
    lv_obj_add_event_cb(racine, sur_dessin, LV_EVENT_DRAW_MAIN, nullptr);
    lv_screen_load(racine);
}

const Reglage kJour = {&vis::kThemeCiel, 0x3A74AD, 0xE6EDF5, 0xF6F8FB, 1000, 52};
const Reglage kNuit = {&vis::kThemeCiel, 0x0B1530, 0x5A6A82, 0xF6F8FB, 1000, 52};
const Reglage kGrand = {&vis::kThemeCiel, 0x0B1530, 0x5A6A82, 0xF6F8FB, 1900, 52};
const Reglage kClair = {&vis::kThemeClair, 0xEEF1F4, 0xFFFFFF, 0x12171C, 1000, 52};
const Reglage kTableau = {&vis::kThemeTableauSombre, 0x0C1117, 0x2C3947, 0xF4F7FA, 1000, 52};

void jour(const banc::Contexte &c) { montrer(c, kJour); }
void nuit(const banc::Contexte &c) { montrer(c, kNuit); }
void grand(const banc::Contexte &c) { montrer(c, kGrand); }
void tableau(const banc::Contexte &c) { montrer(c, kTableau); }
void clair(const banc::Contexte &c) { montrer(c, kClair); }

} // namespace

namespace banc {

const Scene kScenes[] = {
    {"jour", "Sous le nuage : fond de jour, taille des esquisses", jour},
    {"nuit", "Sous le nuage : fond de nuit, taille des esquisses", nuit},
    {"grand", "Sous le nuage : fond de nuit, symboles 1,9 fois plus grands", grand},
    {"tableau", "Sous le nuage : thème Tableau sombre", tableau},
    {"clair", "Sous le nuage : thème Clair", clair},
};
const std::size_t kNombreScenes = sizeof(kScenes) / sizeof(kScenes[0]);

} // namespace banc
