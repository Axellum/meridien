// La page « 14 jours » : voir ui_jours14.h. LVGL pur (rendue aussi sur le PC par tools/rendu/scenes/scene_toucher_heures.cpp et
// scene_vigie_point.cpp).
//
// Comment c'est dessiné : les colonnes sont composées une fois par série de prévisions (noyau : frises::colonnes_jours), leurs FORMES
// (fond doré ou gris de chaque jour, cadre d'aujourd'hui, traits des nuages, points de la lumière, bâtonnets de pluie) calculées une fois
// (frises_ui::formes_jours) et gardées dans l'état ; chaque repeint les pose (dessiner_formes), puis le voile entre les maximales et les
// minimales (cuit dans une image, frises_ui::voile_entre), puis les courbes, les icônes et les textes (frises_ui::dessiner_jours), le tout
// dans le rappel LV_EVENT_DRAW_MAIN d'UN seul objet. Les positions sont celles de l'esquisse D2 (1024 x 600) : la largeur s'étire sur
// l'écran, les rangées suivent l'échelle du plus petit des deux côtés (comme la frise des jours de l'accueil).
#include "ui_jours14.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>

#include "ecran/accueil.hpp"
#include "ecran/accueil_frises.hpp"
#include "ecran/age_meteo.hpp"
#include "ecran/heure_lieu.hpp"
#include "ecran/soleil.hpp"
#include "ecran/visuel_ciel72.hpp"
#include "ecran/visuel_textes.hpp"
#include "ecran/visuel_themes.hpp"
#include "ecran/visuel_vue.hpp"
#include "ui_frises.h"
#include "ui_meteo_dessin.h"
#include "ui_ressources.h"

namespace dz = ecran::dessin;

namespace ecran {
namespace jours14 {

namespace fr = frises;
namespace fu = frises_ui;

namespace {

// ---- textes : une clé de la table commune (i18n/*.yaml, ADR-0006) chacun ------------------------------------------------------------
constexpr const char *kTitre = "14 jours";
constexpr const char *kTitreCourt = "%d jours"; // le repli d'Open-Meteo ne donne que 7 jours : le titre dit la vérité
constexpr const char *kIndisponible = "Météo indisponible";

const char *t(const char *francais) { return visuel::texte_c(francais); }

// La mise en page, en unités de l'esquisse D2 (1024 x 600) : l'en-tête sur 52 unités, puis la frise de x 12 à 1012, de y 52 à 590.
constexpr float kFriseX0 = 12.0F;
constexpr float kFriseX1 = 1012.0F;
constexpr float kFriseY0 = 52.0F;
constexpr float kFriseY1 = 590.0F;

// Les formes des quatorze colonnes : environ 70 par jour (un fond, un cadre, 24 traits de nuages, une vingtaine de points de lumière,
// 12 bâtonnets et leur filet). Au-delà, le dessin reste juste mais incomplet (une forme qui ne trouve pas de place n'est pas posée).
constexpr int FORMES_MAX = 1600;

// ---- l'état de la page (en PSRAM, le temps de l'ouverture) ----------------------------------------------------------------------------

struct Etat {
    ContexteJours14 ctx;
    // ce qui a été lu à la dernière mise à jour
    heure::Fuseau fuseau{};
    char lieu[48] = {};
    std::int64_t maintenant_s = 0;
    std::int32_t latitude_e5 = 0;
    std::int32_t longitude_e5 = 0;
    std::uint32_t version = 0;   // version des prévisions dont les colonnes sont tirées
    bool sans_previsions = true; // les colonnes ont été composées sans prévisions
    bool perimee = false;        // prévisions périmées : les colonnes sont grisées, l'en-tête le dit
    char phrase_perimee[age_meteo::CAP_PHRASE] = {}; // de quand elles datent (ecran/age_meteo.hpp) ; vide : à jour
    std::uint32_t cle_fuseau = 0;                    // empreinte du fuseau : un autre fuseau, d'autres jours locaux
    std::int64_t jour_compose = 0; // le jour local de la composition : à minuit, « Auj. » passe au jour suivant
    // les colonnes et leur dessin
    visuel::VueMeteo
        vide; // colonnes_jours en demande une pour son repli ; jamais lue (la page ne montre que les prévisions)
    fr::ColonneJour jours[fr::COLONNES_JOURS_MAX];
    int nj = 0;
    bool aujourdhui = false;
    char nom[fr::COLONNES_JOURS_MAX][16] = {};
    int sommet_lumiere = fr::SOMMET_LUMIERE_MIN;
    fu::GeoJours geo;
    courbe_jours::Serie serie; // la courbe unique (ADR-0036) : la série des quatorze colonnes
    fu::TraceJours trace;
    fu::Forme formes[FORMES_MAX];
    int nb_formes = 0;
    fu::VoileCuit voile;
    fu::VoileCuit voile_courbe; // sous la courbe unique (ADR-0036) : une autre image, LVGL la pose après le rappel
    visuel::ThemePrincipal theme =
        visuel::kThemeCiel; // grisé quand les prévisions sont périmées (accueil::theme_grise)
    fr::PaletteFrises palette = fr::palette_de(visuel::kThemeCiel);
    // l'échelle : pixels par unité de l'esquisse, en largeur, en hauteur, le plus petit des deux (et en millièmes pour les frises)
    float sx = 1.0F;
    float sy = 1.0F;
    float u = 1.0F;
    int k_pm = 1000;
    dz::Police p12, p13, p14, p15, p16, p18, p19, p22;
    lv_obj_t *fond = nullptr;
    lv_obj_t *retour = nullptr;

    int X(float v) const { return static_cast<int>(std::lround(v * sx)); }
    int Y(float v) const { return static_cast<int>(std::lround(v * sy)); }
    int U(float v) const { return static_cast<int>(std::lround(v * u)); }
};

Etat *courant = nullptr; // la page montrée la plus récente (ui_jours14_mettre_a_jour)

Etat *etat_de(lv_event_t *evenement) { return static_cast<Etat *>(lv_event_get_user_data(evenement)); }

double degres(std::int32_t e5) { return static_cast<double>(e5) / 100000.0; }

void copier_donnees(Etat &E, const DonneesJours14 &d) {
    E.fuseau = d.fuseau != nullptr ? *d.fuseau : heure::fuseau_fixe(0);
    E.maintenant_s = d.maintenant_s;
    E.latitude_e5 = d.latitude_e5;
    E.longitude_e5 = d.longitude_e5;
    E.perimee = d.previsions != nullptr && d.previsions->perimee;
    E.phrase_perimee[0] = '\0';
    if (E.perimee) {
        age_meteo::phrase_perimee(E.phrase_perimee, sizeof E.phrase_perimee, d.previsions->recu_s, d.maintenant_s,
                                  E.fuseau, i18n::langue_courante());
    }
    std::snprintf(E.lieu, sizeof E.lieu, "%s", d.lieu != nullptr ? d.lieu : "");
}

std::int64_t jour_local(const Etat &E) {
    return E.maintenant_s > 0 ? heure::numero_jour_local(E.maintenant_s, E.fuseau) : 0;
}

// La boîte de la frise, en pixels de l'écran.
fu::Boite boite(const Etat &E) {
    const int x0 = E.X(kFriseX0);
    const int y0 = E.Y(kFriseY0);
    return {x0, y0, E.X(kFriseX1) - x0, E.Y(kFriseY1) - y0};
}

// Compose les colonnes et leurs formes. [[gnu::noinline]] : le calcul du soleil (durée du jour, sommet de la lumière) garde ses
// temporaires dans SA trame, rendue avant le repeint (tools/pile_statique.py mesure ce chemin).
[[gnu::noinline]] void composer(Etat &E, const DonneesJours14 &d) {
    const visuel::Previsions *p = d.previsions;
    E.version = p != nullptr ? p->version : 0;
    E.sans_previsions = p == nullptr;
    E.cle_fuseau = heure::cle_du_fuseau(E.fuseau);
    E.jour_compose = jour_local(E);
    E.theme = E.perimee ? accueil::theme_grise(visuel::kThemeCiel) : visuel::kThemeCiel;
    const fr::PaletteFrises &source = fr::palette_de(visuel::kThemeCiel);
    E.palette = E.perimee ? fr::palette_grisee(source, visuel::kThemeCiel.carte) : source;

    // La durée du jour d'aujourd'hui au lieu (la part de soleil de chaque jour, comme la frise de l'accueil) et le midi solaire (le haut
    // de l'échelle de la lumière). Sans heure sûre : ni l'un ni l'autre n'est calculé, la règle des frises prend le repli.
    int duree_min = -1;
    std::int64_t midi = E.maintenant_s > 0 ? E.maintenant_s / 86400 * 86400 + 43200 : 43200;
    const double lat = degres(E.latitude_e5);
    const double lon = degres(E.longitude_e5);
    if (E.maintenant_s > 0) {
        const heure::HeureLocale h = heure::en_heure_locale(E.maintenant_s, E.fuseau);
        const soleil::LeverCoucher lc = soleil::lever_coucher(lat, lon, h.an, h.mois, h.jour, h.decalage_s);
        if (lc.situation == soleil::Situation::Normal) {
            duree_min = static_cast<int>((lc.coucher_s - lc.lever_s) / 60);
            midi = (lc.lever_s + lc.coucher_s) / 2;
        }
    }
    E.nj = p != nullptr && p->nb_jours > 0
               ? fr::colonnes_jours(p, E.vide, E.maintenant_s, duree_min, E.jours, fr::COLONNES_JOURS_MAX)
               : 0;
    E.aujourdhui = fu::premier_est_aujourdhui(E.jours, E.nj, E.maintenant_s, E.fuseau);
    fu::nommer_jours(E.jours, E.nj, E.aujourdhui, E.fuseau, E.nom);
    E.sommet_lumiere = fr::sommet_lumiere(midi, lat, lon);

    // La courbe unique (ADR-0036) sur les jours que la série traverse, les deux courbes sur les suivants ; sans courbe, les deux
    // courbes partout, au pixel d'avant. Le lieu 0° N, 0° E est celui d'une zone pas encore choisie : pas de nuits.
    courbe_jours::preparer(E.serie, p, E.jours, E.nj, E.maintenant_s, E.latitude_e5 != 0 || E.longitude_e5 != 0,
                           E.latitude_e5, E.longitude_e5);
    E.geo = fu::geometrie_jours(boite(E), E.jours, E.nj, fu::RANGS_JOURS_PAGE, E.k_pm, &E.serie, &E.trace);
    fu::Formes fs{E.formes, 0, FORMES_MAX, false};
    fu::formes_jours(fs, E.geo, E.jours, E.aujourdhui, fu::RANGS_JOURS_PAGE, E.k_pm, E.sommet_lumiere, E.theme,
                     E.palette);
    E.nb_formes = fs.n;
    if (fs.plein) {
        LV_LOG_WARN("JOURS14 : plus de %d formes, les dernières ne sont pas dessinées", FORMES_MAX);
    }
}

// ---- le dessin -------------------------------------------------------------------------------------------------------------------------

void dessiner_entete(const dz::Pinceau &pc, const Etat &E) {
    char titre[40];
    if (E.nj > 0 && E.nj < fr::COLONNES_JOURS_MAX) {
        std::snprintf(titre, sizeof titre, t(kTitreCourt), E.nj);
    } else {
        std::snprintf(titre, sizeof titre, "%s", t(kTitre));
    }
    fu::EnTetePage e;
    e.sx = E.sx;
    e.sy = E.sy;
    e.u = E.u;
    e.texte = &E.p18;
    e.titre = &E.p22;
    e.accent = ciel72::kPalette.accent;
    e.couleur_titre = visuel::kThemeCiel.texte;
    e.couleur_lieu = visuel::kThemeCiel.texte_3;
    e.couleur_avertissement = visuel::kThemeCiel.avertissement;
    fu::dessiner_entete_page(pc, e, titre, E.lieu, E.maintenant_s, E.fuseau, E.phrase_perimee,
                             t(age_meteo::PHRASE_COURTE.data()));
}

fu::PolicesFrise polices(const Etat &E) {
    fu::PolicesFrise f;
    f.temp = &E.p19;
    f.petit = &E.p13;
    f.nom = &E.p15;
    f.max = &E.p19;
    f.min = &E.p16;
    f.unite = &E.p12;
    f.soleil = &E.p14;
    return f;
}

void dessiner_colonnes(const dz::Pinceau &pc, Etat &E) {
    fu::dessiner_formes(pc, E.formes, E.nb_formes);
    const fu::GeoJours &g = E.geo;
    // Le voile sous la courbe unique (ADR-0036), cuit dans son image.
    if (fu::a_courbe_unique(g)) {
        fu::voile_courbe_jours(pc, g, fu::RANGS_JOURS_PAGE, E.k_pm, E.theme, g.b.x, g.b.x + g.b.w,
                               std::max(2, fu::u(4, E.k_pm)), E.voile_courbe);
    }
    // La bande entre les maximales et les minimales (un dégradé de l'une à l'autre, 35 % puis 12 %), cuite dans son image.
    if (g.haut.n >= 2 && g.bas.n >= 2) {
        const int y0 = g.b.y + fu::u(fu::RANGS_JOURS_PAGE.t_haut, E.k_pm);
        const int y1 = g.b.y + g.b.h - fu::u(fu::RANGS_JOURS_PAGE.t_bas_depuis_bas, E.k_pm);
        const fu::DegradeGlobal d = {E.palette.courbe_max, E.palette.courbe_min, 89, 31, y0, y1};
        fu::voile_entre(pc, g.haut, g.bas, std::max(g.haut.p[0].x, g.bas.p[0].x),
                        std::min(g.haut.p[g.haut.n - 1].x, g.bas.p[g.bas.n - 1].x), std::max(2, fu::u(4, E.k_pm)), d,
                        E.voile);
    }
    bool dim[fr::COLONNES_JOURS_MAX] = {};
    for (int i = 0; i < g.n && i < fr::COLONNES_JOURS_MAX; ++i) {
        dim[i] = ecran::heure::jour_semaine_du_jour(E.jours[i].date_s, E.fuseau) == 0;
    }
    fu::dessiner_jours(pc, g, E.jours, E.aujourdhui, E.nom, fu::RANGS_JOURS_PAGE, E.k_pm, E.theme, E.palette,
                       polices(E), fu::Parties::Tout, dim);
}

void dessiner_page(lv_event_t *evenement) {
    Etat *E = etat_de(evenement);
    lv_layer_t *couche = lv_event_get_layer(evenement);
    const dz::Pinceau pc{couche, &E->theme};
    dessiner_entete(pc, *E);
    if (E->nj <= 0) {
        const fu::Boite b = boite(*E);
        dz::texte(pc, E->p22, t(kIndisponible), b.x, b.y + b.h / 2 - dz::hauteur_ligne(E->p22) / 2, b.w,
                  LV_TEXT_ALIGN_CENTER, visuel::kThemeCiel.texte_2);
        return;
    }
    dessiner_colonnes(pc, *E);
}

void sur_evenement_retour(lv_event_t *evenement) {
    Etat *E = etat_de(evenement);
    if (lv_event_get_code(evenement) == LV_EVENT_CLICKED && E->ctx.fermer != nullptr) {
        E->ctx.fermer();
    }
}

// La suppression de l'écran de la page (LV_EVENT_DELETE, envoyé AVANT celle de ses enfants) rend l'état et le voile. Les rappels des deux
// objets sont retirés d'abord : plus rien ne lira l'état pendant qu'ils partent.
void sur_suppression(lv_event_t *evenement) {
    Etat *E = etat_de(evenement);
    for (lv_obj_t *o : {E->fond, E->retour}) {
        if (o != nullptr) {
            lv_obj_remove_event_cb_with_user_data(o, nullptr, E);
        }
    }
    fu::rendre_voile(E->voile);
    fu::rendre_voile(E->voile_courbe);
    if (courant == E) {
        courant = nullptr;
    }
    E->~Etat();
    lv_free(E);
}

lv_obj_t *creer_zone(lv_obj_t *parent, int x, int y, int w, int h) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    return o;
}

bool preparer_polices(const ContexteJours14 &ctx, Etat &E) {
    const auto prendre = [&](float reference, dz::Police &p) {
        p.px = std::max(12, E.U(reference));
        p.f = ressources::police(ctx.ttf, ctx.ttf_taille, p.px);
        return p.f != nullptr;
    };
    return prendre(12.0F, E.p12) && prendre(13.0F, E.p13) && prendre(14.0F, E.p14) && prendre(15.0F, E.p15) &&
           prendre(16.0F, E.p16) && prendre(18.0F, E.p18) && prendre(19.0F, E.p19) && prendre(22.0F, E.p22);
}

} // namespace

} // namespace jours14

bool ui_jours14_creer(const ContexteJours14 &ctx, const DonneesJours14 &donnees) {
    using namespace jours14;
    if (ctx.racine == nullptr || ctx.ttf == nullptr || ctx.largeur <= 0 || ctx.hauteur <= 0) {
        return false;
    }
    void *memoire = lv_malloc(sizeof(Etat));
    if (memoire == nullptr) {
        return false;
    }
    Etat *E = new (memoire) Etat();
    E->ctx = ctx;
    E->sx = static_cast<float>(ctx.largeur) / 1024.0F;
    E->sy = static_cast<float>(ctx.hauteur) / 600.0F;
    E->u = std::min(E->sx, E->sy);
    E->k_pm = static_cast<int>(std::lround(E->u * 1000.0F));
    if (!preparer_polices(ctx, *E)) {
        E->~Etat();
        lv_free(E);
        return false;
    }
    copier_donnees(*E, donnees);
    composer(*E, donnees);

    lv_obj_t *racine = ctx.racine;
    lv_obj_remove_flag(racine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(racine,
                       LV_OBJ_FLAG_CLICKABLE); // pas d'appui long ici : la roue n'est pas rouverte par cette page
    lv_obj_set_style_bg_color(racine, lv_color_hex(ciel72::kPalette.fond_page), 0);
    lv_obj_set_style_bg_opa(racine, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(racine, sur_suppression, LV_EVENT_DELETE, E);

    E->fond = creer_zone(racine, 0, 0, ctx.largeur, ctx.hauteur);
    lv_obj_add_event_cb(E->fond, dessiner_page, LV_EVENT_DRAW_MAIN, E);

    // « ‹ Accueil » : la zone tactile fait au moins 64 pixels de haut, comme sur la page « 72 heures »
    E->retour = creer_zone(racine, 0, 0, E->X(190), std::max(64, E->Y(52)));
    lv_obj_add_flag(E->retour, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(E->retour, sur_evenement_retour, LV_EVENT_CLICKED, E);

    courant = E;
    return true;
}

void ui_jours14_mettre_a_jour(const DonneesJours14 &donnees) {
    using namespace jours14;
    Etat *E = courant;
    if (E == nullptr) {
        return;
    }
    const std::int64_t minute_avant = E->maintenant_s / 60;
    char lieu_avant[sizeof E->lieu];
    std::memcpy(lieu_avant, E->lieu, sizeof lieu_avant);
    const bool perimee_avant = E->perimee;
    char phrase_avant[sizeof E->phrase_perimee];
    std::memcpy(phrase_avant, E->phrase_perimee, sizeof phrase_avant);
    const bool lieu_change = donnees.latitude_e5 != E->latitude_e5 || donnees.longitude_e5 != E->longitude_e5;
    copier_donnees(*E, donnees);
    const std::uint32_t version = donnees.previsions != nullptr ? donnees.previsions->version : 0;
    const bool colonnes_changent = version != E->version || (donnees.previsions == nullptr) != E->sans_previsions ||
                                   heure::cle_du_fuseau(E->fuseau) != E->cle_fuseau ||
                                   jour_local(*E) != E->jour_compose || perimee_avant != E->perimee || lieu_change;
    if (colonnes_changent) {
        composer(*E, donnees);
        lv_obj_invalidate(E->fond);
        return;
    }
    if ((E->maintenant_s / 60) != minute_avant || std::strcmp(lieu_avant, E->lieu) != 0 ||
        std::strcmp(phrase_avant, E->phrase_perimee) != 0) {
        // seul l'en-tête change : les colonnes ne sont pas repeintes
        const lv_area_t entete = {0, 0, static_cast<int32_t>(E->ctx.largeur - 1),
                                  static_cast<int32_t>(E->Y(kFriseY0) - 1)};
        lv_obj_invalidate_area(E->fond, &entete);
    }
}

} // namespace ecran
