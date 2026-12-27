// Briques des FRISES (ADR-0032) : la frise des heures, celle des jours et leurs petits dessins (lueur, traits des nuages, points de
// la lumière, bâtonnets de pluie, flèches). Une seule source pour l'accueil B et, plus tard, les pages « 72 heures » et « 14 jours ».
// LVGL pur (aucun en-tête ESP-IDF) : compilé tel quel par le banc de rendu du PC.
//
// Deux sortes de dessins :
//   - les FORMES (rectangles arrondis à dégradé d'opacité, cadres, disques, lune) ne changent qu'avec les données : elles sont
//     peintes une fois dans l'image du fond (ui_fond_cuit.cpp), tramées, au lieu d'être refondues à chaque repeint ;
//   - le reste (texte, icônes, courbes des températures, flèches du vent) est dessiné par LVGL dans la zone, comme avant.
// Les deux se calculent à partir de la même géométrie (geometrie_*) : les bâtonnets et les étiquettes ne peuvent pas se décaler.
//
// Les règles (couleurs, hauteurs, opacités) sont dans le noyau pur, ecran/accueil_frises.hpp ; les positions des rangées sont celles
// de l'esquisse, en unités de la 7B (`Rangs*`), mises à l'échelle par `k_pm`.
#pragma once

#include <algorithm>
#include <cstdint>

#include "ecran/accueil.hpp"
#include "ecran/accueil_frises.hpp"
#include "ecran/ciel_choix.hpp"
#include "ecran/ciel_frises.hpp"
#include "ecran/courbe_jours.hpp"
#include "ecran/frises_glisse.hpp"
#include "ecran/heure_lieu.hpp"
#include "ecran/vigie_bandeau.hpp"
#include "ui_meteo_dessin.h"

namespace ecran::frises_ui {

namespace dz = ecran::dessin;
using frises::ColonneHeure;
using frises::ColonneJour;
using frises::PaletteFrises;

// ---- formes peintes dans le fond -----------------------------------------------------------------------------------------------

struct Forme {
    enum Type : std::uint8_t { RECT, CADRE, DISQUE, LUNE, IMAGE };
    Type type = RECT;
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0; // la boîte (disque, lune : centre ± rayon), en pixels de l'écran
    float rayon = 0;                      // rayon des coins (rect, cadre) ou du disque
    float epaisseur = 0;                  // cadre : épaisseur du trait, dedans
    std::uint32_t rgb = 0;
    std::uint8_t a_haut = 255, a_milieu = 255, a_bas = 255; // opacité en haut, à `milieu` (0 à 1) et en bas (rect)
    float milieu = 0.5F;
    std::uint32_t rgb_ombre =
        0; // lune : la part dans l'ombre (rgb : la part éclairée) ; image : ce qu'elle montre (son empreinte)
    int eclairement_pm = 0; // lune : part éclairée, 0 à 1000
    bool croissante = true; // lune : éclairée à droite (hémisphère nord)
};

struct Formes {
    Forme *f = nullptr;
    int n = 0;
    int cap = 0;
    bool plein = false; // une forme n'a pas trouvé de place (le journal le dit, le dessin reste juste mais incomplet)
    void ajouter(const Forme &forme) {
        if (n < cap) {
            f[n++] = forme;
        } else {
            plein = true;
        }
    }
};

void rect(Formes &fs, float x, float y, float w, float h, float rayon, std::uint32_t rgb, std::uint8_t opa);
void cadre(Formes &fs, float x, float y, float w, float h, float rayon, float epaisseur, std::uint32_t rgb,
           std::uint8_t opa);
void disque(Formes &fs, float cx, float cy, float r, std::uint32_t rgb, std::uint8_t opa);
void lueur(Formes &fs, float x, float y, float w, float h, float rayon, const visuel::Lueur &l);
void lune(Formes &fs, float cx, float cy, float r, int eclairement_pm, bool croissante, std::uint32_t claire,
          std::uint32_t ombre);
// Une IMAGE parmi les formes, à son rang (le ciel dessiné d'une frise, ADR-0039) : celle posée à l'emplacement `emplacement` par
// poser_image, en (x, y). `cle` dit ce qu'elle montre : l'empreinte des formes change avec elle (la cuisson la repeint). Une image
// absente ou d'une autre taille que la boîte n'est pas dessinée.
inline constexpr int IMAGES_MAX = 4;
void image(Formes &fs, int emplacement, float x, float y, float w, float h, std::uint32_t cle);
void poser_image(int emplacement, const lv_draw_buf_t *image);
// Les bâtonnets de pluie de `n` intensités (mm/h × 100) posés sur la ligne `base`, dans [x, x + w), hauts d'au plus `zone`.
void batons(Formes &fs, float x, float w, float base, float zone, const int *cent_mm_h, int n, float ecart, int k_pm,
            const visuel::ThemePrincipal &t, bool filet = true);
// Les trois traits des nuages (hauts, moyens, bas) d'un pas centré sur `cx`, larges de `w`, à partir de `haut`.
void traits_nuages(Formes &fs, float cx, float w, float haut, const int *pct, float epaisseur, float pas,
                   std::uint32_t rgb);
// La ligne de la lumière : `n` points (x, W/m²), un point tous les `pas` pixels, de rayon `r`.
void ligne_lumiere(Formes &fs, const float *x, const int *wm2, int n, int sommet, float y0, float hauteur, float pas,
                   float r, const visuel::ThemePrincipal &t);

// Dessine les formes avec LVGL : dans l'image du fond (cuisson) ou en direct (premier écran, image absente), par les MÊMES appels
// pour que les deux donnent le même pixel. Un dégradé à trois arrêts est fait de deux dégradés coupés à `milieu` (LVGL n'en a que deux).
void dessiner_formes(const dz::Pinceau &pc, const Forme *f, int n);
// La lune ligne par ligne (la part éclairée bord à bord, bords adoucis) : `eclairement_pm` 0 à 1000, éclairée à droite ou à gauche.
void lune_directe(const dz::Pinceau &pc, int cx, int cy, int r, int eclairement_pm, bool a_droite, std::uint32_t claire,
                  std::uint32_t ombre);

// ---- petits dessins directs ----------------------------------------------------------------------------------------------------

// Flèche du vent (pointe, deux ailes, un creux), qui pointe VERS `angle_deg` (0 en haut, sens horaire).
void fleche_vent(const dz::Pinceau &pc, int cx, int cy, int taille, int angle_deg, std::uint32_t rgb);
// Petite flèche à tige (lever, coucher, tendance de la pression) : 0 = vers le haut, 45 = en hausse, 180 = vers le bas.
void petite_fleche(const dz::Pinceau &pc, int cx, int cy, int angle_deg, int taille, int epaisseur, std::uint32_t rgb);
// Un petit soleil (disque et huit rayons) de rayon extérieur `r`.
void petit_soleil(const dz::Pinceau &pc, int cx, int cy, int r, std::uint32_t rgb);
// Une courbe monotone d'une seule couleur, en petits traits arrondis de `pas` pixels, posés à partir de son premier point ; ou, si
// `ancre` est donnée, sur une grille qui part d'`ancre` (le calque du glissé, ADR-0035 : la courbe d'une bande dessinée par tranches
// est la même d'une tranche à l'autre).
inline constexpr int SANS_ANCRE = INT32_MIN;
void trace_courbe(const dz::Pinceau &pc, const accueil::CourbeMonotone &c, std::uint32_t rgb, int epaisseur, int pas,
                  int ancre = SANS_ANCRE);
// La courbe unique des jours (une heure par point, ADR-0036) : les mêmes traits, posés seulement entre `x_debut` et `x_fin` (la
// courbe d'une bande va bien au-delà de la frise) ; un trait est le même quelles que soient les bornes.
void trace_courbe(const dz::Pinceau &pc, const courbe_jours::Courbe &c, std::uint32_t rgb, int epaisseur, int pas,
                  int ancre, int x_debut, int x_fin);
// Un point de courbe : un disque du fond cerclé de la couleur du texte (l'esquisse).
void point_cercle(const dz::Pinceau &pc, int cx, int cy, int r, int epaisseur, std::uint32_t fond, std::uint32_t bord);

// ---- voile entre deux courbes ---------------------------------------------------------------------------------------------------

// Empreinte FNV-1a de ce qu'un dessin montre : on ne refait une image cuite que si elle change.
struct Empreinte {
    std::uint32_t h = 2166136261U;
    void u(std::uint32_t v) { h = (h ^ v) * 16777619U; }
    void i(std::int64_t v) {
        u(static_cast<std::uint32_t>(v));
        u(static_cast<std::uint32_t>(v >> 32));
    }
    void s(const char *t) {
        for (; t != nullptr && *t != '\0'; ++t) {
            u(static_cast<unsigned char>(*t));
        }
        u(0xFF);
    }
};

// Un dégradé vertical GLOBAL : couleur et opacité (0 à 255) valent `c0`, `a0` à l'ordonnée `y0` et `c1`, `a1` à `y1`, linéairement.
struct DegradeGlobal {
    std::uint32_t c0, c1;
    int a0, a1;
    int y0, y1;
    void en(int y, std::uint32_t *rgb, std::uint8_t *opa) const {
        int pm = y1 != y0 ? (y - y0) * 1000 / (y1 - y0) : 0;
        pm = std::max(0, std::min(1000, pm));
        *rgb = visuel::en_hex(visuel::melanger(visuel::depuis_hex(c0), visuel::depuis_hex(c1), pm));
        *opa = static_cast<std::uint8_t>(a0 + (a1 - a0) * pm / 1000);
    }
};

// Un voile sous une courbe, cuit en image (voir voile_entre) : l'image, l'empreinte de ce qu'elle montre, sa place à l'écran.
struct VoileCuit {
    lv_draw_buf_t *image = nullptr;
    std::uint32_t cle = 0;
    int x = 0, y = 0;
    std::uint32_t teinte = 0; // image A8 (une seule couleur) : la couleur à lui donner
};

// Le voile entre `haut` et `bas`, de `x_debut` à `x_fin`, par bandes de `pas` pixels prises dans le dégradé global `d` ; cuit dans
// l'image de `v` (PSRAM), refaite seulement quand ce qu'il montre change (ui_frises.cpp le détaille).
void voile_entre(const dz::Pinceau &pc, const accueil::CourbeMonotone &haut, const accueil::CourbeMonotone &bas,
                 int x_debut, int x_fin, int pas, const DegradeGlobal &d, VoileCuit &v);
void voile_entre(const dz::Pinceau &pc, const courbe_jours::Courbe &haut, const accueil::CourbeMonotone &bas,
                 int x_debut, int x_fin, int pas, const DegradeGlobal &d, VoileCuit &v);
// Rend l'image d'un voile (reconstruction de l'accueil, fermeture d'une page) et remet `v` à zéro.
void rendre_voile(VoileCuit &v);
// Les images de voile allouées et pas encore rendues, toutes pages confondues (l'accueil en a 2 au plus ; l'accueil B 3, avec la
// courbe unique des jours, ADR-0036).
int images_voile();

// ---- en-tête des pages pleines -------------------------------------------------------------------------------------------------

// L'en-tête d'une page pleine (« 14 jours » ; la page « 72 heures » a encore le sien, au même pixel) : « ‹ Accueil » à gauche, le titre
// au centre, à droite « <lieu> · <heure> » (sans l'heure si `maintenant_s` vaut 0), précédé de `avertissement` s'il n'est pas nul
// (« Données périmées »). Positions de l'esquisse en unités de la 7B (1024 x 600), mises à l'échelle par `sx`, `sy` et `u`.
struct EnTetePage {
    float sx = 1.0F, sy = 1.0F, u = 1.0F; // pixels par unité : en largeur, en hauteur, le plus petit des deux (traits)
    const dz::Police *texte = nullptr;    // « Accueil », le lieu et l'heure (18)
    const dz::Police *titre = nullptr;    // le titre (22)
    std::uint32_t accent = 0, couleur_titre = 0, couleur_lieu = 0, couleur_avertissement = 0;
};
// `avertissement_court` : à la place de l'autre quand il toucherait le titre.
void dessiner_entete_page(const dz::Pinceau &pc, const EnTetePage &e, const char *titre, const char *lieu,
                          std::int64_t maintenant_s, const heure::Fuseau &fuseau, const char *avertissement,
                          const char *avertissement_court = nullptr);

// ---- frises ---------------------------------------------------------------------------------------------------------------------

struct Boite {
    int x = 0, y = 0, w = 0, h = 0;
};

// Les rangées de la frise des heures, en unités de la 7B depuis le haut de la frise (l'esquisse : friseHeures).
struct RangsHeures {
    float ico, ico_s, nua, t_haut, t_bas, t_s, lum_y, lum_h, pl_base, pl_zone, vent, heure;
    float nua_ep = 3.6F, nua_pas = 5.4F;
};
// Accueil B plein écran (Variante A, ADR-0049) : heures 296 unités, soleil 112, pluie 80, températures 22 px avec halo.
// La courbe des températures passe dans le haut-milieu du ciel (104 à 192), laissant la place au soleil et à la pluie en bas.
inline constexpr RangsHeures RANGS_HEURES_ACCUEIL = {0, 0, 0, 104, 192, 22, 0, 0, 0, 0, 286, 15};

// Les rangées de la frise des jours (l'esquisse : friseJours). Celles qui dépendent de la hauteur sont données depuis le BAS.
struct RangsJours {
    float nom, nom_s, ico, ico_s, nua, t_haut;
    float t_bas_depuis_bas, lum_depuis_bas, lum_h, pl_base_depuis_bas, pl_zone, bas1_depuis_bas, bas2_depuis_bas;
    float t_s, bas_s;
};
// Accueil B plein écran (Variante A, ADR-0049) : jours 252 unités en paysage, courbe de 108 à 68 depuis le bas (sans cumul mm).
inline constexpr RangsJours RANGS_JOURS_PAYSAGE = {19, 19, 0, 0, 0, 108, 68, 72, 30, 206, 15, 42, 17, 20, 15};
inline constexpr RangsJours RANGS_JOURS_PORTRAIT = {19, 19, 0, 0, 0, 114, 82, 72, 30, 206, 15, 42, 17, 20, 15};
// La page « 14 jours » (ADR-0034, esquisse D2) : quatorze colonnes pleine page, hautes de 538 unités ; les heures de soleil sous la
// ligne de la lumière, le cumul et le vent en bas.
inline constexpr RangsJours RANGS_JOURS_PAGE = {24, 15, 58, 42, 88, 160, 218, 166, 34, 68, 40, 40, 13, 19, 13};

// Les polices d'une frise (déjà à l'échelle de l'écran).
struct PolicesFrise {
    const dz::Police *temp;   // températures des heures (19)
    const dz::Police *petit;  // vent, heures, cumul, soleil (15)
    const dz::Police *nom;    // nom des jours (18)
    const dz::Police *max;    // maximales (24)
    const dz::Police *min;    // minimales (22)
    const dz::Police *unite;  // « km/h » (13)
    const dz::Police *soleil; // heures de soleil sous la ligne de la lumière (14)
};

// Ce qui se calcule une fois pour une frise des heures : les bords des colonnes, l'ordonnée de chaque température, la courbe.
struct GeoHeures {
    Boite b;
    int n = 0;
    int bord[frises::COLONNES_HEURES_MAX + 1] = {};
    int y_temp[frises::COLONNES_HEURES_MAX] = {}; // INT32_MIN : température inconnue
    int y_avant = 0; // l'ordonnée des points d'avant (Fenetre::avant_temp_dix), INT32_MIN : aucun
    int tmin_dix = 0, amp_dix = 40, y_haut = 0, y_bas = 1; // échelle pour colorer la courbe selon la température
    accueil::CourbeMonotone courbe;
    int ancre = SANS_ANCRE; // la grille des traits de la courbe (trace_courbe) ; posée par le calque du glissé
    // La ligne du gel (la carte Vigie de Home Assistant, vigie-api#401, `freezeLine`) : un pointillé à 0 °C quand les températures de
    // la frise, la colonne « maintenant » comprise, passent sous 0 et au-dessus (`gel`) ; `y_zero` son ordonnée sur l'échelle de la
    // frise (INT32_MIN : inconnue) ; « 0° » à son bout gauche si `etiquette_zero` (sinon la colonne « maintenant » le porte).
    bool gel = false;
    int y_zero = 0;
    bool etiquette_zero = true;
};

GeoHeures geometrie_heures(const Boite &b, const ColonneHeure *c, int n, const RangsHeures &r, int k_pm);

// La place d'une frise qui glisse au doigt (ADR-0035) : ses colonnes sont celles d'une BANDE plus longue que la boîte
// (glisse::Bande : `n_visibles` colonnes dans la largeur de la boîte, mêmes bords que la frise immobile), décalée de `decalage` pixels
// vers la gauche ; `c[0]` est la colonne `premiere` de la bande. Les températures sont posées sur `echelle` (au repos : les extrêmes
// des colonnes visibles, comme la frise immobile ; en mouvement : glisse::echelle). La frise immobile de `n` colonnes est la fenêtre
// { 0, n, 0, extrêmes de c[0..n) } : les surcharges sans fenêtre la prennent, au même pixel qu'avant.
struct Fenetre {
    int premiere = 0;
    int n_visibles = 1;
    int decalage = 0;
    glisse::Etendue echelle;
    // À gauche de la première colonne, hors de la boîte : la colonne « maintenant » de l'accueil B. La courbe des températures part de
    // ces deux points (abscisses en pixels de l'écran, croissantes, à la température `avant_temp_dix`, sur `echelle`) : elle entre
    // dans la colonne « maintenant », qui en dessine sa part. INCONNU_DIX : aucun, la courbe commence à la première colonne.
    int avant_x[2] = {0, 0};
    int avant_temp_dix = visuel::INCONNU_DIX;
};
GeoHeures geometrie_heures(const Boite &b, const ColonneHeure *c, int n, const RangsHeures &r, int k_pm,
                           const Fenetre &f);
// Ce qu'un dessin direct d'une frise pose (ADR-0035, le calque du glissé) : tout, ce qui ne dépend pas de l'échelle des températures
// (préparé d'avance dans la bande du calque), ou seulement ce qui en dépend (courbes, points et températures, dessinés en direct sur le
// calque avec l'échelle mêlée du mouvement). `Tout` est l'ordre d'avant ; les deux autres, posés l'un sur l'autre, donnent le même
// pixel parce que ce qui dépend de l'échelle ne croise rien d'autre que les formes du fond.
enum class Parties : std::uint8_t { Tout, SansEchelle, Echelle };

// Le vent de la case de maintenant (l'accueil B, 13/12/2026) : le texte d'avant, ou la bande ou la pastille des frises du ciel.
enum class VentMaintenant : std::uint8_t { Texte, Bande, Pastille };

// `etiquette[i]` : « 11h » ou le nom du jour.
void dessiner_heures(const dz::Pinceau &pc, const GeoHeures &g, const ColonneHeure *c, const bool *nouveau_jour,
                     const char (*etiquette)[16], const RangsHeures &r, int k_pm, const visuel::ThemePrincipal &t,
                     const PaletteFrises &p, const PolicesFrise &f, Parties parties = Parties::Tout,
                     VentMaintenant vent_maintenant = VentMaintenant::Texte, bool au_dixieme = false);

// Le vent d'une case sous le ciel (13/12/2026, la carte Vigie de Home Assistant : `windBand`, `windPills`). En bande
// (`pastille` faux) : un rectangle arrondi teinté par la force du vent (ciel_frises::teinte_vent), et dessus, en blanc, d'où il vient,
// sa vitesse sur la ligne de base `base` et, 5 km/h au moins au-dessus d'elle, sa rafale dans une petite pastille sombre, sans
// tiret (« 15 [21] », ADR-0045 ; « raf. 21 » dans la case de maintenant). En pastille : une pastille de verre, le vent et la
// rafale chacun dans la couleur de sa force, en gris sous 20 km/h (visuel::couleur_vent, ADR-0050). `unite` :
// « km/h » après la vitesse (la case de maintenant, les jours), effacé s'il ne tient pas. Rien sans vitesse connue.
struct VentCase {
    int vent_dix_kmh = visuel::INCONNU_DIX;
    int rafales_dix_kmh = visuel::INCONNU_DIX;
    int direction_deg = -1;
    bool unite = false;
    bool maintenant = false;
    bool pastille = false;
};
void vent_en_bande(const dz::Pinceau &pc, int x, int w, int base, const VentCase &v, int k_pm,
                   const visuel::ThemePrincipal &t, const PaletteFrises &p, const PolicesFrise &f);

// La courbe unique des jours posée pour une géométrie (ADR-0036) : ses points à l'écran (un par heure de la série), la courbe, la
// place et le texte de ses étiquettes. À l'appelant, en PSRAM (≈ 10 Ko) : une par géométrie qui dessine la courbe (la frise, une
// tranche de la bande du calque).
struct TraceJours {
    accueil::Pt points[courbe_jours::POINTS_MAX];
    courbe_jours::Courbe courbe;
    courbe_jours::Boite etiquette[courbe_jours::TOURNANTS_MAX];
    bool gardee[courbe_jours::TOURNANTS_MAX] = {};
    char texte[courbe_jours::TOURNANTS_MAX][16] = {}; // 16 comme les autres étiquettes (GCC voit un int)
    int rang[courbe_jours::TOURNANTS_MAX] = {};       // le sommet ou le creux (Serie::tournant) de chaque étiquette
    courbe_jours::Cadre cadre; // l'échelle et les bords de `points` (la ligne du gel le reprend d'un seul tenant)
};

struct GeoJours {
    Boite b;
    int n = 0;
    int bord[frises::COLONNES_JOURS_MAX + 1] = {};
    int y_max[frises::COLONNES_JOURS_MAX] = {}; // INT32_MIN : inconnue
    int y_min[frises::COLONNES_JOURS_MAX] = {};
    int tmin_dix = 0, amp_dix = 60, y_haut = 0, y_bas = 1; // échelle de repli pour colorer les courbes
    accueil::CourbeMonotone haut, bas;                     // vides si une seule valeur connue
    int ancre = SANS_ANCRE; // la grille des traits des courbes (trace_courbe) ; posée par le calque du glissé
    // La courbe unique (ADR-0036) : la série de la frise (ses heures, ses nuits) quand elle a une courbe, sinon nulle (les deux
    // courbes d'avant, au pixel) ; sa trace si cette géométrie la dessine. `haut` et `bas` ne passent alors que par les jours
    // qu'elle ne traverse pas. `premiere` : le rang dans la série de la colonne 0. Les étiquettes
    // restent entre `etiquettes_x_min` et `etiquettes_x_max` : la frise (la bande entière pour une tranche du calque, mode A).
    const courbe_jours::Serie *serie = nullptr;
    TraceJours *trace = nullptr;
    int premiere = 0;
    int etiquettes_x_min = 0, etiquettes_x_max = 0;
    // Les étiquettes de la courbe unique : le plus haut et le plus bas de chaque jour, chacun dans sa colonne (le ciel de l'accueil B,
    // ADR-0041), au lieu des sommets et des creux (la page « 14 jours »).
    bool par_jour = false;
};

// La première colonne est aujourd'hui : le jour local (au fuseau) qui contient `maintenant_s`. Faux sans heure sûre (0).
bool premier_est_aujourdhui(const ColonneJour *c, int n, std::int64_t maintenant_s, const heure::Fuseau &fuseau);
// Le nom de chaque colonne : « Auj. » pour aujourd'hui, sinon « Jeu 10 » (jour court de la langue, capitale, quantième local).
void nommer_jours(const ColonneJour *c, int n, bool premier_aujourdhui, const heure::Fuseau &fuseau, char (*nom)[16]);

// Toutes les colonnes, à l'échelle de toutes (courbe_jours::echelle_de_colonne : les extrêmes des heures des jours que la courbe
// unique traverse, la maximale et la minimale des autres).
GeoJours geometrie_jours(const Boite &b, const ColonneJour *c, int n, const RangsJours &r, int k_pm,
                         const courbe_jours::Serie *serie = nullptr, TraceJours *trace = nullptr);
// `serie` (courbe_jours::preparer, avec une courbe) : sur les jours qu'elle traverse (courbe_jours::sur_la_courbe), la courbe unique
// remplace les maximales et les minimales ; les jours suivants gardent les leurs. Elle est posée dans `trace` (si non nulle) sur
// TOUTE la série, aux bords de la bande (glisse::bord) décalés comme la fenêtre : la même courbe d'une fenêtre, d'une tranche ou
// d'un décalage à l'autre. Son échelle : `f.echelle`.
GeoJours geometrie_jours(const Boite &b, const ColonneJour *c, int n, const RangsJours &r, int k_pm, const Fenetre &f,
                         const courbe_jours::Serie *serie = nullptr, TraceJours *trace = nullptr);
// `premier_aujourdhui` : la première colonne est aujourd'hui (cadre de l'accent).
// `marge_nuit` : ce que la bande de nuit laisse de chaque côté de sa colonne (des tuiles séparées), en pixels.
void formes_jours(Formes &fs, const GeoJours &g, const ColonneJour *c, bool premier_aujourdhui, const RangsJours &r,
                  int k_pm, int sommet_lumiere, const visuel::ThemePrincipal &t, const PaletteFrises &p,
                  int marge_nuit = 0);
// `nom[i]` : « Auj. », « Jeu 10 ». Le voile entre les deux courbes (ou sous la courbe unique : voile_courbe_jours) est posé par
// l'appelant (il garde l'image cuite). La courbe unique : ses traits entre les bords de la fenêtre, un point et la température à
// chaque sommet et chaque creux (au-dessus, au-dessous), les étiquettes rangées sans se chevaucher.
void dessiner_jours(const dz::Pinceau &pc, const GeoJours &g, const ColonneJour *c, bool premier_aujourdhui,
                    const char (*nom)[16], const RangsJours &r, int k_pm, const visuel::ThemePrincipal &t,
                    const PaletteFrises &p, const PolicesFrise &f, Parties parties = Parties::Tout,
                    const bool *dimanche = nullptr);

// Le voile sous la courbe unique de `g` (teinté selon les températures extrêmes de la courbe, 26 % au haut de l'échelle, rien
// 26 unités sous son bas : la planche), de `x_debut` à `x_fin` bornés à la courbe, en bandes de `pas` pixels ; cuit dans `v`.
void voile_courbe_jours(const dz::Pinceau &pc, const GeoJours &g, const RangsJours &r, int k_pm,
                        const visuel::ThemePrincipal &t, int x_debut, int x_fin, int pas, VoileCuit &v);
// La courbe unique est-elle tracée dans `g` ?
inline bool a_courbe_unique(const GeoJours &g) {
    return g.serie != nullptr && g.trace != nullptr && g.trace->courbe.n >= 2;
}

// ---- frises au ciel dessiné (accueil B, ADR-0039) -------------------------------------------------------------------------------
//
// Choix d'Axel du 10/12/2026 (esquisse ciel_frises.js, accueil « B · cases plus larges ») : plus d'icône météo dans les frises. Le temps
// est raconté par un CIEL DESSINÉ, la trame de la page « 72 heures » (visuel_ciel72_trame.hpp) posée sur l'axe des colonnes de la frise
// (ciel_frises.hpp), peint en image ; par-dessus, des formes (les barres de pluie posées sur l'horizon, au pas de la source ; les
// repères, les séparateurs, les en-têtes des jours) et le texte. Positions de l'esquisse, en unités de la 7B depuis le haut de la frise.

// Les cases (13/12/2026, la carte Vigie de Home Assistant, vigie-api main 3ff1afa ; choix d'Axel « A · 6 h, 5 jours », ADR-0042) : une
// case par heure et par jour, à `marge` du bord de sa colonne (deux cases voisines sont à 2 × marge), aux coins de `rayon`. En haut de
// la case, son en-tête (haut de `entete`, coins de `rayon_entete`), doré par le soleil (entete_soleil.hpp) ; dessous, à partir de
// `ciel`, le ciel jusqu'à l'horizon, puis le sol jusqu'en bas, où est le vent. Les températures, leur courbe, la course du soleil et
// la Lune sont posées sur le ciel. Toutes les positions depuis le haut de la frise, sauf celles marquées « depuis le bas ».
struct RangsCielHeures {
    float marge = 2, rayon = 9;
    float entete = 20, rayon_entete = 7,
          heure = 15; // l'en-tête et la ligne de base de l'heure (le nom du jour à minuit)
    float ciel = 22;
    float horizon = 266;                  // Variante A (ADR-0049) : ciel agrandi (heures 296 unités)
    float nappe_centre[3] = {30, 40, 52}; // hautes, moyennes, basses
    float nappe_ep[3] = {10, 14, 18};
    float barre = 80; // pluie bien visible de loin (80 unités max)
    // La courbe du soleil et la lumière dessous (ADR-0040, ADR-0044, relevée à 112 unités par ADR-0049).
    float soleil_h = 112, trait_soleil = 2.4F;
    float vent = 286;    // la ligne de base du vent, dans le sol
    float lumiere = 262; // non utilisé dans la case Maintenant plein écran
    // Sous le nuage : gouttes agrandies sur tout le ciel avec fondu progressif (Option A, Variante 3).
    float signes = 62, signes_bas = 228;
    float eclair = 58, eclair_bas = 80;
    float brume = 20;
    int pas_signes_s = 900; // les signes au quart d'heure, là où AROME-PI le donne
};
inline constexpr RangsCielHeures RANGS_CIEL_HEURES = {};

struct RangsCielJours {
    float marge = 2, rayon = 10;
    float entete = 22, rayon_entete = 8, nom = 17; // l'en-tête et la ligne de base du nom du jour
    float ciel = 24;
    // L'horizon, à `horizon_depuis_bas` du bas (frise de 252 unités à la 7B -> horizon à 224 sans cumul mm).
    float horizon = 224, horizon_depuis_bas = 28;
    float nappe_centre[3] = {32, 42, 54};
    float nappe_ep[3] = {10, 14, 18};
    float barre = 84;
    float soleil_h = 96, trait_soleil = 2.4F;
    float cumul_depuis_bas = 27, vent_depuis_bas = 8;
    float signes = 62, signes_bas = 192;
    float eclair = 50, eclair_bas = 70;
    float brume = 20;
    int pas_signes_s = 3600; // les signes à l'heure : un quart d'heure n'y a qu'un pixel et demi
};
inline constexpr RangsCielJours RANGS_CIEL_JOURS = {};

// Les rangs d'une frise des jours haute de `hauteur_unites` : l'horizon à sa place depuis le bas.
inline RangsCielJours avec_hauteur(RangsCielJours r, float hauteur_unites) {
    r.horizon = hauteur_unites - r.horizon_depuis_bas;
    return r;
}

// Un texte posé par sa ligne de base sur le ciel, avec un liseré sombre (quatre copies décalées d'`ep` pixels, à la teinte `halo` du
// ciel) : lisible sur le ciel clair comme sur les nuages (l'esquisse : haloT ; la page « 72 heures » a le même).
void texte_halo(const dz::Pinceau &pc, const dz::Police &p, const char *s, int x, int base, int w,
                lv_text_align_t align, std::uint32_t rgb, int ep);

// L'axe d'une frise : le début de chaque colonne de sa bande et la fin de la dernière (`n_total` + 1 instants) ; son ciel composé.
struct AxeCiel {
    const std::int64_t *instants = nullptr;
    int n_total = 0;
    const ciel_frises::Frises *f = nullptr;
    // Aucun signe sous le nuage avant cet instant (0 : partout) : le passé du jour est éteint dans l'image du ciel, et un signe posé
    // par-dessus y serait en pleine couleur.
    std::int64_t signes_depuis_s = 0;
    // Maintenant (0 : inconnu) : la barre des tranches de la pluie part d'ici, et la case qui le contient ne dit pas sa quantité.
    std::int64_t maintenant_s = 0;
    // La pluie et le vent du ciel (13/12/2026) : le voile est dans l'image du ciel (ciel_frises::Supplement), les barres n'y sont
    // alors pas posées.
    ciel_choix::Pluie pluie = ciel_choix::Pluie::Voile;
    ciel_choix::Vent vent = ciel_choix::Vent::Bande;
    // Vigilances officielles Vigie affichées graphiquement dans la frise (rubans, badges, cadres O/R ; ADR-0049).
    const vigie::AlertesFrises *alertes = nullptr;
};

// Les cases d'une frise sans ciel (pas de données, pas de lieu, ou la frise qui suit le doigt sans calque) : le verre de chaque case,
// sous son en-tête, aux bords de `bord` (n colonnes), de `y` à `y + h`.
void verre_des_cases(Formes &fs, const int *bord, int n, float y, float h, float marge, float rayon,
                     const frises::Teinte &verre);
// Les en-têtes des cases (`n` colonnes aux bords `bord`), chacun teint par la part de soleil de sa colonne (`soleil_pm`, indexé comme
// elles ; entete_soleil::teinte).
void entetes_des_cases(Formes &fs, const int *bord, int n, float y, float h, float marge, float rayon,
                       const int *soleil_pm);
// Les formes posées sur la frise des heures, pour les colonnes [premiere, premiere + g.n) de la bande (aux bords de `g`) : l'en-tête
// de chaque case (`soleil_pm` : la part de soleil de chaque heure), le pointillé d'un nouveau jour entre deux cases ; sur le ciel, les
// barres de pluie sur l'horizon (selon le choix de la pluie), les repères des quarts d'heure (là où AROME-PI les donne), le point du
// lever et du coucher du soleil et de la Lune. `verre` : les cases sans image du ciel, leur verre. `nouveau_jour`, `soleil_pm` :
// indexés comme les colonnes de `g`.
void formes_ciel_heures(Formes &fs, const GeoHeures &g, int premiere, const AxeCiel &a, const bool *nouveau_jour,
                        const int *soleil_pm, bool verre, const RangsCielHeures &r, int k_pm,
                        const visuel::ThemePrincipal &t, const PaletteFrises &p);
// Ce qui tombe sous le nuage d'une frise (ADR-0037, brique ui_sous_nuage). À dessiner AVANT l'échelle (voile, courbe, températures) :
// des flocons posés sur « 2° » le rendaient illisible.
void signes_des_heures(const dz::Pinceau &pc, const GeoHeures &g, int premiere, const AxeCiel &a,
                       const RangsCielHeures &r, int k_pm);
void signes_des_jours(const dz::Pinceau &pc, const GeoJours &g, int premiere, const AxeCiel &a, const RangsCielJours &r,
                      int k_pm);
// Le dessin de la frise des heures sur son ciel, sans l'échelle des températures ni ce qui tombe : le vent et ses rafales ; dans l'en-tête, l'heure, ou le nom du jour à l'accent au premier pas d'un jour
// (`nom_jour`). `c`, `nouveau_jour`, `etiquette`, `nom_jour` : indexés comme les colonnes de `g`.
void dessiner_ciel_heures(const dz::Pinceau &pc, const GeoHeures &g, int premiere, const AxeCiel &a,
                          const ColonneHeure *c, const bool *nouveau_jour, const char (*etiquette)[16],
                          const char (*nom_jour)[16], const RangsCielHeures &r, int k_pm,
                          const visuel::ThemePrincipal &t, const PaletteFrises &p, const PolicesFrise &f,
                          const bool *dimanche = nullptr);
// Les degrés de la hauteur réelle (15/12/2026, ADR-0044, la carte : `peaks`, `sun.marks`, le chiffre de la Lune) posés sur le ciel d'une
// frise des heures ou de la case « maintenant » (colonnes [premiere, premiere + g.n) de l'axe `a`) : au sommet de l'arc de chaque jour la
// hauteur maximale du soleil (dedans quand l'arc est haut), à côté du disque de chaque Lune sa hauteur au transit (si Vigie la donne),
// et, `echelle` (la case « maintenant » seulement, la première de la carte), « 30° » et « 60° » au bord gauche des deux graduations que
// la trame trace sur toute la bande. Rien sans hauteurs posées (`Frises::hauteurs`).
void degres_du_ciel_heures(const dz::Pinceau &pc, const GeoHeures &g, int premiere, const AxeCiel &a,
                           const RangsCielHeures &r, int k_pm, const PolicesFrise &f, bool echelle);
// Les signes sous le nuage (gouttes, bruine, flocons, grêle, éclair, brouillard) d'une seule colonne entre `x0` et `x1` (la case
// « Maintenant » plein écran, ADR-0049).
void signes_du_ciel_heures(const dz::Pinceau &pc, int x0, int x1, int y, const AxeCiel &a, const RangsCielHeures &r,
                           int k_pm);
// Badge icône d'une vigilance officielle Vigie (fond `fond`, contour sombre `bordure`, icône du phénomène teintée `encre`).
void badge_alerte_frise(const dz::Pinceau &pc, int x, int y, int w, int h, int rayon, int bordure, std::uint32_t fond,
                        std::uint32_t encre, vigie::Phenomene phenomene);
// Les formes de la frise des jours : l'en-tête de chaque case (`soleil_pm` : la part de soleil de chaque jour) ; sur le ciel, les
// barres de pluie sur l'horizon (selon le choix de la pluie) et le lever et le coucher de la Lune. `verre` : comme les heures.
void formes_ciel_jours(Formes &fs, const GeoJours &g, int premiere, const AxeCiel &a, const int *soleil_pm, bool verre,
                       const RangsCielJours &r, int k_pm, const visuel::ThemePrincipal &t, const PaletteFrises &p);
// Le dessin de la frise des jours sur son ciel, sans l'échelle ni ce qui tombe (colonnes [premiere, premiere + g.n) de l'axe `a`) : le
// nom du jour dans l'en-tête, le cumul de pluie, le vent.
void dessiner_ciel_jours(const dz::Pinceau &pc, const GeoJours &g, int premiere, const AxeCiel &a, const ColonneJour *c,
                         const char (*nom)[16], const RangsCielJours &r, int k_pm, const visuel::ThemePrincipal &t,
                         const PaletteFrises &p, const PolicesFrise &f, const bool *dimanche = nullptr);

// ---- les styles « Nuages » et « Classique » des frises (ADR-0054) --------------------------------------------------------------------
//
// À la place du ciel dessiné, dans les mêmes cases : mêmes en-têtes dorés, même vent, mêmes rubans et badges d'alerte. « Nuages » : les
// briques des frises d'avant le ciel (icône, nuages par étage, courbe, lumière, pluie), celles de la page « 14 jours ». « Classique » :
// une tuile par heure et par jour, sans courbe. Comme pour le ciel, `formes_*` va dans l'image cuite, `dessiner_*` est le reste, sauf la
// courbe et ses températures (`dessiner_heures` et `dessiner_jours`, Parties::Echelle, « Nuages » seul).
inline constexpr RangsHeures RANGS_HEURES_NUAGES = {53, 36, 75, 122, 178, 22, 190, 28, 266, 34, 286, 15};
inline constexpr RangsJours RANGS_JOURS_NUAGES = {17, 15, 52, 30, 72, 119, 116, 88, 9, 26, 14, 45, 8, 19, 15};
// Le milieu de l'icône et les lignes de base des textes ; les jours pour une frise haute de HAUTEUR_CLASSIQUE_JOURS unités.
struct RangsClassique {
    float ico, ico_s, temp, pluie, soleil;
};
inline constexpr float HAUTEUR_CLASSIQUE_JOURS = 252;
inline constexpr RangsClassique RANGS_CLASSIQUE_HEURES = {80, 48, 156, 218, 0};
inline constexpr RangsClassique RANGS_CLASSIQUE_JOURS = {62, 48, 126, 164, 200};
// `c` et `nouveau_jour` : la première colonne de `g`, au rang `premiere` de l'axe `a`.
void formes_style_heures(Formes &fs, ciel_choix::Style style, const GeoHeures &g, int premiere, const AxeCiel &a,
                         const ColonneHeure *c, const bool *nouveau_jour, const int *soleil_pm, int sommet_lumiere,
                         int k_pm, const visuel::ThemePrincipal &t, const PaletteFrises &p);
void dessiner_style_heures(const dz::Pinceau &pc, ciel_choix::Style style, const GeoHeures &g, int premiere,
                           const AxeCiel &a, const ColonneHeure *c, const bool *nouveau_jour,
                           const char (*etiquette)[16], const char (*nom_jour)[16], int k_pm,
                           const visuel::ThemePrincipal &t, const PaletteFrises &p, const PolicesFrise &f,
                           const bool *dimanche);
void formes_style_jours(Formes &fs, ciel_choix::Style style, const GeoJours &g, int premiere, const AxeCiel &a,
                        const ColonneJour *c, const int *soleil_pm, int sommet_lumiere, int k_pm,
                        const visuel::ThemePrincipal &t, const PaletteFrises &p);
void dessiner_style_jours(const dz::Pinceau &pc, ciel_choix::Style style, const GeoJours &g, int premiere,
                          const AxeCiel &a, const ColonneJour *c, const char (*nom)[16], int k_pm,
                          const visuel::ThemePrincipal &t, const PaletteFrises &p, const PolicesFrise &f,
                          const bool *dimanche);

// Une longueur de l'esquisse (unités de la 7B) -> pixels.
inline int u(float unites, int k_pm) {
    const float v = unites * static_cast<float>(k_pm) / 1000.0F;
    return static_cast<int>(v >= 0 ? v + 0.5F : v - 0.5F);
}
inline float uf(float unites, int k_pm) { return unites * static_cast<float>(k_pm) / 1000.0F; }

} // namespace ecran::frises_ui
