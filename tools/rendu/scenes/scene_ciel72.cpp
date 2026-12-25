// Scène « ciel72 » : la page « 72 heures » en ciel dessiné (main/ui_ciel72.cpp), compilée telle quelle, sur des prévisions INVENTÉES
// (pas des mesures) : Lorient, mercredi 9 décembre 2026, 10 h 40, les 72 heures qui commencent à 11 h. Ce sont les données de l'esquisse
// D1a choisie par Axel (brouillons/meridien-refonte/donnees.js) : une averse le mercredi matin, du ciel dégagé le jeudi avec une pluie nocturne,
// un front le vendredi après-midi (9 mm/h à 17 h) puis un ciel qui se dégage. On y compare le rendu à l'esquisse.
//
// Directives lues par tools/rendu/rendre.py (une scène = ce seul fichier ; voir docs/outils.md) :
// rendu-sources: main/ui_ciel72.cpp main/horloge.cpp
// rendu-langues: fr en de nl es it tr
// rendu-langues-defaut: fr en tr
// rendu-tailles: 1280x720 1024x600
// rendu-sequence: ciel72
//
// La 7B (1024x600) n'a pas été essayée : le rendu à cette taille n'est qu'une simulation. Ce rendu n'est pas une photo de la carte.
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "banc.h"
#include "ecran/heure_lieu.hpp"
#include "ecran/visuel_previsions.hpp"
#include "horloge.h"
#include "lvgl.h"
#include "ui_ciel72.h"

// La police du firmware (symboles posés par le banc, comme EMBED_FILES dans main/CMakeLists.txt).
extern const uint8_t roboto_700_start[] asm("_binary_roboto_700_ttf_start");
extern const uint8_t roboto_700_end[] asm("_binary_roboto_700_ttf_end");

namespace {

namespace visuel = ecran::visuel;
using visuel::INCONNU;
using visuel::INCONNU_DIX;

constexpr std::int32_t kLatitudeE5 = 4775000; // Lorient
constexpr std::int32_t kLongitudeE5 = -337000;
constexpr int64_t kDebutS =
    ecran::heure::detail::jours_depuis_epoch(2026, 12, 9) * 86400 + 10 * 3600; // 11 h locale (+1 h)
constexpr int64_t kMaintenantS = kDebutS - 20 * 60;                            // 10 h 40 locale

// Une heure : température (dixièmes), pluie (centièmes de mm/h), nuages bas, moyens, hauts (%), lumière (W/m²), vent et rafales (km/h x 10),
// direction (d'où il vient).
struct Ligne {
    int temp, pluie, bas, moy, haut, lumiere, vent, rafales, direction;
};

constexpr Ligne kHeures[72] = {
    {103, 80, 95, 70, 40, 72, 290, 500, 277},  {117, 20, 70, 40, 40, 144, 300, 510, 274},
    {127, 0, 40, 20, 60, 208, 300, 520, 271},  {130, 0, 22, 10, 60, 212, 300, 510, 270},
    {129, 0, 22, 10, 60, 142, 290, 500, 271},  {127, 0, 30, 10, 40, 55, 270, 470, 273},
    {124, 0, 40, 20, 30, 0, 250, 430, 276},    {120, 0, 40, 20, 30, 0, 220, 390, 281},
    {114, 0, 40, 20, 30, 0, 200, 340, 286},    {108, 0, 40, 20, 30, 0, 170, 290, 291},
    {101, 0, 60, 40, 20, 0, 170, 290, 295},    {94, 0, 60, 40, 20, 0, 170, 290, 298},
    {86, 0, 60, 40, 20, 0, 170, 290, 300},     {79, 0, 80, 60, 20, 0, 80, 150, 10},
    {72, 0, 80, 60, 20, 0, 80, 150, 15},       {66, 0, 80, 60, 20, 0, 80, 150, 19},
    {60, 40, 95, 80, 30, 0, 80, 150, 23},      {56, 130, 95, 80, 30, 0, 80, 150, 25},
    {53, 260, 95, 80, 30, 0, 80, 150, 25},     {51, 60, 95, 80, 30, 0, 80, 150, 24},
    {50, 0, 70, 40, 30, 0, 100, 180, 21},      {53, 0, 70, 40, 30, 0, 110, 210, 17},
    {63, 0, 70, 40, 30, 30, 120, 230, 12},     {77, 0, 15, 5, 40, 148, 140, 250, 7},
    {93, 0, 15, 5, 40, 227, 140, 270, 2},      {107, 0, 15, 5, 40, 272, 150, 280, 359},
    {117, 0, 15, 5, 40, 274, 150, 280, 356},   {120, 0, 15, 5, 40, 232, 150, 280, 355},
    {120, 0, 15, 5, 40, 156, 140, 270, 356},   {119, 0, 15, 5, 40, 63, 140, 250, 358},
    {117, 0, 10, 0, 20, 0, 120, 230, 1},       {115, 0, 10, 0, 20, 0, 110, 210, 6},
    {112, 0, 10, 0, 20, 0, 100, 180, 11},      {109, 0, 10, 0, 20, 0, 80, 150, 16},
    {105, 0, 10, 0, 20, 0, 80, 150, 20},       {102, 0, 10, 0, 20, 0, 80, 150, 23},
    {98, 0, 10, 0, 20, 0, 80, 150, 25},        {95, 0, 20, 10, 40, 0, 250, 400, 220},
    {91, 0, 20, 10, 40, 0, 250, 400, 225},     {88, 0, 20, 10, 40, 0, 250, 400, 229},
    {85, 0, 20, 10, 40, 0, 250, 400, 233},     {83, 0, 20, 10, 40, 0, 250, 400, 235},
    {81, 0, 20, 10, 40, 0, 250, 400, 235},     {80, 0, 20, 10, 40, 0, 250, 400, 234},
    {80, 0, 20, 10, 40, 0, 290, 470, 231},     {81, 0, 20, 10, 40, 0, 340, 540, 227},
    {86, 0, 60, 50, 70, 32, 370, 600, 222},    {92, 0, 60, 50, 70, 85, 410, 650, 217},
    {98, 0, 60, 50, 70, 130, 430, 690, 212},   {104, 0, 60, 50, 70, 156, 440, 710, 209},
    {109, 30, 95, 90, 60, 79, 450, 720, 206},  {110, 60, 95, 90, 60, 67, 440, 710, 205},
    {110, 220, 95, 90, 60, 45, 430, 690, 206}, {108, 550, 95, 90, 60, 18, 410, 650, 208},
    {106, 900, 95, 90, 60, 0, 370, 600, 211},  {103, 310, 95, 90, 60, 0, 340, 540, 216},
    {100, 100, 95, 90, 60, 0, 290, 470, 221},  {96, 30, 95, 90, 60, 0, 250, 400, 226},
    {92, 20, 80, 60, 30, 0, 250, 400, 230},    {87, 0, 80, 60, 30, 0, 250, 400, 233},
    {83, 0, 80, 60, 30, 0, 250, 400, 235},     {78, 0, 56, 39, 41, 0, 150, 260, 270},
    {74, 0, 45, 50, 30, 0, 150, 260, 275},     {70, 0, 56, 39, 41, 0, 150, 260, 279},
    {67, 0, 65, 30, 50, 0, 150, 260, 283},     {64, 0, 51, 44, 36, 0, 150, 260, 285},
    {62, 0, 46, 49, 31, 0, 150, 260, 285},     {60, 0, 61, 34, 46, 0, 150, 260, 284},
    {60, 0, 62, 33, 47, 0, 180, 310, 281},     {62, 0, 47, 48, 32, 0, 210, 350, 277},
    {68, 0, 50, 45, 35, 40, 230, 390, 272},    {76, 30, 64, 31, 49, 84, 250, 420, 267},
};

// Les prévisions inventées, en PSRAM sur la carte : ici un objet statique, jamais sur la pile (7,8 Ko).
visuel::Previsions &previsions() {
    static visuel::Previsions p;
    return p;
}

void remplir(visuel::Previsions &p) {
    p = visuel::Previsions{};
    p.version = 1;
    p.source = visuel::SourcePrevisions::Exemple;
    p.recu_s = kMaintenantS;
    p.nb_heures = 72;
    for (int i = 0; i < 72; ++i) {
        const Ligne &l = kHeures[i];
        visuel::HeureFrise &h = p.heures[i];
        h.instant_s = kDebutS + static_cast<int64_t>(i) * 3600;
        h.temp_dix = l.temp;
        h.pluie_cent_mm = l.pluie;
        h.nuages_bas_pct = l.bas;
        h.nuages_moyens_pct = l.moy;
        h.nuages_hauts_pct = l.haut;
        h.lumiere_wm2 = l.lumiere;
        h.vent_dix_kmh = l.vent;
        h.rafales_dix_kmh = l.rafales;
        h.direction_deg = l.direction;
    }
}

void montrer(const banc::Contexte &c, const visuel::Previsions *p, int64_t maintenant_s = kMaintenantS) {
    lv_obj_t *racine = lv_obj_create(nullptr);
    ecran::ContexteCiel72 ctx;
    ctx.racine = racine;
    ctx.ttf = roboto_700_start;
    ctx.ttf_taille = static_cast<std::size_t>(roboto_700_end - roboto_700_start);
    ctx.largeur = c.largeur;
    ctx.hauteur = c.hauteur;
    ecran::heure::Fuseau fuseau{};
    ecran::horloge_fuseau(fuseau); // la zone posée par le banc (Lyon, Europe/Paris : +1 h en décembre, comme Lorient)
    ecran::DonneesCiel72 d;
    d.previsions = p;
    d.fuseau = &fuseau;
    d.latitude_e5 = kLatitudeE5;
    d.longitude_e5 = kLongitudeE5;
    d.lieu = "Lorient";
    d.maintenant_s = maintenant_s;
    if (!ecran::ui_ciel72_creer(ctx, d)) {
        lv_obj_delete(racine);
        return; // police non créée : l'écran reste vide, le PNG le montrera
    }
    lv_screen_load(racine);
}

// ---- les variantes ----
// Les données de l'esquisse retenue.
void esquisse(const banc::Contexte &c) {
    remplir(previsions());
    montrer(c, &previsions());
}

// La même série, mais la fenêtre part à 20 h : la nuit, le lever du jeudi, une pluie qui commence tout de suite.
void nuit(const banc::Contexte &c) {
    visuel::Previsions &p = previsions();
    remplir(p);
    for (int i = 0; i < 72; ++i) {
        p.heures[i].instant_s += 9 * 3600; // 20 h locale
    }
    montrer(c, &p, kMaintenantS + 9 * 3600);
}

// Ciel dégagé partout, pas une goutte : le ciel nu, la courbe du soleil, les étoiles.
void degage(const banc::Contexte &c) {
    visuel::Previsions &p = previsions();
    remplir(p);
    for (int i = 0; i < 72; ++i) {
        visuel::HeureFrise &h = p.heures[i];
        h.nuages_bas_pct = 0;
        h.nuages_moyens_pct = 0;
        h.nuages_hauts_pct = 0;
        h.pluie_cent_mm = 0;
        h.lumiere_wm2 = 0;
    }
    // la lumière d'un ciel clair : de ~0 à ~300 W/m² autour du midi solaire (13 h)
    for (int i = 0; i < 72; ++i) {
        const int heure = (11 + i) % 24;
        const int d = heure > 13 ? heure - 13 : 13 - heure;
        p.heures[i].lumiere_wm2 = d >= 4 ? 0 : (4 - d) * 75;
    }
    montrer(c, &p);
}

// Une averse qui tombe dès la première heure : son sommet (2,6 mm/h) est écrit au-dessus de la toute première barre, au bord gauche de la carte.
// Le libellé doit rester dans l'écran (décalé vers la droite), pas sortir à gauche.
void pluie_debut(const banc::Contexte &c) {
    visuel::Previsions &p = previsions();
    remplir(p);
    const int pluies[4] = {260, 150, 60, 20};
    for (int i = 0; i < 4; ++i) {
        p.heures[i].pluie_cent_mm = pluies[i];
    }
    montrer(c, &p);
}

// L'inverse : l'averse tombe jusqu'à la dernière heure, son sommet (12,3 mm/h, le libellé le plus large) est écrit au-dessus de la toute
// dernière barre, au bord droit de la carte. Le libellé doit rester dans l'écran (décalé vers la gauche).
void pluie_fin(const banc::Contexte &c) {
    visuel::Previsions &p = previsions();
    remplir(p);
    const int pluies[4] = {20, 60, 150, 1230};
    for (int i = 0; i < 4; ++i) {
        p.heures[68 + i].pluie_cent_mm = pluies[i];
    }
    montrer(c, &p);
}

// Ce que l'appareil sait quand une source ne donne ni les nuages, ni la lumière, ni la pluie de certaines heures : rien n'est dessiné pour
// ces valeurs (jamais un ciel clair ni une pluie nulle inventés).
void inconnu(const banc::Contexte &c) {
    visuel::Previsions &p = previsions();
    remplir(p);
    for (int i = 0; i < 72; ++i) {
        visuel::HeureFrise &h = p.heures[i];
        h.nuages_bas_pct = INCONNU;
        h.nuages_moyens_pct = INCONNU;
        h.nuages_hauts_pct = INCONNU;
        h.lumiere_wm2 = INCONNU;
        if (i >= 20 && i < 30) {
            h.pluie_cent_mm = INCONNU_DIX;
            h.temp_dix = INCONNU_DIX;
        }
        if (i % 5 == 0) {
            h.vent_dix_kmh = INCONNU_DIX;
        }
    }
    montrer(c, &p);
}

// Une source de repli (Open-Meteo, MET Norway, NWS) : 24 heures seulement, ni nuages ni lumière. Le titre dit « 24 heures ».
void courte(const banc::Contexte &c) {
    visuel::Previsions &p = previsions();
    remplir(p);
    p.nb_heures = 24;
    for (int i = 0; i < 24; ++i) {
        visuel::HeureFrise &h = p.heures[i];
        h.nuages_bas_pct = INCONNU;
        h.nuages_moyens_pct = INCONNU;
        h.nuages_hauts_pct = INCONNU;
        h.lumiere_wm2 = INCONNU;
    }
    montrer(c, &p);
}

// AROME outre-mer : 35 heures, avec les nuages et la lumière. Le titre dit « 35 heures ».
void outre_mer(const banc::Contexte &c) {
    visuel::Previsions &p = previsions();
    remplir(p);
    p.nb_heures = 35;
    montrer(c, &p);
}

// Les prévisions ont trente heures : « Données du … · périmées » dans l'en-tête (ADR-0052).
void perimee(const banc::Contexte &c) {
    visuel::Previsions &p = previsions();
    remplir(p);
    p.perimee = true;
    p.recu_s = kMaintenantS - 30 * 3600;
    montrer(c, &p);
}

// Pas de prévisions (jamais reçues) : « Météo indisponible », pas de ciel inventé.
void sans_previsions(const banc::Contexte &c) { montrer(c, nullptr); }

// L'heure de l'appareil n'est pas sûre : le ciel est le même, l'heure n'est pas écrite.
void sans_heure(const banc::Contexte &c) {
    remplir(previsions());
    montrer(c, &previsions(), 0);
}

} // namespace

namespace banc {

const Scene kScenes[] = {
    {"esquisse", "72 heures : les données de l'esquisse D1a (Lorient, 9 décembre, 10 h 40)", esquisse},
    {"nuit", "72 heures : la fenêtre part à 20 h", nuit},
    {"degage", "72 heures : ciel dégagé, sans pluie", degage},
    {"pluie-debut", "72 heures : une averse dès la première heure (libellé au bord gauche)", pluie_debut},
    {"pluie-fin", "72 heures : une averse jusqu'à la dernière heure (libellé au bord droit)", pluie_fin},
    {"inconnu", "72 heures : nuages et lumière inconnus, des trous de température, de pluie et de vent", inconnu},
    {"courte", "24 heures : source de repli, ni nuages ni lumière", courte},
    {"outre-mer", "35 heures : AROME outre-mer", outre_mer},
    {"perime", "72 heures : prévisions périmées", perimee},
    {"sans-previsions", "72 heures : pas de prévisions", sans_previsions},
    {"sans-heure", "72 heures : heure de l'appareil pas sûre", sans_heure},
};
const std::size_t kNombreScenes = sizeof(kScenes) / sizeof(kScenes[0]);

} // namespace banc
