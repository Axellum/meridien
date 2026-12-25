#include "ui_mer_ouvrir.h"

#include <cstdint>
#include <cstring>
#include <ctime>

#include "board.h"
#include "esp_log.h"
#include "lvgl.h"

#include "ecran/heure_fr.hpp"
#include "ecran/horloge_materielle.hpp"
#include "ecran/mer_spots.hpp"
#include "ecran/mer_trame.hpp"
#include "horloge.h"
#include "mer_etat.h"
#include "reglages_mer.h"
#include "reseau.h"
#include "ui_mer.h"

// Police Roboto Bold embarquée (main/assets/roboto_700.ttf) : EMBED_FILES de main/CMakeLists.txt, la même que celle de l'écran principal.
extern const uint8_t roboto_700_start[] asm("_binary_roboto_700_ttf_start");
extern const uint8_t roboto_700_end[] asm("_binary_roboto_700_ttf_end");

namespace ecran {

namespace {

const char *TAG = "mer";

lv_obj_t *g_page = nullptr;       // l'écran de la page, supprimé à « Fermer »
lv_obj_t *g_retour = nullptr;     // l'écran qui était affiché quand elle s'est ouverte
const mer::Mer g_vide{};          // « aucune mer » : la page le dit en toutes lettres
lv_timer_t *g_minuteur = nullptr; // la mise à jour de la page, le temps de l'ouverture

constexpr std::uint32_t kPeriodeMs = 500;
// Le repère « maintenant », la prochaine marée et l'âge des données avancent par pas de cinq minutes : la page se redessine en entier.
constexpr std::int64_t kPasS = 5 * 60;

// Ce que la page montre : quand l'un change, elle est à refaire.
struct Montre {
    std::int64_t recu_s = 0; // la trame (0 : aucune mer pour ce spot)
    std::int64_t pas = 0;    // l'instant, par pas de kPasS (0 : pas d'horloge)
    std::int32_t decalage_s = 0;
    char spot[mer::ID_OCTETS] = {};
};
Montre g_montre;

bool meme(const Montre &a, const Montre &b) {
    return a.recu_s == b.recu_s && a.pas == b.pas && a.decalage_s == b.decalage_s && std::strcmp(a.spot, b.spot) == 0;
}

// La mer en mémoire n'est montrée que si elle est celle du spot choisi : jamais la mer d'un autre lieu sous le nom du bon. `lecture` doit
// vivre tant que `d` sert.
Montre composer(const MerLecture &lecture, DonneesMer &d) {
    const std::int64_t instant = static_cast<std::int64_t>(std::time(nullptr));
    const bool heure_vraie = rtc::heure_affichable(reseau_etat().heure_synchronisee, instant);
    const mer::DemandeMer demande = reglages_mer_demande();
    const bool bonne_mer = lecture.valide() && demande.presente && std::strcmp(lecture.spot(), demande.spot) == 0;
    d.mer = bonne_mer ? &lecture.mer() : &g_vide;
    d.maintenant_s = heure_vraie ? instant : 0;
    d.decalage_s = horloge_decalage_s(instant);
    Montre m;
    m.recu_s = bonne_mer ? lecture.recu_s() : 0;
    m.pas = d.maintenant_s / kPasS;
    m.decalage_s = d.decalage_s;
    if (bonne_mer) {
        static_assert(sizeof m.spot == sizeof demande.spot);
        std::memcpy(m.spot, demande.spot, sizeof m.spot); // le même que lecture.spot()
    }
    return m;
}

// Deux fois par seconde tant que la page est ouverte ; jamais sous un doigt posé, dont l'appui désigne la mer qu'il voit.
void rafraichir_mer(lv_timer_t *) {
    for (lv_indev_t *p = lv_indev_get_next(nullptr); p != nullptr; p = lv_indev_get_next(p)) {
        if (lv_indev_get_type(p) == LV_INDEV_TYPE_POINTER && lv_indev_get_state(p) == LV_INDEV_STATE_PRESSED) {
            return;
        }
    }
    const MerLecture lecture;
    DonneesMer donnees;
    const Montre m = composer(lecture, donnees);
    if (!meme(m, g_montre)) {
        g_montre = m;
        ui_mer_mettre_a_jour(donnees);
    }
}

// « Fermer » : l'écran d'avant revient d'un coup, la page est supprimée (ses polices sont gardées pour la prochaine ouverture : ui_mer.cpp).
void fermer() {
    if (g_minuteur != nullptr) {
        lv_timer_delete(g_minuteur);
        g_minuteur = nullptr;
    }
    if (g_retour != nullptr) {
        lv_screen_load(g_retour);
        g_retour = nullptr;
    }
    if (g_page != nullptr) {
        lv_obj_delete_async(g_page);
        g_page = nullptr;
    }
}

} // namespace

bool ui_mer_ouverte() { return g_page != nullptr; }

bool ui_mer_ouvrir(const visuel::ThemePrincipal &theme) {
    const board_info_t *carte = board_get_info();
    if (g_page != nullptr || carte == nullptr) {
        return false;
    }
    // L'heure des barres, de la marée et du soleil est celle du lieu : sans son fuseau on n'ouvre pas, plutôt que d'écrire l'heure d'un autre.
    heure::Fuseau fuseau;
    if (!horloge_fuseau(fuseau)) {
        ESP_LOGW(TAG, "page mer non ouverte : fuseau du lieu illisible");
        return false;
    }
    const MerLecture lecture;
    DonneesMer donnees;
    const Montre montre = composer(lecture, donnees);

    lv_obj_t *racine = lv_obj_create(nullptr);
    ContexteMer ctx;
    ctx.racine = racine;
    ctx.ttf = roboto_700_start;
    ctx.ttf_taille = static_cast<size_t>(roboto_700_end - roboto_700_start);
    ctx.largeur = carte->width;
    ctx.hauteur = carte->height;
    ctx.theme = &theme;
    ctx.fermer = fermer;
    if (!ui_mer_creer(ctx, donnees)) {
        ESP_LOGE(TAG, "page mer non créée (police TrueType ou écran trop petit) : l'écran affiché reste");
        lv_obj_delete(racine);
        return false;
    }
    g_retour = lv_screen_active();
    g_page = racine;
    g_montre = montre;
    lv_screen_load(racine);
    g_minuteur = lv_timer_create(rafraichir_mer, kPeriodeMs, nullptr);
    ESP_LOGI(TAG, "page mer ouverte : %s, heure %s",
             montre.recu_s != 0 ? "mer du spot choisi" : "aucune mer pour ce spot",
             donnees.maintenant_s != 0 ? "vraie" : "inconnue");
    return true;
}

} // namespace ecran
