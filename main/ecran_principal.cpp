#include "ecran_principal.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <new>
#include <optional>
#include <type_traits>

#include "board.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"

#include "climat_etat.h"
#include "ecran/accueil_epinglage.hpp"
#include "ecran/accueil_pilote.hpp"
#include "ecran/climat_normales.hpp"
#include "ecran/credits.hpp"
#include "ecran/horloge_materielle.hpp"
#include "ecran/i18n.hpp"
#include "ecran/meteo_synthese.hpp"
#include "ecran/roue_entrees.hpp"
#include "ecran/vigie_bandeau.hpp"
#include "ecran/vigie_vue.hpp"
#include "ecran/visuel_previsions.hpp"
#include "ecran/visuel_vue.hpp"
#include "horloge.h"
#include "meteo_etat.h"
#include "meteo_interne.h"
#include "meteo_zone.h"
#include "reglages.h"
#include "reglages_alertes.h"
#include "reglages_mer.h"
#include "reseau.h"
#include "textes_principal.h"
#include "ui_alertes.h"
#include "ui_bonjour.h"
#include "ui_ciel72.h"
#include "ui_details.h"
#include "ui_jour.h"
#include "ui_jours14.h"
#include "ui_mer_ouvrir.h"
#include "ui_principal.h"
#include "ui_reglages.h"
#include "ui_roue.h"
#include "ui_roue_profil.h"
#include "ui_sources.h"
#include "vigie_etat.h"
#include "vue_depuis_detail.h"

// Police Roboto Bold embarquée (main/assets/roboto_700.ttf) et jeu d'icônes météo (main/assets/icones_meteo.bin, lu par
// ui_meteo_icones.cpp) : EMBED_FILES de main/CMakeLists.txt.
extern const uint8_t roboto_700_start[] asm("_binary_roboto_700_ttf_start");
extern const uint8_t roboto_700_end[] asm("_binary_roboto_700_ttf_end");
// Sous-ensemble de la police d'icônes Material Design Icons pour la roue (main/assets/mdi_roue.ttf, target_add_binary_data).
extern const uint8_t mdi_roue_start[] asm("_binary_mdi_roue_ttf_start");
extern const uint8_t mdi_roue_end[] asm("_binary_mdi_roue_ttf_end");

namespace ecran {

namespace {

const char *TAG = "principal";

constexpr uint32_t kPeriodeMs = 500;
constexpr uint32_t kMiseAJourLongueMs = 500; // au-delà, une pause et une ligne au journal
constexpr int kJournalToutesLesN = 120;      // une minute à 500 ms

lv_obj_t *g_ecran_principal = nullptr;
lv_obj_t *g_ecran_diagnostic = nullptr;
lv_obj_t *g_diag_retour = nullptr; // l'écran d'où le diagnostic a été ouvert (les réglages), pour y revenir
int g_compteur = 0;
bool g_heure_journalisee = false;
std::uint32_t g_ciel_journalise = UINT32_MAX; // clé du dernier ciel écrit au journal (journaliser_ciel)

const char *nom_moment(visuel::MomentJour m) {
    switch (m) {
    case visuel::MomentJour::NUIT:
        return "nuit";
    case visuel::MomentJour::AUBE:
        return "aube";
    case visuel::MomentJour::JOUR:
        return "jour";
    case visuel::MomentJour::CREPUSCULE:
        return "crépuscule";
    }
    return "?";
}

const char *nom_ambiance(visuel::Ambiance a) {
    switch (a) {
    case visuel::Ambiance::CLAIR:
        return "clair";
    case visuel::Ambiance::NUAGEUX:
        return "nuageux";
    case visuel::Ambiance::COUVERT:
        return "couvert";
    case visuel::Ambiance::BRUME:
        return "brume";
    case visuel::Ambiance::PLUIE:
        return "pluie";
    case visuel::Ambiance::NEIGE:
        return "neige";
    case visuel::Ambiance::ORAGE:
        return "orage";
    case visuel::Ambiance::NOMBRE:
        break;
    }
    return "?";
}

// Une ligne quand le ciel change (tout l'écran est repeint) ou quand un relevé propose une autre ambiance (en attente du relevé
// suivant pour la confirmer) : de quoi recouper un repeint vu sur la dalle avec l'heure du journal.
void journaliser_ciel() {
    const EtatCiel c = ui_principal_ciel();
    const std::uint32_t cle = (c.changements << 16) | (static_cast<std::uint32_t>(c.moment) << 8) |
                              (static_cast<std::uint32_t>(c.ciel) << 4) | static_cast<std::uint32_t>(c.releve);
    if (cle == g_ciel_journalise) {
        return;
    }
    g_ciel_journalise = cle;
    if (c.releve != c.ciel) {
        ESP_LOGI(TAG, "ciel : %s, %s ; le dernier relevé dit %s, en attente du suivant ; %u changement(s) de ciel",
                 nom_moment(c.moment), nom_ambiance(c.ciel), nom_ambiance(c.releve),
                 static_cast<unsigned>(c.changements));
    } else {
        ESP_LOGI(TAG, "ciel : %s, %s ; %u changement(s) de ciel (chacun repeint tout l'écran)", nom_moment(c.moment),
                 nom_ambiance(c.ciel), static_cast<unsigned>(c.changements));
    }
}
char g_ville[sizeof(ZoneMeteo::nom)] = {};

// Le mode automatique de l'accueil (ADR-0023) : le pilote garde l'état de la décision d'un passage au suivant (le dernier changement de
// profil, le gel pendant un toucher). Un seul, lu et écrit par la tâche LVGL.
accueil::Pilote g_pilote;
lv_timer_t *g_minuteur =
    nullptr; // le passage `rafraichir` (500 ms) : « Profil » le déclenche tout de suite quand la personne choisit

// Un doigt est-il posé sur l'écran à cet instant ? Lu sur le périphérique tactile lui-même : peu importe quel objet reçoit l'appui
// (l'écran, la pastille de l'alerte), et la roue ouverte par-dessus n'en est pas un.
bool doigt_pose() {
    for (lv_indev_t *p = lv_indev_get_next(nullptr); p != nullptr; p = lv_indev_get_next(p)) {
        if (lv_indev_get_type(p) == LV_INDEV_TYPE_POINTER && lv_indev_get_state(p) == LV_INDEV_STATE_PRESSED) {
            return true;
        }
    }
    return false;
}

void vers_principal() {
    if (g_ecran_principal != nullptr) {
        lv_screen_load(g_ecran_principal);
    }
}

// Appui long sur l'écran de diagnostic : on rend l'écran d'où l'on venait (les réglages, ouverts dessous et intacts), sinon l'écran
// principal. Sans cela le diagnostic rendrait l'écran principal et laisserait les réglages « déjà ouverts » sans écran pour les fermer.
void revenir_du_diagnostic() {
    lv_obj_t *cible = (g_diag_retour != nullptr && lv_obj_is_valid(g_diag_retour)) ? g_diag_retour : g_ecran_principal;
    g_diag_retour = nullptr;
    if (cible != nullptr) {
        lv_screen_load(cible);
    }
}

lv_obj_t *g_ecran_alertes =
    nullptr; // la page des alertes officielles (ADR-0009), créée à l'appui sur la pastille, supprimée à « Fermer »

// Le réglage « thème » de la page de réglages (reglages.h) choisit l'habillage de l'écran principal : « auto » = ciel (suit l'heure
// et le temps), « clair » = clair, « sombre » = tableau sombre. Le thème « horloge » (heure géante) n'a pas de valeur dans ce
// réglage : il faudrait une quatrième valeur au registre des réglages (session reglages-ecran), donc il n'est pas atteignable.
const visuel::ThemePrincipal &theme_du_reglage() {
    switch (reglages_affichage().theme) {
    case reglages::Theme::Clair:
        return visuel::kThemeClair;
    case reglages::Theme::Sombre:
        return visuel::kThemeTableauSombre;
    case reglages::Theme::Auto:
        break;
    }
    return visuel::kThemeCiel;
}

lv_timer_t *g_minuteur_alertes = nullptr; // la mise à jour de la page des alertes, le temps de l'ouverture

// Ce que la page des alertes montre à cet instant. `lecture` doit vivre tant que `DonneesAlertes` sert.
DonneesAlertes donnees_alertes(const VigieLecture &lecture) {
    DonneesAlertes d;
    d.alertes = lecture.valide() ? &lecture.alertes() : nullptr;
    d.recu_s = lecture.valide() ? lecture.recu_s() : 0;
    d.page = vigie::composer_page(d.alertes, static_cast<std::int64_t>(std::time(nullptr)), d.recu_s,
                                  reglages_alertes().niveau_min);
    return d;
}

// Deux fois par seconde tant que la page est ouverte : une alerte finie s'en va, une nouvelle arrive. Jamais sous un doigt posé.
void rafraichir_alertes(lv_timer_t *) {
    if (doigt_pose()) {
        return;
    }
    const VigieLecture lecture;
    const std::uint32_t debut_ms = lv_tick_get();
    if (ui_alertes_mettre_a_jour(donnees_alertes(lecture))) {
        ESP_LOGI(TAG, "page des alertes refaite : %u ms", static_cast<unsigned>(lv_tick_elaps(debut_ms)));
    }
}

// « Fermer » de la page des alertes : l'écran principal revient d'un coup, la page est supprimée (ses polices sont gardées pour la
// prochaine ouverture : ui_alertes.cpp).
void fermer_alertes() {
    if (g_minuteur_alertes != nullptr) {
        lv_timer_delete(g_minuteur_alertes);
        g_minuteur_alertes = nullptr;
    }
    vers_principal();
    if (g_ecran_alertes != nullptr) {
        lv_obj_delete_async(g_ecran_alertes);
        g_ecran_alertes = nullptr;
    }
}

// Appui sur la pastille de l'alerte officielle : la page des alertes, bâtie sur la dernière réponse de Vigie et tenue à jour par
// `rafraichir_alertes` jusqu'à « Fermer ».
void ouvrir_alertes() {
    const board_info_t *carte = board_get_info();
    if (g_ecran_alertes != nullptr || g_ecran_principal == nullptr || carte == nullptr) {
        return;
    }
    const VigieLecture lecture; // sans réponse en mémoire, la page s'ouvre quand même : elle dit que rien n'a été lu
    lv_obj_t *ecran = lv_obj_create(nullptr);
    ContexteAlertes ctx;
    ctx.racine = ecran;
    ctx.ttf = roboto_700_start;
    ctx.ttf_taille = static_cast<size_t>(roboto_700_end - roboto_700_start);
    ctx.largeur = carte->width;
    ctx.hauteur = carte->height;
    ctx.theme = &theme_du_reglage();
    ctx.fermer = fermer_alertes;
    ctx.heure_locale = horloge_heure_locale;
    const DonneesAlertes donnees = donnees_alertes(lecture);
    if (!ui_alertes_creer(ctx, donnees)) {
        ESP_LOGE(TAG, "page des alertes non créée (police TrueType) : l'écran principal reste affiché");
        lv_obj_delete(ecran);
        return;
    }
    g_ecran_alertes = ecran;
    lv_screen_load(ecran);
    g_minuteur_alertes = lv_timer_create(rafraichir_alertes, kPeriodeMs, nullptr);
    ESP_LOGI(TAG, "page des alertes ouverte : %u alerte(s) en vigueur, %u à venir, lecture %u",
             static_cast<unsigned>(donnees.page.en_vigueur.nombre), static_cast<unsigned>(donnees.page.a_venir.nombre),
             static_cast<unsigned>(donnees.page.lecture));
}

// « Sources » de la roue (ADR-0029) : la page des sources et des crédits de ce que l'écran affiche à cet instant. Les mentions viennent du
// noyau pur (ecran/credits.hpp, la même table que la page de réglages) ; ici seulement ce que l'appareil sait : la météo montrée et le
// service qui l'a donnée, les alertes activées, la réponse des normales du mois local, le spot de mer choisi. La page est une image du
// moment de l'ouverture.
bool mer_atteignable(); // définie plus bas, avec « Mer » de la roue
lv_obj_t *g_ecran_sources = nullptr;
bool g_meteo_connue = false; // mis à jour à chaque passage de rafraichir() : une météo est montrée

void fermer_sources() {
    vers_principal();
    if (g_ecran_sources != nullptr) {
        lv_obj_delete_async(g_ecran_sources);
        g_ecran_sources = nullptr;
    }
}

credits::Presences presences_des_sources() {
    credits::Presences pr;
    pr.meteo = g_meteo_connue;
    pr.origine = meteo_etat_origine();
    static char fournisseur[visuel::PREV_SOURCE_MAX]; // lu par composer() pendant l'appel ; tâche LVGL seule
    meteo_etat_fournisseur(fournisseur, sizeof fournisseur);
    pr.fournisseur = fournisseur;
    static char annee[12]; // de même
    const int an = meteo_etat_nuages_satellite_an();
    annee[0] = '\0';
    if (an > 0) {
        std::snprintf(annee, sizeof annee, "%d", an);
    }
    pr.annee_nuages_satellite = annee;
    pr.alertes = reglages_alertes().actives;
    pr.mer = mer_atteignable();
    climat::Normales normales;
    std::int64_t recu_s = 0;
    heure::HeureLocale local;
    if (pr.alertes && climat_etat_lire(normales, recu_s) &&
        horloge_heure_locale(static_cast<std::int64_t>(std::time(nullptr)), local) &&
        climat::pour_ce_mois(normales, local.mois)) {
        pr.normales = true;
        static char edition
            [climat::EDITION_CAP]; // lue par composer() puis recopiée dans la page : vivante pendant l'appel seulement
        std::memcpy(edition, normales.edition, sizeof edition);
        pr.edition = edition;
    }
    return pr;
}

void ouvrir_sources() {
    const board_info_t *carte = board_get_info();
    if (g_ecran_sources != nullptr || g_ecran_principal == nullptr || carte == nullptr) {
        return;
    }
    const credits::Liste liste = credits::composer(presences_des_sources());
    lv_obj_t *ecran = lv_obj_create(nullptr);
    ContexteSources ctx;
    ctx.racine = ecran;
    ctx.ttf = roboto_700_start;
    ctx.ttf_taille = static_cast<size_t>(roboto_700_end - roboto_700_start);
    ctx.largeur = carte->width;
    ctx.hauteur = carte->height;
    ctx.theme = &theme_du_reglage();
    ctx.fermer = fermer_sources;
    if (!ui_sources_creer(ctx, liste)) {
        ESP_LOGE(TAG, "page des sources non créée (police TrueType) : l'écran principal reste affiché");
        lv_obj_delete(ecran);
        return;
    }
    g_ecran_sources = ecran;
    lv_screen_load(ecran);
    ESP_LOGI(TAG, "page des sources ouverte : %u mention(s)", static_cast<unsigned>(liste.n));
}

// La page des alertes existe dès que les alertes sont activées : sans réponse de Vigie ou sans heure sûre, elle dit que les vigilances
// ne sont pas disponibles, au lieu de disparaître de la roue comme s'il n'y avait rien à craindre.
bool alertes_atteignables() { return reglages_alertes().actives; }

// « Profil » de la roue (ADR-0023) : toucher un profil écrit le réglage « Profil » (NVS, comme la page de réglages et la page web), puis
// le passage de l'accueil est déclenché tout de suite : épingler Météo ou revenir à Auto se voit à l'instant, sans attendre les 500 ms.
// Choisir le profil déjà en vigueur ne change rien (rien n'est écrit).
void choisir_profil(reglages::ProfilAccueil profil) {
    reglages::Affichage a = reglages_affichage();
    if (a.profil == profil) {
        return;
    }
    a.profil = profil;
    if (!reglages_enregistrer_affichage(a)) {
        ESP_LOGE(TAG, "profil de l'accueil « %.*s » non enregistré", static_cast<int>(reglages::code(profil).size()),
                 reglages::code(profil).data());
        return;
    }
    ESP_LOGI(TAG, "profil de l'accueil : %.*s", static_cast<int>(reglages::code(profil).size()),
             reglages::code(profil).data());
    if (g_minuteur != nullptr) {
        lv_timer_ready(g_minuteur);
    }
}
void choisir_profil_auto() { choisir_profil(reglages::ProfilAccueil::Auto); }
void choisir_profil_meteo() { choisir_profil(reglages::ProfilAccueil::Meteo); }

// « Mer » : la page mer (ui_mer_ouvrir.h, ADR-0022) sur le spot choisi dans le registre, dans le thème du réglage comme les alertes. La
// page s'ouvre même si la mer de ce spot n'est pas encore arrivée : elle le dit en toutes lettres.
void ouvrir_mer() { ui_mer_ouvrir(theme_du_reglage()); }

// L'entrée « Mer » existe-t-elle à cet instant ? Quand un spot est choisi dans le registre (ADR-0019). Un registre vide (appareil neuf,
// ou rien ne l'a encore écrit) ne montre aucun bouton vers une page qui n'aurait rien à dire.
bool mer_atteignable() { return reglages_mer_demande().presente; }

// LE PREMIER ANNEAU de la roue d'appui long (ADR-0021, ADR-0024 et ADR-0023). QUELLES entrées et dans quel ordre, c'est le noyau pur
// (ecran/roue_entrees.hpp, testé, partagé avec le banc de rendu) : « Réglages » et « Détails » toujours, aux deux premiers rangs ;
// « Alertes » quand la page des alertes existe ; « Mer » quand un spot est choisi ; « Profil ▸ » en dernier, quand son second anneau a de
// quoi choisir (« Auto » et au moins un profil que l'appareil dessine : le profil en vigueur est marqué). Ici, ce que chaque entrée
// montre et fait : son mot, son glyphe, son action. Pour une entrée de plus : un identifiant dans le noyau, UN cas ici, et son glyphe
// dans tools/icones/roue_glyphes.json (puis régénérer, voir docs/outils.md).
// Les chaînes sont des littéraux ou la table de traduction : elles vivent aussi longtemps que la roue est ouverte. `choix_profil` (au moins
// reglages::NOMBRE_PROFILS_ACCUEIL cases) doit vivre jusqu'à ui_roue_ouvrir.
int composer_entrees(EntreeRoue *sortie, ChoixRoue *choix_profil) {
    ActionsProfil actions;
    actions.choisir[static_cast<std::size_t>(reglages::ProfilAccueil::Auto)] = choisir_profil_auto;
    actions.choisir[static_cast<std::size_t>(reglages::ProfilAccueil::Meteo)] = choisir_profil_meteo;
    const int nb_profil = composer_choix_profil(reglages_affichage().profil, actions, choix_profil);
    const roue::Liste liste = roue::entrees_du_premier_anneau(
        {alertes_atteignables(), mer_atteignable(), roue::profil_a_proposer(nb_profil)});
    int n = 0;
    for (int i = 0; i < liste.n; i++) {
        switch (liste.entree[i]) {
        case roue::Entree::Reglages:
            sortie[n++] = {visuel::texte_c("roue|Réglages"), ICONE_REGLAGES, ui_reglages_ouvrir, nullptr, 0};
            break;
        case roue::Entree::Details:
            sortie[n++] = {visuel::texte_c("Détails"), ICONE_DETAILS, ui_details_ouvrir, nullptr, 0};
            break;
        case roue::Entree::Alertes:
            sortie[n++] = {visuel::texte_c("roue|Alertes"), ICONE_ALERTES, ouvrir_alertes, nullptr, 0};
            break;
        case roue::Entree::Mer:
            sortie[n++] = {visuel::texte_c("Mer"), ICONE_MER, ouvrir_mer, nullptr, 0};
            break;
        case roue::Entree::Sources:
            sortie[n++] = {visuel::texte_c(credits::TITRE), ICONE_SOURCES, ouvrir_sources, nullptr, 0};
            break;
        case roue::Entree::Profil:
            sortie[n++] = entree_profil(choix_profil, nb_profil);
            break;
        }
    }
    return n;
}

// Appui long sur l'écran principal : la roue s'ouvre au point d'appui (x, y), en pixels de l'écran.
void ouvrir_roue(int32_t x, int32_t y) {
    const board_info_t *carte = board_get_info();
    if (carte == nullptr || g_ecran_principal == nullptr || ui_roue_ouverte()) {
        return;
    }
    EntreeRoue entrees[ENTREES_ROUE_MAX] = {};
    ChoixRoue choix_profil[reglages::NOMBRE_PROFILS_ACCUEIL] = {};
    const int n = composer_entrees(entrees, choix_profil);
    ContexteRoue ctx;
    ctx.couche = lv_display_get_layer_top(board_get_display());
    ctx.ttf = roboto_700_start;
    ctx.ttf_taille = static_cast<size_t>(roboto_700_end - roboto_700_start);
    ctx.mdi = mdi_roue_start;
    ctx.mdi_taille = static_cast<size_t>(mdi_roue_end - mdi_roue_start);
    ctx.largeur = carte->width;
    ctx.hauteur = carte->height;
    ctx.theme = &theme_du_reglage();
    if (!ui_roue_ouvrir(ctx, entrees, n, x, y)) {
        // Les réglages doivent rester atteignables même si la roue ne peut pas se construire (police ou mémoire) : on les ouvre tout de suite.
        ESP_LOGE(TAG, "roue non ouverte en (%d, %d) : les réglages s'ouvrent directement", static_cast<int>(x),
                 static_cast<int>(y));
        ui_reglages_ouvrir();
        return;
    }
    ESP_LOGI(TAG, "roue ouverte en (%d, %d) : %d entrée(s)", static_cast<int>(x), static_cast<int>(y), n);
}

// Ce qu'un passage de `rafraichir` compose : les entrées de l'écran et la date qu'elles pointent, plus le lieu et l'instant repris
// par le journal. ≈ 1,8 Ko, dans un seul bloc alloué une fois en PSRAM et non sur la pile : sur la pile, ces entrées et les
// temporaires de leur composition donnaient à `rafraichir` une trame de 3 712 o, sous laquelle l'accueil B descend encore
// (ui_principal_mettre_a_jour, preparer_b, frises, calcul du soleil). Au premier passage, fait par la tâche main, sa pile de 8 Ko
// débordait (7B, main 8c88868, 09/12/2026 : docs/depannage.md). Lu et écrit par la tâche LVGL, et par la tâche main pour ce
// premier passage, toujours verrou de l'affichage pris ; jamais par une interruption ni le DMA.
struct Passage {
    EntreesPrincipal entrees;
    ZoneMeteo zone;
    char date[48];
    std::int64_t instant;
};
static_assert(std::is_trivially_destructible_v<Passage>,
              "Passage est refait en place à chaque passage, sans destructeur");

Passage *passage() {
    static Passage *const p =
        static_cast<Passage *>(heap_caps_calloc(1, sizeof(Passage), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    return p;
}

// La marge de pile de la tâche LVGL (octets jamais touchés depuis sa création, uxTaskGetStackHighWaterMark) : une ligne au premier
// passage du minuteur, donc après la première image et les dessins de l'accueil, puis une à chaque nouveau minimum d'au moins
// 128 o (une page plus profonde ouverte, par exemple). Sa pile : `task_stack` de lvgl_port_init, dans boards/<carte>.
void noter_pile_lvgl() {
    static UBaseType_t s_notee = 0;
    const UBaseType_t marge = uxTaskGetStackHighWaterMark(nullptr);
    if (s_notee == 0 || marge + 128 <= s_notee) {
        s_notee = marge;
        ESP_LOGI(TAG, "pile de la tâche %s : %u o jamais utilisés depuis son démarrage", pcTaskGetName(nullptr),
                 static_cast<unsigned>(marge));
    }
}

// Compose les entrées de l'écran dans `p`, déjà remis à zéro. À part de `rafraichir` et jamais en ligne : ses temporaires (relevé,
// vue météo rendue par valeur, alertes, normales) vivent dans sa propre trame, rendue avant que l'écran ne dessine.
[[gnu::noinline]] void composer_passage(Passage &p) {
    EntreesPrincipal &entrees = p.entrees;
    const EtatReseau etat = reseau_etat();
    const int64_t instant = static_cast<int64_t>(std::time(nullptr));
    p.instant = instant;
    // L'heure est vraie dès que le réseau l'a donnée OU que celle du système est plausible (reprise de l'horloge matérielle au
    // démarrage, ou gardée à travers un redémarrage logiciel) : l'écran n'attend plus SNTP (≈ 13 s) pour l'heure et le ciel.
    const bool heure_vraie = rtc::heure_affichable(etat.heure_synchronisee, instant);
    entrees.maintenant_s = heure_vraie ? instant : 0;
    // Le LIEU choisi (ADR-0012) : relu à chaque passage, de sorte qu'une autre ville choisie sur l'écran ou sur la page web change
    // l'heure, la date, les colonnes « heure par heure » et le ciel au passage suivant (500 ms), sans notification. zone_lire copie la
    // zone gardée en RAM par meteo_zone.cpp (la NVS n'est lue qu'au premier appel).
    ZoneMeteo &zone = p.zone;
    const bool zone_connue = zone_lire(&zone);
    entrees.fuseau_connu = horloge_fuseau(entrees.fuseau);
    entrees.position_connue = zone_connue;
    entrees.latitude_deg = zone.latitude;
    entrees.longitude_deg = zone.longitude;
    entrees.heure_connue = heure_vraie && horloge_hhmm(instant, entrees.heure, sizeof entrees.heure);
    if (entrees.heure_connue && !horloge_date_localisee(instant, i18n::langue_courante(), p.date, sizeof p.date)) {
        entrees.heure_connue = false;
    }
    entrees.date = p.date; // copiée par l'écran pendant l'appel
    entrees.date_attente = texte_principal::kDateAttente;

    // La ville : celle de la zone enregistrée, lue plus haut.
    if (zone_connue) {
        std::memcpy(g_ville, zone.nom, sizeof g_ville);
        g_ville[sizeof g_ville - 1] = '\0';
    }

    // La météo : d'abord la météo riche (contrat v2 : courant complet, 24 heures, 7 jours, pluie proche, tendance de pression),
    // sinon le relevé v1 (repli tant que la v2 n'est pas lue : cache absent ou première requête pas encore faite).
    // `detail` pèse ≈ 2 Ko : alloué une fois en PSRAM plutôt que sur la pile de la tâche LVGL (seule à passer ici) ou en variable
    // statique (RAM interne). Lu par cette tâche seule, jamais par une interruption ni le DMA. Sans place : le relevé v1 ci-dessous.
    static MeteoDetail *const detail =
        static_cast<MeteoDetail *>(heap_caps_calloc(1, sizeof(MeteoDetail), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (detail != nullptr && meteo_detail_lire(detail) && detail->valide) {
        entrees.meteo = visuel::vue_depuis_detail(*detail, g_ville);
    } else {
        meteo::Releve releve = {};
        int echecs = 0;
        if (meteo_etat_lire_releve(&releve, &echecs)) {
            entrees.meteo = visuel::vue_depuis_releve(releve, instant, g_ville);
            entrees.meteo.perimee = meteo::est_perime(releve, instant, echecs);
        }
    }

    // Les prévisions riches du nouvel accueil (ADR-0031) : 72 heures, 14 jours, nuages par étage, lumière, pluie proche. 7,8 Ko en
    // PSRAM, alloués une fois et lus par cette tâche seule ; recopiés seulement quand une nouvelle météo est publiée (sinon seule
    // `perimee` change). Nul quand aucune météo n'est connue ou que la PSRAM manque : l'écran se rabat sur `entrees.meteo`.
    static visuel::Previsions *const previsions = []() -> visuel::Previsions * {
        void *place = heap_caps_calloc(1, sizeof(visuel::Previsions), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        return place != nullptr ? new (place) visuel::Previsions() : nullptr;
    }();
    entrees.previsions = previsions != nullptr && meteo_previsions_lire(previsions) ? previsions : nullptr;
    // La pluie et le vent du ciel des frises (13/12/2026 : écran de réglages, page web, /api/display).
    {
        const reglages::Affichage aff = reglages_affichage();
        entrees.pluie_ciel = aff.pluie_ciel;
        entrees.vent_ciel = aff.vent_ciel;
        entrees.style_frises = aff.style_frises;
    }

    // L'alerte officielle de Vigie (ADR-0009) : la dernière réponse lue, ce qui est en vigueur à cet instant, la pastille. Aucune
    // pastille quand les alertes sont désactivées, que l'heure n'est pas sûre (on ne sait pas ce qui est « en vigueur »), qu'aucune
    // réponse n'est en mémoire ou que rien n'est en vigueur : jamais de bandeau permanent.
    const reglages::Alertes alertes = reglages_alertes();
    static vigie::AttenteReponse s_attente; // cette tâche seule
    const std::int64_t horloge_s = esp_timer_get_time() / 1'000'000;
    if (!alertes.actives) {
        s_attente.avancer(true, horloge_s);
    } else {
        const VigieLecture lecture;
        const bool valide = lecture.valide();
        entrees.vigilances_non_lues =
            vigie::accueil_dit_non_lues(valide ? &lecture.alertes() : nullptr, entrees.maintenant_s,
                                        valide ? lecture.recu_s() : 0, s_attente.avancer(valide, horloge_s));
        if (heure_vraie && valide) {
            const vigie::Vue vue = vigie::composer(lecture.alertes(), instant, lecture.recu_s(), alertes.niveau_min);
            entrees.bandeau = vigie::composer_bandeau(lecture.alertes(), vue, i18n::langue_courante());
            entrees.alertes_frises =
                vigie::composer_frises(lecture.alertes(), instant, lecture.recu_s(), alertes.niveau_min);
        }
    }

    // Le mode automatique : les mesures de cet instant, et la décision du noyau pur. Le réglage « Profil » (ADR-0023, page web, écran de
    // réglages et roue d'appui long) dit si un profil est épinglé : « Auto » n'épingle rien, et une valeur hors table non plus. Les données
    // de mer, les spots et le seuil de vent n'existent pas encore sur l'appareil : le noyau ne peut donc choisir que Météo, et ne bascule
    // jamais sur une entrée qu'il ne connaît pas.
    accueil::Mesures mesures;
    mesures.maintenant_s = entrees.maintenant_s;
    mesures.fuseau = entrees.fuseau;
    mesures.fuseau_connu = entrees.fuseau_connu;
    mesures.position_connue = entrees.position_connue;
    mesures.latitude_deg = entrees.latitude_deg;
    mesures.longitude_deg = entrees.longitude_deg;
    mesures.lieu = zone_connue ? accueil::cle_du_lieu(zone.nom, zone.latitude, zone.longitude) : 0U;
    mesures.meteo_connue = entrees.meteo.connue;
    mesures.meteo_perimee = entrees.meteo.perimee;
    mesures.pluie_dans_min = entrees.meteo.pluie_dans_min;
    mesures.niveau_alerte = entrees.bandeau.present ? entrees.bandeau.niveau : vigie::Niveau::Inconnu;
    mesures.toucher = doigt_pose();
    const accueil::Epinglage epinglage = accueil::epinglage_de(reglages_affichage().profil);
    mesures.epingle = epinglage.epingle;
    mesures.profil_epingle = epinglage.profil;
    entrees.mode_auto = g_pilote.avancer(mesures);

    // « +1,0° sur la normale » (ADR-0029) : le maximum prévu du jour contre la normale du mois lue chez Vigie. Rien quand les alertes
    // (donc Vigie) sont désactivées, que l'heure n'est pas sûre, qu'aucune réponse n'est en mémoire ou qu'elle n'est pas du mois local.
    g_meteo_connue = entrees.meteo.connue;
    entrees.normale = {};
    if (alertes.actives && heure_vraie && entrees.meteo.connue) {
        climat::Normales normales;
        std::int64_t recu_s = 0;
        ecran::heure::HeureLocale local;
        if (climat_etat_lire(normales, recu_s) && horloge_heure_locale(instant, local)) {
            const auto en_dixiemes = [](int dix) {
                return dix == visuel::INCONNU_DIX ? std::optional<int>() : std::optional<int>(dix);
            };
            entrees.normale = climat::juger(normales, en_dixiemes(entrees.meteo.max_dix),
                                            en_dixiemes(entrees.meteo.min_dix), local.mois, instant - recu_s);
        }
    }
}

// Appelé par LVGL (dans sa tâche, verrou pris) deux fois par seconde, et une fois par ecran_principal_creer (tâche main, verrou pris,
// `minuteur` nul) avant la première image.
void rafraichir(lv_timer_t *minuteur) {
    ui_principal_changer_theme(theme_du_reglage()); // rien si le thème n'a pas changé depuis la page de réglages
    ui_roue_changer_theme(theme_du_reglage());      // la roue, si elle est ouverte, suit le thème
    Passage *const p = passage();
    if (p == nullptr) {
        static bool signale = false;
        if (!signale) {
            signale = true;
            ESP_LOGE(TAG, "pas de PSRAM pour les entrées de l'écran : l'écran principal n'est pas mis à jour");
        }
        return;
    }
    new (p) Passage(); // remis à zéro en place : aucune copie temporaire de 1,8 Ko sur la pile
    composer_passage(*p);
    const EntreesPrincipal &entrees = p->entrees;
    const std::uint32_t debut_ms = lv_tick_get();
    ui_principal_mettre_a_jour(entrees);
    const std::uint32_t duree_ms = lv_tick_elaps(debut_ms);
    if (duree_ms >= kMiseAJourLongueMs) {
        // Une pause avant le repeint qui suit : la mise à jour et lui, d'une traite, dépassaient les 5 s du chien de garde, dont le
        // rapport fait flasher la 7B (docs/mesures/flash-blanc-7b.md). Deux tics : au moins un entier.
        vTaskDelay(2);
        ESP_LOGI(TAG, "mise à jour de l'accueil : %u ms", static_cast<unsigned>(duree_ms));
    }
    journaliser_ciel();
    if (minuteur != nullptr) {
        noter_pile_lvgl();
    }

    // Trace de ce qui est affiché : à la première heure valide puis chaque minute (l'écran n'est pas photographié).
    if (entrees.heure_connue && (!g_heure_journalisee || g_compteur % kJournalToutesLesN == 0)) {
        g_heure_journalisee = true;
        ESP_LOGI(TAG, "affichage : « %s » / « %s » ; fuseau %s ; météo %s ; utc=%lld", entrees.heure, entrees.date,
                 entrees.fuseau_connu ? p->zone.fuseau : "inconnu",
                 entrees.meteo.connue ? (entrees.meteo.perimee ? "périmée" : "à jour") : "indisponible",
                 static_cast<long long>(p->instant));
    }
    ++g_compteur;
}

} // namespace

void ecran_principal_ouvrir_diagnostic() {
    if (g_ecran_diagnostic == nullptr || lv_screen_active() == g_ecran_diagnostic) {
        return;
    }
    g_diag_retour = lv_screen_active(); // les réglages, d'où la ligne « Diagnostic » a été touchée
    lv_screen_load(g_ecran_diagnostic);
}

void ecran_principal_finir_demarrage() { ui_principal_cuire_verre_differe(); }

void ecran_principal_creer(const BootInfo &boot) {
    const board_info_t *carte = board_get_info();
    lv_display_t *affichage = board_get_display();

    // Écran de diagnostic : l'écran « Bonjour » des phases 1a et 1b (cause du dernier redémarrage, état du Wi-Fi, point tactile,
    // bouton Redémarrer). Il garde l'écran actif par défaut ; l'écran principal est créé à part puis chargé. On l'atteint par
    // Réglages > Appareil > Diagnostic (ecran_principal_ouvrir_diagnostic) ; son appui long rend l'écran d'où l'on venait.
    ui_bonjour_creer(boot);
    g_ecran_diagnostic = lv_display_get_screen_active(affichage);
    ui_bonjour_sur_appui_long(revenir_du_diagnostic);

    g_ecran_principal = lv_obj_create(nullptr);
    const size_t libre_interne_avant = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    const RessourcesPrincipal ressources = {roboto_700_start, static_cast<size_t>(roboto_700_end - roboto_700_start)};
    ui_principal_differer_verre(
        true); // cuit après la lumière (ecran_principal_finir_demarrage) : même image, allumée plus tôt
    if (!ui_principal_creer(g_ecran_principal, ressources, carte->width, carte->height, theme_du_reglage())) {
        ESP_LOGE(TAG, "écran principal non créé (police TrueType) : l'écran de diagnostic reste affiché");
        lv_obj_delete(g_ecran_principal);
        g_ecran_principal = nullptr; // l'appui long de l'écran de diagnostic ne charge alors rien
        return;
    }
    ui_principal_sur_appui_long(
        ouvrir_roue); // ADR-0021 : l'appui long ouvre la roue, d'où l'on atteint les réglages (ADR-0007)
    ui_principal_sur_alertes(ouvrir_alertes); // ADR-0009 : la pastille de l'alerte officielle ouvre la page des alertes
    // ADR-0032 et ADR-0033 : un appui court sur la frise des heures de l'accueil B ouvre la page « 72 heures », avec les prévisions que
    // l'écran affiche ; sans prévisions riches, la page dit « Météo indisponible ».
    ui_principal_sur_toucher_heures(ui_ciel72_ouvrir);
    // ADR-0038 : un appui court sur une colonne de la frise des jours ouvre la fenêtre de ce jour (et, sans prévisions riches, la page
    // « 14 jours » de l'ADR-0034, qui dit « Météo indisponible »).
    ui_principal_sur_toucher_jours(ui_jour_ouvrir);

    // Une première mise à jour avant d'afficher : jamais d'écran vide, même une demi-seconde.
    rafraichir(nullptr);
    lv_screen_load(g_ecran_principal);
    // Carte neuve ou redémarrage au milieu de l'installation guidée : elle reprend ici, par-dessus l'écran principal (demande de
    // reglages-ecran ; sans cet appel les réglages marchent mais l'installation ne reprend pas au démarrage).
    // Réglages illisibles : on le dit, au lieu de proposer une installation dont rien ne serait gardé.
    if (boot.reglages_lisibles) {
        ui_installation_ouvrir_si_necessaire();
    } else {
        ui_memoire_illisible_ouvrir(boot.effacement_tente);
    }
    g_minuteur = lv_timer_create(rafraichir, kPeriodeMs, nullptr);

    const CoutEcran cout = ui_principal_cout();
    const CoutRoue cout_roue = ui_roue_cout();
    ESP_LOGI(TAG,
             "écran principal %dx%d chargé (%d objets LVGL, %d polices) ; appui long (400 ms) : roue (1 objet LVGL "
             "tant qu'elle est "
             "ouverte, %u o de RAM statique) ; mémoire interne libre %u -> %u o",
             static_cast<int>(carte->width), static_cast<int>(carte->height), cout.objets, cout.polices,
             static_cast<unsigned>(cout_roue.ram_statique), static_cast<unsigned>(libre_interne_avant),
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
}

} // namespace ecran
