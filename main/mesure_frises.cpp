// Commande série « frises » (mesure_frises.h) : chaque mode repeint une frise 24 fois de suite par lv_refr_now et chronomètre chaque
// passage (rendu, copie des zones vers l'autre tampon d'image et attente de la fin du balayage sur la 7B : le temps qu'un mouvement
// coûterait vraiment). Rien ne tourne tant que la commande n'est pas tapée.
#include "mesure_frises.h"

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "board.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "lvgl.h"
#include "ui_principal.h"

namespace ecran {

namespace {

const char *TAG = "frises";
constexpr int kPas = 24;     // passages par mode
constexpr int kDecalage = 9; // pixels de déplacement du calque par passage

void journal(const char *frise, const char *mode, std::int64_t *v, int n) {
    std::sort(v, v + n);
    ESP_LOGI(TAG, "FRISES %s %s min_us=%lld mediane_us=%lld p90_us=%lld max_us=%lld n=%d", frise, mode,
             static_cast<long long>(v[0]), static_cast<long long>(v[n / 2]), static_cast<long long>(v[n * 9 / 10]),
             static_cast<long long>(v[n - 1]), n);
}

std::int64_t passage(lv_display_t *d) {
    const std::int64_t t0 = esp_timer_get_time();
    lv_refr_now(d);
    return esp_timer_get_time() - t0;
}

// La frise repeinte `kPas` fois, telle qu'elle est (avec les réglages de mesure en cours).
void repeints(lv_display_t *d, lv_obj_t *ecran, const lv_area_t &a, const char *frise, const char *mode) {
    std::int64_t v[kPas];
    for (int i = 0; i < kPas; ++i) {
        lv_obj_invalidate_area(ecran, &a);
        v[i] = passage(d);
    }
    journal(frise, mode, v, kPas);
}

// Un calque : une image de la frise, deux fois plus large, déplacée de kDecalage pixels à chaque passage dans un cadre qui la coupe.
void calque(lv_display_t *d, lv_obj_t *ecran, const lv_area_t &a, const char *frise, lv_color_format_t cf,
            const char *mode) {
    const int w = lv_area_get_width(&a);
    const int h = lv_area_get_height(&a);
    lv_draw_buf_t *image =
        lv_draw_buf_create(static_cast<std::uint32_t>(2 * w), static_cast<std::uint32_t>(h), cf, LV_STRIDE_AUTO);
    if (image == nullptr) {
        ESP_LOGW(TAG, "FRISES %s %s : pas de mémoire pour l'image (%d x %d)", frise, mode, 2 * w, h);
        return;
    }
    // Un motif qui change avec x et y (le coût ne dépend pas du contenu, mais l'image ne doit pas être unie).
    for (int y = 0; y < h; ++y) {
        auto *ligne = static_cast<std::uint8_t *>(image->data) + static_cast<std::size_t>(y) * image->header.stride;
        for (int x = 0; x < 2 * w; ++x) {
            if (cf == LV_COLOR_FORMAT_RGB565) {
                const auto c = static_cast<std::uint16_t>(((x >> 3) & 0x1F) << 11 | ((y >> 2) & 0x3F) << 5 | 0x0F);
                std::memcpy(ligne + 2 * x, &c, 2);
            } else {
                ligne[4 * x + 0] = static_cast<std::uint8_t>(x);
                ligne[4 * x + 1] = static_cast<std::uint8_t>(y);
                ligne[4 * x + 2] = 0x80;
                ligne[4 * x + 3] = 200; // translucide : fondu sur le fond, comme un calque sans fond
            }
        }
    }
    lv_obj_t *cadre = lv_obj_create(ecran);
    lv_obj_remove_style_all(cadre);
    lv_obj_remove_flag(cadre, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(cadre, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(cadre, a.x1, a.y1);
    lv_obj_set_size(cadre, w, h);
    lv_obj_t *img = lv_image_create(cadre);
    lv_image_set_src(img, image);
    lv_obj_set_pos(img, 0, 0);
    lv_refr_now(d); // le calque apparaît (coût d'apparition non compté)
    std::int64_t v[kPas];
    for (int i = 0; i < kPas; ++i) {
        lv_obj_set_x(img, -((i + 1) * kDecalage) % w);
        v[i] = passage(d);
    }
    journal(frise, mode, v, kPas);
    lv_obj_delete(cadre);
    lv_refr_now(d);
    lv_draw_buf_destroy(image);
}

void mesurer(void *) {
    lv_display_t *d = board_get_display();
    lv_obj_t *ecran = lv_screen_active();
    const std::int64_t debut = esp_timer_get_time();
    lv_refr_now(d); // rien en attente
    // Le coût fixe d'un passage : un pixel repeint (copie vers l'autre tampon, attente du balayage).
    {
        const lv_area_t point = {0, 0, 0, 0};
        repeints(d, ecran, point, "ecran", "un_pixel");
    }
    for (int f = 0; f < 2; ++f) {
        lv_area_t a;
        const char *nom = f == 0 ? "heures" : "jours";
        if (!ui_principal_rect_frise(f, &a)) {
            ESP_LOGW(TAG, "FRISES %s : pas de frise (l'accueil B n'est pas l'écran affiché)", nom);
            continue;
        }
        ESP_LOGI(TAG, "FRISES %s rect x=%d y=%d w=%d h=%d", nom, static_cast<int>(a.x1), static_cast<int>(a.y1),
                 static_cast<int>(lv_area_get_width(&a)), static_cast<int>(lv_area_get_height(&a)));
        repeints(d, ecran, a, nom, "redessin_cuit");
        ui_principal_formes_en_direct(true);
        repeints(d, ecran, a, nom, "redessin_formes_directes");
        if (f == 1) {
            ui_principal_voile_a_chaque_dessin(true);
            repeints(d, ecran, a, nom, "redessin_formes_directes_voile_recuit");
            ui_principal_voile_a_chaque_dessin(false);
        }
        ui_principal_formes_en_direct(false);
        calque(d, ecran, a, nom, LV_COLOR_FORMAT_RGB565, "calque_rgb565_opaque");
        calque(d, ecran, a, nom, LV_COLOR_FORMAT_ARGB8888, "calque_argb8888_fondu");
    }
    {
        std::int64_t v[4];
        for (std::int64_t &t : v) {
            const std::int64_t t0 = esp_timer_get_time();
            ui_principal_recuire_formes();
            t = esp_timer_get_time() - t0;
        }
        journal("toutes", "cuisson_des_formes", v, 4);
    }
    lv_obj_invalidate(ecran);
    lv_refr_now(d);
    ESP_LOGI(TAG, "FRISES fin (%lld ms)", static_cast<long long>((esp_timer_get_time() - debut) / 1000));
}

} // namespace

void mesure_frises_lancer() {
    if (!board_display_lock(2000)) {
        ESP_LOGW(TAG, "FRISES : verrou de LVGL non pris en 2 s");
        return;
    }
    lv_async_call(mesurer, nullptr); // dans la tâche LVGL : sa pile, pas celle de la console
    board_display_unlock();
}

} // namespace ecran
