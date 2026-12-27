// Scène « principal » : l'écran principal (main/ui_principal.cpp), compilé tel quel, avec le thème par défaut (« Ciel »). L'accueil :
// lieu, grande horloge, date, météo du moment, courbe des 12 heures, bandeau (pluie à venir, alerte officielle), cinq jours.
// Données fixées à la place du temps réel et de la météo (scene_principal_donnees.hpp). Les variantes « esquisse », « calme »,
// « alerte-* » et « esquisse-perimee » reprennent les états de l'esquisse retenue (Lorient, dimanche 08 h 45) : les rendre avec
// -Instant 2026-11-08T07:45:00Z.
//
// Directives lues par tools/rendu/rendre.py (une scène = ce seul fichier ; voir docs/outils.md) :
// rendu-sources: main/ui_principal.cpp main/ui_principal_outils.cpp main/ui_principal_donnees.cpp main/ui_principal_disposition.cpp main/ui_principal_barre.cpp main/ui_principal_horloge.cpp main/ui_principal_voiles.cpp main/ui_principal_carte_heure.cpp main/ui_principal_heures.cpp main/ui_principal_bandeau.cpp main/ui_principal_mode_auto.cpp main/ui_principal_jours.cpp main/ui_principal_dessin.cpp main/ui_principal_toucher.cpp main/ui_principal_ciel.cpp main/ui_principal_b.cpp main/ui_frises.cpp main/ui_sous_nuage.cpp main/ui_meteo_icones.cpp main/horloge.cpp
// rendu-langues: fr en de nl es it tr
// rendu-langues-defaut: fr de tr
// rendu-tailles: 1280x720 1024x600 720x1280 600x1024
// rendu-sequence: principal
//
// L'accueil B (ADR-0032) est mis en page en unités de la 7B (1024 x 600) mises à l'échelle par min(largeur / 1024, hauteur / 600),
// la place en plus allant aux frises ; ce rendu n'est qu'une simulation de chaque taille, pas une photo de la carte.
//
// Les variantes « refonte » et « refonte-sans-previsions » reprennent les données de l'esquisse validée (Lorient, mercredi
// 9 décembre, 10 h 40 ; scene_principal_previsions.hpp) avec et sans les prévisions riches : les rendre avec
// -Instant 2026-12-09T09:40:00Z.
//
// Fixtures (inventées, pas des mesures). « donnees-minimales » montre ce que l'appareil reçoit aujourd'hui du client météo (ni
// heure par heure, ni tendance, ni cumul de pluie) ; les autres variantes, les données complètes demandées à la session météo.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include "banc.h"
#include "lvgl.h"
#include "scenes/scene_principal_donnees.hpp"
#include "scenes/scene_principal_previsions.hpp"
#include "ui_principal.h"

// La police du firmware (symboles posés par le banc, comme EMBED_FILES dans main/CMakeLists.txt).
extern const uint8_t roboto_700_start[] asm("_binary_roboto_700_ttf_start");
extern const uint8_t roboto_700_end[] asm("_binary_roboto_700_ttf_end");

namespace {

using namespace donnees;

constexpr int64_t kDouzeHeures = 12 * 3600;

void afficher(const banc::Contexte &contexte, const ecran::EntreesPrincipal &e) {
    lv_obj_t *ecran_lvgl = lv_obj_create(nullptr);
    const ecran::RessourcesPrincipal ressources = {roboto_700_start,
                                                   static_cast<std::size_t>(roboto_700_end - roboto_700_start)};
    // BANC_VERRE_DIFFERE=1 : l'écran comme à la première image du démarrage (verre dessiné en direct, pas cuit) ; les PNG doivent être
    // identiques à ceux d'un rendu normal (docs/mesures/demarrage-attentes.md).
    ecran::ui_principal_differer_verre(std::getenv("BANC_VERRE_DIFFERE") != nullptr);
    if (!ecran::ui_principal_creer(ecran_lvgl, ressources, contexte.largeur, contexte.hauteur)) {
        return; // police non créée : l'écran reste vide, le PNG le montrera
    }
    ecran::ui_principal_mettre_a_jour(e);
    lv_screen_load(ecran_lvgl);
}

// BANC_VOILES=1 : les images des voiles ne fuient pas. 40 mises à jour qui changent la météo (donc les voiles, recuits à chaque fois
// avec d'autres tailles et formats), un repeint après chacune, deux reconstructions de l'écran ; il ne doit jamais rester plus de
// deux images. Code de sortie 4 sinon. L'état final est celui de la variante : le PNG ne change pas.
void verifier_voiles(const banc::Contexte &c, const ecran::EntreesPrincipal &final) {
    if (std::getenv("BANC_VOILES") == nullptr) {
        return;
    }
    const Cas *const cas[] = {&SOLEIL, &PLUIE, &NEIGE, &ORAGE, &BROUILLARD, &CHALEUR, &PIRES_CAS};
    int pire = 0;
    for (int i = 0; i < 40; ++i) {
        if (i == 13 || i == 27) {
            afficher(c, final); // reconstruction : ui_principal_creer rend les images de la précédente
        }
        ecran::ui_principal_mettre_a_jour(entrees(c, 0, vue(*cas[i % 7], c.instant_utc_s)));
        lv_refr_now(c.affichage);
        pire = std::max(pire, ecran::ui_principal_images_voile());
    }
    // Reconstruction finale : les 40 mises à jour portent toutes le même relevé (même `instant_s`), et le ciel ne suit une nouvelle
    // ambiance qu'au relevé suivant (visuel::stabiliser_ciel) ; recréé, l'écran prend celle de la variante, comme un rendu normal.
    afficher(c, final);
    lv_refr_now(c.affichage);
    std::fprintf(stderr, "voiles : au plus %d images vivantes sur 40 mises à jour, %d à la fin\n", pire,
                 ecran::ui_principal_images_voile());
    if (pire > 2) {
        std::exit(4);
    }
}

void depuis(const banc::Contexte &c, const Cas &cas, int64_t decalage = 0) {
    const ecran::EntreesPrincipal e = entrees(c, decalage, vue(cas, c.instant_utc_s + decalage));
    afficher(c, e);
    verifier_voiles(c, e);
}

void soleil(const banc::Contexte &c) { depuis(c, SOLEIL); }
void pluie(const banc::Contexte &c) { depuis(c, PLUIE); }
void neige(const banc::Contexte &c) { depuis(c, NEIGE); }
void orage(const banc::Contexte &c) { depuis(c, ORAGE); }
void brouillard(const banc::Contexte &c) { depuis(c, BROUILLARD); }
void nuit(const banc::Contexte &c) { depuis(c, NUIT, kDouzeHeures); } // 23 h 40 locale
void chaleur(const banc::Contexte &c) { depuis(c, CHALEUR); }

// Ce que l'appareil reçoit aujourd'hui : pas d'heure par heure, pas de tendance de pression, pas de cumul ni de minutage de la pluie.
void donnees_minimales(const banc::Contexte &c) { afficher(c, entrees(c, 0, vue(SOLEIL, c.instant_utc_s, false))); }

// La dernière météo reçue est trop ancienne : l'écran la garde et le dit.
void perimee(const banc::Contexte &c) {
    VueMeteo v = vue(PLUIE, c.instant_utc_s);
    v.perimee = true;
    afficher(c, entrees(c, 0, v));
}

// Ce que l'appareil montre tant que la météo vient du bouchon du contrat : l'écran le dit.
void exemple(const banc::Contexte &c) {
    VueMeteo v = vue(SOLEIL, c.instant_utc_s, false);
    v.exemple = true;
    afficher(c, entrees(c, 0, v));
}

// Aucune météo reçue (pas de zone choisie, ou réseau absent) : « Météo indisponible ».
void meteo_absente(const banc::Contexte &c) { afficher(c, entrees(c, 0, VueMeteo{})); }

// Les premières secondes : pas d'heure du réseau (« --:-- » et phrase d'attente), pas de météo.
void attente(const banc::Contexte &c) { afficher(c, entrees(c, 0, VueMeteo{}, false)); }

// Pires cas de largeur : ville très longue, températures négatives à deux chiffres, libellé le plus long, météo périmée.
void pires_cas(const banc::Contexte &c) {
    VueMeteo v = vue(PIRES_CAS, c.instant_utc_s);
    v.perimee = true;
    afficher(c, entrees(c, 0, v));
}

// L'esquisse « croquis aéré » (voir scene_principal_donnees.hpp) : à rendre avec -Instant 2026-11-08T07:45:00Z (dimanche 08 h 45).
void esquisse(const banc::Contexte &c) {
    ecran::EntreesPrincipal e = entrees(c, 0, vue_esquisse(c.instant_utc_s));
    e.bandeau = alerte_vent(c.instant_utc_s);
    afficher(c, e);
}

// La même, tout juste périmée : le relevé date de 07 h 52 (« Données de 07:52 · périmées »), l'alerte officielle reste en vigueur.
void esquisse_perimee(const banc::Contexte &c) {
    VueMeteo v = vue_esquisse(c.instant_utc_s);
    v.perimee = true;
    v.instant_s = c.instant_utc_s - 53 * 60;
    ecran::EntreesPrincipal e = entrees(c, 0, v);
    e.bandeau = alerte_vent(c.instant_utc_s);
    afficher(c, e);
}

// Ni pluie ni alerte : une seule puce calme, la place gagnée reste vide.
void calme(const banc::Contexte &c) { afficher(c, entrees(c, 0, sans_pluie(vue_esquisse(c.instant_utc_s)))); }

// Une alerte officielle sans pluie, puis une alerte avec deux autres en vigueur et de la pluie.
void alerte_seule(const banc::Contexte &c) {
    ecran::EntreesPrincipal e = entrees(c, 0, sans_pluie(vue_esquisse(c.instant_utc_s)));
    e.bandeau = alerte_vent(c.instant_utc_s);
    afficher(c, e);
}
void alerte_et_autres(const banc::Contexte &c) {
    ecran::EntreesPrincipal e = entrees(c, 0, vue_esquisse(c.instant_utc_s));
    e.bandeau = alerte_vent(c.instant_utc_s, 2);
    afficher(c, e);
}

// « +1,0° sur la normale » (ADR-0029) : la pastille sur la ligne du lieu, dans l'esquisse (Lorient ; -Instant 2026-11-08T07:45:00Z). Le
// jugement est celui du noyau pur ; le banc le pose tel quel (l'appareil le calcule à partir de la réponse de Vigie).
ecran::EntreesPrincipal avec_normale(const banc::Contexte &c, ecran::climat::Etat etat, int ecart_dix) {
    ecran::EntreesPrincipal e = entrees(c, 0, vue_esquisse(c.instant_utc_s));
    e.bandeau = alerte_vent(c.instant_utc_s);
    e.normale = {etat, ecart_dix};
    return e;
}
void normale_au_dessus(const banc::Contexte &c) { afficher(c, avec_normale(c, ecran::climat::Etat::AuDessus, 10)); }
void normale_au_dessus_fort(const banc::Contexte &c) {
    afficher(c, avec_normale(c, ecran::climat::Etat::AuDessus, 142));
}
void normale_en_dessous(const banc::Contexte &c) { afficher(c, avec_normale(c, ecran::climat::Etat::EnDessous, -42)); }
void normale_dans(const banc::Contexte &c) { afficher(c, avec_normale(c, ecran::climat::Etat::Normal, 4)); }
void normale_record_chaud(const banc::Contexte &c) {
    afficher(c, avec_normale(c, ecran::climat::Etat::RecordChaud, 0));
}
void normale_record_froid(const banc::Contexte &c) {
    afficher(c, avec_normale(c, ecran::climat::Etat::RecordFroid, 0));
}
// Aucun jugement (hors couverture, réponse d'un autre mois, rien en mémoire) : l'accueil de l'esquisse, sans pastille de plus.
// L'esquisse de l'accueil B : les prévisions riches (72 heures, 14 jours, nuages par étage, lumière, pluie par 5 min) et l'alerte
// « Vent » jaune ; puis les mêmes données sans les prévisions riches (24 heures, 7 jours, quarts d'heure : ce qu'a l'appareil tant
// que le lot « données » n'est pas branché).
ecran::visuel::Previsions s_previsions;
void refonte_style(const banc::Contexte &c, ecran::ciel_choix::Style style) {
    donnees_b::previsions(c.instant_utc_s, s_previsions);
    ecran::EntreesPrincipal e = entrees(c, 0, donnees_b::vue(c.instant_utc_s));
    e.previsions = &s_previsions;
    e.bandeau = donnees_b::alerte(c.instant_utc_s);
    e.style_frises = style;
    afficher(c, e);
}
void refonte(const banc::Contexte &c) { refonte_style(c, ecran::ciel_choix::Style::Ciel); }
void refonte_nuages(const banc::Contexte &c) { refonte_style(c, ecran::ciel_choix::Style::Nuages); }
void refonte_classique(const banc::Contexte &c) { refonte_style(c, ecran::ciel_choix::Style::Classique); }
void refonte_alertes(const banc::Contexte &c) {
    donnees_b::previsions(c.instant_utc_s, s_previsions);
    ecran::EntreesPrincipal e = entrees(c, 0, donnees_b::vue(c.instant_utc_s));
    e.previsions = &s_previsions;
    e.bandeau = donnees_b::alerte(c.instant_utc_s);
    e.bandeau.niveau = ecran::vigie::Niveau::Orange;
    e.bandeau.autres = 4;
    // Multi-alertes en cours et futures (triées par gravité décroissante) :
    // - Rouge Pluie : +3 h à +36 h (future sur heures, chevauche Orange Vent sur heures et Jeu 10)
    // - Orange Vent : -1 h à +18 h (en cours sur Maintenant + heures, déborde sur Jeu 10)
    // - Orange NeigeVerglas : +52 h à +80 h (future sur Ven 11–Sam 12, chevauche Jaune Cotier)
    // - Jaune Orage : -1 h à +3 h (en cours sur Maintenant + début heures, chevauche Orange Vent)
    // - Jaune Cotier : +48 h à +72 h (future sur Ven 11–Sam 12, chevauche Orange NeigeVerglas)
    ecran::vigie::AlertesFrises f = {};
    f.nombre = 5;
    f.alertes[0] = {ecran::vigie::Niveau::Rouge, ecran::vigie::Phenomene::Pluie, c.instant_utc_s + 3 * 3600,
                    c.instant_utc_s + 36 * 3600};
    f.alertes[1] = {ecran::vigie::Niveau::Orange, ecran::vigie::Phenomene::Vent, c.instant_utc_s - 3600,
                    c.instant_utc_s + 18 * 3600};
    f.alertes[2] = {ecran::vigie::Niveau::Orange, ecran::vigie::Phenomene::NeigeVerglas, c.instant_utc_s + 52 * 3600,
                    c.instant_utc_s + 80 * 3600};
    f.alertes[3] = {ecran::vigie::Niveau::Jaune, ecran::vigie::Phenomene::Orage, c.instant_utc_s - 3600,
                    c.instant_utc_s + 3 * 3600};
    f.alertes[4] = {ecran::vigie::Niveau::Jaune, ecran::vigie::Phenomene::Cotier, c.instant_utc_s + 48 * 3600,
                    c.instant_utc_s + 72 * 3600};
    f.empreinte = 0xA1E7E7u;
    e.alertes_frises = f;
    afficher(c, e);
}
// Une alerte orange dont l'émetteur ne donne pas la fin (déjà commencée, ou demain à 8 h), ou pas le début (elle finit dans 4 h).
void alerte_ouverte(const banc::Contexte &c, std::int64_t debut_s, std::int64_t fin_s) {
    donnees_b::previsions(c.instant_utc_s, s_previsions);
    ecran::EntreesPrincipal e = entrees(c, 0, donnees_b::vue(c.instant_utc_s));
    e.previsions = &s_previsions;
    e.bandeau = donnees_b::alerte(c.instant_utc_s);
    e.bandeau.niveau = ecran::vigie::Niveau::Orange;
    e.bandeau.phenomene = ecran::vigie::Phenomene::Orage;
    e.bandeau.debut_s = debut_s;
    e.bandeau.fin_s = fin_s;
    afficher(c, e);
}
void alerte_sans_fin(const banc::Contexte &c) { alerte_ouverte(c, c.instant_utc_s - 3600, 0); }
void alerte_sans_fin_a_venir(const banc::Contexte &c) {
    alerte_ouverte(c, c.instant_utc_s - c.instant_utc_s % 86400 + 31 * 3600, 0);
}
void alerte_sans_debut(const banc::Contexte &c) {
    alerte_ouverte(c, 0, c.instant_utc_s - c.instant_utc_s % 3600 + 4 * 3600);
}
// Une alerte dont Vigie n'a pas reconnu le niveau : ruban et badge neutres, à côté d'une jaune.
void refonte_niveau_inconnu(const banc::Contexte &c) {
    donnees_b::previsions(c.instant_utc_s, s_previsions);
    ecran::EntreesPrincipal e = entrees(c, 0, donnees_b::vue(c.instant_utc_s));
    e.previsions = &s_previsions;
    e.bandeau = donnees_b::alerte(c.instant_utc_s);
    ecran::vigie::AlertesFrises f = {};
    f.nombre = 2;
    f.alertes[0] = {ecran::vigie::Niveau::Jaune, ecran::vigie::Phenomene::Pluie, c.instant_utc_s + 3 * 3600,
                    c.instant_utc_s + 30 * 3600};
    f.alertes[1] = {ecran::vigie::Niveau::Inconnu, ecran::vigie::Phenomene::Vent, c.instant_utc_s - 3600,
                    c.instant_utc_s + 5 * 3600};
    f.empreinte = 0x9A15u;
    e.alertes_frises = f;
    afficher(c, e);
}
void refonte_orage_style(const banc::Contexte &c, ecran::ciel_choix::Style style) {
    donnees_b::previsions(c.instant_utc_s, s_previsions);
    const std::int64_t h0 = c.instant_utc_s - (c.instant_utc_s % 3600);
    s_previsions.orage_debut_s = h0;
    s_previsions.nb_orage = 48;
    for (int i = 0; i < 48; ++i) {
        s_previsions.orage_niveau[i] = 0;
    }
    s_previsions.orage_niveau[0] = 3;  // heure en cours : fort (orange)
    s_previsions.orage_niveau[1] = 2;  // +1 h : probable (jaune)
    s_previsions.orage_niveau[3] = 1;  // +3 h : possible (pâle)
    s_previsions.orage_niveau[28] = 3; // demain après-midi : fort (orange)
    ecran::EntreesPrincipal e = entrees(c, 0, donnees_b::vue(c.instant_utc_s));
    e.previsions = &s_previsions;
    e.bandeau = donnees_b::alerte(c.instant_utc_s);
    e.bandeau.niveau = ecran::vigie::Niveau::Orange;
    e.bandeau.phenomene = ecran::vigie::Phenomene::Orage;
    e.style_frises = style;
    afficher(c, e);
}
void refonte_orage(const banc::Contexte &c) { refonte_orage_style(c, ecran::ciel_choix::Style::Ciel); }
void refonte_orage_nuages(const banc::Contexte &c) { refonte_orage_style(c, ecran::ciel_choix::Style::Nuages); }
void refonte_orage_classique(const banc::Contexte &c) { refonte_orage_style(c, ecran::ciel_choix::Style::Classique); }
// Les six paliers de la force du vent (ADR-0050), un par case (sous 20 km/h compris) : vents inventés pour les voir tous.
void vent_paliers(const banc::Contexte &c, ecran::ciel_choix::Vent dessin) {
    static constexpr int VENT[9] = {12, 15, 23, 31, 42, 54, 66, 80, 28};
    static constexpr int RAFALE[9] = {22, 18, 36, 47, 60, 72, 90, 110, 110};
    donnees_b::previsions(c.instant_utc_s, s_previsions);
    for (int i = 0; i < s_previsions.nb_heures; ++i) {
        s_previsions.heures[i].vent_dix_kmh = VENT[i % 9] * 10;
        s_previsions.heures[i].rafales_dix_kmh = RAFALE[i % 9] * 10;
    }
    for (int i = 0; i < s_previsions.nb_jours; ++i) {
        s_previsions.jours[i].vent_max_dix_kmh = VENT[(i + 2) % 9] * 10;
    }
    VueMeteo v = donnees_b::vue(c.instant_utc_s);
    v.vent_dix_kmh = 120;
    v.rafales_dix_kmh = 220;
    ecran::EntreesPrincipal e = entrees(c, 0, v);
    e.previsions = &s_previsions;
    e.vent_ciel = dessin;
    afficher(c, e);
}
void vent_en_bande(const banc::Contexte &c) { vent_paliers(c, ecran::ciel_choix::Vent::Bande); }
void vent_en_pastilles(const banc::Contexte &c) { vent_paliers(c, ecran::ciel_choix::Vent::Pastilles); }
void refonte_sans_previsions(const banc::Contexte &c) {
    ecran::EntreesPrincipal e = entrees(c, 0, donnees_b::vue(c.instant_utc_s));
    e.bandeau = donnees_b::alerte(c.instant_utc_s);
    afficher(c, e);
}

// La rangée des pastilles de l'accueil B (ADR-0032) : le cas courant (« Auto · Météo » et la normale), puis le pire cas (mode en
// pause, la normale la plus longue, « Exemple », données périmées). Rien n'est masqué : Axel tranchera sur les images.
void refonte_pastilles(const banc::Contexte &c) {
    donnees_b::previsions(c.instant_utc_s, s_previsions);
    ecran::EntreesPrincipal e = entrees(c, 0, donnees_b::vue(c.instant_utc_s));
    e.previsions = &s_previsions;
    e.bandeau = donnees_b::alerte(c.instant_utc_s);
    e.normale = {ecran::climat::Etat::AuDessus, 10};
    afficher(c, e);
}
void refonte_pastilles_pires(const banc::Contexte &c) {
    donnees_b::previsions(c.instant_utc_s, s_previsions);
    VueMeteo v = donnees_b::vue(c.instant_utc_s);
    v.exemple = true;
    v.perimee = true;
    v.instant_s = c.instant_utc_s - 53 * 60;
    ecran::EntreesPrincipal e = entrees(c, 0, v);
    e.previsions = &s_previsions;
    e.bandeau = donnees_b::alerte(c.instant_utc_s);
    e.mode_auto.epingle = true;
    e.normale = {ecran::climat::Etat::RecordChaud, 0};
    afficher(c, e);
}

// La météo qui vieillit (ADR-0052). Une coupure de `age_s` : le relevé garde ses 21,5° sous un ciel clair, l'écran doit dire la prévision
// de l'heure et de quand datent les données.
void coupure(const banc::Contexte &c, std::int64_t age_s, bool heures) {
    donnees_b::previsions(c.instant_utc_s, s_previsions);
    s_previsions.perimee = true;
    s_previsions.recu_s = c.instant_utc_s - age_s;
    s_previsions.pluie_mesuree = -1;
    VueMeteo v = donnees_b::vue(c.instant_utc_s);
    v.perimee = true;
    v.instant_s = c.instant_utc_s - age_s;
    v.temp_dix = 215;
    v.code = 0;
    if (!heures) { // une coupure plus longue que les prévisions : plus aucune heure ne couvre le moment
        s_previsions.nb_heures = 0;
        v.nb_heures = 0;
    }
    ecran::EntreesPrincipal e = entrees(c, 0, v);
    e.previsions = &s_previsions;
    afficher(c, e);
}
void coupure_3h(const banc::Contexte &c) { coupure(c, 3 * 3600, true); }
void coupure_30h(const banc::Contexte &c) { coupure(c, 30 * 3600, true); }
void coupure_4j(const banc::Contexte &c) { coupure(c, 4 * 86400, false); }
// La météo est à jour, mais sa pluie proche a 45 minutes : plus de « Pluie dans 10 min ».
void pluie_ancienne(const banc::Contexte &c) {
    donnees_b::previsions(c.instant_utc_s, s_previsions);
    s_previsions.recu_s = c.instant_utc_s - 45 * 60;
    s_previsions.pluie_mesuree = -1;
    VueMeteo v = donnees_b::vue(c.instant_utc_s);
    v.instant_s = s_previsions.recu_s;
    ecran::EntreesPrincipal e = entrees(c, 0, v);
    e.previsions = &s_previsions;
    afficher(c, e);
}

// Le brouillard mesuré par une station proche (ADR-0053) : la station à `km` kilomètres au nord du lieu, il y a 12 minutes.
// `sec` : aucune pluie prévue, le cas courant d'un matin de brouillard.
void brouillard_mesure(const banc::Contexte &c, double km, bool sec) {
    donnees_b::previsions(c.instant_utc_s, s_previsions);
    s_previsions.brouillard_s = c.instant_utc_s - 12 * 60;
    s_previsions.brouillard_valable_s = 30 * 60;
    VueMeteo v = donnees_b::vue(c.instant_utc_s);
    v.code = sec ? 3 : v.code;
    ecran::EntreesPrincipal e = entrees(c, 0, v);
    s_previsions.brouillard_lat_e5 = static_cast<std::int32_t>((e.latitude_deg + km / 111.195) * 1e5);
    s_previsions.brouillard_lon_e5 = static_cast<std::int32_t>(e.longitude_deg * 1e5);
    if (sec) {
        s_previsions.pluie_mesuree = -1;
        s_previsions.nb_proche = 0;
        s_previsions.nb_aromepi = 0;
        for (auto &code : s_previsions.serie_code) {
            code = 3;
        }
        for (int i = 0; i < s_previsions.nb_serie; ++i) {
            s_previsions.serie_pluie_cent_mm[i] = 0;
        }
        for (int i = 0; i < s_previsions.nb_heures; ++i) {
            s_previsions.heures[i].pluie_cent_mm = 0;
            s_previsions.heures[i].code = 3;
        }
    }
    e.previsions = &s_previsions;
    afficher(c, e);
}
void brouillard_sec(const banc::Contexte &c) { brouillard_mesure(c, 6, true); }
void brouillard_pluie(const banc::Contexte &c) { brouillard_mesure(c, 18, false); }
void brouillard_ici(const banc::Contexte &c) { brouillard_mesure(c, 0.3, true); }

void normale_aucune(const banc::Contexte &c) { afficher(c, avec_normale(c, ecran::climat::Etat::Aucun, 0)); }
// Pire cas de place : la ville la plus longue, la pastille du mode épinglée (« Auto en pause »), « Exemple » et la normale la plus longue.
void normale_pires_cas(const banc::Contexte &c) {
    VueMeteo v = vue(PIRES_CAS, c.instant_utc_s);
    v.exemple = true;
    ecran::EntreesPrincipal e = entrees(c, 0, v);
    e.mode_auto.epingle = true;
    e.normale = {ecran::climat::Etat::RecordChaud, 0};
    afficher(c, e);
}
void normale_pires_cas_ecart(const banc::Contexte &c) {
    VueMeteo v = vue(PIRES_CAS, c.instant_utc_s);
    ecran::EntreesPrincipal e = entrees(c, 0, v);
    e.normale = {ecran::climat::Etat::EnDessous, -142};
    afficher(c, e);
}

} // namespace

namespace banc {

const Scene kScenes[] = {
    {"soleil", "Soleil, ciel clair", soleil},
    {"pluie", "Pluie, vent, pression qui baisse", pluie},
    {"neige", "Neige, gel", neige},
    {"orage", "Orage, rafales", orage},
    {"brouillard", "Brouillard", brouillard},
    {"nuit", "Nuit, froid, lune", nuit},
    {"chaleur", "Forte chaleur, UV extrême", chaleur},
    {"donnees-minimales", "Données reçues aujourd'hui (sans heure par heure)", donnees_minimales},
    {"perimee", "Météo périmée", perimee},
    {"exemple", "Météo d'exemple (bouchon)", exemple},
    {"meteo-absente", "Aucune météo reçue", meteo_absente},
    {"attente", "Au démarrage : heure en attente", attente},
    {"pires-cas", "Pires cas de largeur", pires_cas},
    {"esquisse", "Esquisse : Lorient, dimanche 08 h 45 (-Instant 2026-11-08T07:45:00Z)", esquisse},
    {"esquisse-perimee", "Esquisse, météo périmée", esquisse_perimee},
    {"calme", "Rien à signaler (ni pluie ni alerte)", calme},
    {"alerte-seule", "Alerte officielle sans pluie", alerte_seule},
    {"alerte-et-autres", "Alerte officielle + 2 autres et pluie", alerte_et_autres},
    {"normale-au-dessus", "Normales : +1,0° sur la normale (esquisse)", normale_au_dessus},
    {"normale-au-dessus-fort", "Normales : +14,2° sur la normale (esquisse)", normale_au_dessus_fort},
    {"normale-en-dessous", "Normales : -4,2° sous la normale (esquisse)", normale_en_dessous},
    {"normale-dans", "Normales : dans la normale (esquisse)", normale_dans},
    {"normale-record-chaud", "Normales : record de chaleur battu (esquisse)", normale_record_chaud},
    {"normale-record-froid", "Normales : record de froid battu (esquisse)", normale_record_froid},
    {"normale-aucune", "Normales : aucun jugement, pas de pastille (esquisse)", normale_aucune},
    {"normale-pires-cas", "Normales : ville longue, mode épinglé, « Exemple » et record battu", normale_pires_cas},
    {"normale-pires-cas-ecart", "Normales : ville longue et -14,2° sous la normale", normale_pires_cas_ecart},
    {"refonte", "Accueil B, esquisse : Lorient, mercredi 10 h 40 (-Instant 2026-12-09T09:40:00Z)", refonte},
    {"refonte-nuages", "Accueil B, le style de frises « Nuages » (ADR-0054)", refonte_nuages},
    {"refonte-classique", "Accueil B, le style de frises « Classique » (ADR-0054)", refonte_classique},
    {"refonte-orage-nuages", "Accueil B, « Nuages » : éclairs et alertes", refonte_orage_nuages},
    {"refonte-orage-classique", "Accueil B, « Classique » : éclairs et alertes", refonte_orage_classique},
    {"refonte-alertes", "Accueil B, alertes officielles Orange en cours + Rouge à venir dans les frises",
     refonte_alertes},
    {"refonte-niveau-inconnu", "Accueil B, une alerte de niveau inconnu (neutre) et une jaune", refonte_niveau_inconnu},
    {"refonte-sans-fin", "Accueil B, une alerte en cours dont la fin n'est pas communiquée", alerte_sans_fin},
    {"refonte-sans-fin-a-venir", "Accueil B, une alerte qui commence demain, fin non communiquée",
     alerte_sans_fin_a_venir},
    {"refonte-sans-debut", "Accueil B, une alerte au début non communiqué, qui finit dans 4 h", alerte_sans_debut},
    {"refonte-orage", "Accueil B, éclairs AROME sur Maintenant, les heures et les jours", refonte_orage},
    {"vent-bande", "Accueil B, les six paliers du vent en bande", vent_en_bande},
    {"vent-pastilles", "Accueil B, les six paliers du vent en pastilles", vent_en_pastilles},
    {"refonte-sans-previsions", "Accueil B, esquisse sans prévisions riches (24 h, 7 jours)", refonte_sans_previsions},
    {"refonte-pastilles", "Accueil B, pastilles : « Auto · Météo » et la normale", refonte_pastilles},
    {"refonte-pastilles-pires", "Accueil B, pastilles : mode en pause, normale, « Exemple », données périmées",
     refonte_pastilles_pires},
    {"coupure-3h", "Accueil B, coupure de 3 h : la prévision de l'heure, « Données de … »", coupure_3h},
    {"coupure-30h", "Accueil B, coupure de 30 h : « Données du 8 décembre »", coupure_30h},
    {"coupure-4j", "Accueil B, coupure plus longue que les prévisions : la température est masquée", coupure_4j},
    {"brouillard-mesure", "Accueil B, brouillard mesuré à 6 km, temps sec", brouillard_sec},
    {"brouillard-mesure-pluie", "Accueil B, brouillard mesuré à 18 km et pluie à venir", brouillard_pluie},
    {"brouillard-mesure-ici", "Accueil B, brouillard mesuré à moins de 1 km", brouillard_ici},
    {"pluie-ancienne", "Accueil B, pluie proche lue il y a 45 minutes : elle ne s'annonce plus", pluie_ancienne},
};
const std::size_t kNombreScenes = sizeof(kScenes) / sizeof(kScenes[0]);

} // namespace banc
