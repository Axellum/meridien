// Écran principal : le toucher (anneau sous le doigt, appui long) et la création des zones.
#include "ecran/accueil_frises.hpp"
#include "ecran/visuel_jour.hpp"
#include "ui_principal_interne.h"

namespace ecran {
namespace principal {

// ---- tactile : anneau sous le doigt, appui long ---------------------------------------------------------------------------

namespace {

void montrer(lv_obj_t *objet, bool visible) {
    const bool cache = lv_obj_has_flag(objet, LV_OBJ_FLAG_HIDDEN);
    if (visible && cache) {
        lv_obj_remove_flag(objet, LV_OBJ_FLAG_HIDDEN);
    } else if (!visible && !cache) {
        lv_obj_add_flag(objet, LV_OBJ_FLAG_HIDDEN);
    }
}

// Le jour sous le doigt dans la frise des jours de l'accueil B : son indice dans `Previsions::jours` (les jours déjà finis sautés,
// comme les colonnes de la frise : jour::indice_de_colonne), ou -1 (pas de prévisions riches, doigt hors des colonnes). La colonne
// vient de la géométrie de la frise elle-même, glissé compris (`ui_principal_jour_sous`, glisse::colonne_sous, ADR-0039).
int jour_sous(int x, int y) {
    const visuel::Previsions *p = g.e.previsions;
    if (p == nullptr) {
        return -1;
    }
    const int colonne = ui_principal_jour_sous(x, y);
    return colonne < 0 ? -1 : jour::indice_de_colonne(*p, g.e.maintenant_s, colonne);
}
} // namespace

void sur_toucher(lv_event_t *evenement) {
    switch (lv_event_get_code(evenement)) {
    case LV_EVENT_PRESSED:
        g.appui_long_fait = false;
        if (lv_indev_t *indev = lv_indev_active(); indev != nullptr) {
            lv_indev_get_point(indev, &g.appui_depart);
        }
        glisse_poser(g.appui_depart.x, g.appui_depart.y); // le glissé des frises de l'accueil B (ADR-0035)
        [[fallthrough]];
    case LV_EVENT_PRESSING: {
        // Après un appui long, le doigt est encore posé : LVGL continue d'envoyer les événements à cet écran. L'anneau est sur la
        // couche supérieure, donc visible sur le nouvel écran : on l'ignore jusqu'au relâchement.
        lv_indev_t *indev = lv_indev_active();
        if (g.appui_long_fait || indev == nullptr) {
            return;
        }
        lv_point_t p;
        lv_indev_get_point(indev, &p);
        glisse_bouger(p.x, p.y); // une frise suit le doigt
        if (g.anneau == nullptr) {
            return;
        }
        lv_obj_set_pos(g.anneau, p.x - g.diametre_anneau / 2, p.y - g.diametre_anneau / 2);
        montrer(g.anneau, true);
        break;
    }
    case LV_EVENT_RELEASED:
    case LV_EVENT_PRESS_LOST:
        g.appui_long_fait = false;
        glisse_lever(); // la frise qui suivait le doigt s'aligne sur une colonne
        if (g.anneau != nullptr) {
            montrer(g.anneau, false);
        }
        break;
    case LV_EVENT_SHORT_CLICKED: {
        // Un appui court sur une frise de l'accueil B (ADR-0032) : celle des heures ouvre la page « 72 heures » (ADR-0033), une colonne
        // de celle des jours la fenêtre de ce jour (ADR-0038) ; branchées dans ecran_principal.cpp. Un doigt qui a glissé n'ouvre rien,
        // même revenu à son point de départ (ADR-0035 : un glissé ne l'ouvre jamais).
        if (!g.est_accueil || (g.toucher_heures == nullptr && g.toucher_jours == nullptr)) {
            break;
        }
        lv_point_t p = g.appui_depart;
        if (lv_indev_t *indev = lv_indev_active(); indev != nullptr) {
            lv_indev_get_point(indev, &p);
        }
        if (roue::a_glisse({g.appui_depart.x, g.appui_depart.y}, {p.x, p.y}, g.seuil_glissement) ||
            !glisse_appui_court()) {
            break;
        }
        if (g.ouvrir_alertes != nullptr && g.e.bandeau.present && alerte_sous_b(p.x, p.y)) {
            g.ouvrir_alertes();
        } else if (g.toucher_heures != nullptr && dans_les_heures_b(p.x, p.y)) {
            g.toucher_heures(g.e.previsions);
        } else if (g.toucher_jours != nullptr && dans_les_jours_b(p.x, p.y)) {
            g.toucher_jours(g.e.previsions, jour_sous(p.x, p.y));
        }
        break;
    }
    case LV_EVENT_LONG_PRESSED:
        if (g.appui_long != nullptr) {
            // La roue s'ouvre là où le doigt est, s'il n'a pas glissé depuis qu'il s'est posé (un glissement n'est pas un appui long).
            lv_point_t p = g.appui_depart;
            if (lv_indev_t *indev = lv_indev_active(); indev != nullptr) {
                lv_indev_get_point(indev, &p);
            }
            if (roue::a_glisse({g.appui_depart.x, g.appui_depart.y}, {p.x, p.y}, g.seuil_glissement) ||
                glisse_en_cours()) {
                break; // ni un doigt qui a glissé, ni une frise qui le suit
            }
            g.appui_long_fait = true;
            if (g.anneau != nullptr) {
                montrer(g.anneau, false);
            }
            g.appui_long(p.x, p.y);
        }
        break;
    default:
        break;
    }
}

lv_obj_t *creer_zone(lv_obj_t *parent) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    ++g.objets;
    return o;
}

} // namespace principal
} // namespace ecran
