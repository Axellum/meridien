// Scène « alertes » : la pastille de l'alerte officielle de Vigie dans la barre de l'écran principal (main/ui_principal.cpp) et la page
// que son appui ouvre (main/ui_alertes.cpp), compilées telles quelles.
//
// Les alertes ne sont PAS inventées : ce sont de VRAIES réponses de Vigie captées le 2026-11-07 (test/host/donnees/vigie_*.inc,
// test/host/donnees/LISEZMOI_vigie.md), lues par le même noyau que l'appareil (vigie::analyser, composer, composer_bandeau). Seules la
// météo (scene_principal_donnees.hpp, inventée) et l'heure de l'écran sont des fixtures : l'horloge de l'écran est calée sur l'instant de
// la capture, pour que l'alerte soit « en vigueur » comme elle l'était, et la réponse est tenue pour « reçue à cet instant ».
// Les réponses ont été demandées en français et en anglais (`lang=fr,en`) : sur un écran en allemand ou en turc, l'appareil demande
// `lang=de,en` ou `lang=tr,en`, ce que ce banc ne peut pas rejouer ; l'émetteur est ici montré dans les deux langues captées.
//
// Directives lues par tools/rendu/rendre.py (une scène = ce seul fichier ; voir docs/outils.md) :
// rendu-sources: main/ui_principal.cpp main/ui_principal_outils.cpp main/ui_principal_donnees.cpp main/ui_principal_disposition.cpp main/ui_principal_barre.cpp main/ui_principal_horloge.cpp main/ui_principal_voiles.cpp main/ui_principal_carte_heure.cpp main/ui_principal_heures.cpp main/ui_principal_bandeau.cpp main/ui_principal_mode_auto.cpp main/ui_principal_jours.cpp main/ui_principal_dessin.cpp main/ui_principal_toucher.cpp main/ui_principal_ciel.cpp main/ui_principal_b.cpp main/ui_frises.cpp main/ui_sous_nuage.cpp main/ui_meteo_icones.cpp main/ui_alertes.cpp main/horloge.cpp
// rendu-langues: fr en de nl es it tr
// rendu-langues-defaut: fr de tr
// rendu-tailles: 1280x720 1024x600 720x1280
// rendu-sequence: alertes
//
// La 7B n'a pas été essayée : le rendu 1024x600 n'est qu'une simulation de sa taille. Ce rendu n'est pas une photo de la carte.
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "banc.h"
#include "ecran/vigie_alertes.hpp"
#include "ecran/vigie_bandeau.hpp"
#include "ecran/vigie_vue.hpp"
#include "horloge.h"
#include "lvgl.h"
#include "scenes/scene_principal_donnees.hpp"
#include "ui_alertes.h"
#include "ui_principal.h"

// La police du firmware (symboles posés par le banc, comme EMBED_FILES dans main/CMakeLists.txt).
extern const uint8_t roboto_700_start[] asm("_binary_roboto_700_ttf_start");
extern const uint8_t roboto_700_end[] asm("_binary_roboto_700_ttf_end");

namespace {

using namespace donnees;
using sv = std::string_view;
namespace vigie = ecran::vigie;

// Réponses réelles de Vigie (octets du fil, décompressés).
constexpr sv OSLO =
#include "../../../test/host/donnees/vigie_oslo.inc"
    ;
constexpr sv LA_PALMA =
#include "../../../test/host/donnees/vigie_la_palma.inc"
    ;
constexpr sv EBERSWALDE =
#include "../../../test/host/donnees/vigie_eberswalde.inc"
    ;

constexpr sv TOKYO =
#include "../../../test/host/donnees/vigie_tokyo.inc"
    ;
constexpr sv FUNCHAL =
#include "../../../test/host/donnees/vigie_funchal.inc"
    ;
constexpr sv HAMBOURG =
#include "../../../test/host/donnees/vigie_hambourg.inc"
    ;

constexpr int64_t kOsloS = 1794041558;       // server_utc de la capture : l'avertissement jaune y est en vigueur
constexpr int64_t kEberswaldeS = 1794041555; // idem
constexpr int64_t kLaPalmaS =
    1794086000; // trois avertissements orange et un jaune sont en vigueur (voir test_vigie_bandeau.cpp)

vigie::Alertes g_alertes; // ≈ 70 Ko : hors pile

struct Lu {
    bool ok = false;
    vigie::Vue vue;
    vigie::VuePage page;
    int64_t maintenant_s = 0;
    int64_t recu_s = 0;
};

// `age_s` : depuis combien de temps la réponse est arrivée. `json` vide : aucune réponse.
Lu lire(const banc::Contexte &c, sv json, int64_t maintenant_s, vigie::NiveauMin minimum = vigie::NiveauMin::Jaune,
        int64_t age_s = 0) {
    Lu l;
    l.maintenant_s = maintenant_s;
    l.recu_s = json.empty() ? 0 : maintenant_s - age_s;
    l.ok = vigie::analyser(json, ecran::i18n::code(c.langue), g_alertes) == vigie::Statut::Ok;
    if (l.ok) {
        l.vue = vigie::composer(g_alertes, maintenant_s, l.recu_s, minimum);
    }
    l.page = vigie::composer_page(l.ok ? &g_alertes : nullptr, maintenant_s, l.recu_s, minimum);
    return l;
}

void ecran_principal(const banc::Contexte &c, const Lu &l, bool perimee = false, bool exemple = false) {
    lv_obj_t *ecran_lvgl = lv_obj_create(nullptr);
    const ecran::RessourcesPrincipal ressources = {roboto_700_start,
                                                   static_cast<std::size_t>(roboto_700_end - roboto_700_start)};
    if (!ecran::ui_principal_creer(ecran_lvgl, ressources, c.largeur, c.hauteur)) {
        return;
    }
    VueMeteo v = vue(SOLEIL, l.maintenant_s);
    v.perimee = perimee;
    v.exemple = exemple;
    ecran::EntreesPrincipal e = entrees(c, l.maintenant_s - c.instant_utc_s, v);
    e.vigilances_non_lues = l.page.lecture == vigie::Lecture::NonLue;
    if (l.ok) {
        e.bandeau = vigie::composer_bandeau(g_alertes, l.vue, c.langue);
    }
    ecran::ui_principal_mettre_a_jour(e);
    lv_screen_load(ecran_lvgl);
}

void page(const banc::Contexte &c, const Lu &l) {
    lv_obj_t *racine = lv_obj_create(nullptr);
    ecran::ContexteAlertes ctx;
    ctx.racine = racine;
    ctx.ttf = roboto_700_start;
    ctx.ttf_taille = static_cast<std::size_t>(roboto_700_end - roboto_700_start);
    ctx.largeur = c.largeur;
    ctx.hauteur = c.hauteur;
    ctx.heure_locale = ecran::horloge_heure_locale;
    ecran::DonneesAlertes d;
    d.alertes = l.ok ? &g_alertes : nullptr;
    d.page = l.page;
    d.recu_s = l.recu_s;
    if (!ecran::ui_alertes_creer(ctx, d)) {
        return;
    }
    lv_screen_load(racine);
}

// L'écran principal : une seule alerte jaune (Oslo), puis plusieurs (La Palma : la plus grave, « +3 »), puis un avertissement allemand (Eberswalde).
void pastille_oslo(const banc::Contexte &c) { ecran_principal(c, lire(c, OSLO, kOsloS)); }
void pastille_la_palma(const banc::Contexte &c) { ecran_principal(c, lire(c, LA_PALMA, kLaPalmaS)); }
void pastille_eberswalde(const banc::Contexte &c) { ecran_principal(c, lire(c, EBERSWALDE, kEberswaldeS)); }
// Pire cas de place : la pastille la plus longue (La Palma) avec la mention « Exemple » et la météo périmée dans la même barre.
void pastille_et_etats(const banc::Contexte &c) { ecran_principal(c, lire(c, LA_PALMA, kLaPalmaS), true, true); }
// Rien n'est en vigueur (le niveau minimal est trop haut pour La Palma) : l'écran principal est celui des autres scènes, sans pastille.
void sans_alerte(const banc::Contexte &c) { ecran_principal(c, lire(c, LA_PALMA, kLaPalmaS, vigie::NiveauMin::Rouge)); }

// Rien n'a pu être lu : « Vigilances non lues » à côté de la ville ; puis avec « périmée » et « Exemple » sur la même ligne.
void accueil_non_lues(const banc::Contexte &c) { ecran_principal(c, lire(c, TOKYO, kOsloS)); }
void accueil_non_lues_et_etats(const banc::Contexte &c) { ecran_principal(c, lire(c, {}, kOsloS), true, true); }

// La page des alertes.
void page_oslo(const banc::Contexte &c) { page(c, lire(c, OSLO, kOsloS)); }
void page_la_palma(const banc::Contexte &c) { page(c, lire(c, LA_PALMA, kLaPalmaS)); }
void page_eberswalde(const banc::Contexte &c) { page(c, lire(c, EBERSWALDE, kEberswaldeS)); }
// Tout a été lu et il n'y a rien : « Aucune alerte en vigueur » et la carte des sources.
void page_vide(const banc::Contexte &c) { page(c, lire(c, HAMBOURG, kOsloS)); }
// Ce qu'on ne sait pas se dit : liste incomplète, pays sans source, aucune réponse encore.
void page_incomplete(const banc::Contexte &c) { page(c, lire(c, FUNCHAL, kOsloS)); }
void page_sans_source(const banc::Contexte &c) { page(c, lire(c, TOKYO, kOsloS)); }
void page_sans_reponse(const banc::Contexte &c) { page(c, lire(c, {}, kOsloS)); }
// Coupure de plus de 6 h : l'alerte dont la fin est connue reste, avec l'heure où elle a été reçue.
void page_coupure(const banc::Contexte &c) { page(c, lire(c, OSLO, kOsloS + 25200, vigie::NiveauMin::Jaune, 25200)); }
// La veille : rien en cours à La Palma, tout est « À venir ».
void page_a_venir(const banc::Contexte &c) { page(c, lire(c, LA_PALMA, kOsloS)); }
// La page restée ouverte : bâtie sur « rien en vigueur », puis la réponse de La Palma arrive. La même image que « page-la-palma ».
void page_suit(const banc::Contexte &c) {
    page(c, lire(c, HAMBOURG, kOsloS));
    const Lu l = lire(c, LA_PALMA, kLaPalmaS);
    ecran::DonneesAlertes d;
    d.alertes = &g_alertes;
    d.page = l.page;
    d.recu_s = l.recu_s;
    if (!ecran::ui_alertes_mettre_a_jour(d) || ecran::ui_alertes_mettre_a_jour(d)) { // refaite une fois, pas deux
        lv_obj_clean(lv_screen_active());                                            // l'image vide se voit
    }
}

} // namespace

namespace banc {

const Scene kScenes[] = {
    {"pastille-oslo", "Pastille : un avertissement jaune (Oslo, réponse réelle)", pastille_oslo},
    {"pastille-la-palma", "Pastille : la plus grave de quatre (La Palma, réponse réelle)", pastille_la_palma},
    {"pastille-eberswalde",
     "Pastille : gel allemand, textes de l'émetteur en français et en anglais (Eberswalde, réponse réelle)",
     pastille_eberswalde},
    {"pastille-et-etats", "Pastille avec « Exemple » et météo périmée", pastille_et_etats},
    {"sans-alerte", "Rien en vigueur : aucune pastille", sans_alerte},
    {"accueil-non-lues", "Accueil : vigilances non lues", accueil_non_lues},
    {"accueil-non-lues-etats", "Accueil : vigilances non lues, météo périmée, exemple", accueil_non_lues_et_etats},
    {"page-oslo", "Page des alertes : un avertissement (Oslo)", page_oslo},
    {"page-la-palma", "Page des alertes : quatre avertissements (La Palma)", page_la_palma},
    {"page-eberswalde", "Page des alertes : Eberswalde", page_eberswalde},
    {"page-vide", "Page des alertes : tout lu, rien en vigueur (Hambourg)", page_vide},
    {"page-incomplete", "Page des alertes : liste incomplète (Funchal)", page_incomplete},
    {"page-sans-source", "Page des alertes : pays sans source (Tokyo)", page_sans_source},
    {"page-sans-reponse", "Page des alertes : aucune réponse de Vigie", page_sans_reponse},
    {"page-coupure", "Page des alertes : 7 h sans nouvelles, alerte gardée (Oslo)", page_coupure},
    {"page-suit", "Page des alertes : restée ouverte, une nouvelle réponse arrive (La Palma)", page_suit},
    {"page-a-venir", "Page des alertes : la veille (La Palma)", page_a_venir},
};
const std::size_t kNombreScenes = sizeof(kScenes) / sizeof(kScenes[0]);

} // namespace banc
