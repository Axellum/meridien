// Écran principal : grande horloge, date, météo du moment, grandeurs (vent, pluie, humidité, pression, UV, soleil, lune), prévision
// heure par heure et sur sept jours, alertes. Fond en dégradé qui suit l'heure du jour et le temps. Les réglages s'ouvrent par la roue
// d'appui long (ui_roue.h).
//
// LVGL PUR (contrat d'interface n° 3) : ce fichier et ses voisins (ui_principal*.cpp, ui_meteo_*.cpp) n'incluent AUCUN en-tête
// ESP-IDF, ni FreeRTOS, ni journal. Ils reçoivent leurs données par paramètre, la police et les icônes par leurs octets, afin que
// le rendu sur le PC (tools/rendu/) les compile tels quels. Le branchement sur l'appareil (minuteur, heure du réseau, lecture de la
// météo) est dans ecran_principal.cpp.
//
// Tout ce qui est calculable sans LVGL est dans le noyau pur (components/core/include/ecran/visuel_*.hpp, testé sur le PC) ; les
// couleurs, opacités et dispositions sont dans les thèmes (visuel_themes.hpp). L'écran est dessiné pour un écran de référence de
// 1280 x 720 (paysage) ou 720 x 1280 (portrait) et mis à l'échelle sur les autres tailles (1024 x 600 de la 7B).
#pragma once

#include <cstddef>
#include <cstdint>

#include "ecran/accueil_pilote.hpp"
#include "ecran/ciel_choix.hpp"
#include "ecran/climat_normales.hpp"
#include "ecran/heure_fr.hpp"
#include "ecran/vigie_bandeau.hpp"
#include "ecran/visuel_previsions.hpp"
#include "ecran/visuel_themes.hpp"
#include "ecran/visuel_vue.hpp"
#include "lvgl.h"

namespace ecran {

// Ce que l'écran affiche, à chaque mise à jour. Les chaînes sont copiées pendant l'appel (rien n'est gardé).
struct EntreesPrincipal {
    bool heure_connue; // faux : l'heure est masquée (ADR-0045) et la date est remplacée par `date_attente`
    char heure[8];     // « 11:40 » (24 h, deux chiffres)
    const char *date;  // « vendredi 6 novembre 2026 » dans la langue de l'écran (utilisée seulement si heure_connue)
    const char
        *date_attente; // phrase d'attente quand l'heure du réseau n'est pas encore là (nul : la phrase de l'écran)
    std::int64_t maintenant_s; // instant UTC du moment : position du soleil, lune, colonne « maintenant » (0 : inconnu)
    visuel::VueMeteo meteo;    // la météo ; `connue` faux : « Météo indisponible »
    // Le LIEU choisi (ADR-0012). `fuseau` : les règles de son fuseau (décalage et changements d'heure), qui convertissent CHAQUE
    // instant affiché en heure locale : étiquette de chaque colonne « heure par heure », lever et coucher du soleil, noms des jours,
    // « aujourd'hui ». Un seul décalage pour toute la fenêtre serait faux dès qu'elle contient un changement d'heure.
    // `fuseau_connu` faux : le nom du fuseau n'est pas dans la table ; l'écran garde alors le décalage de la réponse météo (fixe) et,
    // sans météo, ne devine pas le ciel (nuit). `latitude_deg` / `longitude_deg` (`position_connue`) : le ciel (jour ou nuit) tant que la
    // météo n'est pas lue est calculé au lever et au coucher du soleil du lieu (ecran/soleil.hpp), plus avec une plage d'heures fixe.
    ecran::heure::Fuseau fuseau;
    bool fuseau_connu;
    bool position_connue;
    double latitude_deg;
    double longitude_deg;
    // L'alerte officielle de Vigie en vigueur (ADR-0009) : `present` faux = rien n'est dessiné à sa place (pas de bandeau permanent).
    // Quand elle est présente, sa pastille remplace celle de l'alerte déduite de la météo, dans la barre du haut.
    vigie::Bandeau bandeau;
    // Ce que le mode automatique a décidé (ADR-0023, accueil_pilote.hpp) : la raison dite par la pastille à côté du lieu, et les deux
    // drapeaux qui changent la zone du bas (la carte pluie, le bandeau d'alerte agrandi). Valeur par défaut : profil Météo, raison
    // « Auto · Météo », rien d'agrandi. L'écran ne décide rien : il dessine cette présentation (le calcul est dans le noyau pur).
    accueil::Presentation mode_auto;
    // « +1,0° sur la normale » (ADR-0029) : le jugement du maximum prévu du jour contre la normale du mois, fait par le noyau pur
    // (climat_normales.hpp) ; `Etat::Aucun` (valeur par défaut) = pas de pastille.
    climat::Verdict normale;
    // Les prévisions riches du nouvel accueil (contrat ecran/visuel_previsions.hpp, 09/12/2026) : 72 heures, 14 jours, nuages par
    // étage, lumière, pluie proche. Nul (valeur par défaut) = aucune : l'écran se rabat sur `meteo`. Pointe sur un tampon en PSRAM
    // rempli dans la tâche LVGL juste avant cet appel ; il reste valable et inchangé jusqu'à l'appel suivant, l'écran peut donc
    // garder le pointeur pour ses dessins. Ajouté en fin de structure.
    const visuel::Previsions *previsions;
    // Le ciel dessiné de l'accueil B (13/12/2026) : comment il montre la pluie et le vent. Valeurs par défaut : le voile bleu, la bande
    // teintée. Ajouté en fin de structure.
    ciel_choix::Pluie pluie_ciel;
    ciel_choix::Vent vent_ciel;
    // Vigilances officielles non terminées (en cours et à venir), dessinées en ruban dans les frises (ADR-0049).
    vigie::AlertesFrises alertes_frises;
    // Rien n'a pu être lu des vigilances (vigie::accueil_dit_non_lues) : « Vigilances non lues » à côté de la ville (choix d'Axel du
    // 25/12/2026, ADR-0009).
    bool vigilances_non_lues;
    // Le style des frises de l'accueil B (ADR-0054) ; par défaut, le ciel dessiné. Ajouté en fin de structure.
    ciel_choix::Style style_frises;
};

// Données du jeu d'icônes et de la police : octets embarqués, qui doivent vivre aussi longtemps que l'écran.
struct RessourcesPrincipal {
    const std::uint8_t *ttf; // Roboto Bold
    std::size_t ttf_taille;
};

// Construit l'écran sur `ecran` (un objet d'écran LVGL vide, de `largeur` x `hauteur` pixels logiques) avec le thème `theme`.
// Rend faux si une police n'a pas pu être créée. Les icônes (ui_meteo_icones.cpp) sont lues dans le binaire embarqué.
bool ui_principal_creer(lv_obj_t *ecran, const RessourcesPrincipal &ressources, int32_t largeur, int32_t hauteur,
                        const visuel::ThemePrincipal &theme = visuel::kThemeCiel);

// Met à jour les textes et les dessins (sans redessiner ce qui n'a pas changé). À appeler dans la tâche LVGL, verrou pris.
void ui_principal_mettre_a_jour(const EntreesPrincipal &entrees);

// Change de thème sur l'écran déjà construit (couleurs, fond), tout est redessiné au passage suivant. Les thèmes qui ont la même
// composition (« ciel », « tableau sombre », « clair ») se remplacent à chaud ; passer de ou vers « horloge » demande une autre
// taille de police et une autre disposition : rend faux sans rien changer, il faut alors reconstruire l'écran. Rend vrai si le
// thème demandé est maintenant celui de l'écran. À appeler dans la tâche LVGL, verrou pris. Le thème doit vivre aussi longtemps
// que l'écran (les thèmes de visuel_themes.hpp sont des constantes).
bool ui_principal_changer_theme(const visuel::ThemePrincipal &theme);

// Appui long (400 ms) sur l'écran : `rappel(x, y)` est appelé dans la tâche LVGL, avec le point où le doigt est (pixels de l'écran).
// Un doigt qui a glissé de plus que le seuil de glissement depuis qu'il s'est posé n'est pas un appui long : rien n'est appelé.
// nullptr : rien. Sert à ouvrir la roue (ui_roue.h, ADR-0021), d'où l'on atteint les réglages : il n'y a plus de bouton « Réglages »
// sur cet écran.
void ui_principal_sur_appui_long(void (*rappel)(int32_t x, int32_t y));

// Pastille de l'alerte officielle (ADR-0009) : `rappel` est appelé dans la tâche LVGL sur un appui court sur la pastille, qui n'est
// tactile que tant qu'une alerte est en vigueur (EntreesPrincipal::bandeau.present). Le branchement sur la page des alertes est dans
// ecran_principal.cpp. nullptr : la pastille est dessinée mais ne fait rien.
void ui_principal_sur_alertes(void (*rappel)());

// Appui court sur la frise des heures de l'accueil B (ADR-0032) : `rappel(previsions)` est appelé dans la tâche LVGL avec les
// prévisions que l'écran affiche (EntreesPrincipal::previsions, nullptr s'il n'en a pas). ecran_principal.cpp y branche la page
// « 72 heures » (`ui_ciel72_ouvrir`, ADR-0033) ; le banc le vérifie avec un vrai doigt (scene_toucher_heures.cpp). nullptr : rien.
void ui_principal_sur_toucher_heures(void (*rappel)(const ecran::visuel::Previsions *previsions));

// Appui court sur une colonne de la frise des jours de l'accueil B : `rappel(previsions, jour)`, `jour` étant l'indice dans
// `previsions->jours` du jour touché (-1 : pas de prévisions riches, ou le doigt entre deux colonnes). ecran_principal.cpp y branche la
// fenêtre d'un jour (`ui_jour_ouvrir`, ADR-0038), qui ouvre la page « 14 jours » (ADR-0034) quand elle n'a pas de jour. Un doigt qui a
// glissé n'ouvre rien. nullptr : rien.
void ui_principal_sur_toucher_jours(void (*rappel)(const ecran::visuel::Previsions *previsions, int jour));

// Pour les essais : nombre d'objets LVGL de l'écran (racine comprise) et de polices créées, afin de mesurer ce que l'écran coûte
// en mémoire interne (chaque objet est alloué en RAM interne).
struct CoutEcran {
    int objets;
    int polices;
};
CoutEcran ui_principal_cout();

// Pour les essais : images de voile (sous les courbes des heures et des cinq jours) allouées en ce moment. Deux au plus : chaque
// voile réutilise ou rend son image quand il est recuit, et ui_principal_creer les rend toutes.
int ui_principal_images_voile();

// Le ciel en cours, pour le journal : moment du jour, ambiance du ciel, ambiance du dernier relevé (différente tant qu'un second
// relevé ne l'a pas confirmée) et nombre de changements de ciel depuis la création de l'écran (chacun repeint tout l'écran).
struct EtatCiel {
    visuel::MomentJour moment;
    visuel::Ambiance ciel;
    visuel::Ambiance releve;
    std::uint32_t changements;
};
EtatCiel ui_principal_ciel();

// Démarrage : le verre des grandes cartes n'est pas cuit dans l'image du ciel avant la première image (≈ 70 ms de moins avant la
// lumière, docs/mesures/accueil-cache-verre.md) ; il est dessiné en direct, au même pixel (vérifié au banc, BANC_VERRE_DIFFERE).
// `ui_principal_differer_verre(true)` AVANT ui_principal_creer ; `ui_principal_cuire_verre_differe()` une fois la lumière allumée :
// il cuit le verre et fait repeindre l'écran (même image). Sans cet appel, le verre reste dessiné en direct, juste plus lent à
// repeindre. À appeler dans la tâche LVGL, verrou pris.
void ui_principal_differer_verre(bool differer);
void ui_principal_cuire_verre_differe();

// Le glissé des frises de l'accueil B (ADR-0035) : de combien de pixels la frise des heures (`frise` 0) ou des jours (1) a glissé
// depuis « maintenant » ; -1 hors de l'accueil B. Pour le banc de rendu et le journal. À appeler dans la tâche LVGL, verrou pris.
int ui_principal_decalage_frise(int frise);
// Le jour sous le point (x, y) de l'écran dans la frise des jours de l'accueil B, glissé compris (ADR-0039) : son rang dans les
// colonnes des jours (0 : la première, aujourd'hui quand elle l'est ; 13 au plus), ou -1 hors de la frise, hors de ses colonnes ou hors
// de l'accueil B. La géométrie est celle de la frise (glisse::colonne_sous) : un seul calcul pour le dessin et le toucher. À appeler
// dans la tâche LVGL, verrou pris.
int ui_principal_jour_sous(int x, int y);

// Pour la mesure du glissé des frises sur la carte (commande série « frises », main/mesure_frises.cpp). À appeler dans la tâche
// LVGL, verrou pris.
// Le rectangle de la frise des heures (`frise` 0) ou des jours (1) de l'accueil B, en pixels de l'écran ; faux sans accueil B.
bool ui_principal_rect_frise(int frise, lv_area_t *zone);
// Vrai : les formes de l'accueil B sont AUSSI dessinées en direct à chaque repeint (le coût d'une frise décalée, dont les formes ne
// seraient plus dans l'image du fond). Les pixels sont faux (formes en double) tant que c'est vrai : repeindre l'écran après.
void ui_principal_formes_en_direct(bool oui);
// Vrai : le voile des jours est recuit à chaque dessin (le coût d'un voile qui change à chaque mouvement).
void ui_principal_voile_a_chaque_dessin(bool oui);
// Recuit toutes les formes de l'accueil B dans l'image du fond (le coût d'un alignement qui les recuirait) ; faux sans image.
bool ui_principal_recuire_formes();
// Un doigt simulé, par le vrai chemin du glissé (celui du toucher, sans l'anneau ni l'ouverture d'une page) : `phase` 0 le pose en
// (x, y), 1 le déplace en (x, y), 2 le lève. Vrai tant qu'une frise suit le doigt.
bool ui_principal_doigt_simule(int phase, int x, int y);
// Le calque du glissé (ADR-0035) : faux, un glissé redessine la frise à chaque mouvement (le chemin d'avant le calque, pour comparer) ;
// vrai par défaut.
void ui_principal_calque_permis(bool oui);
// L'échelle des températures du calque (ADR-0035), basculée à chaud : 'B' (au démarrage) la bande sans l'échelle, l'échelle dessinée
// en direct par-dessus (le rendu d'avant le calque) ; 'A' tout dans la bande, à une échelle pour toute la bande. Les bandes sont
// refaites ensuite (d'ici là, un glissé redessine la frise). Pas gardé : au démarrage, B.
void ui_principal_mode_glisse(char mode);
char ui_principal_mode_glisse_courant();
// Banc : la largeur des tranches des bandes imposée (0 : celle du mode), avant qu'elles soient préparées. Une bande dessinée par
// d'autres tranches doit donner le même pixel : c'est la preuve qu'elle n'a pas de couture.
void ui_principal_pas_tranches(int px);
// Rend la mémoire des deux bandes du calque (elles sont refaites ensuite, tranche par tranche, quand personne ne touche).
void ui_principal_bandes_rendre();
// Dessine tout de suite la tranche suivante de la bande de la frise `frise` (0 : heures, 1 : jours) : 1 s'il en reste, 0 quand la
// bande est prête, -1 s'il n'y a rien à préparer (la frise ne défile pas, pas de mémoire).
int ui_principal_bande_tranche(int frise);
// Vrai : le calque est affiché (une frise glisse, ou vient d'être lâchée et n'est pas encore revenue dessous).
bool ui_principal_calque_montre();
// La frise lâchée revient tout de suite sous le calque, qui se cache (sinon, peu après le lâcher).
void ui_principal_calque_rendre();

} // namespace ecran
