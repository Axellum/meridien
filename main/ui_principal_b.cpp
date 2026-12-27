// Écran principal, accueil B « la colonne de gauche » (ADR-0032, esquisse validée par Axel le 09/12/2026).
//
//   +-- maintenant ----------+-- pluie de l'heure --+-- heures : une colonne par heure -----------------------+
//   | lieu          [alerte] |  Il pleut, modérée   |  icône, traits des nuages, température, lumière,       |
//   | 10:40  mercredi        |  bâtonnets 5 min     |  pluie, vent, heure                                    |
//   | (icône) 11°  Averse    |  fin vers 11 h 20    |                                                        |
//   | [pastilles]            +----------------------+--------------------------------------------------------+
//   +-- vent --+-- pression --+  sept jours : nom, icône, nuages par 3 h, max / min et bande, lumière,            |
//   +-- humid.-+-- nuages ----+  heures de soleil, pluie heure par heure, cumul, vent                              |
//   +-- soleil : arc, lever, coucher, UV | lune ---------------------------------------------------------------------+
//
// En portrait, la colonne de gauche passe en haut (maintenant, tuiles, soleil), puis les heures et les jours. La mise en page est
// calculée par le noyau pur (accueil_b::disposer, testé sur le PC) en unités de la 7B (1024 x 600), mises à l'échelle par
// min(largeur / 1024, hauteur / 600) ; la place en plus va aux frises. Positions et tailles de texte : celles de l'esquisse.
//
// Deux sortes de dessins (ui_frises.h) : les FORMES (verre des cartes, cadres des tuiles, lueurs des colonnes, traits des nuages,
// points de la lumière, bâtonnets de pluie) sont peintes une fois dans l'image du fond (cuire_formes_b) et ne coûtent plus rien au
// repeint ; le reste (texte, icônes, courbes, flèches, arc du soleil) est dessiné par chaque zone. Rien n'est animé. Une valeur
// inconnue n'est pas dessinée, sans tiret à sa place (ADR-0045) : rien n'est inventé.
#include "ui_principal_interne.h"

#include <cstdlib>
#include <cstring>
#include <new>

#include "ecran/accueil_frises.hpp"
#include "ecran/ciel_frises.hpp"
#include "ecran/entete_soleil.hpp"
#include "ecran/frises_calque.hpp"
#include "ecran/grandeurs.hpp"
#include "ecran/souffle.hpp"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "src/core/lv_obj_event_private.h" // le résultat du test de couverture du calque (l'API publique ne sait que l'affaiblir)
#include "ui_frises.h"

namespace ecran {
namespace principal {

namespace fu = frises_ui;
namespace fr = frises;
namespace gl = glisse;
namespace cj = courbe_jours;
namespace ca = calque;

namespace {

// Les formes de tout l'accueil : environ 1 100 sur la 7B (sept jours de 24 bâtonnets, 24 traits de nuages et une trentaine de points
// de lumière chacun). Au-delà, le journal le dit et le dessin reste juste mais incomplet.
constexpr int FORMES_MAX = 2400;
// Les formes de la frise qui suit le doigt (ADR-0035), dessinées en direct : ses colonnes visibles et leurs deux voisines, au plus
// quinze colonnes des heures (Tab5) ou dix jours. Une colonne des jours en a environ 110.
constexpr int FORMES_GLISSE_MAX = 1400;

// La bande d'une frise pour le calque du glissé (ADR-0035) : l'image RGB565 de toutes ses colonnes, préparée d'avance (PSRAM).
// `cle` : ce que montre l'image entière (0 : rien de prêt) ; `voulue` : ce qu'elle doit montrer, préparée tranche par tranche
// (`tranche` : la prochaine) ; `r` : la bande sur l'écran au décalage 0 (le coin de la frise, la largeur de toutes ses colonnes) ;
// `coin` : les coins du verre de la carte qui entrent dans la frise (RGB565A8, fixes, posés sur la bande) ; `refusee` : la bande pour
// laquelle la mémoire a manqué (pas de nouvel essai tant qu'elle ne change pas).
struct BandeCalque {
    lv_draw_buf_t *image = nullptr;
    std::uint32_t cle = 0;
    std::uint32_t voulue = 0;
    int tranche = 0;
    Rect r;
    lv_draw_buf_t *coin[4] = {};
    Rect r_coin[4];
    int n_coins = 0;
    std::uint32_t refusee = 0;
};

// La hauteur des barres de la pluie par 5 min de la colonne « Maintenant », posées sur l'horizon, en unités (Variante A, ADR-0049).
constexpr float ZONE_PLUIE_MAINTENANT = 56;

// Le ciel dessiné des frises au repos (ADR-0039) : trois images RGB565A8 (PSRAM), peintes dans l'image du fond comme des formes
// (Forme::IMAGE). Leur masque arrondit leurs coins (calque::couverture), au pixel des coins fixes du calque.
enum ImageCiel { CIEL_MAINTENANT, CIEL_HEURES, CIEL_JOURS, CIEL_NOMBRE };
struct CielRepos {
    lv_draw_buf_t *image = nullptr;
    std::uint32_t cle = 0; // ce qu'elle montre (0 : rien)
};

// Les formes par carte : chacune a son empreinte, une carte n'est repeinte que si les siennes changent. La frise des heures est à
// part de sa carte (le verre, la colonne de la pluie de l'heure) : c'est elle seule qui glisse.
enum Groupe { G_CARTE, G_TUILES, G_SOLEIL, G_HEURES, G_FRISE_H, G_JOURS, G_NOMBRE };

// L'état de l'accueil B qui ne tient pas dans la RAM interne : alloué une fois (malloc de plus de 256 octets : la PSRAM), jamais rendu
// (une reconstruction de l'écran le réutilise).
struct EtatB {
    fr::ColonneHeure heures[fr::COLONNES_HEURES_MAX];
    int nh = 0;
    bool nouveau_jour[fr::COLONNES_HEURES_MAX] = {};
    char etiquette[fr::COLONNES_HEURES_MAX][16] = {};
    fr::ColonneJour jours[fr::COLONNES_JOURS_MAX];
    int nj = 0;
    bool aujourdhui = false; // la première colonne des jours est aujourd'hui (plus depuis les cases : elle est retirée)
    bool sans_aujourdhui = false; // aujourd'hui a été retiré des jours (la frise des heures le montre déjà, ADR-0042)
    char nom_jour[fr::COLONNES_JOURS_MAX][16] = {};
    // La part de soleil de chaque heure, de chaque jour et de la case « maintenant » : la teinte de leur en-tête (entete_soleil.hpp).
    int soleil_h[fr::COLONNES_HEURES_MAX] = {};
    int soleil_j[fr::COLONNES_JOURS_MAX] = {};
    int soleil_maintenant = 0;
    fr::PluieHeure pluie;
    fr::BrouillardMesure brouillard; // mesuré par une station proche (ADR-0053)
    // La colonne « maintenant » (la première heure, choix d'Axel du 10/12/2026) : ses données, et la frise des heures posée à sa
    // fenêtre 0 au repos, dont la colonne prend le début de la courbe (ses deux points d'avant, puis les deux premières heures) pour
    // qu'elle se raccorde au pixel à la frise immobile.
    fr::ColonneHeure maintenant;
    fu::GeoHeures geo_h0;
    accueil::CourbeMonotone courbe_maintenant;
    // Le palier seul (la frise a glissé), et ce que la colonne dessine : sa géométrie d'une colonne et sa colonne sans icône, ici et
    // pas sur la pile de la tâche LVGL (tools/pile_statique.py).
    accueil::CourbeMonotone palier_maintenant;
    fu::GeoHeures geo_maintenant;
    fr::ColonneHeure maintenant_sans_icone;
    fu::GeoHeures geo_h;
    fu::GeoJours geo_j;
    int premiere_h = 0, premiere_j = 0; // rang de la première colonne de geo_h et de geo_j (le glissé, ADR-0035)
    // Ce que l'échelle et l'ancre du glissé lisent : la température de chaque heure, les extrêmes de chaque jour, leurs instants.
    int temp_h[fr::COLONNES_HEURES_MAX] = {};
    std::int64_t instant_h[fr::COLONNES_HEURES_MAX] = {};
    int max_j[fr::COLONNES_JOURS_MAX] = {};
    int min_j[fr::COLONNES_JOURS_MAX] = {};
    std::int64_t instant_j[fr::COLONNES_JOURS_MAX] = {};
    fu::Forme formes[FORMES_MAX];
    int nb_formes = 0;
    bool formes_pleines = false;
    fu::Forme formes_glisse[FORMES_GLISSE_MAX]; // la frise qui suit le doigt (g.frise_en_mouvement), dessinée en direct
    int nb_glisse = 0;
    std::uint32_t cle_formes = 0; // ce que montrent les formes (recalculée à chaque préparation)
    std::uint32_t cle_cuite = 0;  // ce que montre l'image du fond
    std::uint32_t ciel_cuit = 0;  // le ciel (couleurs, image) de la dernière cuisson entière
    std::uint32_t groupe[G_NOMBRE] =
        {}; // empreinte des formes par carte (maintenant, tuiles, soleil, heures, frise, jours)
    std::uint32_t groupe_cuit[G_NOMBRE] = {};
    // Le calque du glissé (ADR-0035) : les deux bandes, les formes d'une tranche de bande, et une géométrie de travail (la frise
    // immobile cachée sous le calque, une tranche de bande) qui ne tient pas sur la pile de la tâche LVGL.
    BandeCalque bandes[2];
    fu::Forme formes_bande[FORMES_GLISSE_MAX];
    fu::GeoHeures geo_travail_h;
    fu::GeoJours geo_travail_j;
    fu::VoileCuit
        voile_bande; // mode A : le voile des jours d'une tranche (celui de la frise reste cuit) ; rendu, la bande prête
    fu::VoileCuit voile_bande_courbe; // de même, sous la courbe unique des jours (ADR-0036)
    // La courbe unique des jours (ADR-0036) : la série de toutes les colonnes, et sa trace pour la frise (geo_j) et pour la
    // géométrie de travail (une tranche de bande).
    cj::Serie serie_j;
    fu::TraceJours trace_j;
    fu::TraceJours trace_travail_j;
    // Le ciel dessiné des frises (ADR-0039) : composé une fois pour les deux (du minuit d'aujourd'hui à la fin du dernier jour), les
    // instants des colonnes de chaque bande (ses axes), le nom du jour des heures qui le commencent, le travail d'une colonne de la
    // trame (ici, pas sur la pile de la tâche LVGL) et les trois images au repos.
    ciel_frises::Frises frises;
    std::uint32_t cle_frises = 0;
    std::int64_t axe_h[fr::COLONNES_HEURES_MAX + 1] = {};
    std::int64_t axe_j[fr::COLONNES_JOURS_MAX + 1] = {};
    std::int64_t axe_m[2] = {}; // la colonne « maintenant » : maintenant (au pas de 5 min), une heure plus tard
    char nom_jour_h[fr::COLONNES_HEURES_MAX][16] = {};
    bool dimanche_h[fr::COLONNES_HEURES_MAX] = {};
    bool dimanche_j[fr::COLONNES_JOURS_MAX] = {};
    ciel72::Travail travail;
    CielRepos ciel[CIEL_NOMBRE];
    vigie::AlertesFrises alertes;
    int sommet_lumiere = fr::SOMMET_LUMIERE_MIN; // le haut de l'échelle de la lumière, style « Nuages » (ADR-0054)
};

EtatB *s_etat = nullptr;
// Ce que la colonne « maintenant » montre, ou va montrer à sa prochaine peinture : le palier seul (frise des heures glissée) ou le début
// de la courbe. Le glissé ne repasse pas par les empreintes des zones : suivre_colonne la fait repeindre quand ce n'est plus ce qu'il
// faut, une fois par passage (pas à chaque mouvement, même si plusieurs mouvements arrivent avant la peinture).
bool s_colonne_en_palier = false;

EtatB *etat() {
    if (s_etat == nullptr) {
        void *m = std::malloc(sizeof(EtatB));
        if (m != nullptr) {
            s_etat = new (m) EtatB();
        } else {
            LV_LOG_WARN("ACCUEIL_B : pas de mémoire pour l'état (%u octets)", static_cast<unsigned>(sizeof(EtatB)));
        }
    }
    return s_etat;
}

// La palette des frises ; grisée quand la météo est périmée, comme le thème de la météo (accueil::theme_grise).
const fr::PaletteFrises &palette() {
    static fr::PaletteFrises grisee = {};
    static const fr::PaletteFrises *source = nullptr;
    static std::uint32_t fond = 0;
    const fr::PaletteFrises &p = fr::palette_de(*g.theme);
    if (!g.e.meteo.perimee) {
        return p;
    }
    if (source != &p || fond != g.theme->carte) {
        grisee = fr::palette_grisee(p, g.theme->carte);
        source = &p;
        fond = g.theme->carte;
    }
    return grisee;
}

// Le thème et la palette de ce qui s'écrit DANS les cases (« Maintenant », heures, jours). Leur ciel est sombre dans tous les thèmes :
// le thème clair, écrit en noir pour un fond clair, y perdait l'heure et les noms des jours. Seul le fond de page le suit.
const ThemePrincipal &theme_cases() {
    static ThemePrincipal gris = {};
    static const ThemePrincipal *source = nullptr;
    const ThemePrincipal &t = fr::theme_des_cases(*g.theme);
    if (!g.e.meteo.perimee || &t == g.theme) {
        return &t == g.theme ? theme_meteo() : t;
    }
    if (source != &t) {
        gris = accueil::theme_grise(t);
        source = &t;
    }
    return gris;
}

const fr::PaletteFrises &palette_cases() {
    static fr::PaletteFrises grisee = {};
    static bool prete = false;
    if (&fr::theme_des_cases(*g.theme) == g.theme) {
        return palette();
    }
    if (!g.e.meteo.perimee) {
        return fr::PALETTE_CASES_THEME_CLAIR;
    }
    if (!prete) {
        grisee = fr::palette_grisee(fr::PALETTE_CASES_THEME_CLAIR, visuel::kThemeCiel.carte);
        prete = true;
    }
    return grisee;
}

// Le pinceau des cases : les signes sous les nuages prennent leurs teintes dans son thème.
dz::Pinceau pinceau_cases(lv_layer_t *couche) { return {couche, &fr::theme_des_cases(*g.theme)}; }

Rect en_rect(const accueil_b::Rect &r) { return {r.x, r.y, r.w, r.h}; }

bool vide(const Rect &r) { return r.w <= 0 || r.h <= 0; }

// Texte posé par sa ligne de base et centré sur `cx`.
void texte_centre(const dz::Pinceau &pc, const Police &p, const char *s, int cx, int base, int w, std::uint32_t rgb) {
    texte_base(pc, p, s, cx - w / 2, base, w, LV_TEXT_ALIGN_CENTER, rgb);
}

// Texte posé par sa ligne de base et aligné à droite sur `x_droite`.
void texte_droite(const dz::Pinceau &pc, const Police &p, const char *s, int x_droite, int base, int w,
                  std::uint32_t rgb) {
    texte_base(pc, p, s, x_droite - w, base, w, LV_TEXT_ALIGN_RIGHT, rgb);
}

// Valeur et unité (« 24 km/h ») posées par leur ligne de base à partir de `x` ; rend le bord droit.
int valeur_unite(const dz::Pinceau &pc, const Police &pv, const char *valeur, const Police &pu, const char *unite,
                 int x, int base, std::uint32_t rgb) {
    const int wv = dz::largeur_texte(pv, valeur);
    texte_base(pc, pv, valeur, x, base, wv + ub(4), LV_TEXT_ALIGN_LEFT, rgb);
    int fin = x + wv;
    if (unite != nullptr && unite[0] != '\0') {
        const int wu = dz::largeur_texte(pu, unite);
        texte_base(pc, pu, unite, fin + ub(3), base, wu + ub(4), LV_TEXT_ALIGN_LEFT, rgb);
        fin += ub(3) + wu;
    }
    return fin;
}

std::int64_t jour_local(std::int64_t instant_s) { return ecran::heure::numero_jour_local(instant_s, fuseau()); }

// L'heure dans une phrase : « 11 h 20 » en français, « 11:20 » ailleurs.
void heure_phrase(char *sortie, std::size_t n, std::int64_t instant_s) {
    accueil::formater_heure_phrase(heure_du(instant_s), en_francais(), sortie, n);
}

// Première lettre en capitale (ASCII seulement : « jeu » -> « Jeu » ; « Çar » l'est déjà).
void capitale(char *s) {
    if (s[0] >= 'a' && s[0] <= 'z') {
        s[0] = static_cast<char>(s[0] - 'a' + 'A');
    }
}

} // namespace

int ub(float unites_7b) { return fu::u(unites_7b, g.b.k_pm); }

// ---- polices --------------------------------------------------------------------------------------------------------------------
//
// Les tailles de l'esquisse (unités de la 7B) : l'heure 52, la température 34 (38 en portrait), les valeurs 24 et 22, le lieu, le
// texte du moment et les températures des heures 19, la date et les noms des jours 18, l'arc du soleil 16, le petit texte 15, 14 et
// 13, les lettres de la boussole et des étages de nuages 10. Onze polices, partagées avec les autres pages quand la taille est la même.

namespace {
Police police_b(const std::uint8_t *ttf, std::size_t taille, float unites) {
    Police p;
    p.px = std::max(6, ub(unites));
    p.f = ressources::police(ttf, taille, p.px);
    return p;
}
} // namespace

bool creer_polices_b(const std::uint8_t *ttf, std::size_t taille) {
    g.b.k_pm = accueil_b::disposer(g.largeur, g.hauteur, 1).k_pm;
    g.heure = police_b(ttf, taille, 52);
    g.temperature = police_b(ttf, taille, g.portrait ? 38 : 34);
    g.titre = police_b(ttf, taille, 24);
    g.corps = police_b(ttf, taille, 19);
    g.petit = police_b(ttf, taille, 15);
    g.mini = police_b(ttf, taille, 14);
    g.micro = police_b(ttf, taille, 13);
    g.b22 = police_b(ttf, taille, 22);
    g.b18 = police_b(ttf, taille, 18);
    g.b16 = police_b(ttf, taille, 16);
    g.b10 = police_b(ttf, taille, 10);
    return g.heure.f != nullptr && g.temperature.f != nullptr && g.titre.f != nullptr && g.corps.f != nullptr &&
           g.petit.f != nullptr && g.mini.f != nullptr && g.micro.f != nullptr && g.b22.f != nullptr &&
           g.b18.f != nullptr && g.b16.f != nullptr && g.b10.f != nullptr;
}

// ---- mise en page ---------------------------------------------------------------------------------------------------------------

void disposer_b() {
    g.b = accueil_b::disposer(g.largeur, g.hauteur, rangees_b(g.composition));
    const accueil_b::Disposition &d = g.b;
    // Plein écran (Variante A, ADR-0049) : l'ancienne colonne de gauche est supprimée.
    g.rect[Z_BARRE] = {};
    g.rect[Z_HORLOGE] = {};
    g.rect[Z_MAINTENANT] = {};
    g.rect[Z_TUILES] = {};
    g.rect[Z_SOLEIL] = {};
    g.rect[Z_PLUIE] = en_rect(d.colonne);
    g.rect[Z_HEURES] = en_rect(d.frise);
    g.rect[Z_SEMAINE] = en_rect(d.jours);
    g.rect[Z_BANDEAU] = en_rect(d.legende); // barre centrale : ville, pastilles d'état, légende de la pluie
    g.extra_h = 0;
    g.bas_en_bande = false;
    g.rect_alerte = {};
    g.rect_tuile = {};
}

// ---- pastilles -------------------------------------------------------------------------------------------------------------------

namespace {

// Une pastille de verre teinté (fond 20 %, filet 65 %) avec son texte en `petit`, jamais réduit (consigne du 09/12/2026) : coupé par
// « … » si `largeur` ne suffit pas. Rend le bord droit (`x` si rien n'a été dessiné).
int pilule(const dz::Pinceau &pc, int x, int cy, int largeur, const char *texte, std::uint32_t teinte) {
    const int h = ub(26);
    const int pad = ub(10);
    if (texte == nullptr || texte[0] == '\0' || largeur <= 2 * pad) {
        return x;
    }
    const Ajuste a = ajuster({&g.petit}, texte, largeur - 2 * pad);
    const int w_texte = std::min(largeur - 2 * pad, dz::largeur_texte(*a.police, a.texte));
    const int w = w_texte + 2 * pad;
    fond_de_puce(pc, x, cy - h / 2, w, h, teinte, 51, 166);
    dz::texte(pc, *a.police, a.texte, x + pad, cy - dz::hauteur_ligne(*a.police) / 2, w_texte + ub(4),
              LV_TEXT_ALIGN_LEFT, g.theme->texte);
    return x + w;
}

int largeur_pilule(const char *texte) {
    return texte == nullptr || texte[0] == '\0' ? 0 : dz::largeur_texte(g.petit, texte) + 2 * ub(10);
}

// Les textes des pastilles et leurs largeurs : le mode (et « Auto en pause »), la normale, les données périmées (forme longue et
// courte), « Exemple ».
struct TextesPastilles {
    const char *mode = "";
    const char *pause = "";
    char normale[96] = {};
    std::uint32_t teinte_normale = 0;
    char perimee[96] = {};
    const char *courte = "";
    const char *exemple = "";
    accueil_b::Mesures m;
};

void textes_pastilles(TextesPastilles *t) {
    const VueMeteo &m = g.e.meteo;
    const char *mode = accueil::phrase_pastille(g.mode.raison, g.mode.profil);
    t->mode = mode != nullptr && mode[0] != '\0' ? texte_principal::t(mode) : "";
    t->pause = g.mode.epingle ? texte_principal::t(accueil::PHRASE_AUTO_EN_PAUSE) : "";
    if (!phrase_normale(t->normale, sizeof t->normale, &t->teinte_normale)) {
        t->normale[0] = '\0';
    }
    if (m.perimee) {
        t->courte = texte_principal::t(texte_principal::kPerimee);
        phrase_perimee(t->perimee, sizeof t->perimee);
    }
    t->exemple = m.exemple ? texte_principal::t(texte_principal::kExemple) : "";
    t->m.w[accueil_b::P_MODE] = largeur_pilule(t->mode);
    t->m.w[accueil_b::P_PAUSE] = t->pause[0] != '\0' ? dz::largeur_texte(g.mini, t->pause) : 0;
    t->m.w[accueil_b::P_NORMALE] = largeur_pilule(t->normale);
    t->m.w[accueil_b::P_PERIMEE] = largeur_pilule(t->perimee);
    t->m.perimee_courte = largeur_pilule(t->courte);
    t->m.w[accueil_b::P_EXEMPLE] = largeur_pilule(t->exemple);
}

// Le triangle d'alerte d'une pastille pleine (la police n'a pas « ⚠ ») : `x`, `y` le coin haut gauche d'une boîte de 14 unités.
void triangle_alerte(const dz::Pinceau &pc, int x, int y, std::uint32_t rgb, std::uint32_t fond) {
    dz::triangle(pc, x + ub(7), y, x + ub(14), y + ub(13), x, y + ub(13), rgb);
    const int tige = std::max(1, ub(1.6F));
    dz::rect(pc, x + ub(6.3F), y + ub(4), tige, ub(5), 0, fond);
    dz::rect(pc, x + ub(6.3F), y + ub(10.2F), tige, tige, 0, fond);
}

// La place de la pastille d'alerte en haut à droite de la carte « maintenant » `carte` pour le texte `texte` (et « +N ») : pleine,
// de la couleur du niveau, comme l'esquisse. Le lieu garde au moins 35 % de la carte.
PlaceOfficielle placer_pilule_alerte(const Rect &carte, const char *texte, unsigned autres) {
    PlaceOfficielle p;
    if (vide(carte)) {
        return p;
    }
    p.h = ub(26);
    p.y = carte.y + ub(8);
    const int droite = carte.x + carte.w - ub(10);
    const int largeur_max = carte.w - ub(10) - std::max(ub(36) + carte.w * 35 / 100, carte.w / 2);
    int d_autres = 0;
    if (autres > 0) {
        std::snprintf(p.autres, sizeof p.autres, "+%u", autres);
        d_autres = std::max(ub(20), dz::largeur_texte(g.micro, p.autres) + ub(8));
    }
    const int x_texte = ub(28);
    const int fixe = x_texte + ub(10) + (d_autres > 0 ? d_autres + ub(6) : 0);
    const int texte_max = largeur_max - fixe;
    if (texte_max >= ub(30) && texte != nullptr && texte[0] != '\0') {
        const Ajuste a = ajuster({&g.petit, &g.mini, &g.micro}, texte, texte_max);
        std::snprintf(p.texte, sizeof p.texte, "%s", a.texte);
        p.police = a.police;
        p.w_texte = std::min(texte_max, dz::largeur_texte(*a.police, a.texte));
        p.x_texte = x_texte;
    }
    p.w = (p.w_texte > 0 ? x_texte + p.w_texte : ub(24)) + ub(10) + (d_autres > 0 ? d_autres + ub(6) : 0);
    if (d_autres > 0) {
        p.d_autres = d_autres;
        p.x_autres = p.w - ub(6) - d_autres;
    }
    p.x = droite - p.w;
    p.ok = true;
    return p;
}

void dessiner_pilule_alerte(const dz::Pinceau &pc, const PlaceOfficielle &p, int x, int y, std::uint32_t fond,
                            bool appuyee) {
    const ThemePrincipal &t = *g.theme;
    const std::uint32_t encre = palette().pilule_texte;
    dz::rect(pc, x, y, p.w, p.h, p.h / 2, fond);
    if (appuyee) {
        dz::rect(pc, x, y, p.w, p.h, p.h / 2, t.texte_sur_couleur, 70);
    }
    triangle_alerte(pc, x + ub(9), y + p.h / 2 - ub(7), encre, fond);
    const int centre = y + p.h / 2;
    if (p.w_texte > 0 && p.police != nullptr) {
        dz::texte(pc, *p.police, p.texte, x + p.x_texte, centre - dz::hauteur_ligne(*p.police) / 2, p.w_texte + ub(4),
                  LV_TEXT_ALIGN_LEFT, encre);
    }
    if (p.d_autres > 0) {
        dz::disque(pc, x + p.x_autres + p.d_autres / 2, centre, p.d_autres / 2, encre);
        dz::texte(pc, g.micro, p.autres, x + p.x_autres, centre - dz::hauteur_ligne(g.micro) / 2, p.d_autres,
                  LV_TEXT_ALIGN_CENTER, fond);
    }
}

// Le texte de l'alerte officielle : le titre de l'émetteur, suivi de la fenêtre « 14–22 h » quand l'alerte tient dans un jour.
void texte_officielle_b(char *sortie, std::size_t n) {
    const vigie::Bandeau &b = g.e.bandeau;
    char fenetre[24] = {};
    if (b.debut_s > 0 && b.fin_s > 0) {
        accueil::formater_fenetre(heure_du(b.debut_s), heure_du(b.fin_s), en_francais(), fenetre, sizeof fenetre);
    }
    if (fenetre[0] != '\0') {
        std::snprintf(sortie, n, "%s%s%s", b.texte, POINT_MEDIAN, fenetre);
    } else {
        std::snprintf(sortie, n, "%s", b.texte);
    }
}

// La pastille de l'alerte officielle sur la ligne du lieu de `carte` (pas la grande carte d'une alerte orange ou rouge).
PlaceOfficielle pilule_officielle(const Rect &carte) {
    const vigie::Bandeau &b = g.e.bandeau;
    char texte[vigie::BANDEAU_TEXTE_CAP + 32];
    texte_officielle_b(texte, sizeof texte);
    PlaceOfficielle p = placer_pilule_alerte(carte, texte, b.autres);
    if (p.ok && p.w_texte > 0 && std::strcmp(p.texte, texte) != 0) {
        // Coupé : le titre seul, la fenêtre partira avant lui.
        p = placer_pilule_alerte(carte, b.texte, b.autres);
    }
    return p;
}

// La ligne du lieu de `carte` : la ville et la place qui reste à sa droite, avant la pastille d'alerte. Partagée par le dessin et par
// le compte des rangées de pastilles (en portrait la première rangée suit la ville), qui tombent ainsi sur les mêmes bornes.
struct LigneLieu {
    int droite = 0;          // le bord droit libre (avant la pastille d'alerte)
    bool a_ville = false;    // une ville est connue
    int x_ville = 0;         // le texte de la ville...
    int w_ville = 0;         // ... et sa largeur
    Ajuste ville = {};       // le nom, coupé par « … » s'il le faut
    PlaceOfficielle deduite; // la pastille d'alerte déduite de la météo, dessinée avec la ligne
};

LigneLieu ligne_lieu(const Rect &carte, bool portrait, accueil::Composition composition) {
    LigneLieu l;
    l.droite = carte.x + carte.w - ub(10);
    if (g.e.bandeau.present) {
        if (composition != accueil::Composition::AlerteAgrandie) {
            const PlaceOfficielle p = pilule_officielle(carte);
            if (p.ok) {
                l.droite = p.x - ub(8);
            }
        }
    } else {
        const Alerte al = alerte_du_jour();
        if (al != Alerte::AUCUNE) {
            l.deduite = placer_pilule_alerte(carte, texte_alerte(al), 0);
            if (l.deduite.ok) {
                l.droite = l.deduite.x - ub(8);
            }
        }
    }
    l.x_ville = carte.x + ub(36);
    const VueMeteo &m = g.e.meteo;
    l.a_ville = m.ville[0] != '\0';
    if (l.a_ville) {
        // En portrait la rangée des pastilles suit le lieu : il en garde au plus 40 %.
        const int bord = portrait ? std::min(l.droite, l.x_ville + carte.w * 40 / 100) : l.droite;
        l.ville = ajuster({&g.corps, &g.petit}, m.ville, std::max(ub(30), bord - l.x_ville));
        l.w_ville = std::min(bord - l.x_ville, dz::largeur_texte(*l.ville.police, l.ville.texte));
    }
    return l;
}

// Les bornes de chaque rangée de pastilles pour la disposition `d` : en paysage, ses rangées ; en portrait, la première commence
// après la ville (la ligne du lieu), la deuxième est sous elle.
struct BornesRangees {
    int x[accueil_b::MAX_RANGEES] = {};
    int x_fin[accueil_b::MAX_RANGEES] = {};
    int cy[accueil_b::MAX_RANGEES] = {};
};

BornesRangees bornes_rangees(const accueil_b::Disposition &d, accueil::Composition composition) {
    BornesRangees b;
    for (int r = 0; r < accueil_b::MAX_RANGEES; ++r) {
        const Rect rg = en_rect(d.rangee[r]);
        b.x[r] = rg.x;
        b.x_fin[r] = rg.x + rg.w;
        b.cy[r] = rg.y + rg.h / 2;
    }
    if (d.portrait) {
        const Rect carte = en_rect(d.carte);
        const LigneLieu l = ligne_lieu(carte, true, composition);
        const int fin_ville = l.a_ville ? l.x_ville + l.w_ville : carte.x + ub(10);
        b.x[0] = std::max(fin_ville + ub(12), d.rangee[0].x);
        b.x_fin[0] = l.droite;
        b.cy[0] = carte.y + ub(21);
    }
    return b;
}

// Le rangement des pastilles sur au plus `max_rangees` rangées de la disposition `d`.
accueil_b::Rangement ranger_pastilles(const TextesPastilles &t, const accueil_b::Disposition &d,
                                      accueil::Composition composition, int max_rangees, BornesRangees *bornes) {
    *bornes = bornes_rangees(d, composition);
    const int largeur[accueil_b::MAX_RANGEES] = {bornes->x_fin[0] - bornes->x[0], bornes->x_fin[1] - bornes->x[1]};
    return accueil_b::ranger(t.m, largeur, ub(6), 2 * ub(10) + ub(24) /* deux lettres et « … » */, max_rangees);
}

// Les rangées des pastilles : sur chacune, à gauche le mode (et « Auto en pause »), puis la normale ; à droite les données périmées
// et « Exemple », collées au bord. Ce qui va sur quelle rangée, et ce qui est coupé, est décidé par le noyau (accueil_b::ranger).
void dessiner_rangees(const dz::Pinceau &pc) {
    if (g.b.rangees <= 0) {
        return;
    }
    const ThemePrincipal &t = *g.theme;
    TextesPastilles tx;
    textes_pastilles(&tx);
    BornesRangees b;
    const accueil_b::Rangement rg = ranger_pastilles(tx, g.b, g.composition, g.b.rangees, &b);
    const char *perimee = rg.courte ? tx.courte : tx.perimee;
    const int ecart = ub(6);
    for (int r = 0; r < rg.rangees; ++r) {
        const int cy = b.cy[r];
        const auto ici = [&](int p) { return rg.w[p] > 0 && rg.rangee[p] == r; };
        int gauche = b.x[r];
        if (ici(accueil_b::P_MODE)) {
            gauche = pilule(pc, gauche, cy, rg.w[accueil_b::P_MODE], tx.mode, teinte_du_mode(t)) + ecart;
        }
        if (ici(accueil_b::P_PAUSE)) {
            const int w = rg.w[accueil_b::P_PAUSE];
            dz::texte(pc, g.mini, tx.pause, gauche, cy - dz::hauteur_ligne(g.mini) / 2, w + ub(4), LV_TEXT_ALIGN_LEFT,
                      t.texte_3);
            gauche += w + ecart;
        }
        if (ici(accueil_b::P_NORMALE)) {
            gauche = pilule(pc, gauche, cy, rg.w[accueil_b::P_NORMALE], tx.normale, tx.teinte_normale) + ecart;
        }
        // À droite : les données périmées puis « Exemple », collées au bord ; jamais par-dessus la gauche.
        const int w_per = ici(accueil_b::P_PERIMEE) ? rg.w[accueil_b::P_PERIMEE] : 0;
        const int w_ex = ici(accueil_b::P_EXEMPLE) ? rg.w[accueil_b::P_EXEMPLE] : 0;
        int xd = std::max(gauche, b.x_fin[r] - (w_per + w_ex + (w_per > 0 && w_ex > 0 ? ecart : 0)));
        if (w_per > 0) {
            xd = pilule(pc, xd, cy, w_per, perimee, t.avertissement) + ecart;
        }
        if (w_ex > 0) {
            // « Exemple » : pleine, couleur d'avertissement (comme sur l'accueil d'avant).
            dz::rect(pc, xd, cy - ub(13), w_ex, ub(26), ub(13), t.avertissement);
            dz::texte(pc, g.petit, tx.exemple, xd, cy - dz::hauteur_ligne(g.petit) / 2, w_ex, LV_TEXT_ALIGN_CENTER,
                      t.texte_sur_couleur);
        }
    }
}

} // namespace

int rangees_b(accueil::Composition) {
    TextesPastilles tx;
    textes_pastilles(&tx);
    for (int p = 0; p < accueil_b::P_NOMBRE; ++p) {
        if (tx.m.w[p] > 0) {
            return 1;
        }
    }
    return 0;
}

bool dans_les_heures_b(int x, int y) {
    const accueil_b::Rect &r = g.b.heures;
    return r.w > 0 && r.h > 0 && x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

bool dans_les_jours_b(int x, int y) {
    const accueil_b::Rect &r = g.b.jours;
    return r.w > 0 && r.h > 0 && x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

bool alerte_sous_b(int x, int y) {
    const EtatB *e = s_etat;
    if (e == nullptr || e->alertes.nombre == 0) {
        return false;
    }
    const std::int64_t m = g.e.maintenant_s;
    const auto &col = g.b.colonne;
    if (col.w > 0 && x >= col.x && x < col.x + col.w && y >= col.y && y < col.y + ub(60)) {
        if (vigie::alerte_sur(e->alertes, m, m + fr::HEURE_S)) {
            return true;
        }
    }
    const auto &fr_r = g.b.frise;
    if (fr_r.w > 0 && x >= fr_r.x && x < fr_r.x + fr_r.w && y >= fr_r.y + ub(20) && y < fr_r.y + ub(78)) {
        const gl::Bande b{fr_r.w, std::max(1, std::min(e->nh, g.b.n_heures)), e->nh};
        const int c = gl::colonne_sous(b, g.decalage_frise[0], x - fr_r.x);
        if (c >= 0 && c < e->nh) {
            const std::int64_t t0 = e->instant_h[c];
            if (vigie::alerte_sur(e->alertes, t0, t0 + fr::HEURE_S)) {
                return true;
            }
        }
    }
    const auto &jr = g.b.jours;
    if (jr.w > 0 && x >= jr.x && x < jr.x + jr.w && y >= jr.y + ub(22) && y < jr.y + ub(78)) {
        const gl::Bande b{jr.w, std::max(1, std::min(e->nj, g.b.n_jours)), e->nj};
        const int c = gl::colonne_sous(b, g.decalage_frise[1], x - jr.x);
        if (c >= 0 && c < e->nj) {
            const std::int64_t t0 = e->instant_j[c];
            if (vigie::alerte_sur(e->alertes, t0, t0 + 24 * fr::HEURE_S)) {
                return true;
            }
        }
    }
    return false;
}

PlaceOfficielle placer_pastille_b() {
    // En accueil B plein écran (ADR-0049), les vigilances officielles vivent graphiquement dans les frises.
    return {};
}

void dessiner_pastille_b(const dz::Pinceau &pc, lv_obj_t *objet, const lv_area_t &a) {
    const PlaceOfficielle &p = g.officielle;
    dessiner_pilule_alerte(pc, p, a.x1, a.y1, couleur_officielle(*g.theme, static_cast<int>(g.e.bandeau.niveau)),
                           lv_obj_has_state(objet, LV_STATE_PRESSED));
}

// ---- les données des frises ---------------------------------------------------------------------------------------------------

namespace {

// Le lever et le coucher d'aujourd'hui : ceux de la météo s'ils sont du jour, sinon ceux calculés pour le lieu (soleil.hpp). Faux si
// ni l'un ni l'autre (nuit ou jour polaire, lieu inconnu).
bool lever_coucher_du_jour(std::int64_t *lever_s, std::int64_t *coucher_s) {
    const VueMeteo &m = g.e.meteo;
    const std::int64_t maintenant = g.e.maintenant_s;
    if (m.lever_s > 0 && m.coucher_s > m.lever_s &&
        (maintenant <= 0 || jour_local(m.lever_s) == jour_local(maintenant))) {
        *lever_s = m.lever_s;
        *coucher_s = m.coucher_s;
        return true;
    }
    if (!g.e.position_connue || maintenant <= 0) {
        return false;
    }
    const ecran::heure::HeureLocale h = heure_du(maintenant);
    const soleil::LeverCoucher lc =
        soleil::lever_coucher(g.e.latitude_deg, g.e.longitude_deg, h.an, h.mois, h.jour, h.decalage_s);
    if (lc.situation != soleil::Situation::Normal) {
        return false;
    }
    *lever_s = lc.lever_s;
    *coucher_s = lc.coucher_s;
    return true;
}

// La pluie de l'heure, et si ce qui tombe est de la neige (« Il neige », « Neige dans 20 min » ; la carte : `kindAt`).
fr::PluieHeure pluie_de_l_heure() {
    const visuel::Previsions *p = g.e.previsions;
    fr::PluieHeure r = fr::pluie_prochaine(p, g.e.meteo, g.e.maintenant_s);
    if (p != nullptr && (r.genre == fr::Genre::EnCours || r.genre == fr::Genre::Bientot)) {
        const std::int64_t quand =
            g.e.maintenant_s + (r.genre == fr::Genre::Bientot ? static_cast<std::int64_t>(r.dans_min) * 60 : 0);
        r.neige = ecran::sous_nuage::neige_a(*p, quand, g.e.meteo.connue ? g.e.meteo.code : INCONNU);
    }
    return r;
}

// ---- le glissé : la bande de chaque frise ----

int rang(gl::Frise f) { return f == gl::Frise::Jours ? 1 : 0; }

// La bande d'une frise : toutes ses colonnes, `n_visibles` dans la largeur de sa carte (moins si la source en donne moins : elles
// s'élargissent, comme la frise immobile).
gl::Bande bande(const EtatB &e, gl::Frise f) {
    if (f == gl::Frise::Jours) {
        return {g.b.jours.w, std::max(1, std::min(e.nj, g.b.n_jours)), e.nj};
    }
    return {g.b.frise.w, std::max(1, std::min(e.nh, g.b.n_heures)), e.nh};
}

// Les colonnes posées et leur échelle. Au repos : la fenêtre visible, exactement la frise immobile qui commencerait à cette colonne
// (au décalage 0 : la frise d'avant le glissé, au pixel). Pendant le glissé : les colonnes visibles et leurs deux voisines (la courbe
// et la ligne de la lumière continuent jusqu'aux bords), à l'échelle mêlée des deux fenêtres entre lesquelles la frise se trouve.
// La fenêtre des heures qui commence à la colonne 0 : la colonne « maintenant » est à sa gauche. Son échelle compte la température de
// maintenant (le point de la colonne reste entre les rangées de la courbe) et la courbe part de deux points dans la colonne : à 10
// unités de son bord gauche, puis en son milieu (le palier de « maintenant », puis la descente ou la montée vers la première heure).
// Ils suivent la frise quand elle glisse (`decalage`).
void devant_la_frise(const EtatB &e, fu::Fenetre &w) {
    const int t = e.maintenant.temp_dix;
    if (g.b.portrait || w.premiere != 0 || !visuel::connu(t)) {
        return;
    }
    w.echelle.bas = w.echelle.connue ? std::min(w.echelle.bas, t) : t;
    w.echelle.haut = w.echelle.connue ? std::max(w.echelle.haut, t) : t;
    w.echelle.connue = true;
    const accueil_b::Rect &col = g.b.colonne;
    // La courbe part du bord droit de la case « Maintenant » pour ne pas traverser la grande heure ni la température (ADR-0049).
    w.avant_x[1] = col.x + col.w - ub(6) - w.decalage;
    w.avant_x[0] = w.avant_x[1] - 1;
    w.avant_temp_dix = t;
}

fu::Fenetre fenetre(const EtatB &e, gl::Frise f, int d, bool bouge, int *n) {
    const gl::Bande b = bande(e, f);
    const bool jours = f == gl::Frise::Jours;
    const int *serie_a = jours ? e.max_j : e.temp_h;
    const int *serie_b = jours ? e.min_j : nullptr;
    fu::Fenetre w;
    w.n_visibles = b.n_visibles;
    w.decalage = d;
    if (bouge) {
        const gl::Plage p = gl::visibles(b, d);
        w.premiere = std::max(0, p.premiere - 1);
        *n = std::max(0, std::min(b.n_total, p.derniere + 2) - w.premiere);
        w.echelle = gl::echelle(b, d, serie_a, serie_b, visuel::INCONNU_DIX);
    } else {
        w.premiere = gl::colonne_gauche(b, d);
        *n = std::max(0, std::min(b.n_visibles, b.n_total - w.premiere));
        w.echelle = gl::etendue(serie_a, serie_b, b.n_total, w.premiere, b.n_visibles, visuel::INCONNU_DIX);
    }
    if (!jours) {
        devant_la_frise(e, w);
    }
    return w;
}

// Jamais en ligne : ses temporaires (les colonnes des heures, des jours et de « maintenant », copiées puis rangées dans `e`) vivent
// dans sa propre trame, rendue avant que `preparer_b` ne descende dans les formes et la géométrie des frises. En ligne, elle
// ajoutait 528 o à la trame de `preparer_b` sur toute cette chaîne (7B, 10/12/2026 : `taskLVGL` à 1 656 o libres au lieu de
// 2 712 o, garde statique `tools/pile_statique.py`, « minuteurs »).
[[gnu::noinline]] void preparer_colonnes(EtatB &e) {
    const VueMeteo &m = g.e.meteo;
    const visuel::Previsions *p = g.e.previsions;
    const std::int64_t maintenant = g.e.maintenant_s;
    const fr::Lieu lieu{g.e.position_connue, g.e.latitude_deg, g.e.longitude_deg};
    // Une frise déplacée garde la colonne qu'elle montre quand de nouvelles colonnes arrivent (l'heure passe, de nouvelles
    // prévisions) : son instant est noté avant, retrouvé après ; s'il n'y est plus, la frise revient à « maintenant » (ADR-0035).
    const gl::Ancre ancre_h = gl::ancre(bande(e, gl::Frise::Heures), g.decalage_frise[0], e.instant_h, e.nh);
    const gl::Ancre ancre_j = gl::ancre(bande(e, gl::Frise::Jours), g.decalage_frise[1], e.instant_j, e.nj);
    // Toutes les colonnes que la source donne (72 heures, 14 jours au plus) : la frise n'en montre qu'une fenêtre.
    e.nh =
        (m.connue || p != nullptr) ? fr::colonnes_heures(p, m, maintenant, lieu, e.heures, fr::COLONNES_HEURES_MAX) : 0;
    for (int i = 0; i < e.nh; ++i) {
        // Les rafales au quart d'heure d'AROME-PI (France, ADR-0037), là où il couvre l'heure entière : la plus forte des quatre.
        const int rafales =
            p != nullptr ? ciel_frises::rafales_quarts_dix_kmh(*p, e.heures[i].instant_s) : visuel::INCONNU_DIX;
        if (rafales != visuel::INCONNU_DIX) {
            e.heures[i].rafales_dix_kmh = rafales;
        }
        e.temp_h[i] = e.heures[i].temp_dix;
        e.instant_h[i] = e.heures[i].instant_s;
        const ecran::heure::HeureLocale h = heure_du(e.heures[i].instant_s);
        e.nouveau_jour[i] = h.heure == 0 && i > 0;
        // L'heure sous chaque colonne (« 0 h » à minuit : le nom du jour est en haut, à droite du pointillé, ADR-0039).
        accueil::formater_heure_phrase(h, en_francais(), e.etiquette[i], sizeof e.etiquette[i]);
        // « 11 h 00 » n'arrive pas (heures rondes) ; en anglais « 11:00 ».
        e.nom_jour_h[i][0] = '\0';
        e.dimanche_h[i] = e.nouveau_jour[i] && h.jour_semaine == 0;
        if (e.nouveau_jour[i]) {
            visuel::jour_court(i18n::langue_courante(), h.jour_semaine, e.nom_jour_h[i], sizeof e.nom_jour_h[i]);
            capitale(e.nom_jour_h[i]);
        }
    }
    std::int64_t lever = 0, coucher = 0;
    const int duree_min = lever_coucher_du_jour(&lever, &coucher) ? static_cast<int>((coucher - lever) / 60) : -1;
    // Le haut de l'échelle de la lumière du style « Nuages » : le ciel clair au midi solaire d'aujourd'hui, comme la page « 14 jours ».
    e.sommet_lumiere = duree_min >= 0 ? fr::sommet_lumiere((lever + coucher) / 2, lieu.latitude_deg, lieu.longitude_deg)
                                      : fr::SOMMET_LUMIERE_MIN;
    e.nj = (m.connue || p != nullptr) ? fr::colonnes_jours(p, m, maintenant, duree_min, e.jours, fr::COLONNES_JOURS_MAX)
                                      : 0;
    // Les jours commencent demain : la frise des heures montre déjà aujourd'hui (la carte Vigie de Home Assistant, ADR-0042).
    e.sans_aujourdhui = fu::premier_est_aujourdhui(e.jours, e.nj, maintenant, fuseau());
    if (e.sans_aujourdhui) {
        for (int i = 1; i < e.nj; ++i) {
            e.jours[i - 1] = e.jours[i];
        }
        --e.nj;
    }
    for (int i = 0; i < e.nj; ++i) {
        e.max_j[i] = e.jours[i].max_dix;
        e.min_j[i] = e.jours[i].min_dix;
        e.instant_j[i] = e.jours[i].date_s;
    }
    // La courbe unique des jours (ADR-0036) : la série de toutes les colonnes. L'échelle d'une fenêtre (au repos, en glissant) se
    // calcule alors sur les extrêmes de la courbe dans les jours qu'elle traverse, plus sur leurs maximales et leurs minimales.
    const auto e5 = [](double deg) { return static_cast<std::int32_t>(std::lround(deg * 100000.0)); };
    cj::preparer(e.serie_j, p, e.jours, e.nj, maintenant, lieu.connu, e5(lieu.latitude_deg), e5(lieu.longitude_deg));
    for (int i = 0; i < e.nj; ++i) {
        const cj::Echelle x = cj::echelle_de_colonne(e.serie_j, e.jours[i], i);
        e.max_j[i] = x.hi_dix;
        e.min_j[i] = x.lo_dix;
    }
    const gl::Ancre ancres[2] = {ancre_h, ancre_j};
    const gl::Frise frises_[2] = {gl::Frise::Heures, gl::Frise::Jours};
    for (int f = 0; f < 2; ++f) {
        const bool jours = f == 1;
        const int avant = g.decalage_frise[f];
        const int apres =
            gl::reancrer(bande(e, frises_[f]), ancres[f], jours ? e.instant_j : e.instant_h, jours ? e.nj : e.nh);
        g.decalage_frise[f] = apres;
        if (g.frise_en_mouvement == frises_[f]) {
            g.doigt.decalage0 += apres - avant; // la frise reste sous le doigt
        }
    }
    e.aujourdhui = false; // retiré plus haut
    fu::nommer_jours(e.jours, e.nj, e.aujourdhui, fuseau(), e.nom_jour);
    for (int i = 0; i < e.nj; ++i) {
        e.dimanche_j[i] = ecran::heure::jour_semaine_du_jour(e.jours[i].date_s, fuseau()) == 0;
    }
    e.pluie = pluie_de_l_heure();
    e.brouillard = p != nullptr ? fr::brouillard_de(*p, lieu, maintenant) : fr::BrouillardMesure{};
    e.maintenant = fr::colonne_maintenant(p, m, maintenant, lieu);
    e.alertes = g.e.alertes_frises.nombre > 0 ? g.e.alertes_frises : vigie::depuis_bandeau(g.e.bandeau);
    vigie::borner_sans_fin(e.alertes, maintenant);
}

// ---- le ciel dessiné des frises (ADR-0039) ----

namespace cf = ciel_frises;
namespace cl = ciel72;

// Les axes des bandes (le début de chaque colonne, la fin de la dernière) et le ciel des deux frises, composé de nouveau seulement
// quand ce qu'il lit change (les prévisions, le lieu, le fuseau, les colonnes). Jamais en ligne : la composition a sa propre trame.
[[gnu::noinline]] void composer_ciel_frises(EtatB &e) {
    for (int i = 0; i < e.nh; ++i) {
        e.axe_h[i] = e.heures[i].instant_s;
    }
    e.axe_h[e.nh] = e.nh > 0 ? e.heures[e.nh - 1].instant_s + fr::HEURE_S : 0;
    for (int i = 0; i < e.nj; ++i) {
        e.axe_j[i] = e.jours[i].date_s;
    }
    e.axe_j[e.nj] = e.nj > 0 ? e.jours[e.nj - 1].date_s + 24 * fr::HEURE_S : 0;
    const std::int64_t maintenant = g.e.maintenant_s;
    // La case « Maintenant » représente toute l'heure en cours [HH:00, HH+1:00) : le grisé et la barre avancent avec la minute.
    e.axe_m[0] = maintenant > 0 ? maintenant - maintenant % fr::HEURE_S : 0;
    e.axe_m[1] = e.axe_m[0] + fr::HEURE_S;
    const visuel::Previsions *p = g.e.previsions;
    std::int64_t debut = e.nj > 0 ? e.axe_j[0] : (e.nh > 0 ? e.axe_h[0] : 0);
    if (e.axe_m[0] > 0 && (debut == 0 || e.axe_m[0] < debut)) {
        debut = e.axe_m[0];
    }
    const std::int64_t fin = std::max({e.axe_j[e.nj], e.axe_h[e.nh], e.axe_m[1]});
    const auto e5 = [](double deg) { return static_cast<std::int32_t>(std::lround(deg * 100000.0)); };
    const std::int32_t lat = g.e.position_connue ? e5(g.e.latitude_deg) : 0;
    const std::int32_t lon = g.e.position_connue ? e5(g.e.longitude_deg) : 0;
    Empreinte c;
    c.u(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(p)));
    c.u(p != nullptr ? p->version : 0);
    c.i(debut);
    c.i(fin);
    c.i(lat);
    c.i(lon);
    c.u(ecran::heure::cle_du_fuseau(fuseau()));
    c.u(g.e.position_connue);
    if (c.h == e.cle_frises) {
        return;
    }
    e.cle_frises = c.h;
    const ecran::heure::Fuseau fz = fuseau();
    cf::Entrees en;
    en.previsions = g.e.position_connue ? p : nullptr; // sans lieu, pas de soleil ni de ciel : rien d'inventé
    en.fuseau = &fz;
    en.latitude_e5 = lat;
    en.longitude_e5 = lon;
    en.debut_s = debut;
    en.fin_s = fin;
    cf::composer(en, e.frises);
}

// Le soleil est-il levé à l'instant `t` ? Lu dans les jours du ciel composé (leur lever et leur coucher au lieu) ; faux hors d'eux.
// L'indice du jour du ciel composé qui contient l'instant `t`, ou -1.
int jour_du_ciel(const EtatB &e, std::int64_t t) {
    const auto &c = e.frises.ciel;
    for (int j = 0; j < c.nb_jours; ++j) {
        const std::int64_t fin = j + 1 < c.nb_jours ? c.jours[j + 1].debut_s : c.jours[j].debut_s + 24 * fr::HEURE_S;
        if (t >= c.jours[j].debut_s && t < fin) {
            return j;
        }
    }
    return -1;
}

bool soleil_leve(const EtatB &e, std::int64_t t) {
    const int j = jour_du_ciel(e, t);
    if (j >= 0) {
        const soleil::LeverCoucher &lc = e.frises.ciel.jours[j].soleil;
        switch (lc.situation) {
        case soleil::Situation::Normal:
            return t > lc.lever_s && t < lc.coucher_s;
        case soleil::Situation::JourPolaire:
            return true;
        case soleil::Situation::NuitPolaire:
            return false;
        }
    }
    return false;
}

// La part de soleil d'une heure qui commence à `debut_s`, de lumière `soleil_pm` (frises::ColonneHeure::soleil_pm).
int part_de_l_heure(const EtatB &e, std::int64_t debut_s, int soleil_pm) {
    const int leves = entete_soleil::pas_leves(debut_s, [&](std::int64_t t) { return soleil_leve(e, t); });
    return entete_soleil::part_heure_pm(soleil_pm, leves); // soleil_pm : INCONNU (-1) sans lumière connue
}

// La durée du jour qui commence à `debut_s` (minutes, du lever au coucher) ; -1 sans elle.
int duree_du_jour_min(const EtatB &e, std::int64_t debut_s) {
    const int j = jour_du_ciel(e, debut_s + 12 * fr::HEURE_S); // le jour local, quel que soit le début de sa fenêtre
    if (j >= 0) {
        const soleil::LeverCoucher &lc = e.frises.ciel.jours[j].soleil;
        switch (lc.situation) {
        case soleil::Situation::Normal:
            return static_cast<int>((lc.coucher_s - lc.lever_s) / 60);
        case soleil::Situation::JourPolaire:
            return 24 * 60;
        case soleil::Situation::NuitPolaire:
            return 0;
        }
    }
    return -1;
}

// La teinte des en-têtes des cases (la carte : `headGlass`) : la part de soleil de chaque heure (sa lumière, les pas de dix minutes
// où le soleil est levé), de chaque jour (ses heures de soleil sur la durée du jour) et de la case « maintenant » (son heure).
[[gnu::noinline]] void preparer_entetes(EtatB &e) {
    for (int i = 0; i < e.nh; ++i) {
        e.soleil_h[i] = part_de_l_heure(e, e.heures[i].instant_s, e.heures[i].soleil_pm);
    }
    for (int i = 0; i < e.nj; ++i) {
        e.soleil_j[i] =
            entete_soleil::part_jour_pm(e.jours[i].ensoleillement_min, duree_du_jour_min(e, e.jours[i].date_s));
    }
    // L'heure en cours : celle qui précède la première de la frise (heures locales, fuseaux à la demi-heure compris).
    const std::int64_t m = g.e.maintenant_s;
    const bool suivante = e.nh > 0 && e.heures[0].instant_s > m && e.heures[0].instant_s - m <= fr::HEURE_S;
    const std::int64_t debut = suivante ? e.heures[0].instant_s - fr::HEURE_S : m - m % fr::HEURE_S;
    e.soleil_maintenant = m > 0 ? part_de_l_heure(e, debut, e.maintenant.soleil_pm) : 0;
}

// La couleur sous une frise : ce vers quoi le ciel se fond sous l'horizon. Le fond du thème sous le verre des cases (ADR-0042 ; avant
// elles, sous le verre de la carte des heures), pas celui du ciel de l'écran : il change avec l'heure du jour après la préparation des
// formes (appliquer_ciel), et l'image du ciel cuite avec l'ancien resterait jusqu'à la préparation suivante.
std::uint32_t sol_sous(bool verre) {
    visuel::Rgb c = visuel::depuis_hex(g.theme != nullptr ? g.theme->fond : cl::kPalette.fond_page);
    if (verre) {
        const fr::Teinte &v = palette_cases().verre_frise;
        c = visuel::melanger(c, visuel::depuis_hex(v.rgb), v.opa * 1000 / 255);
    }
    return visuel::en_hex(c) & 0xFFFFFFU;
}

cl::Palette palette_ciel(bool verre) {
    cl::Palette pal = cl::kPalette;
    pal.sol = sol_sous(verre);
    pal.nappe_nuit = cf::kPalette.nappe_nuit;
    return pal;
}

// Les rangs de la frise des jours posée : l'horizon à sa place depuis le bas (la hauteur des jours change avec l'écran et les
// rangées des pastilles en portrait).
fu::RangsCielJours rangs_ciel_jours() {
    const int k = std::max(1, g.b.k_pm);
    return fu::avec_hauteur(fu::RANGS_CIEL_JOURS, static_cast<float>(g.b.jours.h) * 1000.0F / static_cast<float>(k));
}

// Les cases (ADR-0042) : leur marge (pixels) et le rayon de leurs coins ; la case « maintenant », un peu plus ronde (la carte : 10).
int marge_case() { return ub(fu::RANGS_CIEL_HEURES.marge); }
int rayon_case(ImageCiel quoi) {
    return std::max(0, quoi == CIEL_JOURS        ? ub(fu::RANGS_CIEL_JOURS.rayon)
                       : quoi == CIEL_MAINTENANT ? ub(10)
                                                 : ub(fu::RANGS_CIEL_HEURES.rayon));
}
// Le haut du ciel sous les en-têtes, depuis le haut de la frise (la case « Maintenant » plein écran n'a pas d'en-tête séparé).
int haut_ciel(ImageCiel quoi) {
    if (quoi == CIEL_MAINTENANT) {
        return 0;
    }
    return ub(quoi == CIEL_JOURS ? fu::RANGS_CIEL_JOURS.ciel : fu::RANGS_CIEL_HEURES.ciel);
}

// Les rectangles des trois ciels, à l'écran : sous les en-têtes, jusqu'en bas de la frise. Celui de la case « maintenant » est sa case
// entière (sa colonne moins la marge) ; ceux des frises, toute leur largeur, découpée en cases par leur masque.
Rect rect_ciel(ImageCiel quoi) {
    const accueil_b::Disposition &d = g.b;
    const int haut = haut_ciel(quoi);
    if (quoi == CIEL_MAINTENANT) {
        const Rect col = en_rect(d.colonne);
        const int m = marge_case();
        return {col.x + m, col.y, std::max(0, col.w - 2 * m), std::max(0, col.h)};
    }
    const Rect f = en_rect(quoi == CIEL_HEURES ? d.frise : d.jours);
    return {f.x, f.y + haut, f.w, std::max(0, f.h - haut)};
}

// L'axe d'un ciel : ses colonnes, leur largeur à l'écran (celle de la bande de la frise).
cl::Axe axe_ciel(const EtatB &e, ImageCiel quoi) {
    cl::Axe a;
    if (quoi == CIEL_MAINTENANT) {
        a.instants = e.axe_m;
        a.n = e.axe_m[0] > 0 ? 1 : 0;
        a.largeur = rect_ciel(quoi).w;
        a.n_visibles = 1;
        return a;
    }
    const gl::Bande b = bande(e, quoi == CIEL_JOURS ? gl::Frise::Jours : gl::Frise::Heures);
    a.instants = quoi == CIEL_JOURS ? e.axe_j : e.axe_h;
    a.n = b.n_total;
    a.largeur = b.largeur;
    a.n_visibles = b.n_visibles;
    return a;
}

// La trame d'un ciel, `largeur` colonnes à partir de la colonne `colonne_0` de sa bande (esquisse ciel_frises.js : friseHeures B,
// caseMaintenant, friseJours B).
cl::Trame trame_ciel(ImageCiel quoi, const cl::Axe *axe, int colonne_0, int largeur) {
    const int k = g.b.k_pm;
    const Rect r = rect_ciel(quoi);
    cl::Trame t;
    t.largeur = largeur;
    t.hauteur = r.h;
    t.prolongement_haut_256 = cl::PROLONGEMENT_HAUT_256;
    t.prolongement_bas_256 = cl::PROLONGEMENT_BAS_256;
    t.echelle_pm = k;
    t.axe = axe;
    t.colonne_0 = colonne_0;
    t.lueur_h10 = 16; // la lueur de l'aube : 1,6 heure de part et d'autre, 14 unités au moins, 45 % de haut
    t.lueur_min = ub(14);
    t.lueur_hauteur_pm = 450;
    t.nappes_de_nuit = true; // blanches le jour, ardoise la nuit (esquisse ciel_frises.js)
    if (quoi == CIEL_JOURS) {
        const fu::RangsCielJours rj = rangs_ciel_jours();
        t.hauteur_ciel = ub(rj.horizon - rj.ciel);
        t.soleil = true;
        t.h_soleil = ub(rj.soleil_h);
        t.epaisseur_courbe_16 =
            std::max(16, static_cast<int>(std::lround(rj.trait_soleil * static_cast<float>(k) * 16.0F / 1000.0F)));
        t.etoiles_par_heure = 1;
        t.rayon_lune_10 = 55; // la Lune : son disque plus petit dans les jours (la carte : 5,5 ; 7 dans les heures)
        t.epaisseur_lune_16 = 23;
        t.lissage_nappes = 3; // une heure fait 6 pixels : les nappes lissées sur trois heures (esquisse : « lisse: 3 »)
        for (int n = 0; n < cl::NB_ETAGES; ++n) {
            t.centre_nappe[n] = ub(rj.nappe_centre[n] - rj.ciel);
            t.epaisseur_nappe[n] = ub(rj.nappe_ep[n]);
        }
    } else if (quoi == CIEL_MAINTENANT) {
        const fu::RangsCielHeures &rh = fu::RANGS_CIEL_HEURES;
        const float hor_u = g.b.portrait ? (static_cast<float>(g.b.colonne.h) * 1000.0F / k - 30.0F) : rh.horizon;
        t.hauteur_ciel = ub(hor_u);
        t.soleil = false; // cadran propre pour l'heure et la température en grand (ADR-0049)
        t.etoiles_par_heure = 4;
        if (g.b.portrait) {
            constexpr float pc[cl::NB_ETAGES] = {18, 26, 35};
            constexpr float pe[cl::NB_ETAGES] = {8, 10, 14};
            for (int n = 0; n < cl::NB_ETAGES; ++n) {
                t.centre_nappe[n] = ub(pc[n]);
                t.epaisseur_nappe[n] = ub(pe[n]);
            }
        } else {
            for (int n = 0; n < cl::NB_ETAGES; ++n) {
                t.centre_nappe[n] = ub(rh.nappe_centre[n]);
                t.epaisseur_nappe[n] = ub(rh.nappe_ep[n]);
            }
        }
        t.graduations = false;
    } else {
        const fu::RangsCielHeures &rh = fu::RANGS_CIEL_HEURES;
        t.hauteur_ciel = ub(rh.horizon - rh.ciel);
        // la courbe du soleil et la lumière dessous (ADR-0040, ADR-0044, relevée par ADR-0049)
        t.soleil = true;
        t.h_soleil = ub(rh.soleil_h);
        t.epaisseur_courbe_16 =
            std::max(16, static_cast<int>(std::lround(rh.trait_soleil * static_cast<float>(k) * 16.0F / 1000.0F)));
        t.etoiles_par_heure = 4;
        for (int n = 0; n < cl::NB_ETAGES; ++n) {
            t.centre_nappe[n] = ub(rh.nappe_centre[n] - rh.ciel);
            t.epaisseur_nappe[n] = ub(rh.nappe_ep[n]);
        }
        t.graduations = true; // 30° et 60° sur toute la bande des heures (les jours n'en ont pas : la carte, ADR-0044)
    }
    // La hauteur réelle du soleil et de la Lune, dans les heures comme dans les jours (ADR-0044) : l'arc est l'élévation sur la hauteur
    // du jour le plus haut de l'année ici et les deux jours de référence sont derrière lui ; `hauteurs` est posé par l'appelant
    // (celles des frises composées) ; rien de posé, l'ancien dessin.
    t.references = true;
    return t;
}

// Ce que le ciel ajoute par-dessus la trame : le voile de la pluie, l'horizon ; dans les jours, le passé éteint. La lumière est dans la
// trame, sous la courbe du soleil (ADR-0040).
cf::Supplement supplement_ciel(const EtatB &e, ImageCiel quoi, const cl::Axe &) {
    cf::Supplement s;
    s.f = &e.frises;
    if (quoi == CIEL_JOURS) {
        const fu::RangsCielJours rj = rangs_ciel_jours();
        s.voile_haut = ub(rj.nappe_centre[2] - rj.ciel);
        // Le passé d'aujourd'hui, éteint : au quart d'heure (l'image ne change pas à chaque minute).
        const std::int64_t m = g.e.maintenant_s;
        s.passe_avant_s = m > 0 ? m - m % 900 : 0;
        s.rideau_plein = g.e.pluie_ciel == ciel_choix::Pluie::Voile ? ub(rj.barre) : 0;
    } else if (quoi == CIEL_MAINTENANT) {
        const std::int64_t m = g.e.maintenant_s;
        s.voile_haut = ub(g.b.portrait ? 35.0F : fu::RANGS_CIEL_HEURES.nappe_centre[2]);
        // Grisé prononcé sur le passé de l'heure en cours + vague ondulée de pluie (comme les autres frises).
        s.passe_avant_s = m > 0 ? m - m % 60 : 0;
        s.opa_passe = 148;
        s.rideau_plein = ub(g.b.portrait ? 34.0F : ZONE_PLUIE_MAINTENANT);
    } else {
        s.voile_haut = ub(fu::RANGS_CIEL_HEURES.nappe_centre[2] - fu::RANGS_CIEL_HEURES.ciel);
        s.rideau_plein = g.e.pluie_ciel == ciel_choix::Pluie::Voile ? ub(fu::RANGS_CIEL_HEURES.barre) : 0;
    }
    return s;
}

// La clé d'un ciel au repos posé à la colonne `colonne_0` de sa bande : tout ce que son image montre.
std::uint32_t cle_ciel_repos(const EtatB &e, ImageCiel quoi, const cl::Axe &axe, int colonne_0) {
    const Rect r = rect_ciel(quoi);
    const cf::Supplement s = supplement_ciel(e, quoi, axe);
    Empreinte c;
    c.u(static_cast<std::uint32_t>(quoi) + 1U);
    c.u(e.cle_frises);
    c.i(r.x);
    c.i(r.y);
    c.i(r.w);
    c.i(r.h);
    c.i(g.b.k_pm);
    c.i(colonne_0);
    c.i(axe.n);
    c.i(axe.largeur);
    c.i(axe.n_visibles);
    for (int i = 0; i <= axe.n; ++i) {
        c.i(axe.instants[i]);
    }
    c.u(sol_sous(true));
    c.i(s.passe_avant_s);
    c.u(s.opa_passe);
    c.i(s.rideau_plein);
    return c.h | 1U;
}

// Rend la main un instant au milieu d'un long dessin (ecran/souffle.hpp) : sans cela la tâche d'inactivité ne tourne plus, et le
// rapport du chien de garde, écrit dans une interruption, fait flasher la 7B. Deux tics : au moins un entier. Le verrou de LVGL reste
// pris : personne ne touche aux objets pendant la pause. Toujours appelé sous ce verrou (la tâche
// d'affichage, ou main au tout premier dessin). L'heure vient de FreeRTOS : le tic de LVGL peut être retenu pendant un toucher.
void souffler() {
    static ecran::souffle::Souffle s_souffle;
    if (s_souffle.il_est_temps(pdTICKS_TO_MS(xTaskGetTickCount()))) {
        vTaskDelay(2);
    }
}

std::uint32_t s_ciels_ms = 0; // temps passé à tramer des ciels depuis le début de la mise à jour en cours (preparer_b)

// Ce que le ciel ajoute (cf::Supplement), et une pause possible après chaque colonne.
struct SupplementQuiSouffle : cf::Supplement {
    void apres(int x, std::int64_t t, std::uint8_t *cr, std::uint8_t *cv, std::uint8_t *cb, int h_ciel,
               int h_tout) const noexcept {
        cf::Supplement::apres(x, t, cr, cv, cb, h_ciel, h_tout);
        souffler();
    }
};

// Les lignes de l'image d'un ciel, colonnes [x0, x0 + largeur) d'un tampon RGB565 de `pas` pixels par ligne.
void tramer_ciel(EtatB &e, ImageCiel quoi, const cl::Axe &axe, int colonne_0, int largeur, std::uint16_t *px, int pas) {
    cl::Trame t = trame_ciel(quoi, &axe, colonne_0, largeur);
    t.hauteurs = &e.frises.hauteurs; // la hauteur réelle du soleil et de la Lune (ADR-0044), posée avec les frises
    const SupplementQuiSouffle s{supplement_ciel(e, quoi, axe)};
    const std::uint32_t t0 = lv_tick_get();
    cl::dessiner(e.frises.ciel, t, px, pas, palette_ciel(true), e.travail, s); // le sol : celui des cases (ADR-0042)
    s_ciels_ms += lv_tick_elaps(t0);
}

// Les cases d'un ciel (ADR-0042) : la bande de sa frise (une seule colonne, toute l'image, pour la case « maintenant »), le pixel de
// la bande où commence l'image, la marge et le rayon des cases.
struct CasesCiel {
    gl::Bande b;
    int decalage = 0;
    int marge = 0;
    int rayon = 0;
};

CasesCiel cases_ciel(const EtatB &e, ImageCiel quoi, int decalage) {
    if (quoi == CIEL_MAINTENANT) {
        const Rect r = rect_ciel(quoi);
        return {{r.w, 1, 1}, 0, 0, rayon_case(quoi)};
    }
    return {bande(e, quoi == CIEL_JOURS ? gl::Frise::Jours : gl::Frise::Heures), decalage, marge_case(),
            rayon_case(quoi)};
}

// Le masque d'un ciel au repos (RGB565A8 : le plan RGB565, puis le masque A8, la moitié du pas) : ses cases (calque::couverture_case),
// transparent entre elles, leurs coins arrondis.
void masquer_ciel(lv_draw_buf_t *im, const CasesCiel &c) {
    const std::uint32_t pas = im->header.stride;
    const int w = static_cast<int>(im->header.w);
    const int h = static_cast<int>(im->header.h);
    auto *masque = static_cast<std::uint8_t *>(im->data) + static_cast<std::size_t>(pas) * im->header.h;
    for (int y = 0; y < h; ++y) {
        std::uint8_t *ligne = masque + static_cast<std::size_t>(y) * (pas / 2);
        const bool coins =
            y <= c.rayon || y >= h - c.rayon - 1; // ailleurs, une colonne est pleine ou vide sur toute sa hauteur
        for (int x = 0; x < w; ++x) {
            ligne[x] = static_cast<std::uint8_t>(
                ca::couverture_case(c.b, c.decalage + x, coins ? y : h / 2, h, c.marge, c.rayon));
        }
    }
}

// L'image d'un ciel au repos, à la colonne `colonne_0` de sa bande : refaite seulement si ce qu'elle montre change. Rend sa clé (0 :
// pas d'image, faute de ciel ou de mémoire ; la frise reste sur le verre). Jamais en ligne : la trame a sa propre trame de pile.
[[gnu::noinline]] std::uint32_t ciel_au_repos(EtatB &e, ImageCiel quoi, int colonne_0) {
    CielRepos &cr = e.ciel[quoi];
    const Rect r = rect_ciel(quoi);
    const cl::Axe axe = axe_ciel(e, quoi);
    if (vide(r) || axe.n <= 0 || e.frises.ciel.nb <= 0) {
        fu::poser_image(quoi, nullptr);
        cr.cle = 0;
        return 0;
    }
    const std::uint32_t cle = cle_ciel_repos(e, quoi, axe, colonne_0);
    if (cle == cr.cle && cr.image != nullptr) {
        return cle;
    }
    const auto w = static_cast<std::uint32_t>(r.w);
    const auto h = static_cast<std::uint32_t>(r.h);
    if (cr.image != nullptr && (cr.image->header.w != w || cr.image->header.h != h)) {
        fu::poser_image(quoi, nullptr);
        lv_draw_buf_destroy(cr.image);
        cr.image = nullptr;
    }
    if (cr.image == nullptr) {
        cr.image = lv_draw_buf_create(w, h, LV_COLOR_FORMAT_RGB565A8, LV_STRIDE_AUTO);
        if (cr.image == nullptr) {
            LV_LOG_WARN("ACCUEIL_B : pas de mémoire pour le ciel d'une frise (%d x %d)", r.w, r.h);
            fu::poser_image(quoi, nullptr);
            cr.cle = 0;
            return 0;
        }
    }
    tramer_ciel(e, quoi, axe, colonne_0, r.w, reinterpret_cast<std::uint16_t *>(cr.image->data),
                static_cast<int>(cr.image->header.stride / 2));
    masquer_ciel(cr.image, cases_ciel(e, quoi, colonne_0));
    fu::poser_image(quoi, cr.image);
    cr.cle = cle;
    return cle;
}

// L'axe d'une frise pour ses briques (ui_frises.h).
fu::AxeCiel axe_frise(const EtatB &e, gl::Frise f) {
    fu::AxeCiel a;
    const bool jours = f == gl::Frise::Jours;
    a.instants = jours ? e.axe_j : e.axe_h;
    a.n_total = jours ? e.nj : e.nh;
    a.f = &e.frises;
    // Les jours : pas de signe sous le nuage dans le passé d'aujourd'hui, éteint au quart d'heure comme son ciel (supplement_ciel).
    const std::int64_t m = g.e.maintenant_s;
    a.signes_depuis_s = jours && m > 0 ? m - m % 900 : 0;
    a.maintenant_s = m;
    a.pluie = g.e.pluie_ciel;
    a.vent = g.e.vent_ciel;
    a.alertes = &e.alertes;
    return a;
}

// Le verre d'une carte : le fond et un filet de 1 unité dedans.
void carte_verre(fu::Formes &fs, const Rect &r, float rayon, const fr::Teinte &fond) {
    if (vide(r)) {
        return;
    }
    const fr::PaletteFrises &p = palette();
    const float k = static_cast<float>(g.b.k_pm) / 1000.0F;
    fu::rect(fs, static_cast<float>(r.x), static_cast<float>(r.y), static_cast<float>(r.w), static_cast<float>(r.h),
             rayon * k, fond.rgb, fond.opa);
    fu::cadre(fs, static_cast<float>(r.x), static_cast<float>(r.y), static_cast<float>(r.w), static_cast<float>(r.h),
              rayon * k, std::max(1.0F, k), p.filet_verre.rgb, p.filet_verre.opa);
}

std::uint32_t empreinte_formes(const fu::Forme *f, int n) {
    Empreinte e;
    const auto *octets = reinterpret_cast<const unsigned char *>(f);
    const std::size_t taille = static_cast<std::size_t>(n) * sizeof(fu::Forme);
    for (std::size_t i = 0; i < taille; i += 4) {
        std::uint32_t v = 0;
        std::memcpy(&v, octets + i, std::min<std::size_t>(4, taille - i));
        e.u(v);
    }
    return e.h;
}

bool ciel_dessine() { return g.e.style_frises == ciel_choix::Style::Ciel; }

const fu::RangsHeures &rangs_heures() {
    return g.e.style_frises == ciel_choix::Style::Nuages ? fu::RANGS_HEURES_NUAGES : fu::RANGS_HEURES_ACCUEIL;
}

const fu::RangsJours &rangs_jours() {
    if (g.e.style_frises == ciel_choix::Style::Nuages) {
        return fu::RANGS_JOURS_NUAGES;
    }
    return g.b.portrait ? fu::RANGS_JOURS_PORTRAIT : fu::RANGS_JOURS_PAYSAGE;
}

// Les formes d'une frise posée sur `geo` (sa première colonne : `k`), dans le style choisi (ADR-0054). `ciel` : son image est posée
// dessous (jamais hors du ciel dessiné).
void formes_heures_style(const EtatB &e, fu::Formes &fs, const fu::GeoHeures &geo, int k, bool ciel) {
    const fu::AxeCiel axe = axe_frise(e, gl::Frise::Heures);
    if (ciel_dessine()) {
        fu::formes_ciel_heures(fs, geo, k, axe, e.nouveau_jour + k, e.soleil_h + k, !ciel, fu::RANGS_CIEL_HEURES,
                               g.b.k_pm, theme_cases(), palette_cases());
    } else {
        fu::formes_style_heures(fs, g.e.style_frises, geo, k, axe, e.heures + k, e.nouveau_jour + k, e.soleil_h + k,
                                e.sommet_lumiere, g.b.k_pm, theme_cases(), palette_cases());
    }
}

void formes_jours_style(const EtatB &e, fu::Formes &fs, const fu::GeoJours &geo, int k, bool ciel) {
    const fu::AxeCiel axe = axe_frise(e, gl::Frise::Jours);
    if (ciel_dessine()) {
        fu::formes_ciel_jours(fs, geo, k, axe, e.soleil_j + k, !ciel, rangs_ciel_jours(), g.b.k_pm, theme_cases(),
                              palette_cases());
    } else {
        fu::formes_style_jours(fs, g.e.style_frises, geo, k, axe, e.jours + k, e.soleil_j + k, e.sommet_lumiere,
                               g.b.k_pm, theme_cases(), palette_cases());
    }
}

// La géométrie d'une frise à son décalage, celle que sa zone (ou l'échelle dessinée sur le calque) dessine : la frise immobile au
// repos, la frise qui suit le doigt en mouvement (ses colonnes voisines, l'échelle mêlée).
void poser_geometrie(EtatB &e, gl::Frise f) {
    const accueil_b::Disposition &d = g.b;
    int n = 0;
    const fu::Fenetre w = fenetre(e, f, g.decalage_frise[rang(f)], g.frise_en_mouvement == f, &n);
    if (f == gl::Frise::Jours) {
        e.premiere_j = w.premiere;
        e.geo_j = fu::geometrie_jours({d.jours.x, d.jours.y, d.jours.w, d.jours.h}, e.jours + w.premiere, n,
                                      rangs_jours(), d.k_pm, w, &e.serie_j, &e.trace_j);
        e.geo_j.par_jour = true; // le plus haut et le plus bas de chaque jour (ADR-0041)
    } else {
        e.premiere_h = w.premiere;
        e.geo_h = fu::geometrie_heures({d.frise.x, d.frise.y, d.frise.w, d.frise.h}, e.heures + w.premiere, n,
                                       rangs_heures(), d.k_pm, w);
    }
}

// La frise des heures dans son état et ses formes : dans `fs` au repos, dans les formes dessinées en direct quand elle suit le doigt.
// Sous le calque (ADR-0035), la frise immobile cachée reste dans l'image du fond telle qu'au début du glissé : ses formes y restent,
// posées à leur décalage de repos (l'image ne change pas) ; la géométrie posée est celle de l'échelle dessinée sur le calque.
// La colonne « maintenant » : la frise à sa fenêtre 0 au repos, quelle que soit la fenêtre montrée ; la colonne garde le début de la
// courbe (les deux points d'avant et les deux premières heures : le morceau qui la traverse ne dépend que d'eux), ou, frise glissée,
// son palier seul : du premier point au bord droit de son cadre, moins 10 unités.
void poser_maintenant(EtatB &e) {
    const accueil_b::Disposition &d = g.b;
    fu::Fenetre w0;
    const gl::Bande b = bande(e, gl::Frise::Heures);
    w0.n_visibles = b.n_visibles;
    w0.echelle = gl::etendue(e.temp_h, nullptr, b.n_total, 0, b.n_visibles, visuel::INCONNU_DIX);
    devant_la_frise(e, w0);
    e.geo_h0 = fu::geometrie_heures({d.frise.x, d.frise.y, d.frise.w, d.frise.h}, e.heures,
                                    std::max(0, std::min(b.n_visibles, b.n_total)), rangs_heures(), d.k_pm, w0);
    e.courbe_maintenant = {};
    e.palier_maintenant = {};
    if (!visuel::connu(w0.avant_temp_dix) || e.geo_h0.courbe.n < 2) {
        return;
    }
    e.courbe_maintenant = accueil::courbe_monotone(e.geo_h0.courbe.p, std::min(4, e.geo_h0.courbe.n));
    const Rect col = en_rect(d.colonne);
    const accueil::Pt p0 = e.courbe_maintenant.p[0];
    const accueil::Pt palier[2] = {p0, {col.x + col.w - marge_case() - ub(10), p0.y}};
    e.palier_maintenant = accueil::courbe_monotone(palier, 2);
}

// Le ciel au repos d'une frise, posé à son décalage `decalage` : son image parmi les formes (rien sans image). Vrai s'il est posé.
// Hors du ciel dessiné (ADR-0054), les images des heures et des jours sont rendues ; la case « maintenant » garde la sienne.
bool poser_ciel(EtatB &e, fu::Formes &fs, ImageCiel quoi, int decalage) {
    if (quoi != CIEL_MAINTENANT && !ciel_dessine()) {
        CielRepos &cr = e.ciel[quoi];
        fu::poser_image(quoi, nullptr);
        if (cr.image != nullptr) {
            lv_draw_buf_destroy(cr.image);
            cr = {};
        }
        return false;
    }
    const std::uint32_t cle = ciel_au_repos(e, quoi, decalage);
    if (cle != 0) {
        const Rect r = rect_ciel(quoi);
        fu::image(fs, quoi, static_cast<float>(r.x), static_cast<float>(r.y), static_cast<float>(r.w),
                  static_cast<float>(r.h), cle);
    }
    return cle != 0;
}

void poser_heures(EtatB &e, fu::Formes &fs) {
    const accueil_b::Disposition &d = g.b;
    poser_maintenant(e); // avant le calque : la colonne suit la météo du moment même quand la frise est sous lui
    poser_geometrie(e, gl::Frise::Heures);
    if (g.calque == gl::Frise::Heures) {
        int n = 0;
        const fu::Fenetre w = fenetre(e, gl::Frise::Heures, g.calque_repos[0], false, &n);
        e.geo_travail_h = fu::geometrie_heures({d.frise.x, d.frise.y, d.frise.w, d.frise.h}, e.heures + w.premiere, n,
                                               rangs_heures(), d.k_pm, w);
        const bool ciel = poser_ciel(e, fs, CIEL_HEURES, g.calque_repos[0]);
        formes_heures_style(e, fs, e.geo_travail_h, w.premiere, ciel);
        e.nb_glisse = 0;
        return;
    }
    const int k = e.premiere_h;
    fu::Formes vives{e.formes_glisse, 0, FORMES_GLISSE_MAX, false};
    const bool bouge = g.frise_en_mouvement == gl::Frise::Heures;
    // Le ciel suit la frise au repos ; sous le doigt sans calque (pas de bande prête), les cases glissent sur leur verre (ADR-0039).
    const bool ciel = !bouge && poser_ciel(e, fs, CIEL_HEURES, g.decalage_frise[0]);
    formes_heures_style(e, bouge ? vives : fs, e.geo_h, k, ciel);
    if (bouge) {
        e.nb_glisse = vives.n;
    }
}

void poser_jours(EtatB &e, fu::Formes &fs) {
    const accueil_b::Disposition &d = g.b;
    const fu::RangsJours &rj = rangs_jours();
    poser_geometrie(e, gl::Frise::Jours);
    if (g.calque == gl::Frise::Jours) {
        int n = 0;
        const fu::Fenetre w = fenetre(e, gl::Frise::Jours, g.calque_repos[1], false, &n);
        // La courbe unique pour ses nuits seulement (« Nuages ») : ce sont des formes, l'image du fond ne doit pas changer.
        e.geo_travail_j = fu::geometrie_jours({d.jours.x, d.jours.y, d.jours.w, d.jours.h}, e.jours + w.premiere, n, rj,
                                              d.k_pm, w, &e.serie_j);
        const bool ciel = poser_ciel(e, fs, CIEL_JOURS, g.calque_repos[1]);
        formes_jours_style(e, fs, e.geo_travail_j, w.premiere, ciel);
        e.nb_glisse = 0;
        return;
    }
    const int k = e.premiere_j;
    fu::Formes vives{e.formes_glisse, 0, FORMES_GLISSE_MAX, false};
    const bool bouge = g.frise_en_mouvement == gl::Frise::Jours;
    const bool ciel = !bouge && poser_ciel(e, fs, CIEL_JOURS, g.decalage_frise[1]);
    formes_jours_style(e, bouge ? vives : fs, e.geo_j, k, ciel);
    if (bouge) {
        e.nb_glisse = vives.n;
    }
}

void preparer_formes(EtatB &e) {
    const fr::PaletteFrises &p = palette_cases();
    const ThemePrincipal &t = theme_cases(); // grisé quand la météo est périmée
    const accueil_b::Disposition &d = g.b;
    const int k = d.k_pm;
    const float kf = static_cast<float>(k) / 1000.0F;
    fu::Formes fs{e.formes, 0, FORMES_MAX, false};
    int debut[G_NOMBRE + 1] = {};
    // Ancienne colonne de gauche supprimée (plein écran Variante A, ADR-0049) : groupes G_CARTE, G_TUILES, G_SOLEIL vides.
    debut[G_CARTE] = fs.n;
    debut[G_TUILES] = fs.n;
    debut[G_SOLEIL] = fs.n;
    // La case « Maintenant » plein écran (Variante A, ADR-0049) : ciel de l'heure en cours sur toute la hauteur, ruban + cadre d'alerte
    // si une vigilance officielle est active maintenant (sinon cadre d'accent), et barres radar 5 min bien hautes sur l'horizon.
    debut[G_HEURES] = fs.n;
    const Rect col = en_rect(d.colonne);
    if (!vide(col)) {
        const Rect rc = rect_ciel(CIEL_MAINTENANT);
        const float x = static_cast<float>(rc.x);
        const float y = static_cast<float>(rc.y);
        const float w = static_cast<float>(rc.w);
        const float h = static_cast<float>(rc.h);
        const int bord[2] = {col.x, col.x + col.w};
        if (!poser_ciel(e, fs, CIEL_MAINTENANT, 0)) {
            fu::verre_des_cases(fs, bord, 1, y, h, static_cast<float>(marge_case()),
                                static_cast<float>(rayon_case(CIEL_MAINTENANT)), p.verre_frise);
        }
        // Rubans empilés (jusqu'à 3 pistes) et cadre de vigilance officielle si active sur l'heure en cours, sinon cadre d'accent.
        std::uint8_t actives[vigie::ALERTES_MAX] = {};
        const std::size_t nb_act = e.alertes.nombre > 0 ? vigie::alertes_actives_sur(e.alertes, g.e.maintenant_s,
                                                                                     g.e.maintenant_s + fr::HEURE_S,
                                                                                     actives, vigie::ALERTES_MAX)
                                                        : 0;
        if (nb_act > 0) {
            const std::size_t nb_rub = std::min<std::size_t>(nb_act, vigie::PISTES_ALERTES_MAX);
            const float h_rub = nb_rub <= 1 ? 8.0F : (nb_rub == 2 ? 5.5F : 4.5F);
            const float gap_rub = nb_rub <= 1 ? 0.0F : (nb_rub == 2 ? 2.0F : 1.5F);
            for (std::size_t r = 0; r < nb_rub; ++r) {
                const std::uint32_t col_rub =
                    visuel::couleur_officielle(t, static_cast<int>(e.alertes.alertes[actives[r]].niveau));
                fu::rect(fs, x + 2 * kf, y + (1.0F + static_cast<float>(r) * (h_rub + gap_rub)) * kf, w - 4 * kf,
                         h_rub * kf, h_rub * 0.5F * kf, col_rub, 255);
            }
            const std::uint32_t col_al =
                visuel::couleur_officielle(t, static_cast<int>(e.alertes.alertes[actives[0]].niveau));
            fu::cadre(fs, x, y, w, h, static_cast<float>(rayon_case(CIEL_MAINTENANT)), std::max(1.5F, 2.5F * kf),
                      col_al, 242);
        } else {
            fu::cadre(fs, x, y, w, h, static_cast<float>(rayon_case(CIEL_MAINTENANT)), std::max(1.0F, 1.8F * kf),
                      p.accent, 217);
        }
    }
    // La frise des heures, puis celle des jours : au repos dans l'image du fond, celle qui suit le doigt à part (dessinée en direct).
    debut[G_FRISE_H] = fs.n;
    poser_heures(e, fs);
    debut[G_JOURS] = fs.n;
    poser_jours(e, fs);
    debut[G_NOMBRE] = fs.n;
    e.nb_formes = fs.n;
    if (fs.plein && !e.formes_pleines) {
        LV_LOG_WARN("ACCUEIL_B : plus de %d formes, les dernières ne sont pas dessinées", FORMES_MAX);
    }
    e.formes_pleines = fs.plein;
    Empreinte tout;
    for (int gr = 0; gr < G_NOMBRE; ++gr) {
        e.groupe[gr] = empreinte_formes(e.formes + debut[gr], debut[gr + 1] - debut[gr]);
        tout.u(e.groupe[gr]);
    }
    e.cle_formes = tout.h;
}

void recuire_frise(EtatB &e, gl::Frise f); // plus bas, avec la cuisson
// Le calque du glissé (ADR-0035), plus bas.
std::uint32_t cle_bande(const EtatB &e, gl::Frise f);
void demander_bandes();
void cacher_calque();
bool montrer_calque(EtatB &e, gl::Frise f);
void poser_calque(EtatB &e);
void rendre_frise();
void rendre_bientot();

} // namespace

// Une préparation plus longue que cela laisse une ligne au journal : l'écran ne répond pas au doigt pendant ce temps.
constexpr std::uint32_t DUREE_A_NOTER_MS = 500;

void preparer_b(std::uint32_t *neuf) {
    const VueMeteo &m = g.e.meteo;
    EtatB *ep = etat();
    // Une frise déplacée revient seule à « maintenant » après 30 s sans toucher l'écran (ADR-0035), d'un coup.
    bool revenue[2] = {false, false};
    for (int f = 0; f < 2; ++f) {
        if (gl::doit_revenir(g.decalage_frise[f], g.doigt_pose, lv_tick_get(), g.dernier_toucher_ms)) {
            g.decalage_frise[f] = 0;
            revenue[f] = true;
        }
    }
    if (ep != nullptr) {
        s_ciels_ms = 0;
        const std::uint32_t t0 = lv_tick_get();
        preparer_colonnes(*ep);
        composer_ciel_frises(*ep);
        souffler();
        const std::uint32_t t1 = lv_tick_get();
        preparer_entetes(*ep);
        // Ce que montre la bande du calque a changé pendant qu'il est affiché (de nouvelles données, un autre ciel, thème, langue) : il
        // est caché, la frise reprend le chemin d'avant (redessinée sous le doigt, ou immobile à son décalage si elle est lâchée).
        const gl::Frise fc = g.calque;
        const bool calque_perime = fc != gl::Frise::Aucune && cle_bande(*ep, fc) != ep->bandes[rang(fc)].cle;
        if (calque_perime) {
            cacher_calque();
        }
        preparer_formes(*ep);
        const std::uint32_t t2 = lv_tick_get();
        if (t2 - t0 >= DUREE_A_NOTER_MS) {
            ESP_LOGI("accueil", "préparation en %u ms (calcul %u, ciels %u, reste %u)", static_cast<unsigned>(t2 - t0),
                     static_cast<unsigned>(t1 - t0), static_cast<unsigned>(s_ciels_ms),
                     static_cast<unsigned>(t2 - t1 - s_ciels_ms));
        }
        if (calque_perime) {
            recuire_frise(*ep, fc);
        }
        for (int f = 0; f < 2; ++f) {
            if (revenue[f]) {
                recuire_frise(*ep, f == 1 ? gl::Frise::Jours : gl::Frise::Heures);
            }
        }
        demander_bandes(); // une bande à refaire : la minuterie du calque la prépare, par tranches, quand personne ne touche
    }
    const int langue = i18n::indice(i18n::langue_courante());
    const std::uint32_t cle_fuseau = ecran::heure::cle_du_fuseau(fuseau());
    const auto base = [&](Empreinte &e) {
        e.u(static_cast<std::uint32_t>(langue));
        e.u(m.connue);
        e.u(m.perimee);
        e.u(g.cle_disposition);
        e.u(static_cast<std::uint32_t>(g.e.pluie_ciel)); // la pluie et le vent du ciel (13/12/2026)
        e.u(static_cast<std::uint32_t>(g.e.vent_ciel));
        e.u(static_cast<std::uint32_t>(g.e.style_frises)); // le style des frises (ADR-0054)
    };
    const auto rangee = [&](Empreinte &e) {
        e.u(static_cast<std::uint32_t>(g.mode.raison));
        e.u(static_cast<std::uint32_t>(g.mode.profil));
        e.u(g.mode.epingle);
        e.u(static_cast<std::uint32_t>(g.e.normale.etat));
        e.u(static_cast<std::uint32_t>(g.e.normale.ecart_dix));
        e.u(m.exemple);
        e.s(phrase_perimee_du_moment()); // la phrase passe de l'heure à la date au bout d'un jour
    };
    {
        Empreinte e;
        base(e);
        e.s(m.ville);
        e.u(g.e.bandeau.present); // la pastille d'alerte réserve sa place à droite du lieu
        e.u(g.e.bandeau.empreinte);
        e.u(static_cast<std::uint32_t>(alerte_du_jour()));
        if (g.b.portrait) {
            rangee(e);
        }
        neuf[Z_BARRE] = e.h;
    }
    {
        Empreinte e;
        base(e);
        e.u(g.e.heure_connue);
        e.s(g.e.heure);
        e.s(g.e.date);
        e.s(g.e.date_attente);
        e.i(g.e.maintenant_s > 0 ? jour_local(g.e.maintenant_s) : 0);
        neuf[Z_HORLOGE] = e.h;
    }
    {
        Empreinte e;
        base(e);
        e.u(m.code);
        e.u(m.jour);
        e.u(m.temp_dix);
        e.u(m.ressenti_dix);
        if (!g.b.portrait) {
            rangee(e);
        }
        neuf[Z_MAINTENANT] = e.h;
    }
    {
        Empreinte e;
        base(e);
        e.u(m.vent_dix_kmh);
        e.u(m.rafales_dix_kmh);
        e.u(m.direction_deg);
        e.u(m.pression_dix_hpa);
        e.u(m.tendance_dix_hpa_3h);
        e.u(m.humidite_pct);
        const visuel::Previsions *p = g.e.previsions;
        e.u(p != nullptr ? static_cast<std::uint32_t>(p->nuages_total_pct) : 0xFFFFU);
        e.u(p != nullptr ? static_cast<std::uint32_t>(p->nuages_bas_pct) : 0xFFFFU);
        e.u(p != nullptr ? static_cast<std::uint32_t>(p->nuages_moyens_pct) : 0xFFFFU);
        e.u(p != nullptr ? static_cast<std::uint32_t>(p->nuages_hauts_pct) : 0xFFFFU);
        neuf[Z_TUILES] = e.h;
    }
    {
        Empreinte e;
        base(e);
        e.u(cle_fuseau);
        std::int64_t lever = 0, coucher = 0;
        if (lever_coucher_du_jour(&lever, &coucher)) {
            e.i(lever / 60);
            e.i(coucher / 60);
        }
        e.u(m.uv_dix);
        e.u(m.jour);
        // Le point du soleil avance d'un pixel toutes les quelques minutes : la zone ne se repeint que quand il bouge.
        const Rect &r = g.rect[Z_SOLEIL];
        const int aw = std::max(1, r.w - ub(28) - ub(74));
        if (g.e.maintenant_s > 0) {
            const ecran::heure::HeureLocale h = heure_du(g.e.maintenant_s);
            e.u(static_cast<std::uint32_t>((h.heure * 60 + h.minute) * aw / 1440));
            e.u(static_cast<std::uint32_t>(visuel::phase_lune(g.e.maintenant_s).eclairement_pct));
        }
        neuf[Z_SOLEIL] = e.h;
    }
    {
        Empreinte e;
        base(e);
        e.u(cle_fuseau);
        if (ep != nullptr) {
            const fr::PluieHeure &ph = ep->pluie;
            e.u(static_cast<std::uint32_t>(ph.genre));
            e.u(static_cast<std::uint32_t>(ph.force));
            e.u(ph.force_connue ? 1U : 0U); // le débit du radar lu après coup : la force s'écrit
            e.u(static_cast<std::uint32_t>(ph.dans_min));
            e.i(ph.fin_s / 60);
            e.i(ph.debut_s / 60);
            e.u(static_cast<std::uint32_t>(ph.n));
            e.u(ep->brouillard.present);
            e.u(static_cast<std::uint32_t>(ep->brouillard.km));
            e.i(ep->brouillard.mesure_s);
            // La case « Maintenant » plein écran (Variante A, ADR-0049).
            e.i(g.e.maintenant_s / 60);
            e.u(g.e.heure_connue);
            e.s(g.e.heure);
            e.u(g.decalage_frise[0] != 0);
            e.u(ep->cle_frises); // les signes sous nuage dans la case Maintenant (ADR-0049)
            e.u(ep->alertes.empreinte);
            e.u(m.code);
            e.u(m.jour);
            e.u(m.temp_dix);
            e.u(m.ressenti_dix);
            e.u(m.vent_dix_kmh);
            e.u(m.rafales_dix_kmh);
            e.u(m.direction_deg);
            const fr::ProchainePluie pp = fr::prochaine_pluie_24h(ep->heures, ep->nh, g.e.maintenant_s);
            e.u(pp.trouvee);
            e.u(pp.neige);
            e.i(pp.instant_s / 60);
            const fr::ColonneHeure &c = ep->maintenant;
            e.u(c.temp_dix);
            e.u(c.vent_dix_kmh);
            e.u(c.rafales_dix_kmh);
            e.u(c.direction_deg);
        }
        neuf[Z_PLUIE] = e.h;
    }
    {
        Empreinte e;
        base(e);
        e.u(cle_fuseau);
        if (ep != nullptr) {
            e.i(g.decalage_frise[0]); // la frise glissée se repeint (ADR-0035)
            e.u(g.frise_en_mouvement == gl::Frise::Heures);
            e.u(ep->cle_frises);          // le lever et le coucher (ADR-0039)
            e.u(ep->alertes.empreinte);   // les rubans et badges de vigilances officielles (ADR-0049)
            e.u(ep->maintenant.temp_dix); // l'échelle et le début de la courbe (la colonne « maintenant »)
            for (int i = 0; i < ep->nh; ++i) {
                const fr::ColonneHeure &c = ep->heures[i];
                e.i(c.instant_s);
                e.u(c.temp_dix);
                e.u(c.code);
                e.u(c.jour);
                e.u(c.vent_dix_kmh);
                e.u(c.rafales_dix_kmh);
                e.u(c.direction_deg);
            }
        }
        neuf[Z_HEURES] = e.h;
    }
    {
        Empreinte e;
        base(e);
        e.u(cle_fuseau);
        if (ep != nullptr) {
            e.u(ep->aujourdhui);
            e.i(g.decalage_frise[1]);
            e.u(g.frise_en_mouvement == gl::Frise::Jours);
            e.u(ep->cle_frises);
            e.u(ep->alertes.empreinte); // les rubans et badges de vigilances officielles (ADR-0049)
            for (int i = 0; i < ep->nj; ++i) {
                const fr::ColonneJour &c = ep->jours[i];
                e.i(c.date_s);
                e.u(c.code);
                e.u(c.min_dix);
                e.u(c.max_dix);
                e.u(c.pluie_dix_mm);
                e.u(c.ensoleillement_min);
                e.u(c.vent_dix_kmh);
                e.u(c.direction_deg);
                e.u(c.rafales_dix_kmh);
            }
        }
        neuf[Z_SEMAINE] = e.h;
    }
    {
        Empreinte e; // barre centrale (ADR-0049) : ville, pastilles d'état, légende de la pluie
        base(e);
        e.s(m.ville);
        e.u(g.e.vigilances_non_lues);
        rangee(e);
        neuf[Z_BANDEAU] = e.h;
    }
}

// ---- les formes : dessin direct et cuisson -----------------------------------------------------------------------------------

namespace {
bool s_formes_en_direct = false;      // mesure : formes dessinées en direct en plus de l'image cuite
bool s_voile_a_chaque_dessin = false; // mesure : voile des jours recuit à chaque dessin
} // namespace

void sur_dessin_fond_b(lv_event_t *evenement) {
    if (!g.est_accueil) {
        return;
    }
    const EtatB *e = s_etat;
    if (e == nullptr) {
        return;
    }
    const dz::Pinceau pc = pinceau_cases(lv_event_get_layer(evenement));
    if (!g.b_cuit || s_formes_en_direct) {
        fu::dessiner_formes(pc, e->formes, e->nb_formes);
    }
    // La frise qui suit le doigt (ADR-0035) : ses formes en direct, sur le fond nu de sa carte, sans déborder de la frise (ses colonnes
    // voisines sont posées au-delà de ses bords).
    if (g.frise_en_mouvement != gl::Frise::Aucune && e->nb_glisse > 0) {
        const Rect &r = g.rect[g.frise_en_mouvement == gl::Frise::Jours ? Z_SEMAINE : Z_HEURES];
        lv_layer_t *couche = pc.couche;
        const lv_area_t avant = couche->_clip_area;
        const lv_area_t coupe = {std::max<std::int32_t>(avant.x1, r.x), std::max<std::int32_t>(avant.y1, r.y),
                                 std::min<std::int32_t>(avant.x2, r.x + r.w - 1),
                                 std::min<std::int32_t>(avant.y2, r.y + r.h - 1)};
        if (coupe.x1 <= coupe.x2 && coupe.y1 <= coupe.y2) {
            couche->_clip_area = coupe;
            fu::dessiner_formes(pc, e->formes_glisse, e->nb_glisse);
            couche->_clip_area = avant;
        }
    }
}

namespace {

std::uint32_t cle_ciel() {
    Empreinte c;
    c.u(g.ciel_haut);
    c.u(g.ciel_bas);
    c.u(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(g.ciel_image)));
    return c.h;
}

std::uint32_t cle_cuisson(const EtatB &e) {
    Empreinte cle;
    cle.u(e.cle_formes);
    cle.u(g.ciel_haut);
    cle.u(g.ciel_bas);
    cle.u(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(g.ciel_image)));
    return cle.h;
}

// Une couche de dessin dans l'image `image`, dont le pixel (0, 0) est le pixel (ox, oy) de l'écran, coupée à `zone` (coordonnées de
// l'écran) : les dessins y posent leurs tâches, vider_couche les exécute. Des appels directs (pas de rappel) : la garde de pile
// (tools/pile_statique.py) suit tout le chemin.
void ouvrir_couche(lv_layer_t &couche, lv_draw_buf_t *image, int ox, int oy, const lv_area_t &zone) {
    lv_layer_init(&couche);
    couche.draw_buf = image;
    couche.color_format = static_cast<lv_color_format_t>(image->header.cf);
    couche.buf_area = {ox, oy, ox + static_cast<int32_t>(image->header.w) - 1,
                       oy + static_cast<int32_t>(image->header.h) - 1};
    couche._clip_area = zone;
    couche.phy_clip_area = zone;
    lv_draw_unit_send_event(nullptr, LV_EVENT_CHILD_CREATED, &couche);
}

void vider_couche(lv_layer_t &couche) {
    couche.all_tasks_added = true;
    while (couche.draw_task_head != nullptr) {
        lv_draw_dispatch_wait_for_request();
        if (!lv_draw_dispatch_layer(lv_obj_get_display(g.ecran), &couche)) {
            lv_draw_wait_for_finish();
            lv_draw_dispatch_request();
        }
    }
    lv_draw_unit_send_event(nullptr, LV_EVENT_SCREEN_LOAD_START, &couche);
    lv_draw_unit_send_event(nullptr, LV_EVENT_CHILD_DELETED, &couche);
}

// Peint les formes dans l'image du fond, seulement dans `zone` (l'image entière, ou la carte d'une frise).
void peindre_formes(const EtatB &e, const lv_area_t &zone) {
    lv_layer_t couche;
    ouvrir_couche(couche, g.ciel_image, 0, 0, zone);
    fu::dessiner_formes(pinceau_cases(&couche), e.formes, e.nb_formes);
    vider_couche(couche);
}

} // namespace

bool cuire_formes_b() {
    EtatB *e = s_etat;
    if (e == nullptr || g.ciel_image == nullptr) {
        g.b_cuit = false;
        return false;
    }
    const std::uint32_t cle = cle_cuisson(*e);
    if (g.b_cuit && cle == e->cle_cuite) {
        return false;
    }
    const bool deja = g.b_cuit;
    e->cle_cuite = cle;
    e->ciel_cuit = cle_ciel();
    remplir_fond(g.ciel_image, g.ciel_haut, g.ciel_bas);
    const lv_area_t tout = {0, 0, static_cast<int32_t>(g.ciel_image->header.w) - 1,
                            static_cast<int32_t>(g.ciel_image->header.h) - 1};
    peindre_formes(*e, tout);
    g.b_cuit = true;
    // Seules les cartes dont les formes ont changé sont repeintes (le reste de l'image est retramé au même pixel). La première
    // cuisson (après le premier écran dessiné en direct) ne change aucun pixel : rien à repeindre non plus... sauf si les formes
    // ont changé entre-temps, ce que les empreintes disent.
    const accueil_b::Disposition &d = g.b;
    const Rect cartes[G_NOMBRE] = {en_rect(d.carte),  en_rect(d.bloc_tuiles), en_rect(d.soleil),
                                   en_rect(d.heures), en_rect(d.frise),       en_rect(d.jours)};
    for (int gr = 0; gr < G_NOMBRE; ++gr) {
        if (!deja || e->groupe[gr] != e->groupe_cuit[gr]) {
            if (deja && !vide(cartes[gr])) {
                const lv_area_t zone = {cartes[gr].x, cartes[gr].y, cartes[gr].x + cartes[gr].w - 1,
                                        cartes[gr].y + cartes[gr].h - 1};
                lv_obj_invalidate_area(g.ecran, &zone);
            }
            e->groupe_cuit[gr] = e->groupe[gr];
        }
    }
    return true;
}

namespace {

// Recuit la seule carte d'une frise dont les formes viennent de changer (le glissé : son début, le lâcher, le retour à
// « maintenant ») et la fait repeindre : une fraction du prix de cuire_formes_b. Si autre chose a changé depuis la dernière cuisson
// (une autre carte, le ciel), toute l'image est recuite. Rien sans image (les formes sont alors dessinées en direct).
void recuire_frise(EtatB &e, gl::Frise f) {
    const int groupe = f == gl::Frise::Jours ? G_JOURS : G_FRISE_H;
    const Rect r = en_rect(f == gl::Frise::Jours ? g.b.jours : g.b.frise);
    if (!g.b_cuit || g.ciel_image == nullptr || vide(r)) {
        return;
    }
    bool seule = e.ciel_cuit == cle_ciel();
    for (int gr = 0; gr < G_NOMBRE && seule; ++gr) {
        seule = gr == groupe || e.groupe[gr] == e.groupe_cuit[gr];
    }
    if (!seule) {
        cuire_formes_b();
        return;
    }
    const lv_area_t zone = {r.x, r.y, r.x + r.w - 1, r.y + r.h - 1};
    remplir_fond_zone(g.ciel_image, g.ciel_haut, g.ciel_bas, zone);
    peindre_formes(e, zone);
    e.groupe_cuit[groupe] = e.groupe[groupe];
    e.cle_cuite = cle_cuisson(e);
    lv_obj_invalidate_area(g.ecran, &zone);
}

} // namespace

// ---- le glissé des frises (ADR-0035) ------------------------------------------------------------------------------------------
//
// Le doigt se pose sur une frise ; au-delà du seuil de glissement, s'il part à l'horizontale et que la frise a plus de colonnes que sa
// fenêtre, la frise le suit : elle quitte l'image du fond (sa carte y est recuite sans elle) et se dessine en direct à chaque
// mouvement. Au lâcher, elle s'aligne d'un coup sur la colonne entière la plus proche, sans élan ni fondu, et retrouve l'image du fond.
// Un appui court l'ouvre en page pleine (sur_toucher) ; un doigt qui a glissé n'ouvre rien.

namespace {

gl::Frise frise_sous(int x, int y) {
    if (dans_les_heures_b(x, y)) {
        return gl::Frise::Heures;
    }
    if (dans_les_jours_b(x, y)) {
        return gl::Frise::Jours;
    }
    return gl::Frise::Aucune;
}

void repeindre_frise(gl::Frise f) {
    lv_obj_t *z = g.zone[f == gl::Frise::Jours ? Z_SEMAINE : Z_HEURES];
    if (z != nullptr) {
        lv_obj_invalidate(z);
    }
}

// La colonne « maintenant » montre un palier quand la frise des heures a glissé, le début de la courbe sinon : à repeindre quand ça
// change. Le glissé (sous le calque ou en redessin) ne repasse pas par les empreintes des zones.
void suivre_colonne(gl::Frise f) {
    if (f == gl::Frise::Heures && (g.decalage_frise[0] != 0) != s_colonne_en_palier && g.zone[Z_PLUIE] != nullptr) {
        s_colonne_en_palier = g.decalage_frise[0] != 0;
        lv_obj_invalidate(g.zone[Z_PLUIE]);
    }
}

// La frise qui suit le doigt, posée à son décalage : sa géométrie et ses formes en direct (rien d'autre n'est refait).
void reposer(EtatB &e, gl::Frise f) {
    fu::Formes rien{nullptr, 0, 0, false}; // les formes vont aux formes en direct
    if (f == gl::Frise::Jours) {
        poser_jours(e, rien);
    } else {
        poser_heures(e, rien);
    }
}

} // namespace

void glisse_poser(int x, int y) {
    g.doigt_pose = true;
    g.dernier_toucher_ms = lv_tick_get();
    const gl::Frise sous = g.est_accueil ? frise_sous(x, y) : gl::Frise::Aucune;
    // La frise lâchée il y a un instant est encore sous le calque : un doigt sur l'AUTRE frise la fait revenir tout de suite (il n'y a
    // qu'un calque) ; sur la même, le calque reste et un nouveau glissé repart de lui.
    if (g.calque != gl::Frise::Aucune && g.calque != sous) {
        rendre_frise();
    }
    g.doigt = gl::poser(sous, x, y);
}

void glisse_bouger(int x, int y) {
    EtatB *e = s_etat;
    if (!g.est_accueil || e == nullptr || !g.doigt_pose) {
        return;
    }
    g.dernier_toucher_ms = lv_tick_get();
    if (g.doigt.geste == gl::Geste::Indecis) {
        const gl::Frise f = g.doigt.frise;
        const bool peut = f != gl::Frise::Aucune && gl::defile(bande(*e, f));
        g.doigt = gl::bouger(g.doigt, x, y, g.seuil_glissement, peut ? g.decalage_frise[rang(f)] : 0, peut);
        if (g.doigt.geste == gl::Geste::Glisse) {
            g.frise_en_mouvement = f;
            // Le calque : la bande préparée d'avance cache la frise, l'image du fond ne change pas. Sinon (bande pas prête ou plus à
            // jour) : le chemin d'avant, la frise sort des formes cuites et se dessine en direct.
            if (g.calque == f) {
                poser_calque(*e); // lâchée il y a un instant, encore sous le calque : le glissé repart de lui
            } else if (!montrer_calque(*e, f)) {
                preparer_formes(*e);  // la frise sort des formes cuites (ses formes vont au dessin direct)
                recuire_frise(*e, f); // sa carte, sans elle
                repeindre_frise(f);
            }
        }
    }
    if (g.doigt.geste != gl::Geste::Glisse) {
        return;
    }
    const gl::Frise f = g.doigt.frise;
    const int d = gl::suivre(bande(*e, f), g.doigt, x);
    if (d == g.decalage_frise[rang(f)]) {
        return;
    }
    g.decalage_frise[rang(f)] = d;
    suivre_colonne(f);
    if (g.calque == f) {
        poser_calque(*e); // la bande glisse, l'échelle se redessine par-dessus
        return;
    }
    reposer(*e, f);
    repeindre_frise(f);
}

void glisse_lever() {
    g.doigt_pose = false;
    g.dernier_toucher_ms = lv_tick_get();
    const gl::Frise f = g.frise_en_mouvement;
    EtatB *e = s_etat;
    g.frise_en_mouvement = gl::Frise::Aucune;
    if (f == gl::Frise::Aucune || e == nullptr) {
        return;
    }
    g.decalage_frise[rang(f)] = gl::aligner(bande(*e, f), g.decalage_frise[rang(f)]);
    suivre_colonne(f);
    if (g.calque == f) {
        // Sous le calque : la bande s'aligne d'un coup ; la frise immobile, alignée, revient dessous peu après (rendre_frise), une
        // fois cette image à l'écran : le lâcher ne paie pas la cuisson.
        poser_calque(*e);
        rendre_bientot();
        return;
    }
    e->nb_glisse = 0;
    preparer_formes(*e);  // la frise alignée revient dans les formes cuites
    recuire_frise(*e, f); // sa carte, avec elle
    repeindre_frise(f);
}

bool glisse_appui_court() { return gl::appui_court(g.doigt); }

bool glisse_en_cours() { return g.doigt.geste == gl::Geste::Glisse; }

// ---- zones ------------------------------------------------------------------------------------------------------------------

namespace {

// La carte « maintenant » : positions de l'esquisse, relatives au coin de la carte.
void dessiner_lieu(const Ctx &c) {
    const ThemePrincipal &t = *g.theme;
    const Rect carte = en_rect(g.b.carte);
    // La place à droite : la pastille de l'alerte officielle (un objet à part) ou celle déduite de la météo (dessinée ici).
    const LigneLieu l = ligne_lieu(carte, g.b.portrait, g.composition);
    if (l.deduite.ok) {
        dessiner_pilule_alerte(c.pc, l.deduite, l.deduite.x, l.deduite.y, couleur_alerte(t, alerte_du_jour()), false);
    }
    const int cy = carte.y + ub(21);
    if (l.a_ville) {
        const int cote = ub(22);
        icones::piece(c.pc.couche, Piece::epingle, cote, carte.x + ub(21) - cote / 2, cy - cote / 2, t.texte_2);
        texte_base(c.pc, *l.ville.police, l.ville.texte, l.x_ville, carte.y + ub(28),
                   std::max(ub(30), l.w_ville) + ub(4), LV_TEXT_ALIGN_LEFT, t.texte_2);
    }
    // En portrait les pastilles suivent le lieu, et leur deuxième rangée est sous lui (dans cette zone).
    if (g.b.portrait && g.b.rangees > 0) {
        dessiner_rangees(c.pc);
    }
}

// Coupe `s` en deux lignes à un espace, chacune tenant dans `w` avec la police `p` ; la coupure la plus à droite qui tient. Faux si
// aucune ne tient (un mot plus long que `w`, ou pas d'espace).
bool couper_en_deux(const Police &p, const char *s, int w, char *l1, std::size_t n1, char *l2, std::size_t n2) {
    const std::size_t n = std::strlen(s);
    for (std::size_t i = n; i-- > 0;) {
        if (s[i] != ' ') {
            continue;
        }
        std::snprintf(l1, n1, "%.*s", static_cast<int>(i), s);
        std::snprintf(l2, n2, "%s", s + i + 1);
        if (dz::largeur_texte(p, l1) <= w) {
            return dz::largeur_texte(p, l2) <= w;
        }
    }
    return false;
}

// « mercredi » et « 9 décembre » : la date longue du lieu coupée après le nom du jour (avant lui en turc, où il vient à la fin).
bool date_en_deux_lignes(char *l1, std::size_t n1, char *l2, std::size_t n2) {
    if (!g.e.heure_connue || g.e.maintenant_s <= 0) {
        return false;
    }
    const i18n::Langue langue = i18n::langue_courante();
    const ecran::heure::HeureLocale h = heure_du(g.e.maintenant_s);
    char complete[64];
    if (visuel::formater_date(langue, h, complete, sizeof complete, false) == 0) {
        return false;
    }
    const std::string_view jour = visuel::nom_jour_l(langue, h.jour_semaine);
    std::snprintf(l1, n1, "%.*s", static_cast<int>(jour.size()), jour.data());
    const std::string_view s(complete);
    if (langue == i18n::Langue::Tr) {
        // « 9 Aralık Çarşamba » : la date avant le nom du jour.
        const std::size_t fin = s.size() > jour.size() + 1 ? s.size() - jour.size() - 1 : 0;
        std::snprintf(l2, n2, "%.*s", static_cast<int>(fin), s.data());
    } else {
        std::size_t debut = std::min(jour.size(), s.size());
        while (debut < s.size() && (s[debut] == ' ' || s[debut] == ',')) {
            ++debut;
        }
        std::snprintf(l2, n2, "%.*s", static_cast<int>(s.size() - debut), s.data() + debut);
    }
    return l1[0] != '\0' && l2[0] != '\0';
}

// La carte « maintenant » vue par l'heure et la météo : en portrait elles descendent sous la deuxième rangée de pastilles.
Rect carte_du_corps() {
    Rect carte = en_rect(g.b.carte);
    carte.y += g.b.decalage;
    carte.h -= g.b.decalage;
    return carte;
}

void dessiner_horloge_b(const Ctx &c) {
    const ThemePrincipal &t = *g.theme;
    const Rect carte = carte_du_corps();
    const bool portrait = g.b.portrait;
    const char *heure = g.e.heure_connue ? g.e.heure : texte_principal::kHeureAbsente;
    const int base_heure = carte.y + ub(portrait ? 102 : 86);
    texte_base(c.pc, g.heure, heure, carte.x + ub(14), base_heure, ub(140), LV_TEXT_ALIGN_LEFT, t.texte);
    const int x_date = carte.x + ub(156);
    const int w_date = c.x + c.w - x_date - ub(6);
    char l1[48], l2[64];
    if (date_en_deux_lignes(l1, sizeof l1, l2, sizeof l2)) {
        const Ajuste a1 = ajuster({&g.b18, &g.petit}, l1, w_date);
        const Ajuste a2 = ajuster({&g.b18, &g.petit}, l2, w_date);
        texte_base(c.pc, *a1.police, a1.texte, x_date, carte.y + ub(portrait ? 78 : 62), w_date + ub(4),
                   LV_TEXT_ALIGN_LEFT, t.texte_3);
        texte_base(c.pc, *a2.police, a2.texte, x_date, carte.y + ub(portrait ? 100 : 84), w_date + ub(4),
                   LV_TEXT_ALIGN_LEFT, t.texte_3);
        return;
    }
    // Pas d'heure sûre : la phrase d'attente, sur deux lignes au plus.
    const char *attente = g.e.date_attente != nullptr && g.e.date_attente[0] != '\0'
                              ? g.e.date_attente
                              : texte_principal::t(texte_principal::kDateAttente);
    dz::texte(c.pc, g.petit, attente, x_date, carte.y + ub(portrait ? 64 : 48), w_date, LV_TEXT_ALIGN_LEFT, t.texte_3,
              LV_OPA_COVER, 2);
}

void dessiner_maintenant_b(const Ctx &c) {
    const ThemePrincipal &t = theme_meteo();
    const VueMeteo &m = g.e.meteo;
    const Rect carte = carte_du_corps();
    const bool portrait = g.b.portrait;
    // Positions de l'esquisse (relatives à la carte) : icône, température, texte, ressenti.
    const int ix = carte.x + ub(portrait ? 318 : 44);
    const int iy = carte.y + ub(portrait ? 92 : 140);
    const int cote = ub(portrait ? 62 : 66);
    const int x_temp = carte.x + ub(portrait ? 352 : 84);
    const int base_temp = carte.y + ub(portrait ? 116 : 164);
    const int x_texte = carte.x + ub(portrait ? 456 : 196);
    const int base_texte = carte.y + ub(portrait ? 88 : 134);
    const int base_ressenti = carte.y + ub(portrait ? 112 : 158);
    const int droite = carte.x + carte.w - ub(6);
    if (!m.connue) {
        icones::meteo(c.pc.couche, IdIcone::inconnue, cote, ix - cote / 2, iy - cote / 2, t, 110);
        const int x = x_temp;
        texte_ajuste(c.pc, {&g.corps, &g.petit, &g.micro}, texte_principal::t(texte_principal::kMeteoIndisponible), x,
                     iy, droite - x, LV_TEXT_ALIGN_LEFT, t.texte_2);
    } else {
        icones::meteo(c.pc.couche, icone_pour_code(m.code, m.jour), cote, ix - cote / 2, iy - cote / 2, t);
        char temp[24];
        fmt_temp(temp, sizeof temp, m.temp_dix);
        const int w_temp = dz::largeur_texte(g.temperature, temp);
        texte_base(c.pc, g.temperature, temp, x_temp, base_temp, w_temp + ub(4), LV_TEXT_ALIGN_LEFT,
                   connu(m.temp_dix) ? couleur_temperature(m.temp_dix, t.rampe) : t.texte);
        // Le texte se décale si une température longue (« -12° ») dépasse sa place.
        const int x_t = std::max(x_texte, x_temp + w_temp + ub(6));
        const int w = droite - x_t;
        if (w > ub(30)) {
            char libelle[64];
            libelle_meteo(libelle, sizeof libelle, m.code, m.jour);
            // Une ligne si le libellé tient (19 puis 15) ; sinon deux lignes coupées à un espace (« Partiellement / nuageux »),
            // le ressenti descend d'autant.
            char l1[64] = {}, l2[64] = {};
            const Police *p2 = nullptr;
            if (dz::largeur_texte(g.petit, libelle) > w) {
                for (const Police *pp : {&g.petit, &g.micro}) {
                    if (couper_en_deux(*pp, libelle, w, l1, sizeof l1, l2, sizeof l2)) {
                        p2 = pp;
                        break;
                    }
                }
                // Trop long même sur deux lignes et sur une seule en 13 (« Gewitter mit leichtem Hagel ») : la première ligne
                // entière, la seconde abrégée, plutôt qu'une ligne coupée après deux mots.
                if (p2 == nullptr && dz::largeur_texte(g.micro, libelle) > w) {
                    l1[0] = l2[0] = '\0';
                    couper_en_deux(g.petit, libelle, w, l1, sizeof l1, l2, sizeof l2);
                    if (l2[0] != '\0' && dz::largeur_texte(g.petit, l1) <= w) {
                        p2 = &g.petit;
                    }
                }
            }
            int b_ressenti = base_ressenti;
            if (p2 != nullptr) {
                const int pas = ub(18);
                const Ajuste a2 = ajuster({p2}, l2, w);
                texte_base(c.pc, *p2, l1, x_t, base_texte - ub(8), w + ub(4), LV_TEXT_ALIGN_LEFT, t.texte_2);
                texte_base(c.pc, *p2, a2.texte, x_t, base_texte - ub(8) + pas, w + ub(4), LV_TEXT_ALIGN_LEFT,
                           t.texte_2);
                b_ressenti = base_texte - ub(8) + pas + ub(20);
            } else {
                const Ajuste a = ajuster({&g.corps, &g.petit, &g.micro}, libelle, w);
                texte_base(c.pc, *a.police, a.texte, x_t, base_texte, w + ub(4), LV_TEXT_ALIGN_LEFT, t.texte_2);
            }
            if (connu(m.ressenti_dix)) {
                char ressenti[24], mention[48];
                fmt_temp(ressenti, sizeof ressenti, m.ressenti_dix);
                const char *motif = texte_principal::t("ressenti %s");
                std::snprintf(mention, sizeof mention, motif, ressenti);
                const Ajuste r = ajuster({&g.petit, &g.micro}, mention, w);
                // La valeur dans la couleur de sa température, le mot autour en discret (la carte Vigie de Home Assistant,
                // vigie-api#401) ; une mention abrégée pour tenir reste d'une seule couleur.
                const char *ou = std::strstr(motif, "%s");
                if (ou != nullptr && std::strcmp(r.texte, mention) == 0) {
                    char avant[48] = {};
                    std::snprintf(avant, sizeof avant, "%.*s", static_cast<int>(ou - motif), motif);
                    int x = x_t;
                    const auto morceau = [&](const char *s, std::uint32_t rgb) {
                        const int l = dz::largeur_texte(*r.police, s);
                        texte_base(c.pc, *r.police, s, x, b_ressenti, l + ub(4), LV_TEXT_ALIGN_LEFT, rgb);
                        x += l;
                    };
                    morceau(avant, t.texte_3);
                    morceau(ressenti, couleur_temperature(m.ressenti_dix, t.rampe));
                    morceau(ou + 2, t.texte_3);
                } else {
                    texte_base(c.pc, *r.police, r.texte, x_t, b_ressenti, w + ub(4), LV_TEXT_ALIGN_LEFT, t.texte_3);
                }
            }
        }
    }
    if (!portrait && g.b.rangees > 0) {
        dessiner_rangees(c.pc);
    }
}

// ---- tuiles ----

void boussole(const dz::Pinceau &pc, int cx, int cy, int r, int fleche_deg, std::uint32_t rgb) {
    const int ep = std::max(2, ub(2.4F));
    dz::anneau(pc, cx, cy, r, ep, rgb);
    for (int a = 0; a < 360; a += 90) {
        const double t = a * 3.14159265358979 / 180.0;
        dz::trait(pc, cx + static_cast<int>(std::lround(std::sin(t) * (r - ub(5)))),
                  cy - static_cast<int>(std::lround(std::cos(t) * (r - ub(5)))),
                  cx + static_cast<int>(std::lround(std::sin(t) * (r - ub(1.5F)))),
                  cy - static_cast<int>(std::lround(std::cos(t) * (r - ub(1.5F)))), std::max(1, ub(2)), rgb);
    }
    texte_centre(pc, g.b10, "N", cx, cy - r + ub(13), ub(14), rgb);
    if (fleche_deg != INCONNU) {
        fu::fleche_vent(pc, cx, cy + ub(2), ub(19 * 1.15F), fleche_deg, rgb);
    }
}

// Demi-cercle à cinq segments colorés et aiguille : `v_pm` de 0 (basse) à 1000 (haute) ; INCONNU : sans aiguille.
void jauge(const dz::Pinceau &pc, int cx, int cy, int r, int v_pm, const fr::PaletteFrises &p, std::uint32_t aiguille) {
    const int ep = std::max(2, r * 32 / 100);
    for (int i = 0; i < 5; ++i) {
        // LVGL : angles en degrés, 0 à droite, sens horaire ; le demi-cercle du haut va de 180 à 360.
        const int a1 = 180 + i * 36 + 2;
        const int a2 = 180 + (i + 1) * 36 - 2;
        dz::arc(pc, cx, cy, r + ep / 2, ep, a1, a2, p.jauge[i]);
    }
    if (v_pm != INCONNU) {
        const double a = 3.14159265358979 * (1.0 - std::max(0, std::min(1000, v_pm)) / 1000.0);
        dz::trait(pc, cx, cy, cx + static_cast<int>(std::lround(std::cos(a) * r * 0.85)),
                  cy - static_cast<int>(std::lround(std::sin(a) * r * 0.85)), std::max(2, ub(3)), aiguille);
    }
    dz::disque(pc, cx, cy, std::max(2, r / 5), aiguille);
}

// La goutte de l'humidité : un disque et une pointe (l'esquisse : boîte de 24).
void goutte(const dz::Pinceau &pc, int cx, int cy, int s, std::uint32_t rgb) {
    const int r = s * 85 / 240;
    const int c_y = cy - s * 13 / 24 + s * 162 / 240;
    dz::disque(pc, cx, c_y, r, rgb);
    dz::triangle(pc, cx, cy - s * 13 / 24 + s * 15 / 240, cx + r, c_y - r / 4, cx - r, c_y - r / 4, rgb);
}

// Les trois étages de nuages en barres (H, M, B), larges de `w` à partir de `x`.
void barres_nuages(const dz::Pinceau &pc, int x, int y, int w, const int *pct, const ThemePrincipal &t,
                   const fr::PaletteFrises &) {
    static constexpr const char *LETTRES[3] = {"H", "M", "B"};
    for (int i = 0; i < 3; ++i) {
        const int yy = y + ub(i * 11.0F);
        texte_base(pc, g.b10, LETTRES[i], x, yy + ub(8), ub(10), LV_TEXT_ALIGN_LEFT, t.texte_3);
        const int bx = x + ub(10);
        const int bw = w - ub(10);
        dz::rect(pc, bx, yy + ub(1), bw, ub(7), ub(3.5F), t.creux);
        if (pct[i] >= 0 && pct[i] <= 100) {
            dz::rect(pc, bx, yy + ub(1), std::max(ub(7), bw * pct[i] / 100), ub(7), ub(3.5F), t.texte,
                     static_cast<std::uint8_t>(89 + 153 * pct[i] / 100));
        }
    }
}

void dessiner_tuiles(const Ctx &c) {
    if (g.composition == accueil::Composition::AlerteAgrandie) {
        return; // la grande carte d'alerte (objet g.pastille) est posée ici
    }
    const ThemePrincipal &t = theme_meteo();
    const fr::PaletteFrises &p = palette();
    const VueMeteo &m = g.e.meteo;
    const i18n::Langue langue = i18n::langue_courante();
    const bool portrait = g.b.portrait;
    const Police &pv = portrait ? g.titre : g.b22;
    const Police &ps = portrait ? g.petit : g.mini;
    const Police &pu_kmh = g.mini;
    const Police &pu_pct = g.petit;
    for (int i = 0; i < accueil_b::T_NOMBRE; ++i) {
        const Rect r = en_rect(g.b.tuiles[i]);
        const int cy = r.y + r.h / 2;
        const int gx = r.x + ub(30);
        const int vx = r.x + ub(60);
        const int v1 = cy - ub(2);
        const int v2 = cy + ub(19);
        const int w_txt = r.x + r.w - ub(6) - vx;
        switch (i) {
        case accueil_b::T_VENT: {
            const grandeurs::Tuile tv = grandeurs::tuile_vent(m, langue);
            const std::uint32_t force = couleur_vent(t, m.vent_dix_kmh, t.texte_2);
            boussole(c.pc, gx, cy, ub(19), tv.fleche_deg, force);
            valeur_unite(c.pc, pv, tv.connue ? tv.valeur : "", pu_kmh, tv.unite, vx, v1, force);
            char ligne[96];
            if (tv.ligne1[0] != '\0' && tv.ligne2[0] != '\0') {
                std::snprintf(ligne, sizeof ligne, "%s%s%s", tv.ligne1, POINT_MEDIAN, tv.ligne2);
                // « O · Rafales 41 » trop long : « O · raf. 41 », comme l'esquisse.
                if (dz::largeur_texte(ps, ligne) > w_txt && connu(m.rafales_dix_kmh) && m.rafales_dix_kmh > 0) {
                    char raf[32];
                    std::snprintf(raf, sizeof raf, texte_principal::t("raf. %d"),
                                  visuel::arrondi_dix(m.rafales_dix_kmh));
                    std::snprintf(ligne, sizeof ligne, "%s%s%s", tv.ligne1, POINT_MEDIAN, raf);
                }
                // Encore trop long (« NW · Böen 140 ») : les rafales seules, la boussole dit déjà d'où vient le vent.
                if (dz::largeur_texte(ps, ligne) > w_txt) {
                    std::snprintf(ligne, sizeof ligne, "%s", tv.ligne2);
                }
            } else {
                std::snprintf(ligne, sizeof ligne, "%s", tv.ligne1[0] != '\0' ? tv.ligne1 : tv.ligne2);
            }
            const Ajuste a = ajuster({&ps, &g.micro}, ligne, w_txt);
            texte_base(c.pc, *a.police, a.texte, vx, v2, w_txt + ub(4), LV_TEXT_ALIGN_LEFT, t.texte_2);
            break;
        }
        case accueil_b::T_PRESSION: {
            const grandeurs::Tuile tp = grandeurs::tuile_pression(m, langue);
            const int v_pm = tp.connue ? (visuel::arrondi_dix(m.pression_dix_hpa) - 970) * 1000 / 70 : INCONNU;
            jauge(c.pc, gx, cy + ub(7), ub(17), v_pm, p, t.texte);
            const int fin = valeur_unite(c.pc, pv, tp.connue ? tp.valeur : "", pu_pct, "", vx, v1, p.valeur_pression);
            int angle = INCONNU;
            switch (tp.tendance) {
            case visuel::TendancePression::HAUSSE:
                angle = 45;
                break;
            case visuel::TendancePression::BAISSE:
                angle = 135;
                break;
            case visuel::TendancePression::STABLE:
                angle = 90;
                break;
            case visuel::TendancePression::INCONNUE:
                break;
            }
            if (angle != INCONNU) {
                fu::petite_fleche(c.pc, fin + ub(11), v1 - ub(8), angle, ub(12), std::max(2, ub(2.2F)),
                                  p.valeur_pression);
            }
            const char *ligne = tp.ligne1[0] != '\0' ? tp.ligne1 : tp.unite;
            const Ajuste a = ajuster({&ps, &g.micro}, ligne, w_txt);
            texte_base(c.pc, *a.police, a.texte, vx, v2, w_txt + ub(4), LV_TEXT_ALIGN_LEFT, t.texte_2);
            break;
        }
        case accueil_b::T_HUMIDITE: {
            const grandeurs::Tuile th = grandeurs::tuile_humidite(m, langue);
            goutte(c.pc, gx, cy, ub(34), t.pluie);
            valeur_unite(c.pc, pv, th.connue ? th.valeur : "", pu_pct, th.unite, vx, v1, p.valeur_humidite);
            const Ajuste a = ajuster({&ps, &g.micro}, th.libelle, w_txt);
            texte_base(c.pc, *a.police, a.texte, vx, v2, w_txt + ub(4), LV_TEXT_ALIGN_LEFT, t.texte_2);
            break;
        }
        case accueil_b::T_NUAGES: {
            const visuel::Previsions *pr = m.perimee ? nullptr : g.e.previsions; // ceux du relevé : pas d'hier
            const int etages[3] = {pr != nullptr ? pr->nuages_hauts_pct : INCONNU,
                                   pr != nullptr ? pr->nuages_moyens_pct : INCONNU,
                                   pr != nullptr ? pr->nuages_bas_pct : INCONNU};
            barres_nuages(c.pc, r.x + ub(10), cy - ub(17), ub(42), etages, t, p);
            const int total = pr != nullptr ? pr->nuages_total_pct : INCONNU;
            char v[8] = {}; // inconnue : masquée (ADR-0045)
            const bool connue = total >= 0 && total <= 100;
            if (connue) {
                std::snprintf(v, sizeof v, "%d", total);
            }
            valeur_unite(c.pc, pv, v, pu_pct, connue ? "%" : "", vx, v1, connue ? t.texte : t.texte_3);
            const Ajuste a = ajuster({&ps, &g.micro}, texte_principal::t("nuages"), w_txt);
            texte_base(c.pc, *a.police, a.texte, vx, v2, w_txt + ub(4), LV_TEXT_ALIGN_LEFT, t.texte_2);
            break;
        }
        default:
            break;
        }
    }
}

// ---- soleil ----

// L'élévation du soleil le jour (0 au lever et au coucher, 1 à midi solaire) et la courbe sous l'horizon la nuit (0 à -0,15).
float elevation(float h, float lever, float coucher) {
    constexpr float PI = 3.14159265F;
    if (h > lever && h < coucher) {
        return std::sin(PI * (h - lever) / (coucher - lever));
    }
    const float hh = h < lever ? h + 24.0F : h;
    return -std::sin(PI * (hh - coucher) / (24.0F - coucher + lever)) * 0.15F;
}

void dessiner_soleil(const Ctx &c) {
    const ThemePrincipal &t = theme_meteo();
    const fr::PaletteFrises &p = palette();
    const bool portrait = g.b.portrait;
    const int x = c.x;
    const int y = c.y;
    const int w = c.w;
    const int h = c.h;
    const int lw = ub(74);
    const int ax = x + ub(14);
    const int aw = w - ub(28) - lw;
    const int y_h = y + h * (portrait ? 60 : 56) / 100;
    const int h_a = h * (portrait ? 30 : 26) / 100;
    const auto X = [&](float heure) { return ax + static_cast<int>(std::lround(aw * heure / 24.0F)); };
    std::int64_t lever_s = 0, coucher_s = 0;
    const bool connu_ = lever_coucher_du_jour(&lever_s, &coucher_s);
    // L'horizon et ses graduations (6, 12, 18 h).
    dz::rect(c.pc, ax, y_h, aw, std::max(1, ub(1.2F)), 0, t.texte_4);
    for (const int hh : {6, 12, 18}) {
        dz::rect(c.pc, X(static_cast<float>(hh)), y_h - ub(3), std::max(1, ub(1.2F)), ub(6), 0, t.texte_4);
    }
    char s[48];
    if (connu_) {
        const ecran::heure::HeureLocale hl = heure_du(lever_s);
        const ecran::heure::HeureLocale hc = heure_du(coucher_s);
        const float lever = static_cast<float>(hl.heure) + static_cast<float>(hl.minute) / 60.0F;
        const float coucher = static_cast<float>(hc.heure) + static_cast<float>(hc.minute) / 60.0F;
        if (coucher > lever) {
            // La nuit : deux arcs pointillés sous l'horizon (3 unités de trait, 4 de vide).
            const int ep = std::max(1, ub(2));
            const float tiret = static_cast<float>(ub(3));
            const float vide_ = static_cast<float>(ub(4));
            for (int morceau = 0; morceau < 2; ++morceau) {
                const float a = morceau == 0 ? 0.0F : coucher;
                const float b = morceau == 0 ? lever : 24.0F;
                float reste = 0.0F;
                bool trace = true;
                float px_ = static_cast<float>(X(a));
                float py_ = static_cast<float>(y_h) - elevation(a, lever, coucher) * static_cast<float>(h_a);
                for (float hh = a + 0.05F; hh <= b + 0.001F; hh += 0.05F) {
                    const float nx = static_cast<float>(ax) + static_cast<float>(aw) * hh / 24.0F;
                    const float ny = static_cast<float>(y_h) - elevation(hh, lever, coucher) * static_cast<float>(h_a);
                    reste += std::hypot(nx - px_, ny - py_);
                    if (trace) {
                        dz::trait(c.pc, static_cast<int>(std::lround(px_)), static_cast<int>(std::lround(py_)),
                                  static_cast<int>(std::lround(nx)), static_cast<int>(std::lround(ny)), ep,
                                  t.lueur_nuit, 204);
                    }
                    if (reste >= (trace ? tiret : vide_)) {
                        reste = 0.0F;
                        trace = !trace;
                    }
                    px_ = nx;
                    py_ = ny;
                }
            }
            // Le jour : l'arc d'or, son voile (un dégradé de 45 % à 4 %) et les points du lever et du coucher.
            accueil::Pt pts[9];
            for (int i = 0; i <= 8; ++i) {
                const float hh = lever + (coucher - lever) * static_cast<float>(i) / 8.0F;
                pts[i] = {static_cast<int>(std::lround(static_cast<float>(ax) + static_cast<float>(aw) * hh / 24.0F)),
                          static_cast<int>(std::lround(static_cast<float>(y_h) -
                                                       std::sin(3.14159265F * static_cast<float>(i) / 8.0F) *
                                                           static_cast<float>(h_a)))};
            }
            const accueil::CourbeMonotone arc = accueil::courbe_monotone(pts, 9);
            const accueil::Pt bord[2] = {pts[0], pts[8]};
            const accueil::CourbeMonotone horizon = accueil::courbe_monotone(bord, 2);
            const DegradeGlobal d = {t.lueur_soleil, t.lueur_soleil, 115, 10, y_h - h_a, y_h};
            voile_entre(c.pc, arc, horizon, pts[0].x, pts[8].x, std::max(2, ub(3)), d, g.voile[VOILE_HEURES]);
            fu::trace_courbe(c.pc, arc, t.lueur_soleil, std::max(2, ub(3)), std::max(3, ub(5)));
            dz::disque(c.pc, pts[0].x, y_h, ub(4), t.lueur_soleil);
            dz::disque(c.pc, pts[8].x, y_h, ub(4), t.lueur_soleil);
            // Le soleil maintenant (sur l'arc le jour, sous l'horizon la nuit).
            if (g.e.maintenant_s > 0) {
                const ecran::heure::HeureLocale hm = heure_du(g.e.maintenant_s);
                const float maintenant = static_cast<float>(hm.heure) + static_cast<float>(hm.minute) / 60.0F;
                const float e = elevation(maintenant, lever, coucher);
                const int sx = X(maintenant);
                const int sy = e > 0 ? y_h - static_cast<int>(std::lround(e * static_cast<float>(h_a))) : y_h + ub(6);
                dz::disque(c.pc, sx, sy, ub(9), t.lueur_soleil, 77);
                dz::disque(c.pc, sx, sy, ub(6), t.lueur_soleil);
            }
            // « 8 h 31 de jour », lever et coucher avec leurs flèches.
            const int duree = static_cast<int>((coucher_s - lever_s) / 60);
            char d_txt[24];
            std::snprintf(d_txt, sizeof d_txt, "%d h %02d", duree / 60, duree % 60);
            std::snprintf(s, sizeof s, texte_principal::t("%s de jour"), d_txt);
            texte_base(c.pc, g.b16, s, x + ub(14), y + ub(22), aw - ub(50), LV_TEXT_ALIGN_LEFT, t.texte);
            const int ty = y_h + ub(25);
            char hh_txt[16];
            heure_phrase(hh_txt, sizeof hh_txt, lever_s);
            const int xl = pts[0].x;
            const int xc = pts[8].x;
            const int wl = dz::largeur_texte(g.petit, hh_txt);
            fu::petite_fleche(c.pc, xl + ub(4) - wl - ub(10), ty - ub(6), 0, ub(12), std::max(2, ub(2.2F)), t.texte_2);
            texte_droite(c.pc, g.petit, hh_txt, xl + ub(4), ty, wl + ub(4), t.texte_2);
            heure_phrase(hh_txt, sizeof hh_txt, coucher_s);
            fu::petite_fleche(c.pc, xc + ub(2), ty - ub(6), 180, ub(12), std::max(2, ub(2.2F)), t.texte_2);
            texte_base(c.pc, g.petit, hh_txt, xc + ub(12), ty, dz::largeur_texte(g.petit, hh_txt) + ub(4),
                       LV_TEXT_ALIGN_LEFT, t.texte_2);
        }
    } // lever et coucher inconnus : la durée du jour est masquée (ADR-0045), l'horizon et ses heures restent
    if (!portrait) {
        for (const int hh : {6, 12, 18}) {
            std::snprintf(s, sizeof s, en_francais() ? "%d h" : "%d:00", hh);
            texte_centre(c.pc, g.micro, s, X(static_cast<float>(hh)), y_h + ub(46), ub(50), t.texte_4);
        }
    }
    // L'indice UV en haut à droite de l'arc, dans la couleur de son niveau (celui de la valeur écrite : « UV 3 » est modéré).
    const VueMeteo &m = g.e.meteo;
    if (m.connue && connu(m.uv_dix) && m.uv_dix >= 0) {
        const int uv = visuel::arrondi_dix(m.uv_dix);
        std::snprintf(s, sizeof s, "UV %d", uv);
        texte_droite(c.pc, g.petit, s, ax + aw - ub(2), y + ub(22), ub(60),
                     visuel::couleur_uv(t, visuel::categorie_uv(uv * 10)));
    }
    // La lune, à droite d'un filet.
    const int xf = x + w - lw;
    dz::rect(c.pc, xf, y + ub(10), std::max(1, ub(1.5F)), h - ub(20), 0, t.creux);
    if (g.e.maintenant_s > 0) {
        const visuel::PhaseLune pl = visuel::phase_lune(g.e.maintenant_s);
        const int lx = x + w - lw / 2;
        const int ly = y + h * 40 / 100;
        const int r = std::min(ub(18), h * 20 / 100);
        // La part éclairée, dessinée ligne par ligne (la police n'a pas la lune, les images de lune sont trop grandes ici).
        const bool croissante = pl.indice >= 1 && pl.indice <= 3;
        const bool sud = g.e.position_connue && g.e.latitude_deg < 0;
        int eclairee_pm = pl.eclairement_pct * 10;
        bool a_droite = croissante != sud;
        // Les passages de la Lune de Vigie (13/12/2026), quand ils sont là : celui dont la culmination est la plus proche dit sa part
        // éclairée et son côté vu du lieu (le limbe : à droite de 0 à 180°), plus justes que la phase moyenne.
        const visuel::Previsions *pv = g.e.previsions;
        int proche = -1;
        for (int i = 0; pv != nullptr && i < pv->nb_lune && i < visuel::PREV_LUNE_MAX; ++i) {
            if (proche < 0 || std::llabs(pv->lune[i].culmination_s - g.e.maintenant_s) <
                                  std::llabs(pv->lune[proche].culmination_s - g.e.maintenant_s)) {
                proche = i;
            }
        }
        if (proche >= 0 && std::llabs(pv->lune[proche].culmination_s - g.e.maintenant_s) < 86400) {
            eclairee_pm = pv->lune[proche].eclairee_pm;
            a_droite = pv->lune[proche].limbe_deg > 0 && pv->lune[proche].limbe_deg < 180;
        }
        fu::lune_directe(c.pc, lx, ly, r, eclairee_pm, a_droite, p.lune, t.creux);
        dz::anneau(c.pc, lx, ly, r, std::max(1, ub(1.2F)), t.texte_4); // le bord : la nouvelle lune reste visible
        std::snprintf(s, sizeof s, "%d %%", (eclairee_pm + 5) / 10);
        texte_centre(c.pc, g.petit, s, lx, ly + ub(36), lw, t.texte_2);
    }
}

// ---- la pluie de l'heure ----

fu::PolicesFrise polices_frise(); // plus bas, avec la frise des heures

// La grande case « Maintenant » plein écran (Variante A, ADR-0049) : remplace la colonne de gauche.
// Date en grand (dimanche en vert), heure en grand, badge icône d'alerte officielle si active, température au dixième en grand,
// annotation de prochaine pluie (en cours, dans l'heure, ou sur 24 h ; vide par temps sec), horizon or, bande de vent.
// Pas d'UV. Les bâtonnets radar 5 min sont dans les formes (preparer_formes).
void dessiner_pluie(const Ctx &c) {
    const ThemePrincipal &t = theme_cases();
    const EtatB *e = s_etat;
    if (e == nullptr) {
        return;
    }
    const fr::PluieHeure &ph = e->pluie;
    const VueMeteo &m = g.e.meteo;
    const fu::RangsCielHeures &rc = fu::RANGS_CIEL_HEURES;
    const int marge = marge_case();
    const int xc = c.x + marge;
    const int w = c.w - 2 * marge;
    const int halo = std::max(1, ub(1.5F));
    const bool portrait = g.b.portrait;
    s_colonne_en_palier = g.decalage_frise[0] != 0;
    const int hor_y = c.y + (portrait ? c.h - ub(30) : ub(rc.horizon));
    const int vent_base = c.y + c.h - ub(10);

    // 0) Signes sous le nuage de l'heure en cours (gouttes, bruine, flocons, grêle, éclair, brouillard).
    {
        fu::AxeCiel axe_m;
        axe_m.instants = e->axe_m;
        axe_m.n_total = e->axe_m[0] > 0 ? 1 : 0;
        axe_m.f = &e->frises;
        axe_m.maintenant_s = g.e.maintenant_s;
        fu::RangsCielHeures rc_m = rc;
        if (portrait) {
            rc_m.horizon = static_cast<float>(c.h) * 1000.0F / g.b.k_pm - 30.0F;
            rc_m.nappe_centre[0] = 18;
            rc_m.nappe_centre[1] = 26;
            rc_m.nappe_centre[2] = 35;
            rc_m.signes = 43;
            rc_m.signes_bas = 132;
            rc_m.eclair = 20;
            rc_m.eclair_bas = 38;
            rc_m.brume = 16;
        }
        fu::signes_du_ciel_heures(pinceau_cases(c.pc.couche), xc, xc + w, c.y, axe_m, rc_m, g.b.k_pm);
    }

    // Vigilances officielles actives sur l'heure en cours : rubans empilés déjà dans les formes.
    std::uint8_t actives[vigie::ALERTES_MAX] = {};
    const std::size_t nb_act =
        e->alertes.nombre > 0 ? vigie::alertes_actives_sur(e->alertes, g.e.maintenant_s, g.e.maintenant_s + fr::HEURE_S,
                                                           actives, vigie::ALERTES_MAX)
                              : 0;
    const float bas_rub = nb_act == 0 ? 0.0F : (nb_act >= 3 ? 17.5F : (nb_act == 2 ? 14.0F : 9.0F));

    // 0b) Grisé prononcé sur le passé (y compris les signes passés) + barre verticale qui avance avec la minute.
    if (e->axe_m[0] > 0 && e->axe_m[1] > e->axe_m[0] && g.e.maintenant_s >= e->axe_m[0]) {
        const float frac = std::max(0.0F, std::min(1.0F, static_cast<float>(g.e.maintenant_s - e->axe_m[0]) /
                                                             static_cast<float>(e->axe_m[1] - e->axe_m[0])));
        const int x_now = std::max(xc + 1, std::min(xc + w - 2, xc + static_cast<int>(static_cast<float>(w) * frac)));
        if (x_now > xc) {
            dz::rect(c.pc, xc, c.y, x_now - xc, hor_y - c.y, 0, ciel_frises::kPalette.passe, 110);
        }
        const int y_bar = c.y + ub(nb_act > 0 ? bas_rub + 0.5F : 2.0F);
        const int ep_bar = std::max(2, ub(2.5F));
        dz::rect(c.pc, x_now - ep_bar / 2, y_bar, ep_bar, hor_y - y_bar, 0, 0xFFFFFF, 235);
        dz::disque(c.pc, x_now, hor_y, std::max(3, ub(4.5F)), palette_cases().accent);
    }

    // 1) Phrase de prochaine pluie : en cours, dans l'heure, ou sur 24 h ; rien par temps sec.
    char rain_txt[64] = {};
    std::uint32_t rain_col = palette_cases().accent;
    bool has_rain = false;
    switch (ph.genre) {
    case fr::Genre::EnCours: {
        has_rain = true;
        rain_col = t.pluie;
        const char *verbe = texte_principal::t(ph.neige ? "Il neige" : "Il pleut");
        if (ph.fin_s > 0) {
            char fin[16];
            heure_phrase(fin, sizeof fin, ph.fin_s);
            char fin_txt[32];
            std::snprintf(fin_txt, sizeof fin_txt, texte_principal::t("fin %s"), fin);
            std::snprintf(rain_txt, sizeof rain_txt, "%s%s%s", verbe, POINT_MEDIAN, fin_txt);
        } else if (ph.force_connue) {
            std::snprintf(rain_txt, sizeof rain_txt, "%s%s%s", verbe, POINT_MEDIAN,
                          texte_principal::t(fr::mot_force(ph.force)));
        } else {
            std::snprintf(rain_txt, sizeof rain_txt, "%s", verbe);
        }
        break;
    }
    case fr::Genre::Bientot: {
        has_rain = true;
        rain_col = palette_cases().accent;
        const char *nom = texte_principal::t(ph.neige ? "Neige" : "Pluie");
        char dans[32];
        std::snprintf(dans, sizeof dans, texte_principal::t("dans %d min"), ph.dans_min);
        std::snprintf(rain_txt, sizeof rain_txt, "%s %s", nom, dans);
        break;
    }
    case fr::Genre::Rien:
    case fr::Genre::Inconnu: {
        const fr::ProchainePluie pp = fr::prochaine_pluie_24h(e->heures, e->nh, g.e.maintenant_s);
        if (pp.trouvee) {
            has_rain = true;
            rain_col = t.pluie_claire;
            char hh[16];
            heure_phrase(hh, sizeof hh, pp.instant_s);
            std::snprintf(rain_txt, sizeof rain_txt, texte_principal::t(pp.neige ? "Neige vers %s" : "Pluie vers %s"),
                          hh);
        }
        break;
    }
    }

    // 1b) Le brouillard qu'une station proche mesure (ADR-0053) : la distance et l'heure restent avec lui, c'est une mesure faite ailleurs.
    const char *brume_txt = texte_principal::t("Brouillard mesuré");
    char brume_ou[64] = {};
    if (e->brouillard.present) {
        char hh[16];
        heure_phrase(hh, sizeof hh, e->brouillard.mesure_s);
        if (e->brouillard.km > 0) {
            std::snprintf(brume_ou, sizeof brume_ou, texte_principal::t("à %d km, %s"), e->brouillard.km, hh);
        } else {
            std::snprintf(brume_ou, sizeof brume_ou, texte_principal::t("à moins de 1 km, %s"), hh);
        }
    }

    // 2) Date en grand (verte si dimanche), heure en grand + température à sa droite, et rangée de badges d'alertes officielles.
    const int halo_petit = 1;
    const int halo_date = std::max(1, ub(1.2F));
    const char *heure = g.e.heure_connue ? g.e.heure : texte_principal::kHeureAbsente;
    const int base_h = c.y + ub(portrait ? 102 : 164);

    char date_ligne[64] = {};
    bool est_dimanche = false;
    if (g.e.heure_connue && g.e.maintenant_s > 0) {
        const ecran::heure::HeureLocale hl = heure_du(g.e.maintenant_s);
        est_dimanche = hl.jour_semaine == 0;
        char l_jour[32] = {};
        visuel::jour_court(i18n::langue_courante(), hl.jour_semaine, l_jour, sizeof l_jour);
        capitale(l_jour);
        const std::string_view mois = visuel::nom_mois_l(i18n::langue_courante(), hl.mois);
        std::snprintf(date_ligne, sizeof date_ligne, "%s %d %.*s", l_jour, hl.jour, static_cast<int>(mois.size()),
                      mois.data());
    }
    const std::uint32_t col_date = est_dimanche ? t.officielle[1] : t.texte_2;

    const auto dessiner_badges_now = [&](int by) {
        if (nb_act == 0) {
            return;
        }
        const int bw = std::max(32, ub(34));
        const int bh = std::max(30, ub(32));
        const int ray = ub(8);
        const int bordure = std::max(1, ub(1.5F));
        const int gap = std::max(4, ub(5));
        const int max_badges = std::max(1, (w - ub(16) + gap) / (bw + gap));
        const int nb_aff = std::min<int>(static_cast<int>(nb_act), max_badges);
        const int total_w = nb_aff * bw + (nb_aff - 1) * gap;
        const int x0 = xc + w - ub(8) - total_w;
        for (int i = 0; i < nb_aff; ++i) {
            const vigie::RubanAlerte &al = e->alertes.alertes[actives[i]];
            const std::uint32_t fond = visuel::couleur_officielle(t, static_cast<int>(al.niveau));
            fu::badge_alerte_frise(c.pc, x0 + i * (bw + gap), by, bw, bh, ray, bordure, fond,
                                   palette_cases().pilule_texte, al.phenomene);
        }
    };

    // Température actuelle formatée au dixième (ex. 10,4° / -1,5°), sans arrondi.
    const auto fmt_temp_dix = [](char *buf, std::size_t cap, int dix) {
        const int a = dix < 0 ? -dix : dix;
        const char sep = i18n::langue_courante() == i18n::Langue::En ? '.' : ',';
        std::snprintf(buf, cap, "%s%d%c%d\xC2\xB0", dix < 0 ? "-" : "", a / 10, sep, a % 10);
    };

    // Rangée de badges icônes d'alertes officielles actives en haut à droite, juste sous les rubans (paysage et portrait).
    dessiner_badges_now(c.y + ub(portrait ? bas_rub + 2.0F : bas_rub + 2.5F));

    if (!portrait) {
        // Paysage : date en grand dégagée sous les nuages/gouttes, heure (52) à gauche + température au dixième (34) à sa droite,
        // puis annotation de prochaine pluie bien au-dessus de la vague de pluie.
        if (date_ligne[0] != '\0') {
            const Ajuste ad = ajuster({&g.b22, &g.corps, &g.b18}, date_ligne, w - ub(16));
            fu::texte_halo(c.pc, *ad.police, ad.texte, xc + ub(8), c.y + ub(102), w - ub(16), LV_TEXT_ALIGN_LEFT,
                           col_date, halo_date);
        }
        fu::texte_halo(c.pc, g.heure, heure, xc + ub(8), base_h, ub(148), LV_TEXT_ALIGN_LEFT, t.texte, halo);

        // 3) Température précise au dixième à droite de l'heure, sur la même ligne de base.
        if (m.connue) {
            if (connu(m.temp_dix)) {
                char temp[24];
                fmt_temp_dix(temp, sizeof temp, m.temp_dix);
                const int wh = dz::largeur_texte(g.heure, heure);
                const int tx = xc + ub(8) + wh + ub(6);
                const int dispo_t = std::max(ub(56), xc + w - ub(8) - tx);
                const Ajuste at = ajuster({&g.temperature, &g.titre, &g.b22}, temp, dispo_t);
                fu::texte_halo(c.pc, *at.police, at.texte, tx, base_h, dispo_t, LV_TEXT_ALIGN_RIGHT,
                               visuel::couleur_temperature(m.temp_dix, t.rampe, true), halo);
            }
        } else {
            fu::texte_halo(c.pc, g.petit, texte_principal::t(texte_principal::kMeteoIndisponible), xc + ub(8),
                           c.y + ub(196), w - ub(16), LV_TEXT_ALIGN_LEFT, t.texte_2, halo_petit);
        }

        // 4) Annotation de prochaine pluie plus grande (absente si sec sur 24 h).
        if (has_rain) {
            const int ry = c.y + ub(204);
            dz::disque(c.pc, xc + ub(13), ry - ub(5), ub(4.5F), rain_col);
            const Ajuste ap = ajuster({&g.corps, &g.b18, &g.petit}, rain_txt, w - ub(28));
            fu::texte_halo(c.pc, *ap.police, ap.texte, xc + ub(23), ry, w - ub(28), LV_TEXT_ALIGN_LEFT,
                           ph.genre == fr::Genre::EnCours ? t.texte : rain_col, halo_petit);
        }

        // 5) Le brouillard mesuré, sur deux lignes : sous la pluie s'il y en a une, à sa place sinon.
        if (e->brouillard.present) {
            const int by = c.y + ub(has_rain ? 227 : 204);
            dz::disque(c.pc, xc + ub(13), by - ub(5), ub(4.5F), t.texte_2);
            const Ajuste a1 = ajuster({&g.corps, &g.b18, &g.petit}, brume_txt, w - ub(28));
            fu::texte_halo(c.pc, *a1.police, a1.texte, xc + ub(23), by, w - ub(28), LV_TEXT_ALIGN_LEFT, t.texte,
                           halo_petit);
            const Ajuste a2 = ajuster({&g.b18, &g.petit}, brume_ou, w - ub(28));
            fu::texte_halo(c.pc, *a2.police, a2.texte, xc + ub(23), by + ub(20), w - ub(28), LV_TEXT_ALIGN_LEFT,
                           t.texte, halo_petit);
        }
    } else {
        // Portrait : heure (52) à gauche + température au dixième (38) à droite, puis date en grand + prochaine pluie sur la ligne 2.
        fu::texte_halo(c.pc, g.heure, heure, xc + ub(12), base_h, ub(152), LV_TEXT_ALIGN_LEFT, t.texte, halo);
        if (m.connue && connu(m.temp_dix)) {
            char temp[24];
            fmt_temp_dix(temp, sizeof temp, m.temp_dix);
            const int wh = dz::largeur_texte(g.heure, heure);
            const int tx = xc + ub(12) + wh + ub(16);
            const int dispo_t = std::max(ub(80), xc + w - ub(12) - tx);
            const Ajuste at = ajuster({&g.temperature, &g.titre}, temp, dispo_t);
            fu::texte_halo(c.pc, *at.police, at.texte, tx, base_h, dispo_t, LV_TEXT_ALIGN_LEFT,
                           visuel::couleur_temperature(m.temp_dix, t.rampe, true), halo);
        }
        const int ry = c.y + ub(140);
        if (date_ligne[0] != '\0') {
            const Ajuste ad = ajuster({&g.b22, &g.corps, &g.b18}, date_ligne, ub(240));
            fu::texte_halo(c.pc, *ad.police, ad.texte, xc + ub(12), ry, ub(240), LV_TEXT_ALIGN_LEFT, col_date,
                           halo_date);
        }
        if (has_rain) {
            const int rx = xc + ub(e->brouillard.present ? 284 : 254); // sous le brouillard mesuré, à la même marge
            dz::disque(c.pc, rx, ry - ub(5), ub(4.5F), rain_col);
            const int dispo_r = xc + w - rx - ub(22);
            const Ajuste ap = ajuster({&g.corps, &g.b18, &g.petit}, rain_txt, dispo_r);
            fu::texte_halo(c.pc, *ap.police, ap.texte, rx + ub(10), ry, dispo_r, LV_TEXT_ALIGN_LEFT,
                           ph.genre == fr::Genre::EnCours ? t.texte : rain_col, halo_petit);
        }
        if (e->brouillard.present) { // sur deux lignes, à droite de la température, au-dessus de la pluie
            const int bx = xc + ub(284);
            const int dispo_b = w - ub(304);
            dz::disque(c.pc, bx, ry - ub(47), ub(4.5F), t.texte_2);
            const Ajuste a1 = ajuster({&g.corps, &g.b18, &g.petit}, brume_txt, dispo_b);
            fu::texte_halo(c.pc, *a1.police, a1.texte, bx + ub(10), ry - ub(42), dispo_b, LV_TEXT_ALIGN_LEFT, t.texte,
                           halo_petit);
            const Ajuste a2 = ajuster({&g.b18, &g.petit}, brume_ou, dispo_b);
            fu::texte_halo(c.pc, *a2.police, a2.texte, bx + ub(10), ry - ub(22), dispo_b, LV_TEXT_ALIGN_LEFT, t.texte,
                           halo_petit);
        }
    }

    // 5) Trait d'horizon or + bande de vent en pied.
    dz::rect(c.pc, xc + ub(2), hor_y, w - ub(4), std::max(1, ub(1.3F)), 0, ciel72::kPalette.soleil_or, 165);
    fu::VentCase v;
    v.vent_dix_kmh = m.connue && connu(m.vent_dix_kmh) ? m.vent_dix_kmh : e->maintenant.vent_dix_kmh;
    v.rafales_dix_kmh = m.connue && connu(m.rafales_dix_kmh) ? m.rafales_dix_kmh : e->maintenant.rafales_dix_kmh;
    v.direction_deg = m.connue && m.direction_deg >= 0 ? m.direction_deg : e->maintenant.direction_deg;
    v.unite = true;
    v.maintenant = true;
    v.pastille = g.e.vent_ciel == ciel_choix::Vent::Pastilles;
    fu::PolicesFrise f = polices_frise();
    f.petit = &g.petit;
    fu::vent_en_bande(c.pc, xc + ub(4), w - ub(8), vent_base, v, g.b.k_pm, t, palette_cases(), f);
}

// Barre centrale fine (ADR-0049) : ville en 15 px à gauche et pastilles d'état éventuelles (légende pluie 12 px retirée).
[[gnu::noinline]] void dessiner_legende(const Ctx &c) {
    const ThemePrincipal &t = theme_meteo();
    const int base = c.y + c.h / 2 + ub(5);
    int gx = c.x + ub(4);
    const int limite = c.x + c.w - ub(4);
    const VueMeteo &m = g.e.meteo;
    if (m.ville[0] != '\0' && limite > gx + ub(40)) {
        const int ico = ub(16);
        icones::piece(c.pc.couche, Piece::epingle, ico, gx, c.y + (c.h - ico) / 2, t.texte_2);
        gx += ico + ub(4);
        const Ajuste av = ajuster({&g.petit, &g.mini}, m.ville, std::min(ub(260), limite - gx));
        const int wv = std::min(limite - gx, dz::largeur_texte(*av.police, av.texte));
        texte_base(c.pc, *av.police, av.texte, gx, base, wv + ub(4), LV_TEXT_ALIGN_LEFT, t.texte);
        gx += wv + ub(12);
    }
    // Rien n'a pu être lu des vigilances : dit en toutes lettres, avant les pastilles d'état (ADR-0009). Coupé, il ne dirait plus rien :
    // sans la place entière, il n'est pas écrit. La couleur reste vive
    // quand la météo périmée grise le reste : c'est pendant une coupure qu'il sert.
    if (g.e.vigilances_non_lues) {
        const char *mots = texte_principal::t("Vigilances non lues");
        const Police &police = dz::largeur_texte(g.petit, mots) <= limite - gx ? g.petit : g.mini;
        const int wm = dz::largeur_texte(police, mots);
        if (wm <= limite - gx) {
            texte_base(c.pc, police, mots, gx, base, wm + ub(4), LV_TEXT_ALIGN_LEFT, g.theme->avertissement);
            gx += wm + ub(12);
        }
    }

    // Pastilles d'état (normale, périmée, exemple, auto en pause ; jamais d'alerte locale ici).
    const auto mini_pilule = [&](const char *txt, std::uint32_t teinte, bool pleine = false) {
        if (txt == nullptr || txt[0] == '\0' || limite - gx < ub(36)) {
            return;
        }
        const int pad = ub(7);
        const int wmax = limite - gx - 2 * pad;
        if (wmax <= ub(18)) {
            return;
        }
        const Ajuste a = ajuster({&g.mini, &g.micro}, txt, wmax);
        const int wt = std::min(wmax, dz::largeur_texte(*a.police, a.texte));
        const int pw = wt + 2 * pad;
        const int ph = std::min(c.h, ub(19));
        const int py = c.y + (c.h - ph) / 2;
        if (pleine) {
            dz::rect(c.pc, gx, py, pw, ph, ph / 2, teinte);
            dz::texte(c.pc, *a.police, a.texte, gx + pad, py + (ph - dz::hauteur_ligne(*a.police)) / 2, wt + ub(2),
                      LV_TEXT_ALIGN_LEFT, t.texte_sur_couleur);
        } else {
            fond_de_puce(c.pc, gx, py, pw, ph, teinte, 56, 166);
            dz::texte(c.pc, *a.police, a.texte, gx + pad, py + (ph - dz::hauteur_ligne(*a.police)) / 2, wt + ub(2),
                      LV_TEXT_ALIGN_LEFT, t.texte);
        }
        gx += pw + ub(6);
    };
    TextesPastilles tx;
    textes_pastilles(&tx);
    mini_pilule(tx.normale, tx.teinte_normale);
    // De quand datent les données ; la forme courte plutôt qu'une heure coupée, ou qu'une pastille suivante coupée à sa place.
    const auto large = [&](const char *txt) {
        return txt[0] != '\0' ? dz::largeur_texte(g.mini, txt) + 2 * ub(7) + ub(6) : 0;
    };
    const int suite = large(tx.exemple) + (g.mode.epingle ? large(tx.pause) : 0);
    const bool entiere = large(tx.perimee) + suite <= limite - gx;
    mini_pilule(entiere ? tx.perimee : tx.courte, t.avertissement);
    mini_pilule(tx.exemple, t.avertissement, true);
    if (g.mode.epingle) {
        mini_pilule(tx.pause, t.texte_3);
    }
}

fu::PolicesFrise polices_frise() {
    const bool portrait = g.b.portrait;
    fu::PolicesFrise f;
    f.temp = &g.titre; // températures des heures en 24 px avec halo pour lecture de loin
    f.petit = portrait ? &g.mini : &g.petit;
    f.nom = portrait ? &g.b16 : &g.b18;
    f.max = portrait ? &g.b22 : &g.titre;
    f.min = portrait ? &g.corps : &g.b22;
    f.unite = &g.micro;
    f.soleil = &g.mini;
    return f;
}

// Le dessin direct de la frise des heures posée sur `geo` (sa première colonne : `k`), tout ou une partie (ADR-0035, le calque) : la
// zone dessine tout, la bande du calque ce qui ne dépend pas de l'échelle, le calque l'échelle.
void dessiner_heures_parties(const dz::Pinceau &zone, const EtatB &e, const fu::GeoHeures &geo, int k,
                             fu::Parties parties) {
    const dz::Pinceau pc = pinceau_cases(zone.couche);
    fu::PolicesFrise fh = polices_frise();
    fh.petit = &g.petit;
    if (!ciel_dessine()) { // « Nuages » et « Classique » (ADR-0054) : rien ne tombe, la courbe pour « Nuages » seul
        if (parties != fu::Parties::SansEchelle && g.e.style_frises == ciel_choix::Style::Nuages) {
            fu::dessiner_heures(pc, geo, e.heures + k, e.nouveau_jour + k, e.etiquette + k, rangs_heures(), g.b.k_pm,
                                theme_cases(), palette_cases(), fh, fu::Parties::Echelle);
        }
        if (parties != fu::Parties::Echelle) {
            fu::dessiner_style_heures(pc, g.e.style_frises, geo, k, axe_frise(e, gl::Frise::Heures), e.heures + k,
                                      e.nouveau_jour + k, e.etiquette + k, e.nom_jour_h + k, g.b.k_pm, theme_cases(),
                                      palette_cases(), fh, e.dimanche_h + k);
        }
        return;
    }
    // Ce qui tombe, d'abord : la courbe et les températures passent devant (comme sous le calque du glissé).
    if (parties != fu::Parties::Echelle) {
        fu::signes_des_heures(pc, geo, k, axe_frise(e, gl::Frise::Heures), fu::RANGS_CIEL_HEURES, g.b.k_pm);
    }
    // La courbe et les températures : la brique des heures ; le reste (vent, heures, lever, coucher), celle du ciel (ADR-0039).
    if (parties != fu::Parties::SansEchelle) {
        fu::dessiner_heures(pc, geo, e.heures + k, e.nouveau_jour + k, e.etiquette + k, rangs_heures(), g.b.k_pm,
                            theme_cases(), palette_cases(), fh, fu::Parties::Echelle);
    }
    if (parties != fu::Parties::Echelle) {
        fu::dessiner_ciel_heures(pc, geo, k, axe_frise(e, gl::Frise::Heures), e.heures + k, e.nouveau_jour + k,
                                 e.etiquette + k, e.nom_jour_h + k, fu::RANGS_CIEL_HEURES, g.b.k_pm, theme_cases(),
                                 palette_cases(), fh, e.dimanche_h + k);
    }
}

void dessiner_heures_b(const Ctx &c) {
    const EtatB *e = s_etat;
    if (e == nullptr) {
        return;
    }
    dessiner_heures_parties(c.pc, *e, e->geo_h, e->premiere_h, fu::Parties::Tout); // premiere_h : le glissé, ADR-0035
}

// Le voile des jours dans une tranche de la bande du calque (mode A) : son image à lui (celle de la frise reste cuite), pas de borne à
// la frise, et ses bandes posées sur une grille qui part de `ancre` (le milieu de la colonne 0 de la bande) : la même d'une tranche à
// l'autre, la bande n'a pas de couture.
struct VoileTranche {
    fu::VoileCuit *cuit = nullptr;
    fu::VoileCuit *cuit_courbe = nullptr; // sous la courbe unique (ADR-0036) : une autre image, voir VOILE_COURBE_JOURS
    int ancre = 0;
};

// La frise des jours, de même ; le voile entre les courbes dépend de l'échelle. `vt` : la tranche de bande du mode A, sinon la frise.
void dessiner_jours_parties(const dz::Pinceau &zone, const EtatB &e, const fu::GeoJours &gj, int k, fu::Parties parties,
                            const VoileTranche *vt = nullptr) {
    const dz::Pinceau pc = pinceau_cases(zone.couche);
    const fr::PaletteFrises &p = palette_cases();
    if (!ciel_dessine()) { // « Nuages » et « Classique » (ADR-0054) : ni signes ni voile, la courbe pour « Nuages » seul
        if (parties != fu::Parties::SansEchelle && g.e.style_frises == ciel_choix::Style::Nuages) {
            fu::dessiner_jours(pc, gj, e.jours + k, false, e.nom_jour + k, rangs_jours(), g.b.k_pm, theme_cases(), p,
                               polices_frise(), fu::Parties::Echelle, e.dimanche_j + k);
        }
        if (parties != fu::Parties::Echelle) {
            fu::dessiner_style_jours(pc, g.e.style_frises, gj, k, axe_frise(e, gl::Frise::Jours), e.jours + k,
                                     e.nom_jour + k, g.b.k_pm, theme_cases(), p, polices_frise(), e.dimanche_j + k);
        }
        return;
    }
    // Ce qui tombe, d'abord : le voile, la courbe et les températures passent devant (comme sous le calque du glissé).
    if (parties != fu::Parties::Echelle) {
        fu::signes_des_jours(pc, gj, k, axe_frise(e, gl::Frise::Jours), rangs_ciel_jours(), g.b.k_pm);
    }
    // La bande entre les maximales et les minimales (teintée selon les moyennes max/min de la fenêtre, 35 % puis 12 %), cuite dans son image.
    if (parties != fu::Parties::SansEchelle && gj.haut.n >= 2 && gj.bas.n >= 2) {
        const int y0 = gj.b.y + fu::u(rangs_jours().t_haut, g.b.k_pm);
        const int y1 = gj.b.y + gj.b.h - fu::u(rangs_jours().t_bas_depuis_bas, g.b.k_pm);
        int sum_max = 0, n_max = 0, sum_min = 0, n_min = 0;
        for (int i = 0; i < gj.n; ++i) {
            if (visuel::connu(e.jours[k + i].max_dix)) {
                sum_max += e.jours[k + i].max_dix;
                ++n_max;
            }
            if (visuel::connu(e.jours[k + i].min_dix)) {
                sum_min += e.jours[k + i].min_dix;
                ++n_min;
            }
        }
        const std::uint32_t col_max =
            n_max > 0 ? visuel::couleur_temperature(sum_max / n_max, theme_cases().rampe) : p.courbe_max;
        const std::uint32_t col_min =
            n_min > 0 ? visuel::couleur_temperature(sum_min / n_min, theme_cases().rampe) : p.courbe_min;
        const DegradeGlobal d = {col_max, col_min, 89, 31, y0, y1};
        const int pas = std::max(2, ub(4));
        if (vt != nullptr) {
            const int debut = std::max(gj.haut.p[0].x, gj.bas.p[0].x);
            const int fin = std::min(gj.haut.p[gj.haut.n - 1].x, gj.bas.p[gj.bas.n - 1].x);
            const int sur_grille = vt->ancre + std::max(0, debut - vt->ancre + pas - 1) / pas * pas;
            voile_entre(pc, gj.haut, gj.bas, sur_grille, fin, pas, d, *vt->cuit);
        } else {
            if (s_voile_a_chaque_dessin) {
                g.voile[VOILE_JOURS].cle = 0;
            }
            // Bornée à la frise : pendant le glissé, les courbes vont jusqu'aux colonnes voisines, hors de la frise (ADR-0035) ; au
            // repos, elles commencent et finissent au milieu d'une colonne de la frise et la borne ne change rien.
            voile_entre(pc, gj.haut, gj.bas, std::max({gj.haut.p[0].x, gj.bas.p[0].x, gj.b.x}),
                        std::min({gj.haut.p[gj.haut.n - 1].x, gj.bas.p[gj.bas.n - 1].x, gj.b.x + gj.b.w}), pas, d,
                        g.voile[VOILE_JOURS]);
        }
    }
    // Le voile sous la courbe unique (ADR-0036) : sur une grille qui part du premier point de la courbe (la même pour toutes les
    // tranches de la bande) ; bornée à la frise hors d'une tranche.
    if (parties != fu::Parties::SansEchelle && fu::a_courbe_unique(gj)) {
        const int pas = std::max(2, ub(4));
        if (vt != nullptr) {
            fu::voile_courbe_jours(pc, gj, rangs_jours(), g.b.k_pm, theme_cases(), gj.bord[0], gj.bord[gj.n], pas,
                                   *vt->cuit_courbe);
        } else {
            if (s_voile_a_chaque_dessin) {
                g.voile[VOILE_COURBE_JOURS].cle = 0;
            }
            fu::voile_courbe_jours(pc, gj, rangs_jours(), g.b.k_pm, theme_cases(), std::max(gj.bord[0], gj.b.x),
                                   std::min(gj.bord[gj.n], gj.b.x + gj.b.w), pas, g.voile[VOILE_COURBE_JOURS]);
        }
    }
    // « Aujourd'hui » est la colonne 0 de la bande, pas la première posée. La courbe et les températures : la brique des jours ; le
    // reste (en-tête, cumul, vent), celle du ciel (ADR-0039).
    if (parties != fu::Parties::SansEchelle) {
        fu::dessiner_jours(pc, gj, e.jours + k, e.aujourdhui && k == 0, e.nom_jour + k, rangs_jours(), g.b.k_pm,
                           theme_cases(), p, polices_frise(), fu::Parties::Echelle, e.dimanche_j + k);
    }
    if (parties != fu::Parties::Echelle) {
        fu::dessiner_ciel_jours(pc, gj, k, axe_frise(e, gl::Frise::Jours), e.jours + k, e.nom_jour + k,
                                rangs_ciel_jours(), g.b.k_pm, theme_cases(), p, polices_frise(), e.dimanche_j + k);
    }
}

void dessiner_jours_b(const Ctx &c) {
    const EtatB *e = s_etat;
    if (e == nullptr) {
        return;
    }
    dessiner_jours_parties(c.pc, *e, e->geo_j, e->premiere_j, fu::Parties::Tout); // premiere_j : le glissé, ADR-0035
}

} // namespace

void dessiner_b(int zone, const Ctx &c) {
    switch (zone) {
    case Z_BARRE:
        dessiner_lieu(c);
        break;
    case Z_HORLOGE:
        dessiner_horloge_b(c);
        break;
    case Z_MAINTENANT:
        dessiner_maintenant_b(c);
        break;
    case Z_TUILES:
        dessiner_tuiles(c);
        break;
    case Z_SOLEIL:
        dessiner_soleil(c);
        break;
    case Z_PLUIE:
        dessiner_pluie(c);
        break;
    case Z_HEURES:
        dessiner_heures_b(c);
        break;
    case Z_SEMAINE:
        dessiner_jours_b(c);
        break;
    case Z_BANDEAU:
        dessiner_legende(c);
        break;
    default:
        break;
    }
}

// ---- le calque du glissé (ADR-0035) ---------------------------------------------------------------------------------------------
//
// Choix d'Axel du 10/12/2026 : « au calque ». Chaque frise qui défile a sa BANDE, une image RGB565 de toutes ses colonnes (le ciel,
// le verre de la carte, les formes et ce qui ne dépend pas de l'échelle des températures), préparée d'avance dans la PSRAM, tranche
// par tranche, par une minuterie qui ne travaille que quand personne ne touche l'écran. Pendant le glissé, la bande est posée dans un
// cadre sur la frise, décalée, opaque et déclarée couvrante : LVGL ne repeint qu'elle, la frise immobile dessous reste dans l'image du
// fond telle qu'elle était. Par-dessus : les coins du verre de la carte (fixes) et l'échelle (les courbes, les points, les
// températures, le voile), dessinée en direct à l'échelle mêlée du mouvement, comme avant. Au lâcher, la bande s'aligne ; peu après, la
// frise immobile alignée revient dessous et le calque se cache (même image). Une bande pas prête : le glissé d'avant (redessin).
// Deux façons de poser l'échelle, basculées à chaud par la console (« glisse_a », « glisse_b ») pour qu'Axel les essaie au doigt sur
// le même firmware ; au démarrage, B :
//   - B : la bande sans l'échelle, l'échelle dessinée en direct par-dessus (le rendu d'avant le calque) ;
//   - A : tout dans la bande, à UNE échelle pour toute la bande (rien de dessiné en direct ; l'échelle de la courbe change d'un coup
//     quand le glissé commence et quand la frise immobile revient). Ses tranches sont deux fois plus étroites et posent trois voisines
//     de chaque côté : la courbe lissée (16 points au plus) est la même d'une tranche à l'autre.

namespace {

constexpr std::uint32_t PERIODE_TRANCHES_MS = 40; // une tranche de bande au plus par passage
constexpr std::uint32_t DELAI_RENDU_MS = 40;      // le lâcher à l'écran, puis la frise immobile revient sous le calque

lv_timer_t *s_tranches = nullptr;  // prépare les bandes
lv_timer_t *s_rendu = nullptr;     // fait revenir la frise lâchée sous le calque
bool s_calque_permis = true;       // mesure : faux, le glissé redessine la frise (le chemin d'avant)
bool s_echelle_dans_bande = false; // mode A (voir plus haut) ; pas gardé : au démarrage, B
int s_pas_force = 0; // banc : largeur des tranches imposée (0 : celle du mode), pour prouver qu'il n'y a pas de couture

Rect rect_frise(gl::Frise f) { return en_rect(f == gl::Frise::Jours ? g.b.jours : g.b.frise); }

lv_obj_t *zone_de(gl::Frise f) { return g.zone[f == gl::Frise::Jours ? Z_SEMAINE : Z_HEURES]; }

// Ce que montre la bande d'une frise : tout ce que son dessin lit, sauf l'échelle (dessinée en direct). 0 : pas de bande (la frise ne
// défile pas). Une valeur qui change (une réponse de Vigie, l'heure qui passe, le thème, la langue, le ciel, la disposition) fait
// refaire la bande ; un toucher ne la change jamais.
std::uint32_t cle_bande(const EtatB &e, gl::Frise f) {
    const gl::Bande b = bande(e, f);
    if (!gl::defile(b) || g.theme == nullptr) {
        return 0;
    }
    const accueil_b::Disposition &d = g.b;
    Empreinte c;
    c.u(static_cast<std::uint32_t>(rang(f) + 1));
    for (const Rect &r : {rect_frise(f), en_rect(d.heures)}) {
        c.i(r.x);
        c.i(r.y);
        c.i(r.w);
        c.i(r.h);
    }
    c.i(b.n_visibles);
    c.i(b.n_total);
    c.i(d.k_pm);
    c.u(d.portrait);
    c.i(g.hauteur);
    c.u(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(g.theme)));
    c.u(g.theme->fond);
    c.u(g.theme->carte);
    c.u(g.theme->texte);
    c.u(g.e.meteo.perimee); // la palette et le thème grisés
    c.u(g.ciel_haut);
    c.u(g.ciel_bas);
    c.u(static_cast<std::uint32_t>(i18n::indice(i18n::langue_courante())));
    c.u(s_echelle_dans_bande ? 2U : 1U);               // A et B ne dessinent pas la même bande
    c.u(static_cast<std::uint32_t>(g.e.style_frises)); // le style des frises (ADR-0054)
    c.u(static_cast<std::uint32_t>(g.e.pluie_ciel));
    c.u(static_cast<std::uint32_t>(g.e.vent_ciel));
    c.i(e.sommet_lumiere);
    c.u(e.cle_frises);        // le ciel dessiné (ADR-0039)
    c.u(e.alertes.empreinte); // les rubans de vigilances officielles (ADR-0049)
    if (f == gl::Frise::Jours) {
        c.i(supplement_ciel(e, CIEL_JOURS, axe_ciel(e, CIEL_JOURS)).passe_avant_s);
    } else {
        for (int i = 0; i < e.nh; ++i) {
            c.s(e.nom_jour_h[i]);
        }
    }
    if (f == gl::Frise::Jours) {
        c.u(e.aujourdhui);
        for (int i = 0; i < e.nj; ++i) {
            const fr::ColonneJour &j = e.jours[i];
            c.i(j.date_s);
            c.i(j.code);
            c.i(j.min_dix);
            c.i(j.max_dix);
            c.i(j.pluie_dix_mm);
            c.i(j.ensoleillement_min);
            c.i(j.soleil_pm);
            c.i(j.vent_dix_kmh);
            c.i(j.direction_deg);
            c.i(j.rafales_dix_kmh);
            c.u(j.nuages_connus);
            for (const auto &segment : j.nuages_pct) {
                for (const int v : segment) {
                    c.i(v);
                }
            }
            c.u(j.lumiere_connue);
            for (const int v : j.lumiere_wm2) {
                c.i(v);
            }
            c.u(j.pluie_horaire);
            for (const int v : j.pluie_cent_mm_h) {
                c.i(v);
            }
            c.s(e.nom_jour[i]);
        }
        // La courbe unique (ADR-0036) : ses heures (la première est l'heure en cours) et les nuits de chaque colonne (le lieu).
        const cj::Serie &sj = e.serie_j;
        c.i(sj.n_heures);
        for (int i = 0; i < sj.n_heures; ++i) {
            c.i(sj.heures[i].instant_s);
            c.i(sj.heures[i].temp_dix);
        }
        for (int j = 0; j < sj.n_colonnes; ++j) {
            c.i(sj.debut[j + 1]);
            c.i(sj.n_nuits[j]);
            for (int k = 0; k < sj.n_nuits[j] && k < 2; ++k) {
                c.i(sj.nuit[j][k].debut_s);
                c.i(sj.nuit[j][k].fin_s);
            }
        }
    } else {
        for (int i = 0; i < e.nh; ++i) {
            const fr::ColonneHeure &h = e.heures[i];
            c.i(h.instant_s);
            c.i(h.temp_dix);
            c.i(h.code);
            c.u(h.jour);
            c.i(h.couverture_pct);
            c.i(h.soleil_pm);
            for (const int v : h.nuages_pct) {
                c.i(v);
            }
            c.i(h.lumiere_wm2);
            c.i(h.pluie_cent_mm_h);
            c.i(h.vent_dix_kmh);
            c.i(h.rafales_dix_kmh);
            c.i(h.direction_deg);
            c.u(e.nouveau_jour[i]);
            c.s(e.etiquette[i]);
        }
    }
    return c.h | 1U; // jamais 0 : 0 dit « pas de bande »
}

// La largeur d'une tranche : celle de la frise ; en mode A, la moitié (avec trois voisines de chaque côté, une tranche reste sous les
// 16 points de la courbe lissée).
int pas_tranches(gl::Frise f) {
    if (s_pas_force > 0) {
        return s_pas_force;
    }
    const int w = rect_frise(f).w;
    return s_echelle_dans_bande ? (w + 1) / 2 : w;
}

// L'image de la bande à la taille voulue : réutilisée si elle y tient, sinon rendue et refaite.
bool dimensionner(BandeCalque &bc, int w, int h) {
    const auto lw = static_cast<std::uint32_t>(w);
    const auto lh = static_cast<std::uint32_t>(h);
    if (bc.image != nullptr) {
        if (bc.image->header.w == lw && bc.image->header.h == lh) {
            return true;
        }
        if (lv_draw_buf_reshape(bc.image, LV_COLOR_FORMAT_RGB565, lw, lh, LV_STRIDE_AUTO) != nullptr) {
            return true;
        }
        if (g.calque_image != nullptr) {
            lv_image_set_src(g.calque_image, nullptr); // l'image cachée ne garde pas l'adresse d'une bande rendue
        }
        lv_draw_buf_destroy(bc.image);
        bc.image = nullptr;
    }
    bc.image = lv_draw_buf_create(lw, lh, LV_COLOR_FORMAT_RGB565, LV_STRIDE_AUTO);
    return bc.image != nullptr;
}

void rendre_coins(BandeCalque &bc) {
    for (lv_obj_t *o : g.calque_coin) {
        if (o != nullptr) {
            lv_image_set_src(o, nullptr); // les coins cachés ne gardent pas l'adresse d'une image rendue
        }
    }
    for (lv_draw_buf_t *&c : bc.coin) {
        if (c != nullptr) {
            lv_draw_buf_destroy(c);
            c = nullptr;
        }
    }
    bc.n_coins = 0;
}

// Les coins fixes posés sur la bande d'une frise (ADR-0035, ADR-0039) : depuis les cases (ADR-0042), aucun. La carte des heures n'a
// plus de verre dont les coins entreraient dans la frise, et les coins des cases glissent avec elles : ils sont dans la bande
// (decouper_cases).
void preparer_coins(EtatB &, gl::Frise, BandeCalque &bc) { rendre_coins(bc); }

// Un pixel RGB565 fondu dans un autre : `a` (0..255) du premier.
std::uint16_t fondre(std::uint16_t dessus, std::uint16_t dessous, int a) {
    const auto canal = [&](int decalage, int masque) {
        const int c1 = (dessus >> decalage) & masque;
        const int c0 = (dessous >> decalage) & masque;
        return ((c1 * a + c0 * (255 - a) + 127) / 255) & masque;
    };
    return static_cast<std::uint16_t>((canal(11, 31) << 11) | (canal(5, 63) << 5) | canal(0, 31));
}

// Les cases d'une tranche [x0, x1) de la bande (ADR-0042) : son ciel est tramé à partir de la ligne `haut` ; entre deux cases, le fond
// de l'écran revient ; les coins des cases y sont fondus (calque::couverture_case, le même calcul que le masque du ciel au repos).
void decouper_cases(lv_draw_buf_t *im, const CasesCiel &c, const Rect &r, int x0, int x1, int haut) {
    const int pas = static_cast<int>(im->header.stride / 2);
    auto *px = reinterpret_cast<std::uint16_t *>(im->data);
    const int h = static_cast<int>(im->header.h) - haut; // la hauteur des cases (sous les en-têtes)
    for (int x = x0; x < x1; ++x) {
        if (ca::couverture_case(c.b, x, h / 2, h, c.marge, c.rayon) == 0) {
            remplir_fond_ailleurs(im, g.ciel_haut, g.ciel_bas, x, x, r.x, r.y, g.hauteur); // entre deux cases
            continue;
        }
        for (int y = 0; y < h; ++y) {
            if (y > c.rayon && y < h - c.rayon - 1) {
                y = h - c.rayon - 2; // hors des coins : plein
                continue;
            }
            const int a = ca::couverture_case(c.b, x, y, h, c.marge, c.rayon);
            if (a < 255) {
                std::uint16_t &p = px[static_cast<std::size_t>(haut + y) * pas + x];
                p = fondre(p, pixel_du_fond(g.ciel_haut, g.ciel_bas, r.x + x, r.y + haut + y, g.hauteur), a);
            }
        }
    }
}

// Une tranche [debut, fin) de la bande : son ciel (tramé à sa place sur l'écran au décalage 0), le verre de la carte des heures
// (plein, sur toute la bande), puis les colonnes qui la touchent et leurs voisines, posées comme la frise entière au décalage 0.
// B : sans ce qui dépend de l'échelle des températures ; A : tout, à l'échelle de toute la bande.
void dessiner_tranche(EtatB &e, gl::Frise f, const BandeCalque &bc, const ca::Tranche &t) {
    if (t.fin <= t.debut) {
        return;
    }
    const bool a = s_echelle_dans_bande;
    const Rect &r = bc.r;
    const bool jours = f == gl::Frise::Jours;
    // Le ciel de la tranche (ADR-0039), tramé sur l'axe de la bande : au pixel du ciel au repos posé au même décalage. Au-dessus du
    // ciel des jours, le fond de l'écran, sous leurs en-têtes ; sans ciel, le fond et le verre (ADR-0035).
    const ImageCiel quoi = jours ? CIEL_JOURS : CIEL_HEURES;
    const cl::Axe axe = axe_ciel(e, quoi);
    const bool avec_ciel = ciel_dessine() && e.frises.ciel.nb > 0 && axe.n > 0;
    remplir_fond_ailleurs(bc.image, g.ciel_haut, g.ciel_bas, t.debut, t.fin - 1, r.x, r.y, g.hauteur);
    if (avec_ciel) {
        // Le ciel sous les en-têtes, découpé en cases (ADR-0042) ; au-dessus et entre les cases, le fond de l'écran.
        const int pas_px = static_cast<int>(bc.image->header.stride / 2);
        const int haut = haut_ciel(quoi);
        tramer_ciel(e, quoi, axe, t.debut, t.fin - t.debut,
                    reinterpret_cast<std::uint16_t *>(bc.image->data) + static_cast<std::size_t>(haut) * pas_px +
                        t.debut,
                    pas_px);
        decouper_cases(bc.image, cases_ciel(e, quoi, 0), r, t.debut, t.fin, haut);
    }
    const gl::Bande b = bande(e, f);
    const gl::Plage p = ca::colonnes(b, t.debut, t.fin, a ? 3 : 1);
    const int n = p.derniere - p.premiere + 1;
    fu::Fenetre w;
    w.premiere = p.premiere;
    w.n_visibles = b.n_visibles;
    w.decalage = 0; // B : l'échelle reste inconnue, rien de ce qui en dépend n'est posé
    if (a) {
        const bool jours = f == gl::Frise::Jours;
        w.echelle = gl::etendue(jours ? e.max_j : e.temp_h, jours ? e.min_j : nullptr, b.n_total, 0, b.n_total,
                                visuel::INCONNU_DIX);
    }
    const fu::Parties parties = a ? fu::Parties::Tout : fu::Parties::SansEchelle;
    const accueil_b::Disposition &d = g.b;
    const Rect fr = rect_frise(f);
    fu::Formes fs{e.formes_bande, 0, FORMES_GLISSE_MAX, false};
    if (jours) {
        e.geo_travail_j = fu::geometrie_jours({fr.x, fr.y, fr.w, fr.h}, e.jours + p.premiere, n, rangs_jours(), d.k_pm,
                                              w, &e.serie_j, &e.trace_travail_j);
        // Mode A : les étiquettes de la courbe unique restent dans la bande entière, pas dans la frise (la même d'une tranche à l'autre).
        e.geo_travail_j.etiquettes_x_min = r.x;
        e.geo_travail_j.etiquettes_x_max = r.x + r.w;
        e.geo_travail_j.par_jour = true;
        formes_jours_style(e, fs, e.geo_travail_j, p.premiere, avec_ciel);
    } else {
        e.geo_travail_h =
            fu::geometrie_heures({fr.x, fr.y, fr.w, fr.h}, e.heures + p.premiere, n, rangs_heures(), d.k_pm, w);
        formes_heures_style(e, fs, e.geo_travail_h, p.premiere, avec_ciel);
    }
    if (fs.plein) {
        LV_LOG_WARN("ACCUEIL_B : plus de %d formes dans une tranche de bande, les dernières ne sont pas dessinées",
                    FORMES_GLISSE_MAX);
    }
    const lv_area_t zone = {r.x + t.debut, r.y, r.x + t.fin - 1, r.y + r.h - 1};
    lv_layer_t couche;
    ouvrir_couche(couche, bc.image, r.x, r.y, zone);
    const dz::Pinceau pc = pinceau_cases(&couche);
    fu::dessiner_formes(pc, e.formes_bande, fs.n);
    // Mode A : les courbes et le voile posés sur une grille qui part du milieu de la colonne 0 de la bande, la même pour toutes les
    // tranches (sinon chaque tranche couperait ses traits ailleurs et la courbe aurait un coude à chaque couture).
    const int ancre = r.x + (gl::bord(b, 0) + gl::bord(b, 1)) / 2;
    if (f == gl::Frise::Jours) {
        e.geo_travail_j.ancre = ancre;
        VoileTranche vt;
        vt.cuit = &e.voile_bande;
        vt.cuit_courbe = &e.voile_bande_courbe;
        vt.ancre = ancre;
        dessiner_jours_parties(pc, e, e.geo_travail_j, p.premiere, parties, &vt);
    } else {
        e.geo_travail_h.ancre = ancre;
        dessiner_heures_parties(pc, e, e.geo_travail_h, p.premiere, parties);
    }
    vider_couche(couche);
}

// La tranche suivante de la bande de `f`, si elle n'est pas prête : 1 si une tranche vient d'être dessinée, 0 si la bande est prête,
// -1 s'il n'y a rien à préparer (la frise ne défile pas, pas de mémoire pour elle).
int avancer_bande(EtatB &e, gl::Frise f) {
    BandeCalque &bc = e.bandes[rang(f)];
    const std::uint32_t cle = cle_bande(e, f);
    if (cle == 0 || cle == bc.refusee) {
        return -1;
    }
    if (cle == bc.cle) {
        return 0;
    }
    if (cle != bc.voulue) {
        bc.voulue = cle;
        bc.tranche = 0;
    }
    const gl::Bande b = bande(e, f);
    const Rect fr = rect_frise(f);
    const int largeur = gl::bord(b, b.n_total);
    if (bc.tranche == 0) {
        bc.cle = 0; // l'image va changer : plus rien de prêt
        if (!dimensionner(bc, largeur, fr.h)) {
            LV_LOG_WARN("ACCUEIL_B : pas de mémoire pour la bande de la frise (%d x %d) : le glissé la redessinera",
                        largeur, fr.h);
            bc.refusee = cle;
            bc.voulue = 0;
            return -1;
        }
        bc.r = {fr.x, fr.y, largeur, fr.h};
        preparer_coins(e, f, bc);
    }
    const int pas = pas_tranches(f);
    dessiner_tranche(e, f, bc, ca::tranche(largeur, pas, bc.tranche));
    if (++bc.tranche >= ca::nb_tranches(largeur, pas)) {
        bc.cle = bc.voulue;
        fu::rendre_voile(e.voile_bande); // mode A : plus de tranche à dessiner, son image ne sert plus
        fu::rendre_voile(e.voile_bande_courbe);
    }
    return 1;
}

void sur_tranches(lv_timer_t *t) {
    EtatB *e = s_etat;
    if (e == nullptr || !g.est_accueil || g.ecran == nullptr) {
        lv_timer_pause(t);
        return;
    }
    // Jamais sous le doigt ni pendant que le calque montre une bande ; ni quand une autre page est à l'écran : plus tard.
    if (g.doigt_pose || g.calque != gl::Frise::Aucune || lv_screen_active() != g.ecran) {
        return;
    }
    for (const gl::Frise f : {gl::Frise::Heures, gl::Frise::Jours}) {
        if (avancer_bande(*e, f) > 0) {
            return; // une tranche par passage
        }
    }
    lv_timer_pause(t);
}

void sur_rendu(lv_timer_t *t) {
    lv_timer_pause(t);
    if (g.calque == gl::Frise::Aucune || g.frise_en_mouvement != gl::Frise::Aucune) {
        return; // déjà revenue, ou un nouveau glissé est reparti du calque
    }
    if (g.doigt_pose) { // un doigt posé (un appui, peut-être un glissé qui commence) : plus tard
        lv_timer_reset(t);
        lv_timer_resume(t);
        return;
    }
    rendre_frise();
}

void sur_dessin_echelle(lv_event_t *ev) {
    const EtatB *e = s_etat;
    if (e == nullptr || g.calque == gl::Frise::Aucune || s_echelle_dans_bande) {
        return; // mode A : l'échelle est dans la bande
    }
    const dz::Pinceau pc = pinceau_cases(lv_event_get_layer(ev));
    if (g.calque == gl::Frise::Jours) {
        dessiner_jours_parties(pc, *e, e->geo_j, e->premiere_j, fu::Parties::Echelle);
    } else {
        dessiner_heures_parties(pc, *e, e->geo_h, e->premiere_h, fu::Parties::Echelle);
    }
}

// La bande est opaque : elle se déclare couvrante, LVGL ne repeint pas ce qu'elle cache (lv_image ne couvre jamais rien de lui-même).
void sur_couverture(lv_event_t *ev) {
    auto *info = static_cast<lv_cover_check_info_t *>(lv_event_get_param(ev));
    lv_area_t c;
    lv_obj_get_coords(static_cast<lv_obj_t *>(lv_event_get_current_target(ev)), &c);
    const lv_area_t &a = *info->area;
    if (info->res != LV_COVER_RES_MASKED && a.x1 >= c.x1 && a.y1 >= c.y1 && a.x2 <= c.x2 && a.y2 <= c.y2) {
        info->res = LV_COVER_RES_COVER;
    }
}

lv_obj_t *creer_objet(lv_obj_t *parent, bool image) {
    lv_obj_t *o = image ? lv_image_create(parent) : lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    ++g.objets;
    return o;
}

} // namespace

void creer_calque_b(lv_obj_t *ecran) {
    g.calque_cadre = creer_objet(ecran, false);
    lv_obj_add_flag(g.calque_cadre, LV_OBJ_FLAG_HIDDEN);
    g.calque_image = creer_objet(g.calque_cadre, true);
    lv_obj_add_event_cb(g.calque_image, sur_couverture, LV_EVENT_COVER_CHECK, nullptr);
    // Les coins du verre, puis l'échelle : comme sur la frise immobile, les courbes passent au-dessus du verre de la carte.
    for (lv_obj_t *&coin : g.calque_coin) {
        coin = creer_objet(g.calque_cadre, true);
        lv_obj_add_flag(coin, LV_OBJ_FLAG_HIDDEN);
    }
    g.calque_echelle = creer_objet(g.calque_cadre, false);
    lv_obj_add_event_cb(g.calque_echelle, sur_dessin_echelle, LV_EVENT_DRAW_MAIN, nullptr);
    if (s_tranches == nullptr) { // une fois pour tout l'appareil : l'accueil reconstruit garde ses minuteries
        s_tranches = lv_timer_create(sur_tranches, PERIODE_TRANCHES_MS, nullptr);
        lv_timer_pause(s_tranches);
        s_rendu = lv_timer_create(sur_rendu, DELAI_RENDU_MS, nullptr);
        lv_timer_pause(s_rendu);
    }
}

namespace {

void demander_bandes() {
    if (s_tranches != nullptr) {
        lv_timer_resume(s_tranches); // elle se met en pause quand les deux bandes sont prêtes
    }
}

// Le calque montre la bande de `f`, si elle est prête et à jour : la frise immobile reste dessous, cachée, dans l'image du fond.
bool montrer_calque(EtatB &e, gl::Frise f) {
    BandeCalque &bc = e.bandes[rang(f)];
    if (!s_calque_permis || g.calque_cadre == nullptr || bc.image == nullptr || bc.cle == 0 ||
        bc.cle != cle_bande(e, f)) {
        return false;
    }
    const Rect fr = rect_frise(f);
    lv_obj_set_pos(g.calque_cadre, fr.x, fr.y);
    lv_obj_set_size(g.calque_cadre, fr.w, fr.h);
    lv_image_set_src(g.calque_image, bc.image);
    lv_obj_set_size(g.calque_image, static_cast<int32_t>(bc.image->header.w), static_cast<int32_t>(bc.image->header.h));
    lv_obj_set_size(g.calque_echelle, fr.w, fr.h);
    lv_obj_set_flag(g.calque_echelle, LV_OBJ_FLAG_HIDDEN, s_echelle_dans_bande); // A : rien en direct
    for (int i = 0; i < 4; ++i) {
        lv_obj_t *o = g.calque_coin[i];
        if (i < bc.n_coins) {
            lv_image_set_src(o, bc.coin[i]);
            lv_obj_set_pos(o, bc.r_coin[i].x - fr.x, bc.r_coin[i].y - fr.y);
            lv_obj_set_size(o, bc.r_coin[i].w, bc.r_coin[i].h);
            lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
        }
    }
    g.calque = f;
    g.calque_repos[rang(f)] = g.decalage_frise[rang(f)]; // la frise immobile reste là, dans l'image du fond
    lv_obj_remove_flag(g.calque_cadre, LV_OBJ_FLAG_HIDDEN);
    if (zone_de(f) != nullptr) {
        lv_obj_add_flag(zone_de(f), LV_OBJ_FLAG_HIDDEN); // son dessin direct ne coûte plus rien, même hors du cadre
    }
    poser_calque(e);
    return true;
}

// La bande au décalage de la frise, l'échelle refaite à ce décalage.
void poser_calque(EtatB &e) {
    const gl::Frise f = g.calque;
    if (f == gl::Frise::Aucune) {
        return;
    }
    lv_obj_set_x(g.calque_image, -g.decalage_frise[rang(f)]);
    if (!s_echelle_dans_bande) { // B : l'échelle dessinée par-dessus, à la géométrie du mouvement
        poser_geometrie(e, f);
        lv_obj_invalidate(g.calque_echelle);
    }
}

void cacher_calque() {
    const gl::Frise f = g.calque;
    if (f == gl::Frise::Aucune) {
        return;
    }
    g.calque = gl::Frise::Aucune;
    if (s_rendu != nullptr) {
        lv_timer_pause(s_rendu);
    }
    lv_obj_add_flag(g.calque_cadre, LV_OBJ_FLAG_HIDDEN);
    const Rect fr = rect_frise(f);
    if (zone_de(f) != nullptr && !vide(fr)) {
        lv_obj_remove_flag(zone_de(f), LV_OBJ_FLAG_HIDDEN);
    }
}

// La frise lâchée revient sous le calque, alignée, et le calque se cache : la même image, la frise immobile de nouveau.
void rendre_frise() {
    const gl::Frise f = g.calque;
    if (f == gl::Frise::Aucune || g.frise_en_mouvement == f) {
        return;
    }
    cacher_calque();
    EtatB *e = s_etat;
    if (e == nullptr) {
        return;
    }
    e->nb_glisse = 0;
    preparer_formes(*e);  // la frise alignée revient dans les formes cuites
    recuire_frise(*e, f); // sa carte, avec elle
    repeindre_frise(f);
}

void rendre_bientot() {
    if (s_rendu == nullptr) {
        rendre_frise();
        return;
    }
    lv_timer_reset(s_rendu);
    lv_timer_resume(s_rendu);
}

} // namespace

} // namespace principal

int ui_principal_decalage_frise(int frise) {
    using namespace principal;
    if (!g.est_accueil || frise < 0 || frise > 1) {
        return -1;
    }
    return g.decalage_frise[frise];
}

int ui_principal_jour_sous(int x, int y) {
    using namespace principal;
    const EtatB *e = s_etat;
    const accueil_b::Rect &r = g.b.jours;
    if (!g.est_accueil || e == nullptr || r.w <= 0 || y < r.y || y >= r.y + r.h) {
        return -1;
    }
    const int colonne = gl::colonne_sous(bande(*e, gl::Frise::Jours), g.decalage_frise[1], x - r.x);
    // Les jours commencent demain (ADR-0042) : la colonne 0 est le deuxième jour pas encore fini.
    return colonne < 0 ? -1 : colonne + (e->sans_aujourdhui ? 1 : 0);
}

// ---- mesure du glissé des frises (commande série « frises ») --------------------------------------------------------------------

bool ui_principal_rect_frise(int frise, lv_area_t *zone) {
    using namespace principal;
    if (!g.est_accueil || g.ecran == nullptr || zone == nullptr || lv_screen_active() != g.ecran) {
        return false;
    }
    const Rect &r = g.rect[frise == 0 ? Z_HEURES : Z_SEMAINE];
    if (r.w <= 0 || r.h <= 0) {
        return false;
    }
    *zone = {r.x, r.y, r.x + r.w - 1, r.y + r.h - 1};
    return true;
}

void ui_principal_formes_en_direct(bool oui) { principal::s_formes_en_direct = oui; }

void ui_principal_voile_a_chaque_dessin(bool oui) { principal::s_voile_a_chaque_dessin = oui; }

bool ui_principal_recuire_formes() {
    using namespace principal;
    if (s_etat == nullptr) {
        return false;
    }
    g.b_cuit = false; // la cuisson suivante repart du fond nu et repeint toutes les formes
    return cuire_formes_b();
}

bool ui_principal_doigt_simule(int phase, int x, int y) {
    using namespace principal;
    if (phase == 0) {
        glisse_poser(x, y);
    } else if (phase == 1) {
        glisse_bouger(x, y);
    } else {
        glisse_lever();
    }
    return glisse_en_cours() && g.frise_en_mouvement != gl::Frise::Aucune;
}

void ui_principal_calque_permis(bool oui) { principal::s_calque_permis = oui; }

void ui_principal_mode_glisse(char mode) {
    using namespace principal;
    const bool a = mode == 'A' || mode == 'a';
    if (a == s_echelle_dans_bande) {
        return;
    }
    rendre_frise(); // un calque affiché montre une bande de l'autre mode
    s_echelle_dans_bande = a;
    demander_bandes(); // l'empreinte des bandes a changé : refaites ; d'ici là, le glissé redessine la frise
}

char ui_principal_mode_glisse_courant() { return principal::s_echelle_dans_bande ? 'A' : 'B'; }

void ui_principal_pas_tranches(int px) { principal::s_pas_force = px > 0 ? px : 0; }

void ui_principal_bandes_rendre() {
    using namespace principal;
    EtatB *e = s_etat;
    if (e == nullptr) {
        return;
    }
    rendre_frise(); // une bande affichée n'est pas rendue sous le calque
    if (g.calque_image != nullptr) {
        lv_image_set_src(g.calque_image, nullptr);
    }
    for (BandeCalque &bc : e->bandes) {
        if (bc.image != nullptr) {
            lv_draw_buf_destroy(bc.image);
        }
        rendre_coins(bc);
        bc = BandeCalque{};
    }
    fu::rendre_voile(e->voile_bande);
    fu::rendre_voile(e->voile_bande_courbe);
    demander_bandes();
}

int ui_principal_bande_tranche(int frise) {
    using namespace principal;
    EtatB *e = s_etat;
    if (e == nullptr || !g.est_accueil || g.calque != gl::Frise::Aucune) {
        return -1;
    }
    const gl::Frise f = frise == 1 ? gl::Frise::Jours : gl::Frise::Heures;
    const int r = avancer_bande(*e, f);
    if (r <= 0) {
        return r;
    }
    return e->bandes[rang(f)].cle == 0 ? 1 : 0;
}

bool ui_principal_calque_montre() { return principal::g.calque != principal::gl::Frise::Aucune; }

void ui_principal_calque_rendre() { principal::rendre_frise(); }

} // namespace ecran
