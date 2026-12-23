// La mémoire des réglages ne s'ouvre pas au démarrage : un écran qui le dit, avec les briques des réglages (ui_reglages_interne.h).
// LVGL pur : le rendu PC compile ce fichier tel quel.
#include "ui_reglages.h"
#include "ui_reglages_interne.h"

namespace ecran {

namespace {

void (*g_redemarrer)() = nullptr;

void sur_redemarrer(lv_event_t *) {
    if (g_redemarrer != nullptr) {
        g_redemarrer();
    }
}

void sur_continuer(lv_event_t *) {
    if (ui::env().fermer != nullptr) {
        ui::env().fermer();
    }
}

} // namespace

void ui_memoire_illisible_creer(const ContexteReglages &ctx, bool effaces, void (*redemarrer)()) {
    using namespace ui;
    g_redemarrer = redemarrer;
    env_initialiser(ctx.racine, ctx.ttf, ctx.ttf_taille, ctx.largeur, ctx.hauteur, ctx.hote, ctx.fermer,
                    ctx.ouvrir_diagnostic);
    const PaletteReglages &p = *env().p;
    lv_obj_set_style_bg_color(ctx.racine, couleur(p.fond), 0);
    lv_obj_set_style_bg_opa(ctx.racine, LV_OPA_COVER, 0);

    lv_obj_t *bloc = lv_obj_create(ctx.racine);
    lv_obj_remove_style_all(bloc);
    lv_obj_remove_flag(bloc, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(bloc, LV_PCT(76), LV_SIZE_CONTENT);
    lv_obj_center(bloc);
    lv_obj_set_flex_flow(bloc, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(bloc, S(28), 0);
    creer_texte(bloc, T("Les réglages de l’écran ne sont pas lisibles pour le moment."), env().f.titre, p.texte);
    if (!effaces) {
        creer_texte(
            bloc, T("Rien n’a été effacé. Redémarrez l’écran. Si ce message revient, débranchez-le quelques secondes."),
            env().f.texte, p.texte_discret);
    }

    lv_obj_t *pied = lv_obj_create(bloc);
    lv_obj_remove_style_all(pied);
    lv_obj_remove_flag(pied, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(pied, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(pied, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(pied, S(20), 0);
    lv_obj_set_style_pad_top(pied, S(16), 0);
    creer_bouton(pied, T("Redémarrer"), StyleBouton::Principal, sur_redemarrer, nullptr);
    creer_bouton(pied, T("Continuer"), StyleBouton::Discret, sur_continuer, nullptr);
}

} // namespace ecran
