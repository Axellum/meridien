// Commande série « frises » (mesure_frises.h) : chaque mode repeint une frise 24 fois de suite par lv_refr_now et chronomètre chaque
// passage (rendu, copie des zones vers l'autre tampon d'image et attente de la fin du balayage sur la 7B : le temps qu'un mouvement
// coûterait vraiment). « bande » : la préparation de la bande de chaque frise (ADR-0035, le calque), tranche par tranche, et la
// mémoire libre avant et après ; « calque_b_glisse » et « calque_a_glisse » : le vrai glissé au calque (doigt simulé), l'échelle
// dessinée en direct (B) ou dans la bande (A) ; « glisse » : le même glissé qui redessine la frise (le chemin d'avant le calque, pour
// comparer) ; « calque_*_couvrant » : un calque d'essai qui cache la frise. Rien ne tourne tant que la commande n'est pas tapée. Les
// commandes « glisse_a » et « glisse_b » basculent l'échelle du calque à chaud (glisse_mode_lancer).
#include "mesure_frises.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "board.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "lvgl.h"
#include "src/core/lv_obj_event_private.h" // le résultat du test de couverture (l'API publique ne sait que l'affaiblir)
#include "ui_principal.h"

namespace ecran {

namespace {

const char *TAG = "frises";
constexpr int kPas = 24;           // passages par mode
constexpr int kDecalage = 9;       // pixels de déplacement du calque (ou du doigt) par passage
constexpr int kGestes = 4;         // glissés simulés par frise
constexpr int kAllers = 3;         // mouvements vers la gauche par glissé, puis autant pour revenir
constexpr int kAuDelaDuSeuil = 48; // premier mouvement du doigt : au-delà du seuil de glissement à toute taille
static_assert(kGestes * 2 * kAllers == kPas, "autant de mouvements que de passages des autres modes");

void journal(const char *frise, const char *mode, std::int64_t *v, int n) {
    std::sort(v, v + n);
    ESP_LOGI(TAG, "FRISES %s %s min_us=%lld mediane_us=%lld p90_us=%lld max_us=%lld n=%d", frise, mode,
             static_cast<long long>(v[0]), static_cast<long long>(v[n / 2]), static_cast<long long>(v[n * 9 / 10]),
             static_cast<long long>(v[n - 1]), n);
}

void journal_memoire(const char *quand) {
    ESP_LOGI(TAG, "FRISES memoire %s psram_libre=%u interne_libre=%u interne_plus_grand_bloc=%u", quand,
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)),
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)));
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

// Une image opaque se déclare couvrante : LVGL ne repeint plus ce qu'elle cache (sans cela, lv_image ne couvre jamais rien : le
// test de lv_obj échoue sur son fond transparent et celui de l'image ne le rétablit pas).
void couvrir(lv_event_t *e) {
    auto *info = static_cast<lv_cover_check_info_t *>(lv_event_get_param(e));
    lv_area_t c;
    lv_obj_get_coords(static_cast<lv_obj_t *>(lv_event_get_current_target(e)), &c);
    const lv_area_t &a = *info->area;
    if (info->res != LV_COVER_RES_MASKED && a.x1 >= c.x1 && a.y1 >= c.y1 && a.x2 <= c.x2 && a.y2 <= c.y2) {
        info->res = LV_COVER_RES_COVER;
    }
}

// Un calque : une image de la frise, deux fois plus large, déplacée de kDecalage pixels à chaque passage dans un cadre qui la coupe.
// `couvrant` : l'image (opaque) cache la frise, qui n'est plus repeinte dessous ; sinon la frise est repeinte sous elle.
void calque(lv_display_t *d, lv_obj_t *ecran, const lv_area_t &a, const char *frise, lv_color_format_t cf,
            bool couvrant, const char *mode) {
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
    if (couvrant) {
        lv_obj_add_event_cb(img, couvrir, LV_EVENT_COVER_CHECK, nullptr);
    }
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

// La bande de la frise (ADR-0035, le calque) préparée tranche par tranche, comme la minuterie le fait quand personne ne touche :
// chaque tranche chronométrée (ce qu'un passage de la minuterie tient l'écran), et la bande entière. `mode` : 'a' ou 'b'.
void bande(const char *frise, int indice, char mode) {
    constexpr int kTranchesMax = 40;
    std::int64_t tranches[kTranchesMax];
    int n = 0;
    const std::int64_t t0 = esp_timer_get_time();
    int r = 1;
    while (r > 0 && n < kTranchesMax) {
        const std::int64_t t = esp_timer_get_time();
        r = ui_principal_bande_tranche(indice);
        if (r >= 0) {
            tranches[n++] = esp_timer_get_time() - t;
        }
    }
    const std::int64_t total = esp_timer_get_time() - t0;
    if (r < 0 || n == 0) {
        ESP_LOGW(TAG, "FRISES %s bande : rien à préparer (la frise ne défile pas, ou pas de mémoire)", frise);
        return;
    }
    ESP_LOGI(TAG, "FRISES %s bande_preparation_%c total_us=%lld tranches=%d", frise, mode,
             static_cast<long long>(total), n);
    char nom[24];
    std::snprintf(nom, sizeof nom, "bande_tranche_%c", mode);
    journal(frise, nom, tranches, n);
}

// Le vrai glissé (ADR-0035), doigt simulé au milieu de la frise, kGestes fois : le geste reconnu (au calque : la bande posée sur la
// frise ; sans : la carte recuite sans la frise et le premier dessin), kAllers mouvements de kDecalage pixels vers la gauche puis
// autant pour revenir, et le lâcher (l'alignement ; sans calque : la carte recuite avec la frise). Au calque, le lâcher laisse la
// bande à l'écran et la frise immobile revient dessous peu après : ce retour est chronométré à part (« rendu »). Chaque temps compte
// le geste ET le repeint qui suit. `mode` : « calque_b_glisse », « calque_a_glisse » ou « glisse » (sans calque).
void glisse(lv_display_t *d, const lv_area_t &a, const char *frise, int indice, const char *mode, bool au_calque) {
    ui_principal_calque_permis(au_calque);
    const int x0 = (a.x1 + a.x2) / 2;
    const int y0 = (a.y1 + a.y2) / 2;
    const int x_seuil = x0 - kAuDelaDuSeuil;
    const int avant = ui_principal_decalage_frise(indice);
    std::int64_t debuts[kGestes];
    std::int64_t mouvements[kPas];
    std::int64_t levers[kGestes];
    std::int64_t rendus[kGestes];
    int n = 0;
    int calques = 0;
    for (int k = 0; k < kGestes; ++k) {
        ui_principal_doigt_simule(0, x0, y0);
        std::int64_t t0 = esp_timer_get_time();
        const bool suit = ui_principal_doigt_simule(1, x_seuil, y0);
        lv_refr_now(d);
        debuts[k] = esp_timer_get_time() - t0;
        if (!suit) {
            ui_principal_doigt_simule(2, 0, 0);
            ui_principal_calque_permis(true);
            ESP_LOGW(TAG, "FRISES %s %s : la frise ne suit pas le doigt (pas plus de colonnes que sa fenêtre ?)", frise,
                     mode);
            return;
        }
        calques += ui_principal_calque_montre() ? 1 : 0;
        for (int i = 1; i <= 2 * kAllers; ++i) {
            const int pas = i <= kAllers ? i : 2 * kAllers - i; // 1, 2, 3, puis 2, 1, 0 : retour au point de départ
            t0 = esp_timer_get_time();
            ui_principal_doigt_simule(1, x_seuil - pas * kDecalage, y0);
            lv_refr_now(d);
            mouvements[n++] = esp_timer_get_time() - t0;
        }
        t0 = esp_timer_get_time();
        ui_principal_doigt_simule(2, 0, 0);
        lv_refr_now(d);
        levers[k] = esp_timer_get_time() - t0;
        t0 = esp_timer_get_time();
        ui_principal_calque_rendre(); // sans calque : rien
        lv_refr_now(d);
        rendus[k] = esp_timer_get_time() - t0;
    }
    ui_principal_calque_permis(true);
    char nom[32];
    std::snprintf(nom, sizeof nom, "%s_debut", mode);
    journal(frise, nom, debuts, kGestes);
    std::snprintf(nom, sizeof nom, "%s_mouvement", mode);
    journal(frise, nom, mouvements, n);
    std::snprintf(nom, sizeof nom, "%s_lever", mode);
    journal(frise, nom, levers, kGestes);
    if (au_calque) {
        std::snprintf(nom, sizeof nom, "%s_rendu", mode);
        journal(frise, nom, rendus, kGestes);
    }
    // Au calque, chaque glissé doit l'avoir montré : sinon la bande n'était pas prête et le chemin d'avant a été mesuré.
    ESP_LOGI(TAG, "FRISES %s %s decalage avant=%d apres=%d calque=%d/%d", frise, mode, avant,
             ui_principal_decalage_frise(indice), calques, kGestes);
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
    // Les bandes du calque refaites ici, chronométrées : la mémoire libre sans elles, puis avec les deux. D'abord l'échelle en direct
    // (B), l'échelle dans la bande (A) à la fin ; le mode d'avant la mesure est remis après.
    const char mode_avant = ui_principal_mode_glisse_courant();
    ESP_LOGI(TAG, "FRISES mode_glisse avant=%c", mode_avant);
    ui_principal_mode_glisse('B');
    ui_principal_bandes_rendre();
    journal_memoire("sans_bandes");
    for (int f = 0; f < 2; ++f) {
        bande(f == 0 ? "heures" : "jours", f, 'b');
    }
    journal_memoire("avec_bandes");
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
        glisse(d, a, nom, f, "calque_b_glisse", true);
        glisse(d, a, nom, f, "glisse", false);
        ui_principal_formes_en_direct(true);
        repeints(d, ecran, a, nom, "redessin_formes_directes");
        if (f == 1) {
            ui_principal_voile_a_chaque_dessin(true);
            repeints(d, ecran, a, nom, "redessin_formes_directes_voile_recuit");
            ui_principal_voile_a_chaque_dessin(false);
        }
        ui_principal_formes_en_direct(false);
        calque(d, ecran, a, nom, LV_COLOR_FORMAT_RGB565, false, "calque_rgb565_opaque");
        calque(d, ecran, a, nom, LV_COLOR_FORMAT_ARGB8888, false, "calque_argb8888_fondu");
        calque(d, ecran, a, nom, LV_COLOR_FORMAT_RGB565, true, "calque_rgb565_couvrant");
    }
    // L'échelle dans la bande (A) : les bandes refaites (une seule échelle pour chacune), puis le même glissé au calque.
    ui_principal_mode_glisse('A');
    for (int f = 0; f < 2; ++f) {
        bande(f == 0 ? "heures" : "jours", f, 'a');
    }
    journal_memoire("avec_bandes_a");
    for (int f = 0; f < 2; ++f) {
        lv_area_t a;
        if (ui_principal_rect_frise(f, &a)) {
            glisse(d, a, f == 0 ? "heures" : "jours", f, "calque_a_glisse", true);
        }
    }
    ui_principal_mode_glisse(mode_avant);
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

// « glisse_a » / « glisse_b » : l'échelle du calque basculée dans la tâche LVGL, l'état écrit dans le journal.
void basculer_glisse(void *m) {
    ui_principal_mode_glisse(static_cast<char>(reinterpret_cast<std::uintptr_t>(m)));
    const char mode = ui_principal_mode_glisse_courant();
    ESP_LOGI(TAG, "GLISSE mode=%c (%s)", mode,
             mode == 'A' ? "A : tout dans la bande, une échelle pour toute la bande"
                         : "B : la bande sans l'échelle, l'échelle des températures dessinée en direct");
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

void glisse_mode_lancer(char mode) {
    if (!board_display_lock(2000)) {
        ESP_LOGW(TAG, "GLISSE : verrou de LVGL non pris en 2 s");
        return;
    }
    lv_async_call(basculer_glisse, reinterpret_cast<void *>(static_cast<std::uintptr_t>(mode))); // dans la tâche LVGL
    board_display_unlock();
}

} // namespace ecran
