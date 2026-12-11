// La fenêtre d'un jour : voir ui_jour.h (ADR-0038). LVGL pur (rendu aussi sur le PC par tools/rendu/scenes/scene_jour.cpp).
//
// Comment c'est dessiné : le CIEL du jour (fond, étoiles, aube et crépuscule, courbe et disque du soleil, nappes de nuages) est le tampon
// RGB565 de la page « 72 heures » (visuel_ciel72_trame.hpp), calculé une fois par réponse à partir du jour composé par le noyau
// (visuel_jour.hpp) ; le passé d'aujourd'hui y est estompé. Tout le reste (en-tête, pluie, ce qui tombe sous le nuage, lever et coucher,
// températures, lumière, vent, heures, tuiles) est dessiné par-dessus avec les primitives de ui_meteo_dessin.h, les briques des frises
// (ui_frises.h) et celle du dessous du nuage (ui_sous_nuage.h, ADR-0037), dans le rappel
// LV_EVENT_DRAW_MAIN d'UN seul objet. Les positions sont celles de l'esquisse F1 (1024 x 600) ; elles suivent la taille de l'écran (largeur
// et hauteur), les formes rondes gardent leur forme (échelle du plus petit des deux).
#include "ui_jour.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>

#include "ecran/accueil.hpp"
#include "ecran/accueil_frises.hpp"
#include "ecran/courbe_jours.hpp"
#include "ecran/heure_lieu.hpp"
#include "ecran/i18n.hpp"
#include "ecran/visuel_ciel72.hpp"
#include "ecran/visuel_ciel72_trame.hpp"
#include "ecran/visuel_dates.hpp"
#include "ecran/visuel_echelles.hpp"
#include "ecran/visuel_frises.hpp"
#include "ecran/visuel_jour.hpp"
#include "ecran/visuel_textes.hpp"
#include "ecran/visuel_themes.hpp"
#include "ui_frises.h"
#include "ui_meteo_dessin.h"
#include "ui_ressources.h"
#include "ui_sous_nuage.h"

namespace dz = ecran::dessin;
namespace cl = ecran::ciel72;
namespace fu = ecran::frises_ui;
namespace jr = ecran::jour;

namespace ecran {

namespace {

// ---- textes : une clé de la table commune (i18n/*.yaml, ADR-0006) chacun ------------------------------------------------------------
constexpr const char *kAujourdhui = "Aujourd'hui";
constexpr const char *kLes14Jours =
    "Les %d jours \xE2\x80\xBA"; // « › » : dans Roboto Bold (vérifié par verifier_glyphes.py)
constexpr const char *kIndisponible = "Météo indisponible";
constexpr const char *kPerimee = "Données périmées";
constexpr const char *kNuagesHauts = "ciel|nuages hauts";
constexpr const char *kNuagesMoyens = "ciel|moyens";
constexpr const char *kNuagesBas = "ciel|bas";
constexpr const char *kNuages = "nuages";
constexpr const char *kHeureParHeure = "prévision heure par heure";
constexpr const char *kParPas = "prévision par %d h (la source ne donne pas plus fin)";
constexpr const char *kHeureParHeureJusqua = "prévision heure par heure jusqu'à %s, puis par %d h";
constexpr const char *kParPasJusqua = "prévision par %d h jusqu'à %s, puis par %d h";
constexpr const char *kSansDetail = "pas de détail heure par heure";
constexpr const char *kHeuresDeSoleil = "%s h de soleil";
constexpr const char *kDeSoleil = "de soleil";
constexpr const char *kDeSoleilUv = "de soleil \xC2\xB7 UV %d";
constexpr const char *kSec = "sec";
constexpr const char *kPasDePluie = "pas de pluie";
constexpr const char *kMoinsDUnDemi = "moins de 0,5 mm";
constexpr const char *kConnueParPas = "connue par %d h";
constexpr const char *kHeuresDePluie = "%d h de pluie";
constexpr const char *kCumulDuJour = "cumul du jour";
constexpr const char *kVentLePlusFort = "vent le plus fort";
constexpr const char *kRafales = "raf. %d";
constexpr const char *kA = "à %s";
constexpr const char *kMinMax = "min \xC2\xB7 max";

const char *t(const char *francais) { return visuel::texte_c(francais); }

constexpr const char *DEGRE = "\xC2\xB0";     // °
constexpr const char *POINT = " \xC2\xB7 ";   // « · »
constexpr const char *TIRET = "\xE2\x80\x94"; // « — » : une valeur inconnue

// La mise en page, en unités de l'esquisse F1 (1024 x 600).
constexpr float kCarteX0 = 28.0F, kCarteY0 = 20.0F, kCarteX1 = 996.0F, kCarteY1 = 580.0F, kRayonCarte = 20.0F;
constexpr float kCielX0 = 46.0F, kCielX1 = 978.0F, kCielHaut = 96.0F, kHorizon = 282.0F, kCielBas = 494.0F;
constexpr float kRayonCiel = 14.0F;
constexpr float kHautSoleil = 130.0F; // hauteur de la parabole du soleil
constexpr float kCentresNappes[3] = {24.0F, 58.0F, 102.0F};
constexpr float kEpaisseursNappes[3] = {22.0F, 30.0F, 44.0F};
constexpr float kBasNappes = 124.0F;   // sous la nappe basse : le haut du voile de la pluie
constexpr float kHautSignes = 132.0F;  // ce qui tombe : de sous la nappe basse…
constexpr float kBasSignes = 26.0F;    // … jusqu'à 26 au-dessus de l'horizon (les barres de pluie dessous) ;
constexpr float kHautBrume = 26.0F;    // le brouillard, posé sur l'horizon
constexpr float kTailleSignes = 1.25F; // la taille des gouttes et des flocons (l'esquisse : `k: 1.25`)
constexpr float kHautPluie = 24.0F;    // une barre de pluie à 32 mm/h, posée sur l'horizon
constexpr float kTempHaut = 40.0F;     // la courbe des températures, sous l'horizon : son haut…
constexpr float kTempBas = 84.0F;      // … et son bas
constexpr float kSoleilTexte = 104.0F; // « 1,4 h de soleil »
constexpr float kLumiereBase = 140.0F; // la ligne de base de l'aire de la lumière
constexpr float kLumiereHaut = 40.0F;  // sa hauteur, au haut de l'échelle
constexpr float kVent = 166.0F;        // la rangée du vent
constexpr float kHeures = 190.0F;      // l'axe des heures
constexpr float kTuileHaut = 506.0F, kTuileH = 58.0F, kTuileW = 224.0F, kTuilePas = 236.0F, kRayonTuile = 12.0F;
constexpr int kOpaciteSol = 230;            // le sol sous le ciel (sur 255), comme la page « 72 heures »
constexpr int kEstompePm = 450;             // le passé d'aujourd'hui, mêlé au sol pour 450 ‰
constexpr std::uint8_t kOpaVoilePluie = 56; // en bas du voile (il part de 0 sous la nappe basse)

// ---- l'état de la fenêtre -------------------------------------------------------------------------------------------------------

struct Etat {
    ContexteJour ctx;
    visuel::Previsions travail; // les heures du jour, posées pour le composeur du ciel (≈ 9 Ko : PSRAM)
    jr::Jour jour;
    courbe_jours::Courbe courbe; // la courbe des températures, en pixels (4 Ko)
    heure::Fuseau fuseau{};
    char lieu[48] = {};
    std::int64_t maintenant_s = 0;
    std::int64_t date_s = 0;
    std::int32_t latitude_e5 = 0;
    std::int32_t longitude_e5 = 0;
    std::uint32_t version = 0;
    bool sans_previsions = true;
    std::uint32_t cle_fuseau = 0;
    bool perimee = false;
    int nb_jours_source = 0; // le nombre de jours de la page « 14 jours » (7 au repli d'Open-Meteo)
    int x_estompe = -1;      // l'abscisse (dans le ciel) jusqu'où le tampon est estompé ; -1 : pas estompé
    float sx = 1.0F;
    float sy = 1.0F;
    float u = 1.0F;
    int cx0 = 0, cy0 = 0, cx1 = 0, cy1 = 0;               // la carte
    int x0 = 0, x1 = 0, y_haut = 0, y_hor = 0, y_bas = 0; // le ciel
    dz::Police p14, p15, p18, p20, p24;
    lv_draw_buf_t *image = nullptr;
    lv_obj_t *fond = nullptr;
    lv_obj_t *bouton = nullptr;
    lv_obj_t *croix = nullptr;

    int X(float v) const { return static_cast<int>(std::lround(v * sx)); }
    int Y(float v) const { return static_cast<int>(std::lround(v * sy)); }
    int U(float v) const { return static_cast<int>(std::lround(v * u)); }
    int largeur_ciel() const { return x1 - x0; }
    int hauteur_ciel() const { return y_hor - y_haut; }
    int hauteur_image() const { return std::min(y_bas - y_haut, cl::TRAME_H_MAX); }
};

Etat *courant = nullptr; // la fenêtre montrée (ui_jour_mettre_a_jour)

Etat *etat_de(lv_event_t *evenement) { return static_cast<Etat *>(lv_event_get_user_data(evenement)); }

// ---- géométrie ------------------------------------------------------------------------------------------------------------------

// Abscisse d'un instant du jour : de la gauche (minuit) à la droite (minuit suivant) du ciel.
int abscisse(const Etat &E, std::int64_t instant_s) {
    return E.x0 + jr::position_pm(E.jour, instant_s) * E.largeur_ciel() / 1000;
}

std::int64_t debut_heure(const Etat &E, int i) { return E.jour.debut_s + static_cast<std::int64_t>(i) * 3600; }

int y_temp(const Etat &E, int temp_dix) {
    const int h = jr::hauteur_temp_pm(E.jour, temp_dix);
    const int bas = E.y_hor + E.Y(kTempBas);
    const int haut = E.y_hor + E.Y(kTempHaut);
    return bas - (h < 0 ? 0 : h) * (bas - haut) / 1000;
}

cl::Trame trame_de(const Etat &E) {
    cl::Trame t;
    t.largeur = E.largeur_ciel();
    t.hauteur = E.hauteur_image();
    t.hauteur_ciel = E.hauteur_ciel();
    t.prolongement_haut_256 = cl::PROLONGEMENT_HAUT_256;
    t.prolongement_bas_256 = cl::PROLONGEMENT_BAS_256;
    t.echelle_pm = static_cast<int>(std::lround(E.u * 1000.0F));
    t.h_soleil = E.Y(kHautSoleil);
    t.rayon_disque = std::max(2, E.U(10));
    t.epaisseur_courbe_16 = std::max(16, static_cast<int>(std::lround(3.4F * E.u * 16.0F)));
    for (int k = 0; k < cl::NB_ETAGES; ++k) {
        t.centre_nappe[k] = E.Y(kCentresNappes[k]);
        t.epaisseur_nappe[k] = E.Y(kEpaisseursNappes[k]);
    }
    return t;
}

// ---- le jour : composition, courbe, tampon du ciel -----------------------------------------------------------------------------

// L'abscisse (dans le ciel, depuis son bord gauche) jusqu'où estomper : le présent d'aujourd'hui ; -1 un autre jour.
int x_estompe_de(const Etat &E) {
    if (!E.jour.aujourdhui || E.maintenant_s <= 0) {
        return -1;
    }
    return abscisse(E, E.maintenant_s) - E.x0;
}

// Recompose le jour sur place. Ni `E.jour = Jour{}` ni `E.courbe = Courbe{}` : chacun poserait un temporaire de 2 à 4 Ko sur la pile de
// la tâche LVGL (tools/pile_statique.py) ; jour::composer remet lui-même à zéro ce qu'un jour absent laisserait, construire_courbe aussi.
void composer_jour(Etat &E, const DonneesJour &d) {
    E.courbe.n = 0;
    E.version = d.previsions != nullptr ? d.previsions->version : 0;
    E.sans_previsions = d.previsions == nullptr;
    E.nb_jours_source = d.previsions != nullptr ? d.previsions->nb_jours : 0;
    jr::Entrees e;
    e.previsions = d.previsions;
    e.fuseau = &E.fuseau;
    e.latitude_e5 = d.latitude_e5;
    e.longitude_e5 = d.longitude_e5;
    e.jour = d.previsions != nullptr ? jr::indice_du_jour(*d.previsions, E.date_s) : -1;
    e.maintenant_s = d.maintenant_s;
    jr::composer(e, E.travail, E.jour);
    if (E.jour.indice < 0) {
        return;
    }
    // la courbe des températures : un point au début de chaque heure connue, et celui du minuit suivant
    accueil::Pt pts[jr::HEURES_MAX + 1];
    int n = 0;
    for (int i = 0; i < E.jour.nb; ++i) {
        if (visuel::connu(E.jour.ciel.h[i].temp_dix)) {
            pts[n++] = {abscisse(E, debut_heure(E, i)), y_temp(E, E.jour.ciel.h[i].temp_dix)};
        }
    }
    if (visuel::connu(E.jour.temp_fin_dix) && E.jour.nb > 0 && visuel::connu(E.jour.ciel.h[E.jour.nb - 1].temp_dix)) {
        pts[n++] = {E.x1, y_temp(E, E.jour.temp_fin_dix)};
    }
    accueil::construire_courbe(E.courbe, pts, n);
}

// Recalcule le tampon du ciel, puis estompe le passé d'aujourd'hui. Sans heures ou sans mémoire : pas d'image (« Météo indisponible »).
void construire_image(Etat &E) {
    if (E.image != nullptr) {
        lv_draw_buf_destroy(E.image);
        E.image = nullptr;
    }
    E.x_estompe = -1;
    if (E.jour.indice < 0 || E.jour.ciel.nb <= 0 || E.largeur_ciel() <= 0 || E.hauteur_ciel() <= 0) {
        return;
    }
    E.image = lv_draw_buf_create(static_cast<std::uint32_t>(E.largeur_ciel()),
                                 static_cast<std::uint32_t>(E.hauteur_image()), LV_COLOR_FORMAT_RGB565, LV_STRIDE_AUTO);
    if (E.image == nullptr) {
        return;
    }
    // le ciel s'estompe vers le sol tel qu'il est dessiné (même règle que la page « 72 heures », ui_ciel72.cpp)
    cl::Palette pal = cl::kPalette;
    pal.sol = visuel::en_hex(visuel::melanger(visuel::depuis_hex(cl::kPalette.fond_page),
                                              visuel::depuis_hex(cl::kPalette.sol), kOpaciteSol * 1000 / 255)) &
              0xF8FCF8U;
    auto *px = reinterpret_cast<std::uint16_t *>(E.image->data);
    const int pas = static_cast<int>(E.image->header.stride / sizeof(std::uint16_t));
    cl::dessiner(E.jour.ciel, trame_de(E), px, pas, pal);
    E.x_estompe = x_estompe_de(E);
    if (E.x_estompe > 0) {
        jr::estomper_rgb565(px, pas, E.largeur_ciel(), E.hauteur_image(), E.x_estompe, pal.sol, kEstompePm);
    }
}

void copier_donnees(Etat &E, const DonneesJour &d) {
    E.fuseau = d.fuseau != nullptr ? *d.fuseau : heure::fuseau_fixe(0);
    E.cle_fuseau = heure::cle_du_fuseau(E.fuseau);
    E.latitude_e5 = d.latitude_e5;
    E.longitude_e5 = d.longitude_e5;
    E.maintenant_s = d.maintenant_s;
    E.date_s = d.date_s;
    E.perimee = d.previsions != nullptr && d.previsions->perimee;
    std::snprintf(E.lieu, sizeof E.lieu, "%s", d.lieu != nullptr ? d.lieu : "");
}

// ---- petites briques de dessin --------------------------------------------------------------------------------------------------

enum Ancre { GAUCHE, CENTRE, DROITE };

// Un texte d'une ligne centré verticalement sur `yc`, ancré à `x`. La boîte est large : le texte ne passe jamais à la ligne.
void txt(const dz::Pinceau &pc, const dz::Police &p, const char *s, int x, int yc, Ancre a, std::uint32_t rgb,
         std::uint8_t opa = LV_OPA_COVER) {
    if (s == nullptr || s[0] == '\0') {
        return;
    }
    constexpr int w = 720;
    const int bx = a == GAUCHE ? x : (a == CENTRE ? x - w / 2 : x - w);
    const lv_text_align_t al =
        a == GAUCHE ? LV_TEXT_ALIGN_LEFT : (a == CENTRE ? LV_TEXT_ALIGN_CENTER : LV_TEXT_ALIGN_RIGHT);
    dz::texte(pc, p, s, bx, yc - dz::hauteur_ligne(p) / 2, w, al, rgb, opa);
}

// Le même texte avec un liseré sombre (quatre copies décalées d'`ep` pixels) : lisible sur le ciel clair comme sur les nuages.
void txt_halo(const dz::Pinceau &pc, const dz::Police &p, const char *s, int x, int yc, Ancre a, std::uint32_t rgb,
              int ep) {
    if (s == nullptr || s[0] == '\0') {
        return;
    }
    const std::uint32_t halo = cl::kPalette.halo;
    txt(pc, p, s, x - ep, yc - ep, a, halo, 230);
    txt(pc, p, s, x + ep, yc - ep, a, halo, 230);
    txt(pc, p, s, x - ep, yc + ep, a, halo, 230);
    txt(pc, p, s, x + ep, yc + ep, a, halo, 230);
    txt(pc, p, s, x, yc, a, rgb);
}

// La goutte de la tuile de la pluie : un disque et une pointe (la forme de la goutte de l'accueil B).
void goutte(const dz::Pinceau &pc, int cx, int cy, int s, std::uint32_t rgb) {
    const int r = s * 85 / 240;
    const int c_y = cy - s * 13 / 24 + s * 162 / 240;
    dz::disque(pc, cx, c_y, r, rgb);
    dz::triangle(pc, cx, cy - s * 13 / 24 + s * 15 / 240, cx + r, c_y - r / 4, cx - r, c_y - r / 4, rgb);
}

// « 1,4 » : des minutes en heures, au dixième (virgule de la langue ; « 7 », pas « 7,0 »).
void heures_de(int minutes, char *sortie, std::size_t n) {
    const char sep = i18n::langue_courante() == i18n::Langue::En ? '.' : ',';
    cl::formater_mm_h(minutes * 100 / 60, sep, sortie,
                      n); // le même format au dixième que les mm/h de la page « 72 heures »
}

// L'étiquette de l'heure locale de l'heure `i` du jour (« 14h », « 14:00 »).
void etiquette_heure(const Etat &E, int i, char *sortie, std::size_t n) {
    heure::HeureLocale hl;
    hl.heure = E.jour.ciel.h[i].heure;
    hl.minute = E.jour.ciel.h[i].minute;
    heure::formater_etiquette_heure(hl, i18n::langue_courante() == i18n::Langue::Fr, sortie, n);
}

// « Samedi 12 décembre » : la date longue de la langue, sans l'année, avec une majuscule.
void date_du_jour(const Etat &E, char *sortie, std::size_t n) {
    heure::HeureLocale hl;
    hl.an = E.jour.an;
    hl.mois = E.jour.mois;
    hl.jour = E.jour.jour_mois;
    hl.jour_semaine = E.jour.jour_semaine;
    visuel::formater_date(i18n::langue_courante(), hl, sortie, n, false, false);
    if (sortie[0] >= 'a' && sortie[0] <= 'z') {
        sortie[0] = static_cast<char>(sortie[0] - 'a' + 'A');
    }
}

// ---- le dessin de la fenêtre --------------------------------------------------------------------------------------------------

// L'en-tête : le jour et le lieu à gauche, « Les 14 jours › » et la croix à droite.
void dessiner_entete(const dz::Pinceau &pc, const Etat &E) {
    const visuel::ThemePrincipal &th = *pc.theme;
    char date[64] = {};
    char titre[96] = {};
    if (E.jour.indice >= 0) {
        date_du_jour(E, date, sizeof date);
        if (E.jour.aujourdhui) {
            std::snprintf(titre, sizeof titre, "%s%s%s", t(kAujourdhui), POINT, date);
        } else {
            std::snprintf(titre, sizeof titre, "%s", date);
        }
    }
    txt(pc, E.p24, titre, E.cx0 + E.X(26), E.cy0 + E.Y(30), GAUCHE, th.texte);
    txt(pc, E.p14, E.lieu, E.cx0 + E.X(26), E.cy0 + E.Y(55), GAUCHE, th.texte_3);
    // « Les 14 jours › » : une pilule verte
    const int bx = E.cx1 - E.X(252);
    const int by = E.cy0 + E.Y(14);
    const int bw = E.X(170);
    const int bh = E.Y(38);
    dz::rect(pc, bx, by, bw, bh, bh / 2, cl::kPalette.accent);
    char bouton[48];
    std::snprintf(bouton, sizeof bouton, t(kLes14Jours), E.nb_jours_source > 0 ? E.nb_jours_source : 14);
    txt(pc, E.p18, bouton, bx + bw / 2, by + bh / 2, CENTRE, th.texte_sur_couleur);
    // la croix
    const int xc = E.cx1 - E.X(42);
    const int yc = E.cy0 + E.Y(33);
    dz::disque(pc, xc, yc, E.U(19), cl::kPalette.blanc, 26);
    const int b = E.U(7);
    dz::trait(pc, xc - b, yc - b, xc + b, yc + b, std::max(2, E.U(2.6F)), cl::kPalette.blanc);
    dz::trait(pc, xc - b, yc + b, xc + b, yc - b, std::max(2, E.U(2.6F)), cl::kPalette.blanc);
}

// Le tampon du ciel (et de la teinte qui descend sous l'horizon), les coins arrondis.
void poser_ciel(const dz::Pinceau &pc, const Etat &E) {
    if (E.image == nullptr) {
        return;
    }
    lv_draw_image_dsc_t d;
    lv_draw_image_dsc_init(&d);
    d.src = E.image;
    d.clip_radius = E.U(kRayonCiel);
    d.image_area = {E.x0, E.y_haut, E.x1 - 1, E.y_bas - 1}; // le rayon se mesure sur le ciel entier
    const lv_area_t zone = {E.x0, E.y_haut, E.x1 - 1, E.y_haut + E.hauteur_image() - 1};
    if (dz::hors_zone(pc, zone.x1, zone.y1, zone.x2, zone.y2, 0)) {
        return;
    }
    lv_draw_image(pc.couche, &d, &zone);
}

// Le grain de la source, en haut à gauche du ciel : en jaune dès que le jour n'est pas connu heure par heure.
void dessiner_grain(const dz::Pinceau &pc, const Etat &E) {
    const jr::Jour &j = E.jour;
    char texte[128] = {};
    char hh[12] = {};
    switch (jr::texte_grain(j)) {
    case jr::TexteGrain::HeureParHeure:
        std::snprintf(texte, sizeof texte, "%s", t(kHeureParHeure));
        break;
    case jr::TexteGrain::ParPas:
        std::snprintf(texte, sizeof texte, t(kParPas), j.grain_max);
        break;
    case jr::TexteGrain::Mele:
        etiquette_heure(E, j.heure_grain >= 0 ? j.heure_grain : 0, hh, sizeof hh);
        if (j.grain_min == 1) {
            std::snprintf(texte, sizeof texte, t(kHeureParHeureJusqua), hh, j.grain_max);
        } else {
            std::snprintf(texte, sizeof texte, t(kParPasJusqua), j.grain_min, hh, j.grain_max);
        }
        break;
    case jr::TexteGrain::Aucun:
        std::snprintf(texte, sizeof texte, "%s", t(kSansDetail));
        break;
    }
    // en jaune dès que le jour n'est pas connu heure par heure d'un bout à l'autre (pas plus fin, mêlé, ou aucune heure)
    const std::uint32_t couleur =
        jr::texte_grain(j) == jr::TexteGrain::HeureParHeure ? pc.theme->texte_2 : pc.theme->avertissement;
    txt_halo(pc, E.p14, texte, E.x0 + E.X(10), E.y_haut + E.Y(18), GAUCHE, couleur, std::max(1, E.U(1.4F)));
}

// La pluie : une barre par pas de la source (une heure au grain horaire, 3 ou 6 heures au-delà), posée sur l'horizon et qui monte avec
// l'intensité (échelle de l'accueil), sous un voile de sa couleur qui se fonce de la nappe basse jusqu'à l'horizon.
void dessiner_pluie(const dz::Pinceau &pc, const Etat &E) {
    const jr::Jour &j = E.jour;
    const int pleine = E.Y(kHautPluie);
    const int ecart = std::max(1, E.U(1.5F));
    for (int k = 0; k < j.nb_blocs; ++k) {
        const jr::Bloc &b = j.blocs[k];
        if (!visuel::pluie_visible(b.pluie_cent)) {
            continue;
        }
        const int xa = abscisse(E, debut_heure(E, b.debut)) + ecart;
        const int xb = abscisse(E, debut_heure(E, b.fin)) - ecart;
        if (xb <= xa) {
            continue;
        }
        const std::uint32_t couleur = visuel::couleur_pluie(*pc.theme, b.pluie_cent);
        const int haut_voile = E.y_haut + E.Y(kBasNappes);
        dz::rect_degrade_v(pc, xa, haut_voile, xb - xa, E.y_hor - haut_voile, couleur, 0, couleur, kOpaVoilePluie);
        const int h = visuel::hauteur_pluie_px(b.pluie_cent, pleine);
        dz::rect(pc, xa, E.y_hor - h, xb - xa, h, std::min(E.U(2), (xb - xa) / 2), couleur);
    }
}

// Ce qui tombe sous le nuage (la brique commune, ADR-0037) : pluie, bruine, neige et grêle entre la nappe basse et les barres de pluie,
// le brouillard posé sur l'horizon, tranche par tranche (un pas de la source, ou un quart d'heure d'AROME-PI) ; l'éclair une fois par pas.
// La graine du semis est l'instant de la tranche : la même tranche se repeint à l'identique.
void dessiner_sous_nuage(const dz::Pinceau &pc, const Etat &E) {
    const jr::Jour &j = E.jour;
    const int y_signes = E.y_haut + E.Y(kHautSignes);
    const int y_brume = E.y_hor - E.Y(kHautBrume);
    const int h_signes = E.y_hor - E.Y(kBasSignes) - y_signes;
    const int k_pm = static_cast<int>(std::lround(kTailleSignes * E.u * 1000.0F));
    for (int k = 0; k < j.nb_tranches; ++k) {
        const jr::Tranche &tr = j.tranches[k];
        const std::int64_t debut = j.debut_s + static_cast<std::int64_t>(tr.debut_min) * 60;
        const int xa = abscisse(E, debut);
        const int xb = abscisse(E, j.debut_s + static_cast<std::int64_t>(tr.fin_min) * 60);
        const auto graine = static_cast<std::uint32_t>(debut / 60);
        sous_nuage::Signe tombe = tr.signe;
        tombe.brouillard = 0;
        sous_nuage_ui::dessiner(pc, tombe, xa, y_signes, xb - xa, h_signes, k_pm, graine);
        sous_nuage::Signe brume;
        brume.brouillard = tr.signe.brouillard;
        sous_nuage_ui::dessiner(pc, brume, xa, y_brume, xb - xa, E.y_hor - y_brume, k_pm, graine);
    }
    for (int k = 0; k < j.nb_blocs; ++k) {
        const jr::Bloc &b = j.blocs[k];
        if (!b.signe.orage) {
            continue;
        }
        sous_nuage::Signe eclair;
        eclair.orage = true;
        const int xa = abscisse(E, debut_heure(E, b.debut));
        sous_nuage_ui::dessiner(pc, eclair, xa, y_signes, abscisse(E, debut_heure(E, b.fin)) - xa, h_signes, k_pm, 0);
    }
}

// Les étages de nuages nommés, l'horizon, le lever et le coucher du soleil.
void dessiner_reperes(const dz::Pinceau &pc, const Etat &E) {
    const visuel::ThemePrincipal &th = *pc.theme;
    const cl::Ciel &c = E.jour.ciel;
    const char *noms[3] = {t(kNuagesHauts), t(kNuagesMoyens), t(kNuagesBas)};
    for (int k = 0; k < cl::NB_ETAGES; ++k) {
        if (c.nuages_connus) {
            txt_halo(pc, E.p14, noms[k], E.x1 - E.X(10), E.y_haut + E.Y(kCentresNappes[k]), DROITE, th.texte,
                     std::max(1, E.U(1.4F)));
        }
    }
    // pas d'étage, mais la couverture totale : UNE couche, nommée « nuages » tout court (ADR-0033, point 12)
    if (!c.nuages_connus && c.couche_connue) {
        txt_halo(pc, E.p14, t(kNuages), E.x1 - E.X(10), E.y_haut + E.Y(kCentresNappes[cl::MOYEN]), DROITE, th.texte,
                 std::max(1, E.U(1.4F)));
    }
    dz::trait(pc, E.x0, E.y_hor, E.x1, E.y_hor, std::max(1, E.U(1.5F)), cl::kPalette.soleil_or, 140, false);
    if (c.nb_jours <= 0 || c.jours[0].soleil.situation != soleil::Situation::Normal) {
        return;
    }
    const bool francais = i18n::langue_courante() == i18n::Langue::Fr;
    for (int ev = 0; ev < 2; ++ev) {
        const std::int64_t instant = ev == 0 ? c.jours[0].soleil.lever_s : c.jours[0].soleil.coucher_s;
        if (instant < E.jour.debut_s || instant > E.jour.fin_s) {
            continue;
        }
        const int x = abscisse(E, instant);
        dz::disque(pc, x, E.y_hor, std::max(2, E.U(5)), cl::kPalette.soleil_or);
        char texte[16] = {};
        const heure::HeureLocale hl = heure::en_heure_locale(instant, E.fuseau);
        if (francais) {
            heure::formater_heure(hl, texte, sizeof texte); // « 8 h 53 », comme l'esquisse
        } else {
            heure::formater_hhmm(hl, texte, sizeof texte);
        }
        // le lever écrit son heure à gauche du point, le coucher à droite ; au bord du ciel l'heure passe de l'autre côté
        const int y = E.y_hor - E.Y(12);
        const int l = dz::largeur_texte(E.p15, texte);
        bool a_droite = ev == 1;
        if (a_droite && x + E.U(8) + l > E.x1 - E.U(4)) {
            a_droite = false;
        } else if (!a_droite && x - E.U(8) - l < E.x0 + E.U(4)) {
            a_droite = true;
        }
        txt_halo(pc, E.p15, texte, a_droite ? x + E.U(8) : x - E.U(8), y, a_droite ? GAUCHE : DROITE,
                 cl::kPalette.soleil_or, std::max(1, E.U(1.4F)));
    }
}

// La courbe des températures, tracée seulement entre des heures connues qui se suivent, et sa valeur toutes les trois heures (3 h à 21 h).
void dessiner_temperatures(const dz::Pinceau &pc, const Etat &E) {
    const jr::Jour &j = E.jour;
    if (E.courbe.n < 2) {
        return;
    }
    const int epaisseur = std::max(2, E.U(3.0F));
    const int pas = std::max(3, E.U(6));
    int i = 0;
    while (i < j.nb) {
        if (!visuel::connu(j.ciel.h[i].temp_dix)) {
            ++i;
            continue;
        }
        int k = i;
        while (k + 1 < j.nb && visuel::connu(j.ciel.h[k + 1].temp_dix)) {
            ++k;
        }
        const int xa = abscisse(E, debut_heure(E, i));
        const int xb = k + 1 == j.nb && visuel::connu(j.temp_fin_dix) ? E.x1 : abscisse(E, debut_heure(E, k));
        if (xb > xa) {
            fu::trace_courbe(pc, E.courbe, cl::kPalette.courbe, epaisseur, pas, fu::SANS_ANCRE, xa, xb);
        }
        i = k + 1;
    }
    for (int h = 0; h < j.nb; ++h) {
        const cl::HeureCiel &hc = j.ciel.h[h];
        if (!visuel::connu(hc.temp_dix) || hc.minute != 0 || hc.heure % 3 != 0 || hc.heure == 0) {
            continue;
        }
        char nombre[12] = {};
        visuel::formater_temperature(hc.temp_dix, nombre, sizeof nombre);
        char texte[16];
        std::snprintf(texte, sizeof texte, "%s%s", nombre, DEGRE);
        txt(pc, E.p18, texte, abscisse(E, debut_heure(E, h)), y_temp(E, hc.temp_dix) - E.Y(17), CENTRE,
            cl::kPalette.courbe);
    }
}

// La lumière : l'aire dorée de ce qui arrive (moyenne de chaque heure, posée en son milieu) et, en pointillé pâle, ce qu'un ciel clair
// donnerait ; les heures de soleil du jour au-dessus.
void dessiner_lumiere(const dz::Pinceau &pc, const Etat &E) {
    const jr::Jour &j = E.jour;
    const visuel::ThemePrincipal &th = *pc.theme;
    const int base = E.y_hor + E.Y(kLumiereBase);
    const int haut = E.Y(kLumiereHaut);
    const auto y_de = [&](int wm2) {
        const int w = std::max(0, std::min(wm2, j.haut_lumiere_wm2));
        return base - w * haut / std::max(1, j.haut_lumiere_wm2);
    };
    const auto x_milieu = [&](int i) { return abscisse(E, debut_heure(E, i) + 1800); };
    // ce qu'un ciel clair donnerait : des points pâles le long de la ligne
    const int r = std::max(1, E.U(1.1F));
    const float pas_points = 6.0F * E.u;
    for (int i = 0; i + 1 < j.nb; ++i) {
        if (j.clair_wm2[i] <= 0 && j.clair_wm2[i + 1] <= 0) {
            continue;
        }
        const float xa = static_cast<float>(x_milieu(i));
        const float xb = static_cast<float>(x_milieu(i + 1));
        const float ya = static_cast<float>(y_de(j.clair_wm2[i]));
        const float yb = static_cast<float>(y_de(j.clair_wm2[i + 1]));
        const int n = std::max(1, static_cast<int>(std::lround(std::hypot(xb - xa, yb - ya) / pas_points)));
        for (int k = 0; k < n; ++k) {
            const float s = static_cast<float>(k) / static_cast<float>(n);
            dz::disque(pc, static_cast<int>(std::lround(xa + (xb - xa) * s)),
                       static_cast<int>(std::lround(ya + (yb - ya) * s)), r, th.texte_3, 150);
        }
    }
    // ce qui arrive : une aire dorée par bandes étroites (le dégradé est global : de l'or plein en haut à l'or pâle sur la base)
    const fu::DegradeGlobal deg = {cl::kPalette.soleil_or, cl::kPalette.soleil_or, 217, 64, base - haut, base};
    const int bande = std::max(2, E.U(3));
    for (int i = 0; i + 1 < j.nb; ++i) {
        const int wa = j.ciel.h[i].lumiere_wm2;
        const int wb = j.ciel.h[i + 1].lumiere_wm2;
        if (wa < 0 || wb < 0) {
            continue;
        }
        const int xa = x_milieu(i);
        const int xb = x_milieu(i + 1);
        for (int x = xa; x < xb; x += bande) {
            const int w = std::min(bande, xb - x);
            const int y = y_de(wa + (wb - wa) * (x + w / 2 - xa) / std::max(1, xb - xa));
            if (y >= base) {
                continue;
            }
            std::uint32_t c0 = 0;
            std::uint32_t c1 = 0;
            std::uint8_t a0 = 0;
            std::uint8_t a1 = 0;
            deg.en(y, &c0, &a0);
            deg.en(base, &c1, &a1);
            dz::rect_degrade_v(pc, x, y, w, base - y, c0, a0, c1, a1);
        }
        dz::trait(pc, xa, y_de(wa), xb, y_de(wb), std::max(1, E.U(1.8F)), cl::kPalette.soleil_or);
    }
    // la base, et les heures de soleil du jour
    dz::trait(pc, E.x0 + E.U(8), base, E.x1 - E.U(8), base, std::max(1, E.U(1.2F)), th.creux, 255, false);
    if (j.tuiles.soleil_min >= 0) {
        char nombre[12] = {};
        heures_de(j.tuiles.soleil_min, nombre, sizeof nombre);
        char texte[48];
        std::snprintf(texte, sizeof texte, t(kHeuresDeSoleil), nombre);
        txt(pc, E.p15, texte, E.x0 + E.X(10), E.y_hor + E.Y(kSoleilTexte), GAUCHE, cl::kPalette.soleil_or);
    }
}

// Le vent toutes les trois heures (l'heure du milieu de chaque tranche : 1 h, 4 h… posée en son milieu), puis l'axe des heures.
void dessiner_vent_et_heures(const dz::Pinceau &pc, const Etat &E) {
    const visuel::ThemePrincipal &th = *pc.theme;
    const jr::Jour &j = E.jour;
    const int yv = E.y_hor + E.Y(kVent);
    for (int i = 0; i < j.nb; ++i) {
        const cl::HeureCiel &h = j.ciel.h[i];
        if (h.heure % 3 != 1 || !visuel::connu(h.vent_dix) || h.vent_dix < 0) {
            continue;
        }
        const int cx = abscisse(E, debut_heure(E, i) + 1800);
        const bool fort = visuel::connu(h.rafales_dix) && h.rafales_dix >= visuel::SEUIL_RAFALES_DIX;
        const std::uint32_t couleur = fort ? th.avertissement : th.metrique[static_cast<int>(visuel::Metrique::VENT)];
        if (h.direction >= 0) {
            fu::fleche_vent(pc, cx - E.U(9), yv, E.U(13), visuel::angle_fleche_vent(h.direction), couleur);
        }
        char vitesse[12] = {};
        visuel::formater_entier_signe(visuel::arrondi_dix(h.vent_dix), vitesse, sizeof vitesse);
        txt(pc, E.p15, vitesse, cx + E.U(5), yv, GAUCHE, fort ? th.avertissement : th.texte_2);
    }
    // l'axe : une étiquette au début de chaque heure ronde multiple de 3, et « 24h » au bout
    const int ye = E.y_hor + E.Y(kHeures);
    const bool francais = i18n::langue_courante() == i18n::Langue::Fr;
    for (int i = 0; i < j.nb; ++i) {
        if (j.ciel.h[i].minute != 0 || j.ciel.h[i].heure % 3 != 0) {
            continue;
        }
        char etiquette[12] = {};
        etiquette_heure(E, i, etiquette, sizeof etiquette);
        const int x = cl::cadrer_libelle(abscisse(E, debut_heure(E, i)), dz::largeur_texte(E.p14, etiquette),
                                         E.x0 + E.U(6), E.x1 - E.U(6));
        txt(pc, E.p14, etiquette, x, ye, CENTRE, th.texte_3);
    }
    const char *fin = francais ? "24h" : "24:00";
    txt(pc, E.p14, fin, E.x1 - E.U(6), ye, DROITE, th.texte_3);
}

// Une tuile : le verre, le glyphe à gauche (sauf la dernière), la valeur et sa ligne d'explication.
struct Tuile {
    int x, y, w, h;
};

void verre(const dz::Pinceau &pc, const Etat &E, const Tuile &b) {
    dz::rect_bord(pc, b.x, b.y, b.w, b.h, E.U(kRayonTuile), cl::kPalette.blanc, 13, cl::kPalette.blanc, 18,
                  std::max(1, E.U(1)));
}

void valeurs(const dz::Pinceau &pc, const Etat &E, const Tuile &b, int x, const char *v1, const char *v2,
             std::uint32_t couleur) {
    txt(pc, E.p20, v1, x, b.y + E.Y(20), GAUCHE, couleur);
    txt(pc, E.p14, v2, x, b.y + E.Y(42), GAUCHE, pc.theme->texte_3);
}

void dessiner_tuiles(const dz::Pinceau &pc, const Etat &E) {
    const visuel::ThemePrincipal &th = *pc.theme;
    const jr::Tuiles &tu = E.jour.tuiles;
    Tuile tl[4];
    for (int k = 0; k < 4; ++k) {
        tl[k] = {E.X(kCielX0 + kTuilePas * static_cast<float>(k)), E.Y(kTuileHaut), E.X(kTuileW), E.Y(kTuileH)};
        verre(pc, E, tl[k]);
    }
    const int dx_glyphe = E.X(28);
    const int dx_texte = E.X(54);
    char v1[48] = {};
    char v2[64] = {};
    char hh[12] = {};
    char hh2[12] = {};
    // la pluie
    goutte(pc, tl[0].x + dx_glyphe, tl[0].y + tl[0].h / 2, E.U(24), th.pluie);
    const frises::Cumul cumul = frises::cumul_du_jour(tu.pluie_dix_mm);
    if (cumul == frises::Cumul::Millimetres) {
        std::snprintf(v1, sizeof v1, "%d mm", frises::millimetres_arrondis(tu.pluie_dix_mm));
    } else {
        std::snprintf(v1, sizeof v1, "%s", cumul == frises::Cumul::Sec ? t(kSec) : TIRET);
    }
    switch (tu.texte_pluie) {
    case jr::TextePluie::Rien:
        v2[0] = '\0';
        break;
    case jr::TextePluie::PasDePluie:
        std::snprintf(v2, sizeof v2, "%s", t(kPasDePluie));
        break;
    case jr::TextePluie::MoinsDUnDemi:
        std::snprintf(v2, sizeof v2, "%s", t(kMoinsDUnDemi));
        break;
    case jr::TextePluie::ConnueParPas:
        std::snprintf(v2, sizeof v2, t(kConnueParPas), tu.grain_pluie);
        break;
    case jr::TextePluie::HeuresDePluie:
        std::snprintf(v2, sizeof v2, t(kHeuresDePluie), tu.heures_pluie);
        break;
    case jr::TextePluie::CumulDuJour:
        std::snprintf(v2, sizeof v2, "%s", t(kCumulDuJour));
        break;
    }
    valeurs(pc, E, tl[0], tl[0].x + dx_texte, v1, v2, th.texte);
    // le vent
    const std::uint32_t bleu_vent = th.metrique[static_cast<int>(visuel::Metrique::VENT)];
    fu::fleche_vent(pc, tl[1].x + dx_glyphe, tl[1].y + tl[1].h / 2, E.U(20),
                    tu.direction_vent >= 0 ? visuel::angle_fleche_vent(tu.direction_vent) : 90, bleu_vent);
    if (visuel::connu(tu.vent_dix)) {
        std::snprintf(v1, sizeof v1, "%d km/h", visuel::arrondi_dix(tu.vent_dix));
    } else {
        std::snprintf(v1, sizeof v1, "%s", TIRET);
    }
    if (tu.heure_vent >= 0) {
        etiquette_heure(E, tu.heure_vent, hh, sizeof hh);
        char a[24] = {};
        std::snprintf(a, sizeof a, t(kA), hh);
        if (visuel::connu(tu.rafales_dix)) {
            char r[24] = {};
            std::snprintf(r, sizeof r, t(kRafales), visuel::arrondi_dix(tu.rafales_dix));
            std::snprintf(v2, sizeof v2, "%s%s%s", r, POINT, a);
        } else {
            std::snprintf(v2, sizeof v2, "%s", a);
        }
    } else {
        std::snprintf(v2, sizeof v2, "%s", visuel::connu(tu.vent_dix) ? t(kVentLePlusFort) : "");
    }
    valeurs(pc, E, tl[1], tl[1].x + dx_texte, v1, v2, th.texte);
    // le soleil
    fu::petit_soleil(pc, tl[2].x + dx_glyphe, tl[2].y + tl[2].h / 2, E.U(12), th.lueur_soleil);
    if (tu.soleil_min >= 0) {
        char nombre[12] = {};
        heures_de(tu.soleil_min, nombre, sizeof nombre);
        std::snprintf(v1, sizeof v1, "%s h", nombre);
    } else {
        std::snprintf(v1, sizeof v1, "%s", TIRET);
    }
    if (visuel::connu(tu.uv_dix)) {
        std::snprintf(v2, sizeof v2, t(kDeSoleilUv), visuel::arrondi_dix(tu.uv_dix));
    } else {
        std::snprintf(v2, sizeof v2, "%s", t(kDeSoleil));
    }
    valeurs(pc, E, tl[2], tl[2].x + dx_texte, v1, v2, th.texte);
    // min · max
    if (visuel::connu(tu.tmin_dix) && visuel::connu(tu.tmax_dix)) {
        char a[12] = {};
        char b[12] = {};
        visuel::formater_temperature(tu.tmin_dix, a, sizeof a);
        visuel::formater_temperature(tu.tmax_dix, b, sizeof b);
        std::snprintf(v1, sizeof v1, "%s%s%s%s%s", a, DEGRE, POINT, b, DEGRE);
    } else {
        std::snprintf(v1, sizeof v1, "%s", TIRET);
    }
    if (tu.heure_tmin >= 0 && tu.heure_tmax >= 0) {
        etiquette_heure(E, tu.heure_tmin, hh, sizeof hh);
        etiquette_heure(E, tu.heure_tmax, hh2, sizeof hh2);
        char a[24] = {};
        char b[24] = {};
        std::snprintf(a, sizeof a, t(kA), hh);
        std::snprintf(b, sizeof b, t(kA), hh2);
        std::snprintf(v2, sizeof v2, "%s%s%s", a, POINT, b);
    } else {
        std::snprintf(v2, sizeof v2, "%s", t(kMinMax));
    }
    valeurs(pc, E, tl[3], tl[3].x + E.X(16), v1, v2, cl::kPalette.courbe);
}

void dessiner_fenetre(lv_event_t *evenement) {
    Etat *E = etat_de(evenement);
    lv_layer_t *couche = lv_event_get_layer(evenement);
    const dz::Pinceau pc{couche, &visuel::kThemeCiel};
    // la carte, sur la marge sombre (la couleur de l'écran)
    dz::rect_bord(pc, E->cx0, E->cy0, E->cx1 - E->cx0, E->cy1 - E->cy0, E->U(kRayonCarte), cl::kPalette.fond_page, 255,
                  cl::kPalette.blanc, 41, std::max(1, E->U(1)));
    dessiner_entete(pc, *E);
    if (E->jour.indice < 0 || E->image == nullptr) {
        dz::rect(pc, E->x0, E->y_haut, E->largeur_ciel(), E->y_bas - E->y_haut, E->U(kRayonCiel), cl::kPalette.sol);
        txt(pc, E->p20, t(kIndisponible), (E->x0 + E->x1) / 2, (E->y_haut + E->y_bas) / 2, CENTRE, pc.theme->texte_2);
        return;
    }
    // le sol d'abord (ses coins du bas sont ronds), puis le ciel, puis tout ce qui se pose dessus
    dz::rect(pc, E->x0, E->y_hor - E->U(kRayonCiel), E->largeur_ciel(), E->y_bas - E->y_hor + E->U(kRayonCiel),
             E->U(kRayonCiel), cl::kPalette.sol, kOpaciteSol);
    poser_ciel(pc, *E);
    dessiner_pluie(pc, *E);
    dessiner_sous_nuage(pc, *E);
    dessiner_reperes(pc, *E);
    dessiner_grain(pc, *E);
    dessiner_temperatures(pc, *E);
    dessiner_lumiere(pc, *E);
    dessiner_vent_et_heures(pc, *E);
    dessiner_tuiles(pc, *E);
    if (E->perimee) {
        txt(pc, E->p14, t(kPerimee), E->x1 - E->X(12), E->y_bas - E->Y(12), DROITE, pc.theme->avertissement);
    }
}

bool dans_la_carte(const Etat &E, const lv_point_t &p) {
    return p.x >= E.cx0 && p.x < E.cx1 && p.y >= E.cy0 && p.y < E.cy1;
}

// Un toucher sur la marge (hors de la carte) ferme ; sur la carte, il ne fait rien (le bouton et la croix ont leurs zones).
void sur_toucher_ecran(lv_event_t *evenement) {
    Etat *E = etat_de(evenement);
    lv_indev_t *indev = lv_indev_active();
    if (indev == nullptr || E->ctx.fermer == nullptr) {
        return;
    }
    lv_point_t p;
    lv_indev_get_point(indev, &p);
    if (!dans_la_carte(*E, p)) {
        E->ctx.fermer();
    }
}

void sur_croix(lv_event_t *evenement) {
    Etat *E = etat_de(evenement);
    if (E->ctx.fermer != nullptr) {
        E->ctx.fermer();
    }
}

void sur_bouton_14_jours(lv_event_t *evenement) {
    Etat *E = etat_de(evenement);
    if (E->ctx.vers_14_jours != nullptr) {
        E->ctx.vers_14_jours();
    }
}

// La suppression de l'écran (LV_EVENT_DELETE, envoyé AVANT celle de ses enfants) rend l'état et le ciel. Les rappels sont retirés
// d'abord : plus rien ne lira l'état pendant qu'ils partent.
void sur_suppression(lv_event_t *evenement) {
    Etat *E = etat_de(evenement);
    for (lv_obj_t *o : {E->fond, E->bouton, E->croix}) {
        if (o != nullptr) {
            lv_obj_remove_event_cb_with_user_data(o, nullptr, E);
        }
    }
    lv_obj_remove_event_cb_with_user_data(E->ctx.racine, sur_toucher_ecran, E);
    if (E->image != nullptr) {
        lv_draw_buf_destroy(E->image);
        E->image = nullptr;
    }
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

bool preparer_polices(const ContexteJour &ctx, Etat &E) {
    const auto prendre = [&](float reference) {
        dz::Police p;
        p.px = std::max(12, E.U(reference));
        p.f = ressources::police(ctx.ttf, ctx.ttf_taille, p.px);
        return p;
    };
    E.p14 = prendre(14.0F);
    E.p15 = prendre(15.0F);
    E.p18 = prendre(18.0F);
    E.p20 = prendre(20.0F);
    E.p24 = prendre(24.0F);
    return E.p14.f != nullptr && E.p15.f != nullptr && E.p18.f != nullptr && E.p20.f != nullptr && E.p24.f != nullptr;
}

} // namespace

bool ui_jour_creer(const ContexteJour &ctx, const DonneesJour &donnees) {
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
    if (!preparer_polices(ctx, *E)) {
        E->~Etat();
        lv_free(E);
        return false;
    }
    E->cx0 = E->X(kCarteX0);
    E->cy0 = E->Y(kCarteY0);
    E->cx1 = E->X(kCarteX1);
    E->cy1 = E->Y(kCarteY1);
    E->x0 = E->X(kCielX0);
    E->x1 = E->X(kCielX1);
    E->y_haut = E->Y(kCielHaut);
    E->y_hor = E->Y(kHorizon);
    E->y_bas = E->Y(kCielBas);
    copier_donnees(*E, donnees);
    composer_jour(*E, donnees);
    construire_image(*E);

    lv_obj_t *racine = ctx.racine;
    lv_obj_remove_flag(racine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(racine, LV_OBJ_FLAG_CLICKABLE); // un toucher hors de la carte ferme
    lv_obj_set_style_bg_color(racine, lv_color_hex(cl::kPalette.sol), 0);
    lv_obj_set_style_bg_opa(racine, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(racine, sur_suppression, LV_EVENT_DELETE, E);
    lv_obj_add_event_cb(racine, sur_toucher_ecran, LV_EVENT_CLICKED, E);

    E->fond = creer_zone(racine, 0, 0, ctx.largeur, ctx.hauteur);
    lv_obj_add_event_cb(E->fond, dessiner_fenetre, LV_EVENT_DRAW_MAIN, E);

    // « Les 14 jours › » et la croix : des zones tactiles d'au moins 64 pixels de haut, qui débordent un peu du dessin
    const int haut = std::max(64, E->Y(58));
    E->bouton = creer_zone(racine, E->cx1 - E->X(258), E->cy0 + E->Y(33) - haut / 2, E->X(182), haut);
    lv_obj_add_flag(E->bouton, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(E->bouton, sur_bouton_14_jours, LV_EVENT_CLICKED, E);
    E->croix = creer_zone(racine, E->cx1 - E->X(42) - haut / 2, E->cy0 + E->Y(33) - haut / 2, haut, haut);
    lv_obj_add_flag(E->croix, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(E->croix, sur_croix, LV_EVENT_CLICKED, E);

    courant = E;
    return true;
}

bool ui_jour_mettre_a_jour(const DonneesJour &donnees) {
    Etat *E = courant;
    if (E == nullptr) {
        return true;
    }
    const std::uint32_t version = donnees.previsions != nullptr ? donnees.previsions->version : 0;
    const heure::Fuseau fuseau = donnees.fuseau != nullptr ? *donnees.fuseau : heure::fuseau_fixe(0);
    const bool jour_change = version != E->version || (donnees.previsions == nullptr) != E->sans_previsions ||
                             heure::cle_du_fuseau(fuseau) != E->cle_fuseau || donnees.latitude_e5 != E->latitude_e5 ||
                             donnees.longitude_e5 != E->longitude_e5 || donnees.date_s != E->date_s;
    char lieu_avant[sizeof E->lieu];
    std::memcpy(lieu_avant, E->lieu, sizeof lieu_avant);
    const bool perimee_avant = E->perimee;
    const bool aujourdhui_avant = E->jour.aujourdhui;
    copier_donnees(*E, donnees);
    if (jour_change) {
        composer_jour(*E, donnees);
        if (E->jour.indice < 0) {
            return false; // le jour n'est plus dans les prévisions : la colle ferme la fenêtre
        }
        construire_image(*E);
        lv_obj_invalidate(E->fond);
        return true;
    }
    // « aujourd'hui » se décide à l'heure : il change à minuit, et l'estompe suit le présent (tous les 2 pixels)
    E->jour.aujourdhui = E->maintenant_s >= E->jour.debut_s && E->maintenant_s < E->jour.fin_s;
    const int x = x_estompe_de(*E);
    if (E->jour.aujourdhui != aujourdhui_avant || std::abs(x - E->x_estompe) >= 2) {
        construire_image(*E);
        lv_obj_invalidate(E->fond);
    } else if (std::strcmp(lieu_avant, E->lieu) != 0 || perimee_avant != E->perimee) {
        lv_obj_invalidate(E->fond);
    }
    return true;
}

} // namespace ecran
