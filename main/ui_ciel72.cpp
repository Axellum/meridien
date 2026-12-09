// La page « 72 heures » en ciel dessiné : voir ui_ciel72.h. LVGL pur (rendu aussi sur le PC par tools/rendu/scenes/scene_ciel72.cpp).
//
// Comment c'est dessiné : le CIEL (fond, étoiles, aube et crépuscule, courbe et disque du soleil, nappes de nuages) est un tampon RGB565 que le
// noyau pur calcule une fois par série de prévisions (visuel_ciel72_trame.hpp) et que la page pose d'un coup ; tout le reste (pluie, horizon,
// lever et coucher, températures, lumière, vent, heures) est dessiné par-dessus avec les primitives de ui_meteo_dessin.h, dans le rappel
// LV_EVENT_DRAW_MAIN d'UN seul objet. Les positions sont celles de l'esquisse retenue (1024 x 600) ; l'axe du temps s'étire sur la largeur de l'écran,
// la hauteur suit celle de l'écran, les formes rondes (disque, flèches, points) gardent leur forme (échelle du plus petit des deux).
#include "ui_ciel72.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>

#include "ecran/heure_lieu.hpp"
#include "ecran/i18n.hpp"
#include "ecran/visuel_ciel72.hpp"
#include "ecran/visuel_ciel72_trame.hpp"
#include "ecran/visuel_dates.hpp"
#include "ecran/visuel_echelles.hpp"
#include "ecran/visuel_textes.hpp"
#include "ecran/visuel_themes.hpp"
#include "ui_meteo_dessin.h"
#include "ui_ressources.h"

namespace dz = ecran::dessin;
namespace cl = ecran::ciel72;

namespace ecran {

namespace {

// ---- textes : une clé de la table commune (i18n/*.yaml, ADR-0006) chacun ------------------------------------------------------------
constexpr const char *kTitre = "72 heures";
constexpr const char *kTitreCourt =
    "%d heures"; // une source qui ne donne que 24 ou 35 heures (repli, outre-mer) : le titre dit la vérité
constexpr const char *kRetour = "Accueil";
constexpr const char *kNuagesHauts = "ciel|nuages hauts";
constexpr const char *kNuagesMoyens = "ciel|moyens";
constexpr const char *kNuagesBas = "ciel|bas";
constexpr const char *kNuages =
    "nuages"; // la couverture totale d'une source sans étages : la clé de la tuile « nuages » de l'accueil
constexpr const char *kLumiere = "lumière";
constexpr const char *kIndisponible = "Météo indisponible";
constexpr const char *kPerimee = "Données périmées";

const char *t(const char *francais) { return visuel::texte_c(francais); }

constexpr const char *DEGRE = "\xC2\xB0"; // °

constexpr int kHautLumiereWm2 = 300; // haut de l'échelle de la ligne de lumière (la frise de l'accueil choisit le sien)

// La mise en page, en unités du dessin de référence (1024 x 600). Le ciel est TASSÉ (212 au lieu de 276) ; la pluie est posée en bas, sur sa
// ligne de base, au-dessus du vent ; le creux de nuit descend de 15 % de la hauteur de la parabole du soleil (comme la carte du soleil de l'accueil).
constexpr float kHautCiel = 212.0F;
constexpr float kHautSoleil = 70.0F;
constexpr float kCreuxNuit = 0.15F;
constexpr float kCentresNappes[3] = {38.0F, 80.0F, 124.0F};
constexpr float kEpaisseursNappes[3] = {26.0F, 38.0F, 50.0F};
constexpr float kBaseTemperature = 366.0F; // bas de la courbe des températures
constexpr float kBaseLumiere = 426.0F;     // bas de la ligne de lumière (rien de mesuré : la ligne reste là)
constexpr float kBasePluie = 502.0F;       // la ligne de base des barres de pluie, au-dessus de la rangée du vent
constexpr float kHautPluie = 62.0F;        // hauteur d'une barre à 32 mm/h
constexpr int kOpaciteSol =
    230; // l'opacité du sol posé sous le ciel (sur 255) : le ciel s'estompe vers cette couleur-là

// ---- l'état de la page -----------------------------------------------------------------------------------------------------------------

struct Etat {
    ContexteCiel72 ctx;
    cl::Ciel ciel;
    heure::Fuseau fuseau{};
    char lieu[48] = {};
    std::int64_t maintenant_s = 0;
    std::int32_t latitude_e5 = 0;
    std::int32_t longitude_e5 = 0;
    std::uint32_t version = 0;    // version des prévisions dont le ciel est tiré
    bool sans_previsions = true;  // le ciel a été composé sans prévisions
    std::uint32_t cle_fuseau = 0; // empreinte du fuseau, pour recalculer les jours et les heures s'il change
    bool previsions_perimees = false;
    float sx =
        1.0F; // pixels par unité du dessin de référence (1024 x 600) : en largeur, en hauteur, et le plus petit (formes rondes)
    float sy = 1.0F;
    float u = 1.0F;
    int x0 = 0; // bord gauche et droit du ciel et du bas de page (la carte)
    int x1 = 0;
    int y_haut = 0; // haut du ciel
    int y_hor = 0;  // horizon : bas du ciel, haut du sol
    int y_bas = 0;  // bas de la carte
    dz::Police p15, p18, p20, p22;
    lv_draw_buf_t *image = nullptr; // le ciel
    lv_obj_t *fond = nullptr;
    lv_obj_t *retour = nullptr;

    int X(float v) const { return static_cast<int>(std::lround(v * sx)); }
    int Y(float v) const { return static_cast<int>(std::lround(v * sy)); }
    int U(float v) const { return static_cast<int>(std::lround(v * u)); }
    int largeur_ciel() const { return x1 - x0; }
    int hauteur_ciel() const { return y_hor - y_haut; }
    // La hauteur du tampon : le ciel et la teinte qui descend jusqu'en bas de la carte (sans dépasser TRAME_H_MAX).
    int hauteur_image() const { return std::min(y_bas - y_haut, cl::TRAME_H_MAX); }
};

Etat *courant = nullptr; // la page montrée la plus récente (ui_ciel72_mettre_a_jour)

Etat *etat_de(lv_event_t *evenement) { return static_cast<Etat *>(lv_event_get_user_data(evenement)); }

// ---- géométrie ----------------------------------------------------------------------------------------------------------------------

// Abscisse d'un instant sur l'axe du temps : de la gauche à la droite du ciel, `nb` heures à partir du début de la première.
int abscisse(const Etat &E, std::int64_t instant_s) {
    const std::int64_t duree = static_cast<std::int64_t>(E.ciel.nb) * 3600;
    return E.x0 + static_cast<int>((instant_s - E.ciel.debut_s) * E.largeur_ciel() / (duree > 0 ? duree : 1));
}

int abscisse_heure(const Etat &E, int i) {
    return abscisse(E, E.ciel.debut_s + static_cast<std::int64_t>(i) * 3600 + 1800);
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

// ---- le ciel : composition puis tampon ----------------------------------------------------------------------------------------------

void composer_ciel(Etat &E, const DonneesCiel72 &d) {
    cl::Entrees e;
    e.previsions = d.previsions;
    e.fuseau = &E.fuseau;
    e.latitude_e5 = d.latitude_e5;
    e.longitude_e5 = d.longitude_e5;
    cl::composer(e, E.ciel);
    E.version = d.previsions != nullptr ? d.previsions->version : 0;
    E.sans_previsions = d.previsions == nullptr;
}

// Recalcule le tampon du ciel. Sans heures ou sans mémoire : pas d'image, la page l'écrit (« Météo indisponible »).
void construire_image(Etat &E) {
    if (E.image != nullptr) {
        lv_draw_buf_destroy(E.image);
        E.image = nullptr;
    }
    if (E.ciel.nb <= 0 || E.largeur_ciel() <= 0 || E.hauteur_ciel() <= 0) {
        return;
    }
    E.image = lv_draw_buf_create(static_cast<std::uint32_t>(E.largeur_ciel()),
                                 static_cast<std::uint32_t>(E.hauteur_image()), LV_COLOR_FORMAT_RGB565, LV_STRIDE_AUTO);
    if (E.image == nullptr) {
        return;
    }
    // le ciel s'estompe vers le sol TEL QU'IL EST DESSINÉ : posé un peu transparent sur le fond de la page, puis tronqué à l'écran en RGB565
    // (5-6-5 bits) ; le tampon, lui, est tramé, et tramer une couleur qui n'est pas exactement représentable laisserait un liseré au bord du sol
    cl::Palette pal = cl::kPalette;
    pal.sol = visuel::en_hex(visuel::melanger(visuel::depuis_hex(cl::kPalette.fond_page),
                                              visuel::depuis_hex(cl::kPalette.sol), kOpaciteSol * 1000 / 255)) &
              0xF8FCF8U;
    cl::dessiner(E.ciel, trame_de(E), reinterpret_cast<std::uint16_t *>(E.image->data),
                 static_cast<int>(E.image->header.stride / sizeof(std::uint16_t)), pal);
}

void copier_donnees(Etat &E, const DonneesCiel72 &d) {
    E.fuseau = d.fuseau != nullptr ? *d.fuseau : heure::fuseau_fixe(0);
    E.cle_fuseau = heure::cle_du_fuseau(E.fuseau);
    E.latitude_e5 = d.latitude_e5;
    E.longitude_e5 = d.longitude_e5;
    E.maintenant_s = d.maintenant_s;
    E.previsions_perimees = d.previsions != nullptr && d.previsions->perimee;
    std::snprintf(E.lieu, sizeof E.lieu, "%s", d.lieu != nullptr ? d.lieu : "");
}

// ---- petites briques de dessin -------------------------------------------------------------------------------------------------------

enum Ancre { GAUCHE, CENTRE, DROITE };

// Un texte d'une ligne centré verticalement sur `yc`, ancré à `x`. La boîte est large : le texte ne passe jamais à la ligne.
void txt(const dz::Pinceau &pc, const dz::Police &p, const char *s, int x, int yc, Ancre a, std::uint32_t rgb,
         std::uint8_t opa = LV_OPA_COVER) {
    if (s == nullptr || s[0] == '\0') {
        return;
    }
    constexpr int w = 360;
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

// Une ligne pointillée (les minuits) : la répétition « trait, vide » est faite par LVGL.
void trait_pointille(const dz::Pinceau &pc, int x1, int y1, int x2, int y2, int ep, std::uint32_t rgb, std::uint8_t opa,
                     int trait, int vide) {
    if (dz::hors_zone(pc, std::min(x1, x2) - ep, std::min(y1, y2), std::max(x1, x2) + ep, std::max(y1, y2))) {
        return;
    }
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.p1 = {static_cast<lv_value_precise_t>(x1), static_cast<lv_value_precise_t>(y1)};
    d.p2 = {static_cast<lv_value_precise_t>(x2), static_cast<lv_value_precise_t>(y2)};
    d.width = ep;
    d.color = dz::couleur(rgb);
    d.opa = opa;
    d.dash_width = trait;
    d.dash_gap = vide;
    lv_draw_line(pc.couche, &d);
}

// Une flèche de vent à deux triangles (pointe, deux ailes, un creux) qui pointe VERS où le vent souffle (angle : 0 en haut, sens horaire).
// Même forme que celle de ui_details.cpp (copiée et non partagée pour ne pas toucher à ce fichier ; à factoriser).
void fleche_vent(const dz::Pinceau &pc, int cx, int cy, int taille, int angle_deg, std::uint32_t rgb) {
    const double a = angle_deg * 3.14159265358979 / 180.0;
    const double s = std::sin(a);
    const double co = std::cos(a);
    const double k = taille / 2.0;
    const auto pt = [&](double x, double y) {
        return lv_point_t{cx + static_cast<int>(std::lround((x * co - y * s) * k)),
                          cy + static_cast<int>(std::lround((x * s + y * co) * k))};
    };
    const lv_point_t pointe = pt(0.0, -1.0);
    const lv_point_t aile_d = pt(0.62, 0.85);
    const lv_point_t creux = pt(0.0, 0.42);
    const lv_point_t aile_g = pt(-0.62, 0.85);
    dz::triangle(pc, pointe.x, pointe.y, aile_d.x, aile_d.y, creux.x, creux.y, rgb);
    dz::triangle(pc, pointe.x, pointe.y, creux.x, creux.y, aile_g.x, aile_g.y, rgb);
}

std::uint32_t melange(std::uint32_t a, std::uint32_t b, int pour_mille) {
    return visuel::en_hex(visuel::melanger(visuel::depuis_hex(a), visuel::depuis_hex(b), pour_mille));
}

// « Mer 9 » : le jour abrégé de la langue, avec une majuscule, et le quantième.
void nom_du_jour(const cl::JourCiel &j, char *sortie, std::size_t n) {
    char court[24] = {};
    visuel::jour_court(i18n::langue_courante(), j.jour_semaine, court, sizeof court);
    if (court[0] >= 'a' && court[0] <= 'z') {
        court[0] = static_cast<char>(court[0] - 'a' + 'A');
    }
    std::snprintf(sortie, n, "%s %d", court, j.jour_mois);
}

// ---- le dessin de la page ---------------------------------------------------------------------------------------------------------------

// L'en-tête : « ‹ Accueil » à gauche, le titre au centre, le lieu et l'heure à droite.
void dessiner_entete(const dz::Pinceau &pc, const Etat &E) {
    const visuel::ThemePrincipal &th = *pc.theme;
    const int yc = E.Y(26);
    // le chevron, en deux traits
    const int cx = E.X(24);
    const int h = E.U(8);
    dz::trait(pc, cx + h / 2, yc - h, cx - h / 2, yc, E.U(2.4F), cl::kPalette.accent);
    dz::trait(pc, cx - h / 2, yc, cx + h / 2, yc + h, E.U(2.4F), cl::kPalette.accent);
    txt(pc, E.p18, t(kRetour), E.X(40), yc, GAUCHE, cl::kPalette.accent);
    char titre[40];
    if (E.ciel.nb > 0 && E.ciel.nb < cl::HEURES) {
        std::snprintf(titre, sizeof titre, t(kTitreCourt), E.ciel.nb);
    } else {
        std::snprintf(titre, sizeof titre, "%s", t(kTitre));
    }
    txt(pc, E.p22, titre, E.X(512), yc, CENTRE, th.texte);
    char droite[96];
    if (E.maintenant_s > 0) {
        const heure::HeureLocale hl = heure::en_heure_locale(E.maintenant_s, E.fuseau);
        char hhmm[8] = {};
        heure::formater_hhmm(hl, hhmm, sizeof hhmm);
        std::snprintf(droite, sizeof droite, "%s \xC2\xB7 %s", E.lieu, hhmm);
    } else {
        std::snprintf(droite, sizeof droite, "%s", E.lieu);
    }
    txt(pc, E.p18, droite, E.X(1006), yc, DROITE, th.texte_3);
}

// Le ciel de la page quand il n'y a pas de prévisions : la carte vide et une phrase, jamais de ciel inventé.
void dessiner_vide(const dz::Pinceau &pc, const Etat &E) {
    dz::rect(pc, E.x0, E.y_haut, E.largeur_ciel(), E.y_bas - E.y_haut, E.U(14), cl::kPalette.sol);
    txt(pc, E.p22, t(kIndisponible), (E.x0 + E.x1) / 2, (E.y_haut + E.y_bas) / 2, CENTRE, pc.theme->texte_2);
}

// Le tampon du ciel (et de la teinte qui descend sous l'horizon) posé en haut de la carte, les coins arrondis comme ceux de la carte.
void poser_ciel(const dz::Pinceau &pc, const Etat &E) {
    if (E.image == nullptr) {
        return;
    }
    lv_draw_image_dsc_t d;
    lv_draw_image_dsc_init(&d);
    d.src = E.image;
    d.clip_radius = E.U(14);
    d.image_area = {E.x0, E.y_haut, E.x1 - 1,
                    E.y_bas - 1}; // le rayon se mesure sur la carte entière, pas sur le seul ciel
    const lv_area_t zone = {E.x0, E.y_haut, E.x1 - 1, E.y_haut + E.hauteur_image() - 1};
    if (dz::hors_zone(pc, zone.x1, zone.y1, zone.x2, zone.y2, 0)) {
        return;
    }
    lv_draw_image(pc.couche, &d, &zone);
}

// La pluie : une barre par heure de pluie, posée sur sa ligne de base en bas (au-dessus du vent), qui monte avec l'intensité (échelle logarithmique,
// couleur du radar) ; le sommet de chaque épisode assez fort est écrit au-dessus de sa barre (« 2,6 mm/h »).
void dessiner_pluie(const dz::Pinceau &pc, const Etat &E) {
    const int base = E.Y(kBasePluie);
    const int pleine = E.Y(kHautPluie);
    dz::trait(pc, E.x0 + E.U(8), base, E.x1 - E.U(8), base, std::max(1, E.U(1.4F)), pc.theme->creux, 255, false);
    const float cw = static_cast<float>(E.largeur_ciel()) / static_cast<float>(E.ciel.nb);
    const float ecart = std::min(2.0F * E.u, cw * 0.18F);
    const float largeur = std::min(cw - ecart, 11.0F * E.u);
    for (int i = 0; i < E.ciel.nb; ++i) {
        const cl::HeureCiel &h = E.ciel.h[i];
        if (!visuel::pluie_visible(h.pluie_cent)) {
            continue;
        }
        const int longueur =
            visuel::hauteur_pluie_px(h.pluie_cent, pleine); // échelle de l'accueil (visuel_frises.hpp), 3 px au moins
        const int x = E.x0 + static_cast<int>(std::lround(cw * static_cast<float>(i) + (cw - largeur) / 2.0F));
        dz::rect(pc, x, base - longueur, std::max(1, static_cast<int>(std::lround(largeur))), longueur,
                 largeur > 6.0F * E.u ? E.U(2) : 1, visuel::couleur_pluie(*pc.theme, h.pluie_cent));
    }
    const char sep = i18n::langue_courante() == i18n::Langue::En ? '.' : ',';
    for (int k = 0; k < E.ciel.nb_pointes; ++k) {
        const cl::Pointe &p = E.ciel.pointes[k];
        char nombre[12] = {};
        cl::formater_mm_h(p.cent_mm_h, sep, nombre, sizeof nombre);
        char texte[32];
        std::snprintf(texte, sizeof texte, "%s mm/h", nombre);
        const std::uint32_t radar = visuel::couleur_pluie(*pc.theme, p.cent_mm_h);
        // la toute première ou la toute dernière heure est collée au bord de la carte : le libellé est décalé vers l'intérieur (règle du noyau)
        const int x = cl::cadrer_libelle(abscisse_heure(E, p.heure), dz::largeur_texte(E.p15, texte), E.x0 + E.U(4),
                                         E.x1 - E.U(4));
        txt(pc, E.p15, texte, x, base - visuel::hauteur_pluie_px(p.cent_mm_h, pleine) - E.Y(11), CENTRE,
            melange(radar, cl::kPalette.blanc, 350));
    }
}

// Le creux de la nuit : la courbe du soleil continue SOUS l'horizon entre son coucher et son lever, en pointillé bleu, un creux peu profond
// (15 % de la hauteur de la parabole du jour, au milieu de la nuit) ; plus la nuit est longue, plus il est large. Même style que la carte du
// soleil de l'accueil : les deux écrans parlent la même langue.
void dessiner_creux_nuit(const dz::Pinceau &pc, const Etat &E) {
    const int profondeur =
        std::max(2, static_cast<int>(std::lround(kCreuxNuit * static_cast<float>(E.Y(kHautSoleil)))));
    const std::int64_t duree = static_cast<std::int64_t>(E.ciel.nb) * 3600;
    const int largeur = std::max(1, E.largeur_ciel());
    const auto creux_en = [&](int x) {
        const std::int64_t t = E.ciel.debut_s + (static_cast<std::int64_t>(x - E.x0) * 2 + 1) * duree / (2LL * largeur);
        return cl::creux_nuit_pm(E.ciel, t);
    };
    const int periode = std::max(4, E.U(7.4F));
    const int trait = std::max(2, E.U(3.4F));
    const int epaisseur = std::max(1, E.U(2.0F));
    for (int x = E.x0; x < E.x1; x += periode) {
        const int xe = std::min(x + trait, E.x1);
        const int a = creux_en(x);
        const int b = creux_en(xe);
        if (a < 0 || b < 0) {
            continue;
        }
        dz::trait(pc, x, E.y_hor + a * profondeur / 1000, xe, E.y_hor + b * profondeur / 1000, epaisseur,
                  pc.theme->lueur_nuit, 204, false);
    }
}

// Les minuits (trait pointillé et nom du jour), les étages de nuages, la ligne d'horizon, le lever et le coucher du soleil.
void dessiner_reperes(const dz::Pinceau &pc, const Etat &E) {
    const visuel::ThemePrincipal &th = *pc.theme;
    const int haut_trait = E.y_haut + E.Y(8);
    const int bas_trait = E.y_bas - E.Y(8);
    // les minuits
    for (int j = 1; j < E.ciel.nb_jours; ++j) {
        const int x = abscisse(E, E.ciel.jours[j].debut_s);
        trait_pointille(pc, x, haut_trait, x, bas_trait, std::max(1, E.U(1.3F)), cl::kPalette.blanc, 82,
                        std::max(2, E.U(3)), std::max(2, E.U(4)));
    }
    // les noms des jours, en haut du ciel ; un jour trop court pour son nom (la fenêtre qui part tard le soir) n'est pas nommé
    for (int j = 0; j < E.ciel.nb_jours; ++j) {
        char nom[32];
        nom_du_jour(E.ciel.jours[j], nom, sizeof nom);
        const int x = j == 0 ? E.x0 + E.U(10) : abscisse(E, E.ciel.jours[j].debut_s) + E.U(7);
        const int fin = j + 1 < E.ciel.nb_jours ? abscisse(E, E.ciel.jours[j + 1].debut_s) : E.x1;
        if (x + dz::largeur_texte(E.p18, nom) + E.U(8) > fin) {
            continue;
        }
        txt_halo(pc, E.p18, nom, x, E.y_haut + E.Y(20), GAUCHE, cl::kPalette.accent, std::max(1, E.U(1.6F)));
    }
    // les trois étages de nuages, nommés à droite
    const char *noms[3] = {t(kNuagesHauts), t(kNuagesMoyens), t(kNuagesBas)};
    for (int k = 0; k < cl::NB_ETAGES; ++k) {
        if (E.ciel.nuages_connus) {
            txt_halo(pc, E.p15, noms[k], E.x1 - E.U(8), E.y_haut + E.Y(kCentresNappes[k]), DROITE, th.texte,
                     std::max(1, E.U(1.4F)));
        }
    }
    // Pas d'étage, mais la couverture totale (AROME Outre-mer) : UNE couche, sur la rangée du milieu, nommée « nuages » tout court. Jamais
    // « moyens » ni « bas » : on ne sait pas à quelle hauteur sont les nuages (ADR-0033, point 12).
    if (!E.ciel.nuages_connus && E.ciel.couche_connue) {
        txt_halo(pc, E.p15, t(kNuages), E.x1 - E.U(8), E.y_haut + E.Y(kCentresNappes[cl::MOYEN]), DROITE, th.texte,
                 std::max(1, E.U(1.4F)));
    }
    // l'horizon et le lever et le coucher du soleil
    dz::trait(pc, E.x0, E.y_hor, E.x1, E.y_hor, std::max(1, E.U(1.5F)), cl::kPalette.soleil_or, 140, false);
    for (int j = 0; j < E.ciel.nb_jours; ++j) {
        const soleil::LeverCoucher &s = E.ciel.jours[j].soleil;
        if (s.situation != soleil::Situation::Normal) {
            continue;
        }
        for (int ev = 0; ev < 2; ++ev) {
            const std::int64_t instant = ev == 0 ? s.lever_s : s.coucher_s;
            if (instant < E.ciel.debut_s || instant > E.ciel.debut_s + static_cast<std::int64_t>(E.ciel.nb) * 3600) {
                continue;
            }
            const int x = abscisse(E, instant);
            dz::disque(pc, x, E.y_hor, std::max(2, E.U(4.5F)), cl::kPalette.soleil_or);
            char hhmm[8] = {};
            heure::formater_hhmm(heure::en_heure_locale(instant, E.fuseau), hhmm, sizeof hhmm);
            const int y = E.y_hor - E.Y(11);
            // le coucher écrit son heure à droite du point, le lever à gauche ; au bord de la carte l'heure passe de l'autre côté
            const int l = dz::largeur_texte(E.p15, hhmm);
            bool a_droite = ev == 1;
            if (a_droite && x + E.U(8) + l > E.x1 - E.U(4)) {
                a_droite = false;
            } else if (!a_droite && x - E.U(8) - l < E.x0 + E.U(4)) {
                a_droite = true;
            }
            if (a_droite) {
                txt_halo(pc, E.p15, hhmm, x + E.U(8), y, GAUCHE, cl::kPalette.soleil_or, std::max(1, E.U(1.4F)));
            } else {
                txt_halo(pc, E.p15, hhmm, x - E.U(8), y, DROITE, cl::kPalette.soleil_or, std::max(1, E.U(1.4F)));
            }
        }
    }
}

// La courbe des températures (une courbe lisse, Catmull-Rom) et ses valeurs toutes les trois heures.
void dessiner_temperatures(const dz::Pinceau &pc, const Etat &E) {
    const cl::Ciel &c = E.ciel;
    if (!visuel::connu(c.temp_min_dix)) {
        return;
    }
    const int amplitude = std::max(40, c.temp_max_dix - c.temp_min_dix); // une courbe presque plate reste presque plate
    const int base = E.Y(kBaseTemperature);
    const int hauteur = E.Y(60);
    float px[cl::HEURES];
    float py[cl::HEURES];
    bool ok[cl::HEURES];
    for (int i = 0; i < c.nb; ++i) {
        ok[i] = visuel::connu(c.h[i].temp_dix);
        px[i] = static_cast<float>(abscisse_heure(E, i));
        py[i] = ok[i] ? static_cast<float>(base) - static_cast<float>(c.h[i].temp_dix - c.temp_min_dix) *
                                                       static_cast<float>(hauteur) / static_cast<float>(amplitude)
                      : 0.0F;
    }
    const int epaisseur = std::max(2, E.U(3.4F));
    for (int i = 0; i + 1 < c.nb; ++i) {
        if (!ok[i] || !ok[i + 1]) {
            continue;
        }
        const int a = (i > 0 && ok[i - 1]) ? i - 1 : i;
        const int d = (i + 2 < c.nb && ok[i + 2]) ? i + 2 : i + 1;
        float xp = px[i];
        float yp = py[i];
        for (int k = 1; k <= 4; ++k) {
            const float s = static_cast<float>(k) / 4.0F;
            const float s2 = s * s;
            const float s3 = s2 * s;
            const auto cr = [&](float p0, float p1, float p2, float p3) {
                return 0.5F * ((2.0F * p1) + (-p0 + p2) * s + (2.0F * p0 - 5.0F * p1 + 4.0F * p2 - p3) * s2 +
                               (-p0 + 3.0F * p1 - 3.0F * p2 + p3) * s3);
            };
            const float xn = cr(px[a], px[i], px[i + 1], px[d]);
            const float yn = cr(py[a], py[i], py[i + 1], py[d]);
            dz::trait(pc, static_cast<int>(std::lround(xp)), static_cast<int>(std::lround(yp)),
                      static_cast<int>(std::lround(xn)), static_cast<int>(std::lround(yn)), epaisseur,
                      cl::kPalette.courbe);
            xp = xn;
            yp = yn;
        }
    }
    for (int i = 0; i < c.nb; ++i) {
        if (!ok[i] || c.h[i].heure % 3 != 0) {
            continue;
        }
        char nombre[12] = {};
        visuel::formater_temperature(c.h[i].temp_dix, nombre, sizeof nombre);
        char texte[16];
        std::snprintf(texte, sizeof texte, "%s%s", nombre, DEGRE);
        txt(pc, E.p20, texte, static_cast<int>(px[i]), static_cast<int>(py[i]) - E.Y(17), CENTRE,
            visuel::couleur_temperature(c.h[i].temp_dix, pc.theme->rampe));
    }
}

// La lumière : un fin pointillé qui monte avec le rayonnement du soleil (gris sans lumière, or au grand soleil).
void dessiner_lumiere(const dz::Pinceau &pc, const Etat &E) {
    const cl::Ciel &c = E.ciel;
    const int bas = E.Y(kBaseLumiere);
    const int haut = E.Y(46);
    float px[cl::HEURES];
    float py[cl::HEURES];
    int w[cl::HEURES];
    bool ok[cl::HEURES];
    bool une = false;
    for (int i = 0; i < c.nb; ++i) {
        ok[i] = c.h[i].lumiere_wm2 >= 0;
        une = une || ok[i];
        w[i] = ok[i] ? c.h[i].lumiere_wm2 : 0;
        px[i] = static_cast<float>(abscisse_heure(E, i));
        const int part =
            visuel::part_lumiere_pm(c.h[i].lumiere_wm2, kHautLumiereWm2); // hauteur de la ligne : échelle de l'accueil
        py[i] = static_cast<float>(bas) - static_cast<float>(part < 0 ? 0 : part) * static_cast<float>(haut) / 1000.0F;
    }
    if (!une) {
        return;
    }
    const std::uint32_t gris = pc.theme->texte_3;
    const float pas = 5.0F * E.u;
    const int r = std::max(1, E.U(1.25F));
    for (int i = 0; i + 1 < c.nb; ++i) {
        if (!ok[i] || !ok[i + 1]) {
            continue;
        }
        const float dx = px[i + 1] - px[i];
        const float dy = py[i + 1] - py[i];
        const int n = std::max(1, static_cast<int>(std::lround(std::hypot(dx, dy) / pas)));
        for (int k = 0; k < n; ++k) {
            const float s = static_cast<float>(k) / static_cast<float>(n);
            const int v = static_cast<int>(static_cast<float>(w[i]) + static_cast<float>(w[i + 1] - w[i]) * s);
            dz::disque(pc, static_cast<int>(std::lround(px[i] + dx * s)), static_cast<int>(std::lround(py[i] + dy * s)),
                       r, visuel::couleur_lumiere(*pc.theme, visuel::part_lumiere_pm(v, kHautLumiereWm2)));
        }
    }
    txt(pc, E.p15, t(kLumiere), E.x1 - E.U(12), bas - E.Y(34), DROITE, gris, 170);
}

// Le vent (flèche et vitesse) et l'heure, toutes les trois heures. Une rafale de 60 km/h ou plus se lit en jaune.
void dessiner_vent_et_heures(const dz::Pinceau &pc, const Etat &E) {
    const visuel::ThemePrincipal &th = *pc.theme;
    const cl::Ciel &c = E.ciel;
    const bool francais = i18n::langue_courante() == i18n::Langue::Fr;
    for (int i = 0; i < c.nb; ++i) {
        const cl::HeureCiel &h = c.h[i];
        if (h.heure % 3 != 0) {
            continue;
        }
        const int cx = abscisse_heure(E, i);
        if (visuel::connu(h.vent_dix)) {
            const bool fort = visuel::connu(h.rafales_dix) && h.rafales_dix >= visuel::SEUIL_RAFALES_DIX;
            const std::uint32_t couleur =
                fort ? th.avertissement : th.metrique[static_cast<int>(visuel::Metrique::VENT)];
            char vitesse[12] = {};
            visuel::formater_entier_signe(visuel::arrondi_dix(h.vent_dix), vitesse, sizeof vitesse);
            const int yv = E.Y(532);
            if (h.direction >= 0) {
                fleche_vent(pc, cx - E.U(9), yv, E.U(13), visuel::angle_fleche_vent(h.direction), couleur);
            }
            txt(pc, E.p15, vitesse, cx + E.U(6), yv, CENTRE, fort ? th.avertissement : th.texte_2);
        }
        char etiquette[12] = {};
        heure::HeureLocale hl;
        hl.heure = h.heure;
        hl.minute = h.minute;
        heure::formater_etiquette_heure(hl, francais, etiquette, sizeof etiquette);
        txt(pc, E.p15, etiquette, cx, E.Y(568), CENTRE, th.texte_2);
    }
}

void sur_dessin(lv_event_t *evenement) {
    Etat *E = etat_de(evenement);
    lv_layer_t *couche = lv_event_get_layer(evenement);
    const dz::Pinceau pc{couche, &visuel::kThemeCiel};
    dessiner_entete(pc, *E);
    if (E->ciel.nb <= 0) {
        dessiner_vide(pc, *E);
        return;
    }
    // le sol d'abord (ses coins du bas sont ronds ; ceux du haut passent sous le ciel), puis le ciel, puis tout ce qui se pose dessus
    dz::rect(pc, E->x0, E->y_hor - E->U(14), E->largeur_ciel(), E->y_bas - E->y_hor + E->U(14), E->U(14),
             cl::kPalette.sol, kOpaciteSol);
    poser_ciel(pc, *E);
    dessiner_reperes(pc, *E);
    dessiner_creux_nuit(pc, *E);
    dessiner_pluie(pc, *E);
    dessiner_temperatures(pc, *E);
    dessiner_lumiere(pc, *E);
    dessiner_vent_et_heures(pc, *E);
    if (E->previsions_perimees) {
        txt(pc, E->p15, t(kPerimee), E->x1 - E->U(14), E->y_bas - E->Y(12), DROITE, pc.theme->avertissement);
    }
}

void sur_evenement_retour(lv_event_t *evenement) {
    Etat *E = etat_de(evenement);
    if (lv_event_get_code(evenement) == LV_EVENT_CLICKED && E->ctx.fermer != nullptr) {
        E->ctx.fermer();
    }
}

// La suppression de l'écran de la page (LV_EVENT_DELETE, envoyé AVANT celle de ses enfants) rend l'état et le ciel. Les rappels des deux objets
// sont retirés d'abord : plus rien ne lira l'état pendant qu'ils partent.
void sur_suppression(lv_event_t *evenement) {
    Etat *E = etat_de(evenement);
    for (lv_obj_t *o : {E->fond, E->retour}) {
        if (o != nullptr) {
            lv_obj_remove_event_cb_with_user_data(o, nullptr, E);
        }
    }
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

bool preparer_polices(const ContexteCiel72 &ctx, Etat &E) {
    const auto prendre = [&](float reference) {
        dz::Police p;
        p.px = std::max(12, E.U(reference));
        p.f = ressources::police(ctx.ttf, ctx.ttf_taille, p.px);
        return p;
    };
    const dz::Police a = prendre(15.0F);
    const dz::Police b = prendre(18.0F);
    const dz::Police c = prendre(20.0F);
    const dz::Police d = prendre(22.0F);
    if (a.f == nullptr || b.f == nullptr || c.f == nullptr || d.f == nullptr) {
        return false;
    }
    E.p15 = a;
    E.p18 = b;
    E.p20 = c;
    E.p22 = d;
    return true;
}

} // namespace

bool ui_ciel72_creer(const ContexteCiel72 &ctx, const DonneesCiel72 &donnees) {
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
    E->x0 = E->X(12);
    E->x1 = E->X(1012);
    E->y_haut = E->Y(46);
    E->y_hor = E->y_haut + E->Y(kHautCiel);
    E->y_bas = E->Y(594);
    copier_donnees(*E, donnees);
    composer_ciel(*E, donnees);
    construire_image(*E);

    lv_obj_t *racine = ctx.racine;
    lv_obj_remove_flag(racine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(racine,
                       LV_OBJ_FLAG_CLICKABLE); // pas d'appui long ici : la roue n'est pas rouverte par cette page
    lv_obj_set_style_bg_color(racine, lv_color_hex(cl::kPalette.fond_page), 0);
    lv_obj_set_style_bg_opa(racine, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(racine, sur_suppression, LV_EVENT_DELETE, E);

    E->fond = creer_zone(racine, 0, 0, ctx.largeur, ctx.hauteur);
    lv_obj_add_event_cb(E->fond, sur_dessin, LV_EVENT_DRAW_MAIN, E);

    // « ‹ Accueil » : la zone tactile fait au moins 64 pixels de haut et déborde de 12 pixels
    E->retour = creer_zone(racine, 0, 0, E->X(190), std::max(64, E->Y(52)));
    lv_obj_add_flag(E->retour, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(E->retour, sur_evenement_retour, LV_EVENT_CLICKED, E);

    courant = E;
    return true;
}

void ui_ciel72_mettre_a_jour(const DonneesCiel72 &donnees) {
    Etat *E = courant;
    if (E == nullptr) {
        return;
    }
    const std::uint32_t version = donnees.previsions != nullptr ? donnees.previsions->version : 0;
    const heure::Fuseau fuseau = donnees.fuseau != nullptr ? *donnees.fuseau : heure::fuseau_fixe(0);
    const bool ciel_change = version != E->version || (donnees.previsions == nullptr) != E->sans_previsions ||
                             heure::cle_du_fuseau(fuseau) != E->cle_fuseau || donnees.latitude_e5 != E->latitude_e5 ||
                             donnees.longitude_e5 != E->longitude_e5;
    const std::int64_t minute_avant = E->maintenant_s / 60;
    char lieu_avant[sizeof E->lieu];
    std::memcpy(lieu_avant, E->lieu, sizeof lieu_avant);
    const bool perimee_avant = E->previsions_perimees;
    copier_donnees(*E, donnees);
    const bool texte_change = (E->maintenant_s / 60) != minute_avant || std::strcmp(lieu_avant, E->lieu) != 0 ||
                              perimee_avant != E->previsions_perimees;
    if (ciel_change) {
        composer_ciel(*E, donnees);
        construire_image(*E);
    }
    if (ciel_change || texte_change) {
        lv_obj_invalidate(E->fond);
    }
}

} // namespace ecran
