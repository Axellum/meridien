// En-tête INTERNE de l'écran principal (ui_principal*.cpp) : l'état partagé et ce que les fichiers de zone se prêtent. Rien
// d'autre ne l'inclut. Le code a été réparti par zone sans changer une ligne (lot L18) ; l'API est dans ui_principal.h.
#pragma once

#include "ui_principal.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string_view>

#include "ecran/accueil.hpp"
#include "ecran/accueil_b.hpp"
#include "ecran/accueil_bande_pluie.hpp"
#include "ecran/accueil_cartes.hpp"
#include "ecran/age_meteo.hpp"
#include "ecran/frises_glisse.hpp"
#include "ecran/heure_lieu.hpp"
#include "ecran/i18n.hpp"
#include "ecran/meteo_wmo.hpp"
#include "ecran/roue_commande.hpp"
#include "ecran/soleil.hpp"
#include "ecran/visuel_astres.hpp"
#include "ecran/visuel_dates.hpp"
#include "ecran/visuel_echelles.hpp"
#include "textes_principal.h"
#include "ui_frises.h"
#include "ui_meteo_dessin.h"
#include "ui_meteo_icones.h"
#include "ui_ressources.h"

namespace ecran {
namespace principal {

using namespace visuel;
namespace dz = dessin;
using dz::Police;

// Briques partagées avec la page « 14 jours » (ui_frises.h) : l'empreinte, le dégradé global et le voile cuit entre deux courbes.
using frises_ui::DegradeGlobal;
using frises_ui::Empreinte;
using frises_ui::voile_entre;
using frises_ui::VoileCuit;

// Les zones de l'écran. L'accueil B (ADR-0032) ajoute les tuiles, la carte du soleil et la colonne de la pluie de l'heure ; il laisse
// le bandeau vide (caché). L'horloge en vedette n'utilise que les six premières.
enum Zone { Z_BARRE, Z_HORLOGE, Z_MAINTENANT, Z_HEURES, Z_BANDEAU, Z_SEMAINE, Z_TUILES, Z_SOLEIL, Z_PLUIE, Z_NOMBRE };

struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
};

// Où et comment la pastille de l'alerte officielle est dessinée (calculé quand elle change : placer_pastille_officielle).
// Les décalages `x_*` sont relatifs au bord gauche de la pastille ; `w_texte` 0 : pas de texte (place trop juste) ; `d_autres` 0 : pas de « +N ».
struct PlaceOfficielle {
    bool ok = false;
    int x = 0, y = 0, w = 0, h = 0; // en coordonnées d'écran
    int x_texte = 0, w_texte = 0;
    int x_autres = 0, d_autres = 0;
    const dz::Police *police = nullptr;
    char texte[vigie::BANDEAU_TEXTE_CAP + 4] = {};
    char autres[8] = {};
    // Le bandeau d'alerte AGRANDI (orange ou rouge, ADR-0015 règle 1) : une grande carte au lieu d'une puce. Le titre de l'émetteur est
    // alors posé sur deux lignes au plus (`texte`), la fenêtre « 14–22 h » sur la sienne (`fenetre`).
    bool grande = false;
    char fenetre[24] = {};
};

// VOILE_COURBE_JOURS : sous la courbe unique des jours de l'accueil B (ADR-0036). Une image par voile : LVGL pose une image après le
// rappel qui l'a demandée, deux voiles qui partageraient la leur la referaient sous le dessin du premier.
enum : std::uint8_t { VOILE_HEURES, VOILE_JOURS, VOILE_COURBE_JOURS, VOILE_NOMBRE };

struct Vue {
    const ThemePrincipal *theme = &kThemeCiel;
    int largeur = 0, hauteur = 0;
    bool portrait = false;
    float echelle = 1.0F;
    Police heure, temperature, titre, corps, petit, mini;
    Police
        micro; // le plus petit : seulement la pastille « sur la normale » (ADR-0029), pour tenir à côté de celle du mode
    // Accueil B (ADR-0032) : les tailles de l'esquisse qui n'ont pas de nom au-dessus (voir creer_polices_b).
    Police b22, b18, b16, b10;
    lv_obj_t *ecran = nullptr;
    lv_obj_t *zone[Z_NOMBRE] = {};
    lv_obj_t *pastille =
        nullptr; // pastille de l'alerte officielle : se dessine et reçoit l'appui (cachée sans alerte en vigueur)
    lv_obj_t *anneau = nullptr;
    PlaceOfficielle officielle;
    Rect rect[Z_NOMBRE];
    EntreesPrincipal e = {};
    char date[64] = {};
    char date_attente[64] = {};
    std::uint32_t empreinte[Z_NOMBRE] = {};
    std::uint32_t empreinte_ciel = 0;
    visuel::CielStable ciel_stable;      // l'ambiance du ciel ne change que sur deux relevés (visuel::stabiliser_ciel)
    std::uint32_t changements_ciel = 0;  // changements de ciel (chacun repeint tout l'écran), pour le journal
    lv_draw_buf_t *ciel_image = nullptr; // le ciel tramé (voir appliquer_ciel)
    // Le verre des grandes cartes (heures, cinq jours ou pluie) est cuit dans l'image du ciel (voir cuire_verre) : ces rectangles
    // sont ceux déjà peints, que carte_de_verre ne redessine plus. `nb_verre` 0 : rien de cuit, le verre se dessine comme avant.
    Rect verre[2];
    int nb_verre = 0;
    std::uint32_t cle_verre = 0;
    std::uint32_t ciel_haut = 0, ciel_bas = 0; // les couleurs avec lesquelles l'image du ciel a été remplie
    VoileCuit voile[VOILE_NOMBRE];             // les voiles des heures et des jours, cuits (voir voile_entre)
    bool est_accueil = false;                  // la composition de l'accueil ; faux : celle de l'horloge en vedette
    int extra_h = 0; // hauteur de référence gagnée au-delà de 720 (la 7B) : elle va à la carte des jours
    ThemePrincipal theme_gris = kThemeCiel; // le thème de la météo périmée (accueil::theme_grise)
    accueil::EpisodePluie pluie;            // la pluie à annoncer dans le bandeau (recalculée à chaque mise à jour)
    // Le mode automatique (ADR-0023) : ce qui a été décidé, la composition de la zone du bas qui en découle et ses rectangles.
    accueil::Presentation mode;
    accueil::Composition composition = accueil::Composition::Normale;
    std::uint32_t cle_disposition =
        0; // composition + alerte + tuile : quand elle change, les rectangles sont recalculés
    accueil::BandePluie
        bande; // la bande de pluie de la ligne centrale (ADR-0027) : une barre par quart d'heure ; `presente` faux : rien
    Rect rect_alerte;                 // la grande carte d'alerte (composition d'alerte) ; vide sinon
    Rect rect_tuile;                  // la tuile de pluie à côté d'elle ; vide sinon
    bool bas_en_bande = false;        // la zone du bas est la bande réduite des cinq jours
    bool alerte_dans_bandeau = false; // une alerte (officielle, ou déduite de la météo) occupe le bandeau
    bool tuile_dit_quelque_chose =
        false; // la composition d'alerte a de quoi remplir la tuile (pluie, ou données périmées)
    // Accueil B (ADR-0032) : la mise en page en pixels (noyau pur accueil_b::disposer), son échelle (millièmes : 1000 sur la 7B) et
    // si l'image du fond porte déjà les formes (lueurs, cadres, traits des nuages, bâtonnets ; voir cuire_verre).
    accueil_b::Disposition b;
    bool b_cuit = false;
    int diametre_anneau = 88;
    int objets = 0;
    void (*appui_long)(int32_t x, int32_t y) = nullptr;
    void (*ouvrir_alertes)() = nullptr;
    void (*toucher_heures)(const visuel::Previsions *previsions) =
        nullptr; // appui court sur la frise des heures (accueil B)
    // appui court sur la frise des jours (accueil B) : `jour`, l'indice dans `previsions->jours` de la colonne touchée (-1 : aucune)
    void (*toucher_jours)(const visuel::Previsions *previsions, int jour) = nullptr;
    bool appui_long_fait = false;
    lv_point_t appui_depart = {0, 0}; // où le doigt s'est posé : un doigt qui a glissé depuis n'ouvre pas la roue
    int seuil_glissement = 0;         // en pixels de l'écran réel (roue_commande.hpp : glissement)
    // Le glissé des frises de l'accueil B (ADR-0035, frises_glisse.hpp) : de combien de pixels chaque frise a glissé (0 : à
    // « maintenant » ; au repos, toujours sur le bord d'une colonne), celle qui suit le doigt, le doigt, le dernier toucher de l'écran.
    int decalage_frise[2] = {0, 0}; // [glisse::Frise::Heures], [glisse::Frise::Jours]
    glisse::Frise frise_en_mouvement = glisse::Frise::Aucune;
    glisse::Doigt doigt;
    bool doigt_pose = false;
    std::uint32_t dernier_toucher_ms = 0; // lv_tick_get()
    // Le calque du glissé (ADR-0035) : pendant le glissé, l'image de toute la bande de la frise (préparée d'avance dans la PSRAM) est
    // déplacée dans un cadre posé sur la frise et la cache ; la frise immobile, dessous, n'est plus repeinte. Créés avec l'écran,
    // cachés au repos. `calque` : la frise qu'il montre (Aucune : caché) ; `calque_repos` : le décalage auquel la frise immobile qu'il
    // cache est restée dans l'image du fond (au lâcher, elle revient alignée sous le calque par une minuterie, puis il se cache).
    lv_obj_t *calque_cadre = nullptr;   // le rectangle de la frise : coupe la bande
    lv_obj_t *calque_image = nullptr;   // la bande, opaque, déclarée couvrante, posée à x = -décalage
    lv_obj_t *calque_echelle = nullptr; // courbes, points, températures : en direct, à l'échelle mêlée
    lv_obj_t *calque_coin[4] = {};      // les coins du verre de la carte qui entrent dans la frise (fixes)
    glisse::Frise calque = glisse::Frise::Aucune;
    int calque_repos[2] = {0, 0};
};

// Une valeur inconnue n'a pas de texte de remplacement : elle est masquée (ADR-0045, ni « — » ni « – » ; contrôlé par
// test/host/controle_tirets.py).

// Texte qui tient dans `largeur` : la première police de la liste qui convient, sinon la dernière, tronquée avec « … ».
struct Ajuste {
    const Police *police;
    char texte[vigie::BANDEAU_TEXTE_CAP +
               4]; // le titre d'une alerte officielle est long (jusqu'à 191 octets), la ville bien moins
};

struct Ctx {
    dz::Pinceau pc;
    int x, y, w, h; // la zone, en coordonnées d'écran
};

constexpr int COLONNES_HEURES = 12;

constexpr int COLONNES_JOURS = 5;

constexpr const char *POINT_MEDIAN = " \xC2\xB7 "; // « · » entre deux morceaux d'une phrase

// ui_principal.cpp
extern bool s_verre_differe;
extern Vue g;
inline int px(int reference) {
    return std::max(1, static_cast<int>(std::lround(static_cast<float>(reference) * g.echelle)));
}

// ui_principal_outils.cpp
void fmt_temp(char *sortie, std::size_t n, int dix);
void fmt_dixieme(char *sortie, std::size_t n, int dix);
ecran::heure::Fuseau fuseau();
ecran::heure::HeureLocale heure_du(std::int64_t instant_s);
// De quand datent les données périmées (ecran/age_meteo.hpp : la même phrase sur tous les écrans).
void phrase_perimee(char *sortie, std::size_t n);
// La même, vide quand la météo est à jour : pour les empreintes et la barre de l'horloge. Valable jusqu'à l'appel suivant.
const char *phrase_perimee_du_moment();
void libelle_meteo(char *sortie, std::size_t n, int code, bool jour);
Ajuste ajuster(std::initializer_list<const Police *> polices, const char *s, int largeur);
void texte_ajuste(const dz::Pinceau &pc, std::initializer_list<const Police *> polices, const char *s, int x,
                  int y_centre, int w, lv_text_align_t align, std::uint32_t rgb);

// ui_principal_donnees.cpp
MomentJour moment_du_jour();
Ambiance ambiance_observee();  // celle du dernier relevé
Ambiance ambiance_du_moment(); // celle du ciel : le dernier relevé, une fois confirmé par le suivant
Alerte alerte_du_jour();
const char *texte_alerte(Alerte a);
Piece piece_alerte(Alerte a);
int premiere_heure();
std::int64_t numero_du_jour_prevu(const JourPrevu &j);
int premier_jour();

// ui_principal_disposition.cpp
void appliquer_disposition();
void fond_de_carte(const Ctx &c, int x, int y, int w, int h, int rayon);

// ui_principal_barre.cpp
int largeur_etat_exemple();
void positionner_pastille_officielle();
void dessiner_barre(const Ctx &c);

// ui_principal_horloge.cpp
void dessiner_horloge(const Ctx &c);
void dessiner_maintenant(const Ctx &c);
void dessiner_semaine(const Ctx &c);

// ui_principal_voiles.cpp
const ThemePrincipal &theme_meteo();
bool en_francais();
void texte_base(const dz::Pinceau &pc, const Police &p, const char *s, int x, int base, int w, lv_text_align_t align,
                std::uint32_t rgb);
void carte_de_verre(const Ctx &c, int rayon);
void point_de_courbe(const dz::Pinceau &pc, const ThemePrincipal &t, int x, int y, int rayon_halo, int rayon);
void tracer_courbe(const dz::Pinceau &pc, const accueil::CourbeMonotone &courbe, const std::uint32_t *teintes,
                   int epaisseur, int pas);

// ui_principal_carte_heure.cpp
void dessiner_barre_accueil(const Ctx &c);
void dessiner_horloge_accueil(const Ctx &c);
void dessiner_maintenant_accueil(const Ctx &c);

// ui_principal_heures.cpp
void dessiner_heures_accueil(const Ctx &c);

// ui_principal_bandeau.cpp
void fond_de_puce(const dz::Pinceau &pc, int x, int y, int w, int h, std::uint32_t rgb, std::uint8_t opa_fond,
                  std::uint8_t opa_bord);
void icone_de_puce(const dz::Pinceau &pc, Piece piece, int x, int y, int h, std::uint32_t rgb);
void puce(const dz::Pinceau &pc, const ThemePrincipal &t, const Rect &r, std::uint32_t rgb, std::uint8_t opa_fond,
          std::uint8_t opa_bord, Piece icone, const char *texte);
void texte_de_pluie(char *sortie, std::size_t n, bool avec_cumul);
void dessiner_bandeau(const Ctx &c);
PlaceOfficielle placer_puce_officielle();
PlaceOfficielle placer_carte_alerte(const Rect &r); // la grande carte de l'alerte orange ou rouge (ADR-0015 règle 1)

// ui_principal_mode_auto.cpp
int dessiner_pastille_mode(const Ctx &c, int x, int largeur_max);
int dessiner_pastille_normale(const Ctx &c, int x, int largeur_max);
std::uint32_t teinte_du_mode(const ThemePrincipal &t);
bool phrase_normale(char *phrase, std::size_t n, std::uint32_t *teinte); // faux : pas de verdict (pas de pastille)
const char *texte_force_pluie(accueil::NiveauPluie n);
void dessiner_bande_jours(const Ctx &c);

// ui_principal_jours.cpp
void dessiner_jours(const Ctx &c);

// ui_principal_b.cpp (l'accueil B, ADR-0032)
int ub(float unites_7b); // une longueur de l'esquisse (unités de la 7B) en pixels de cet écran
bool creer_polices_b(const std::uint8_t *ttf, std::size_t taille);
void disposer_b(); // les rectangles des zones (appelée par appliquer_disposition)
// Le nombre de rangées de pastilles (mode, normale, données périmées, exemple) : 0 si rien à dire, 2 quand une ne suffit pas.
int rangees_b(accueil::Composition composition);
void preparer_b(std::uint32_t *neuf); // les colonnes, les formes à cuire et l'empreinte de chaque zone
void dessiner_b(int zone, const Ctx &c);
void sur_dessin_fond_b(lv_event_t *evenement); // les formes dessinées en direct tant qu'elles ne sont pas cuites
bool cuire_formes_b();                         // peint les formes dans l'image du fond ; vrai si l'image a changé
PlaceOfficielle placer_pastille_b();
bool dans_les_heures_b(int x, int y); // le point (pixels de l'écran) est sur la carte de la frise des heures
bool dans_les_jours_b(int x, int y);  // le point (pixels de l'écran) est sur la frise des jours
bool alerte_sous_b(int x, int y); // le point est sur un ruban/badge d'alerte officielle Vigie (ouvre la page alertes)
// Le glissé des frises (ADR-0035), appelé par sur_toucher : le doigt se pose, bouge, se lève (ou l'appui est perdu).
void glisse_poser(int x, int y);
void glisse_bouger(int x, int y);
void glisse_lever();
bool glisse_appui_court(); // le doigt n'a jamais quitté le seuil de glissement depuis qu'il s'est posé : un appui court
bool glisse_en_cours();    // une frise suit le doigt (l'appui long n'ouvre pas la roue)
void creer_calque_b(lv_obj_t *ecran); // le cadre, la bande, l'échelle et les coins du calque du glissé (cachés)
void dessiner_pastille_b(const dz::Pinceau &pc, lv_obj_t *objet, const lv_area_t &a);

// ui_principal_dessin.cpp
void sur_dessin(lv_event_t *evenement);
void sur_dessin_pastille(lv_event_t *evenement);
void sur_pastille(lv_event_t *evenement);

// ui_principal_toucher.cpp
void sur_toucher(lv_event_t *evenement);
lv_obj_t *creer_zone(lv_obj_t *parent);

// ui_principal_ciel.cpp
void remplir_fond(lv_draw_buf_t *buf, std::uint32_t haut,
                  std::uint32_t bas); // le dégradé tramé, du haut au bas de l'image
// Le même dégradé dans un rectangle de l'image seulement (au même pixel que l'image entière) : une frise recuite seule (ADR-0035).
void remplir_fond_zone(lv_draw_buf_t *buf, std::uint32_t haut, std::uint32_t bas, const lv_area_t &zone);
// Le même dégradé dans les colonnes [x1, x2] d'une AUTRE image, toute sa hauteur, dont le pixel (0, 0) est le pixel (ox, oy) d'un écran
// haut de `hauteur_ecran` lignes : la bande du calque d'une frise et les coins du verre (ADR-0035), au pixel de l'écran.
void remplir_fond_ailleurs(lv_draw_buf_t *buf, std::uint32_t haut, std::uint32_t bas, int x1, int x2, int ox, int oy,
                           int hauteur_ecran);
// Le pixel (x, y) de l'écran (haut de `hauteur_ecran` lignes) du fond tramé de `haut` à `bas` : le même que remplir_fond_ailleurs y
// pose (les coins des cases de la bande du glissé y sont fondus, ADR-0042).
std::uint16_t pixel_du_fond(std::uint32_t haut, std::uint32_t bas, int x, int y, int hauteur_ecran);
void cuire_verre();
void appliquer_ciel();

} // namespace principal
} // namespace ecran
