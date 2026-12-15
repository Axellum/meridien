// Mire de gris du banc du « flash blanc » de la 7B : voir mire_gris.h et docs/mesures/mire-gris.md. Rien n'est calculé ici : les niveaux, les
// barres et le repère viennent de ecran/mire_gris.hpp (testé sur le PC) ; ce fichier les pose sur un écran LVGL et le garde au premier plan.
#include "mire_gris.h"

#include "board.h"
#include "esp_log.h"
#include "lvgl.h"

#include "ecran/mire_gris.hpp"
#include "reglages.h"

namespace ecran {

namespace {

namespace mg = mire_gris;

const char *TAG = "mire";

constexpr uint32_t kControleMs = 1000; // la mire se remet d'elle-même si un autre écran la recouvre

lv_obj_t *g_mire = nullptr;

// Un rectangle uni, sans bord, sans coin arrondi, sans ombre, qui ne reçoit pas le doigt : tel que LVGL le peint, c'est la couleur demandée.
void poser_rectangle(lv_obj_t *parent, int x, int y, int largeur, int hauteur, uint32_t rgb) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, largeur, hauteur);
    lv_obj_set_style_bg_color(o, lv_color_hex(rgb), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
}

// Appelé par LVGL (dans sa tâche, verrou pris). Un autre écran par-dessus la mire (une page ouverte par un toucher, par exemple) fausserait le
// film : on la remet, et le journal le dit.
void surveiller(lv_timer_t *) {
    if (g_mire != nullptr && lv_screen_active() != g_mire) {
        ESP_LOGW(TAG, "la mire était recouverte par un autre écran : remise au premier plan");
        lv_screen_load(g_mire);
    }
}

} // namespace

void mire_gris_afficher() {
    lv_display_t *const affichage = board_get_display();
    const int largeur = static_cast<int>(lv_display_get_horizontal_resolution(affichage));
    const int hauteur = static_cast<int>(lv_display_get_vertical_resolution(affichage));

    lv_obj_t *ecran = lv_obj_create(nullptr);
    lv_obj_remove_style_all(ecran);
    lv_obj_remove_flag(ecran, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(ecran, largeur, hauteur);
    lv_obj_set_style_bg_color(ecran, lv_color_hex(mg::couleur_rgb(0)), 0);
    lv_obj_set_style_bg_opa(ecran, LV_OPA_COVER, 0);

    for (int i = 0; i < mg::NB_BARRES; ++i) {
        const int x0 = mg::debut_barre(i, largeur);
        poser_rectangle(ecran, x0, 0, mg::fin_barre(i, largeur) - x0, hauteur, mg::couleur_rgb(i));
    }
    poser_rectangle(ecran, 0, 0, mg::COTE_REPERE, mg::COTE_REPERE, mg::COULEUR_REPERE);

    g_mire = ecran;
    lv_screen_load(ecran);
    lv_timer_create(surveiller, kControleMs, nullptr);
    ESP_LOGI(TAG, "MIRE DE GRIS : %d barres sur %dx%d, du noir (0) au blanc (255) ; luminosité réglée %d %%",
             mg::NB_BARRES, largeur, hauteur, reglages_affichage().luminosite);
}

} // namespace ecran
