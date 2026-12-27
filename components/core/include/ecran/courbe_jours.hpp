// Noyau pur : la COURBE UNIQUE des températures sur les jours (frise des jours de l'accueil B, page « 14 jours »). Choix d'Axel du
// 10/12/2026 (solution 1, dessin A de la planche brouillons/meridien-refonte/une-courbe/, courbe.js) : au lieu de deux courbes d'un
// point par jour (les maximales et les minimales), UNE courbe passe par la température de CHAQUE heure (`Previsions::serie_temp_dix`,
// lue dans `temp_hourly` de Vigie) ; on y lit quand la journée est au plus froid et au plus chaud. Les étiquettes ne sont posées
// qu'aux sommets et aux creux de la courbe (zigzag : la courbe s'en éloigne ensuite d'au moins 1,5 °C), à leur heure ; chaque nuit
// (du coucher au lever) est une bande sombre derrière la courbe. Ce qui se décide sans LVGL est ici ; main/ui_frises.cpp dessine.
// C++17 standard, aucun include ESP-IDF ni LVGL, évaluable à la compilation (test/host/test_courbe_jours.cpp).
//
// La courbe traverse les jours entiers dont la série donne les heures, de l'heure en cours jusqu'au premier trou de plus de 3 heures
// inconnues (`heures_reliees`, `colonnes_traversees`) ; les jours d'après gardent leurs maximales et leurs minimales, comme avant.
// Sans série (une Vigie d'avant le 10/12/2026, le repli d'Open-Meteo) ou si elle ne passe pas la fin du jour, la frise garde ses deux
// courbes, au pixel d'avant. Rien n'est reconstruit à partir du minimum et du maximum d'un jour (mesuré sur Paris le 10/12/2026 :
// jusqu'à 3,9 °C d'écart avec la vraie prévision, et 3 jours sur 7 avaient leur extrême à minuit ou à 23 h).
//
// Mémoire : les heures (16 octets chacune) et la courbe (12 octets par point) d'une fenêtre de 14 jours font environ 9,5 Ko :
// l'appelant les range dans son état en PSRAM, jamais sur la pile de la tâche LVGL (`construire_courbe` remplit sur place).
#pragma once

#include <cstdint>

#include "ecran/accueil.hpp"
#include "ecran/accueil_frises.hpp"
#include "ecran/soleil.hpp"
#include "ecran/visuel_previsions.hpp"

namespace ecran::courbe_jours {

using visuel::INCONNU_DIX;

inline constexpr std::int64_t HEURE_S = 3600;
inline constexpr int POINTS_MAX = visuel::PREV_SERIE_MAX; // une heure par point : les 14 jours de la série
inline constexpr int SEUIL_TOURNANT_DIX = 15;             // 1,5 °C : la planche validée
inline constexpr int AMPLITUDE_MIN_DIX = 60; // 6 °C : une semaine presque plate reste presque plate (la planche)
inline constexpr int TROU_MAX_H = 3;         // au-delà de 3 heures inconnues de suite, pas de courbe unique
inline constexpr int TOURNANTS_MAX = 64;     // au-delà, les suivants sont ignorés (leurs étiquettes se chevaucheraient)

// La courbe d'une heure par point : la même courbe monotone que celle des heures (accueil.hpp, Fritsch-Carlson).
using Courbe = accueil::CourbeMonotoneDe<POINTS_MAX>;

struct Heure {
    std::int64_t instant_s = 0; // début de l'heure (instant UNIX) : `temp_hourly` donne la température de cet instant
    int temp_dix = INCONNU_DIX; // °C × 10
};

// ---- les heures ------------------------------------------------------------------------------------------------------------

// Les heures CONNUES de la série des températures, rangées par instant : celle qui contient `des_s` (l'heure en cours) puis les
// suivantes, jusqu'à celles qui commencent avant `fin_s` (la fin du dernier jour), au plus `n_max`. Rend leur nombre (0 sans série).
constexpr int heures_connues(const visuel::Previsions &p, std::int64_t des_s, std::int64_t fin_s, Heure *sortie,
                             int n_max) noexcept {
    if (sortie == nullptr || n_max <= 0) {
        return 0;
    }
    const int nb = p.nb_serie < visuel::PREV_SERIE_MAX ? p.nb_serie : visuel::PREV_SERIE_MAX;
    int n = 0;
    for (int k = 0; k < nb && n < n_max; ++k) {
        const std::int64_t t = p.serie_debut_s + static_cast<std::int64_t>(k) * HEURE_S;
        if (t + HEURE_S <= des_s) {
            continue; // finie avant l'heure en cours
        }
        if (t >= fin_s) {
            break;
        }
        if (visuel::connu(p.serie_temp_dix[k])) {
            sortie[n++] = Heure{t, p.serie_temp_dix[k]};
        }
    }
    return n;
}

// Combien des premières heures la courbe relie-t-elle ? Aucune si la première est plus de TROU_MAX_H heures après `des_s` (l'heure
// en cours) ; sinon toutes jusqu'au premier trou de plus de TROU_MAX_H heures inconnues de suite : une courbe qui l'enjamberait
// inventerait des heures. Moins de deux : aucune.
constexpr int heures_reliees(const Heure *h, int n, std::int64_t des_s) noexcept {
    if (h == nullptr || n < 2 || h[0].instant_s - des_s > TROU_MAX_H * HEURE_S) {
        return 0;
    }
    const std::int64_t pas_max = (TROU_MAX_H + 1) * HEURE_S;
    int k = 1;
    while (k < n && h[k].instant_s - h[k - 1].instant_s <= pas_max) {
        ++k;
    }
    return k >= 2 ? k : 0;
}

// Combien des premières colonnes (minuits `debut`, `debut[n_colonnes]` la fin de la dernière) la courbe des `n` heures reliées
// traverse-t-elle entières ? Une colonne l'est quand sa fin n'est pas plus loin que TROU_MAX_H heures inconnues après la dernière
// heure : ses dernières heures manquent comme dans un trou toléré.
constexpr int colonnes_traversees(const Heure *h, int n, const std::int64_t *debut, int n_colonnes) noexcept {
    if (h == nullptr || n < 2) {
        return 0;
    }
    int j = 0;
    while (j < n_colonnes && h[n - 1].instant_s >= debut[j + 1] - (TROU_MAX_H + 1) * HEURE_S) {
        ++j;
    }
    return j;
}

// ---- les sommets et les creux ----------------------------------------------------------------------------------------------

struct Tournant {
    int indice = 0;      // rang dans les heures
    bool sommet = false; // un sommet (étiquette au-dessus de la courbe) ou un creux (au-dessous)
    int colonne =
        -1; // le plus haut ou le plus bas d'un jour (`extremes_par_jour`) : sa colonne ; -1 pour un point tournant
};

// Les points tournants de la courbe (zigzag) : un extrême n'est gardé que quand la courbe s'en éloigne ensuite d'au moins
// `seuil_dix`. Ni le premier point (la température du moment est dite ailleurs), ni l'extrême de la fin, que rien ne confirme
// encore. À égalité, le premier atteint. La fonction `tournants` de la planche validée (courbe.js), transcrite. Rend leur nombre.
constexpr int tournants(const Heure *h, int n, int seuil_dix, Tournant *sortie, int n_max) noexcept {
    if (h == nullptr || sortie == nullptr || n < 2 || n_max <= 0) {
        return 0;
    }
    int haut = 0;
    int bas = 0;
    int sens = 0; // 1 : on cherche un sommet ; -1 : un creux ; 0 : pas encore décidé
    int k = 0;
    for (int i = 1; i < n; ++i) {
        if (h[i].temp_dix > h[haut].temp_dix) {
            haut = i;
        }
        if (h[i].temp_dix < h[bas].temp_dix) {
            bas = i;
        }
        if (sens >= 0 && h[haut].temp_dix - h[i].temp_dix >= seuil_dix) {
            if (haut != 0 && k < n_max) {
                sortie[k++] = Tournant{haut, true};
            }
            sens = -1;
            haut = i;
            bas = i;
        } else if (sens <= 0 && h[i].temp_dix - h[bas].temp_dix >= seuil_dix) {
            if (bas != 0 && k < n_max) {
                sortie[k++] = Tournant{bas, false};
            }
            sens = 1;
            haut = i;
            bas = i;
        }
    }
    return k;
}

// ---- l'échelle et les abscisses --------------------------------------------------------------------------------------------

struct Echelle {
    int lo_dix = 0;
    int hi_dix = 0;
};

constexpr Echelle echelle_de(const Heure *h, int n) noexcept {
    Echelle e;
    for (int i = 0; i < n; ++i) {
        if (i == 0 || h[i].temp_dix < e.lo_dix) {
            e.lo_dix = h[i].temp_dix;
        }
        if (i == 0 || h[i].temp_dix > e.hi_dix) {
            e.hi_dix = h[i].temp_dix;
        }
    }
    return e;
}

// Ordonnée (pixels) d'une température : le maximum de la fenêtre en `haut` (< `bas`). Une fenêtre qui varie de moins de
// AMPLITUDE_MIN_DIX garde cette amplitude, comptée depuis le maximum (la planche) : sa courbe reste presque plate.
constexpr int ordonnee(const Echelle &e, int temp_dix, int haut, int bas) noexcept {
    const int amp = e.hi_dix - e.lo_dix > AMPLITUDE_MIN_DIX ? e.hi_dix - e.lo_dix : AMPLITUDE_MIN_DIX;
    const int v = temp_dix > e.hi_dix ? e.hi_dix : (temp_dix < e.hi_dix - amp ? e.hi_dix - amp : temp_dix);
    return haut +
           static_cast<int>(accueil::detail::div_arrondi(static_cast<std::int64_t>(e.hi_dix - v) * (bas - haut), amp));
}

// Abscisse (pixels) de l'instant `t` : la colonne j va du bord `bords[j]` au bord `bords[j + 1]` et du minuit local `debuts[j]` au
// suivant `debuts[j + 1]` (23, 24 ou 25 heures : le changement d'heure), l'instant y est placé en proportion. Avant la première
// colonne : son bord gauche ; à la fin de la dernière ou après : son bord droit. `debuts` et `bords` ont `n + 1` valeurs.
constexpr int abscisse(std::int64_t t, const std::int64_t *debuts, const int *bords, int n) noexcept {
    if (debuts == nullptr || bords == nullptr || n <= 0) {
        return 0;
    }
    if (t <= debuts[0]) {
        return bords[0];
    }
    for (int j = 0; j < n; ++j) {
        const std::int64_t duree = debuts[j + 1] - debuts[j];
        if (t < debuts[j + 1] && duree > 0) {
            return bords[j] + static_cast<int>(accueil::detail::div_arrondi(
                                  (t - debuts[j]) * static_cast<std::int64_t>(bords[j + 1] - bords[j]), duree));
        }
    }
    return bords[n];
}

// Le cadre de la courbe unique : son échelle et ses bords haut et bas (pixels). La courbe et la ligne du gel le reçoivent d'un seul
// tenant : l'écran ne peut pas leur donner des bords différents, ni inverser le haut et le bas de l'une (la revue de Fable de #95).
struct Cadre {
    Echelle echelle;
    int haut = 0;
    int bas = 0;
};

// Les points de la courbe (abscisse de l'heure, ordonnée de sa température dans `cadre`), rangés par x croissant, puis la courbe,
// sur place. `points` et `c` : POINTS_MAX places au moins (état de l'appelant en PSRAM). Rend le nombre de points.
constexpr int construire_courbe(const Heure *h, int n, const Cadre &cadre, const std::int64_t *debuts, const int *bords,
                                int nb_jours, accueil::Pt *points, Courbe &c) noexcept {
    const int k = n < POINTS_MAX ? n : POINTS_MAX;
    for (int i = 0; i < k; ++i) {
        points[i] = accueil::Pt{abscisse(h[i].instant_s, debuts, bords, nb_jours),
                                ordonnee(cadre.echelle, h[i].temp_dix, cadre.haut, cadre.bas)};
    }
    accueil::construire_courbe(c, points, k);
    return k;
}

// La ligne du gel sur la courbe unique : l'ordonnée de 0 °C dans le même `cadre` que les points de la courbe (`ordonnee`, au pixel
// près). Seulement si les heures connues dont le point est entre `x_min` et `x_max` (la frise) passent sous
// 0 °C et au-dessus, la règle de visuel::traverse_zero (la carte : `crosses0`), lue sans copier les températures ; sinon faux.
// Avant le 21/12/2026, l'écran prolongeait la droite de deux points voisins arrondis au pixel : 6 pixels d'écart dans l'exemple
// mesuré par le test, 3,1 puis 2,9 °C (162 au lieu de 156 ; la revue de Fable de #91).
constexpr bool ordonnee_du_gel(const Heure *h, int n, const accueil::Pt *points, int x_min, int x_max,
                               const Cadre &cadre, int &y) noexcept {
    bool dessous = false;
    bool dessus = false;
    const int k = n < POINTS_MAX ? n : POINTS_MAX;
    for (int i = 0; i < k; ++i) {
        const int t = h[i].temp_dix;
        if (!visuel::connu(t) || points[i].x < x_min || points[i].x > x_max) {
            continue;
        }
        dessous = dessous || t < 0;
        dessus = dessus || t > 0;
    }
    if (!dessous || !dessus) {
        return false;
    }
    y = ordonnee(cadre.echelle, 0, cadre.haut, cadre.bas);
    return true;
}

// ---- les nuits -------------------------------------------------------------------------------------------------------------

struct Intervalle {
    std::int64_t debut_s = 0;
    std::int64_t fin_s = 0;
};

// Les nuits du jour local [debut_s, fin_s) : avant le lever et après le coucher (au plus deux morceaux) ; le jour entier pendant
// une nuit polaire ; rien pendant un jour polaire. Chaque colonne pose les siennes : une colonne ne dépend que d'elle-même.
constexpr int nuits_du_jour(std::int64_t debut_s, std::int64_t fin_s, const soleil::LeverCoucher &lc,
                            Intervalle *sortie) noexcept {
    if (sortie == nullptr || fin_s <= debut_s || lc.situation == soleil::Situation::JourPolaire) {
        return 0;
    }
    if (lc.situation == soleil::Situation::NuitPolaire) {
        sortie[0] = Intervalle{debut_s, fin_s};
        return 1;
    }
    int n = 0;
    if (lc.lever_s > debut_s) {
        sortie[n++] = Intervalle{debut_s, lc.lever_s < fin_s ? lc.lever_s : fin_s};
    }
    if (lc.coucher_s < fin_s) {
        sortie[n++] = Intervalle{lc.coucher_s > debut_s ? lc.coucher_s : debut_s, fin_s};
    }
    return n;
}

// ---- les étiquettes --------------------------------------------------------------------------------------------------------

struct Boite {
    int x = 0; // coin haut gauche
    int y = 0;
    int l = 0; // largeur
    int h = 0; // hauteur
};

constexpr bool se_chevauchent(const Boite &a, const Boite &b) noexcept {
    return a.x < b.x + b.l && b.x < a.x + a.l && a.y < b.y + b.h && b.y < a.y + a.h;
}

// Range les étiquettes, dans l'ordre des heures : chacune est ramenée entre `x_min` et `x_max` (sa largeur comprise), puis
// gardée seulement si elle ne chevauche aucune étiquette déjà gardée (la première l'emporte). Sur la planche, aucune ne se
// chevauche : la règle ne joue que pour une semaine très agitée ou une frise étroite. Rend le nombre d'étiquettes gardées.
constexpr int ranger_etiquettes(Boite *b, bool *gardee, int n, int x_min, int x_max) noexcept {
    int k = 0;
    for (int i = 0; i < n; ++i) {
        if (b[i].x + b[i].l > x_max) {
            b[i].x = x_max - b[i].l;
        }
        if (b[i].x < x_min) {
            b[i].x = x_min;
        }
        gardee[i] = true;
        for (int j = 0; j < i && gardee[i]; ++j) {
            gardee[i] = !(gardee[j] && se_chevauchent(b[i], b[j]));
        }
        k += gardee[i] ? 1 : 0;
    }
    return k;
}

// Le haut de la boîte d'une basse, sous son point : si le chiffre (de `y + blanc` à `y + h`) est en travers de la ligne du gel, à
// `y_gel`, la boîte descend pour qu'il s'écrive juste dessous, et la ligne reste entière (choix d'Axel du 27/12/2026 ; la carte :
// `lowTop`). Une basse sous 0 °C a déjà son point sous la ligne : elle ne bouge pas.
constexpr int haut_de_basse(const Boite &b, int temp_dix, int y_gel, int blanc) noexcept {
    return temp_dix >= 0 && b.y + blanc <= y_gel + 1 && y_gel - 1 <= b.y + b.h ? y_gel + 2 : b.y;
}

// ---- la série d'une frise --------------------------------------------------------------------------------------------------

// Tout ce que la courbe unique d'une frise lit, préparé une fois par série de prévisions (et quand l'heure passe), dans l'état de
// l'appelant en PSRAM (≈ 6,6 Ko) : le minuit local de chaque colonne et la fin de la dernière ; les colonnes que la courbe traverse
// (les `n_courbe` premières) ; ses heures, de l'heure en cours à la fin de la dernière qu'elle traverse ; leurs extrêmes et leurs
// nuits, colonne par colonne ; les sommets et les creux. Les colonnes suivantes gardent leurs maximales et leurs minimales.
// `n_heures` vaut 0 (et `n_courbe` aussi) sans courbe unique : la frise garde alors ses deux courbes, au pixel d'avant.
struct Serie {
    Heure heures[POINTS_MAX];
    int n_heures = 0;
    std::int64_t debut[frises::COLONNES_JOURS_MAX + 1] = {}; // [n_colonnes] : la fin de la dernière colonne
    int n_colonnes = 0;
    int n_courbe = 0;                                  // les colonnes [0, n_courbe) sont traversées par la courbe
    Echelle extremes[frises::COLONNES_JOURS_MAX] = {}; // INCONNU_DIX hors de la courbe, ou une colonne sans heure
    Intervalle nuit[frises::COLONNES_JOURS_MAX][2] = {};
    int n_nuits[frises::COLONNES_JOURS_MAX] = {};
    Tournant tournant[TOURNANTS_MAX];
    int n_tournants = 0;
    Tournant
        par_jour[2 * frises::COLONNES_JOURS_MAX]; // le plus haut et le plus bas de chaque colonne (`extremes_par_jour`)
    int n_par_jour = 0;
};

// Le plus bas et le plus haut de la courbe dans la colonne `j` (°C × 10) ; INCONNU_DIX aux deux sans aucune heure (`preparer` les
// range dans `Serie::extremes`).
constexpr Echelle extremes_de_colonne(const Serie &s, int j) noexcept {
    Echelle e{INCONNU_DIX, INCONNU_DIX};
    if (j < 0 || j >= s.n_colonnes) {
        return e;
    }
    bool vu = false;
    for (int i = 0; i < s.n_heures; ++i) {
        const Heure &h = s.heures[i];
        if (h.instant_s < s.debut[j] || h.instant_s >= s.debut[j + 1]) {
            continue;
        }
        e.lo_dix = !vu || h.temp_dix < e.lo_dix ? h.temp_dix : e.lo_dix;
        e.hi_dix = !vu || h.temp_dix > e.hi_dix ? h.temp_dix : e.hi_dix;
        vu = true;
    }
    return e;
}

// Le plus haut et le plus bas de chaque colonne que la courbe traverse, à leur heure (la première qui l'atteint), dans l'ordre des
// colonnes, le plus haut d'abord : les mêmes deux étiquettes chaque jour, au lieu des sommets et des creux (trois un jour, aucune
// le lendemain). Choix d'Axel du 13/12/2026 sur la carte Vigie de Home Assistant (vigie-api#285, son ciel dessiné), repris sur
// le ciel des frises de l'accueil B (ADR-0041). Une colonne d'une seule heure n'a qu'une étiquette ; une colonne sans heure, aucune.
// Rend leur nombre (au plus `n_max`).
constexpr int extremes_par_jour(const Serie &s, Tournant *sortie, int n_max) noexcept {
    if (sortie == nullptr || n_max <= 0) {
        return 0;
    }
    int k = 0;
    for (int j = 0; j < s.n_courbe && j < s.n_colonnes; ++j) {
        int haut = -1;
        int bas = -1;
        for (int i = 0; i < s.n_heures; ++i) {
            const Heure &h = s.heures[i];
            if (h.instant_s < s.debut[j] || h.instant_s >= s.debut[j + 1]) {
                continue;
            }
            haut = haut < 0 || h.temp_dix > s.heures[haut].temp_dix ? i : haut;
            bas = bas < 0 || h.temp_dix < s.heures[bas].temp_dix ? i : bas;
        }
        if (haut < 0) {
            continue;
        }
        if (k < n_max) {
            sortie[k++] = Tournant{haut, true, j};
        }
        if (bas != haut && k < n_max) {
            sortie[k++] = Tournant{bas, false, j};
        }
    }
    return k;
}

// L'heure la plus haute (`sommet`) ou la plus basse de la courbe de `de` à `a` compris, après `maintenant_s` ; -1 sans aucune.
constexpr int extreme_entre(const Serie &s, std::int64_t de, std::int64_t a, std::int64_t maintenant_s,
                            bool sommet) noexcept {
    int m = -1;
    for (int i = 0; i < s.n_heures; ++i) {
        const Heure &h = s.heures[i];
        if (h.instant_s <= maintenant_s || h.instant_s < de || h.instant_s > a) {
            continue;
        }
        if (m < 0 || (sommet ? h.temp_dix > s.heures[m].temp_dix : h.temp_dix < s.heures[m].temp_dix)) {
            m = i;
        }
    }
    return m;
}

// Une basse par nuit et une haute par jour, aux heures que Vigie donne (`JourFrise::nuit_basse_s`, `jour_haute_s`), dans l'ordre des
// heures : une nuit froide à 23 h et plus froide à 3 h était écrite deux fois (choix d'Axel du 27/12/2026). La température est celle
// de la courbe à cette heure. Jamais celle du moment, dite ailleurs. Un jour à venir sans l'une des deux (une heure inconnue), ou
// dont la basse tombe avant la courbe (la frise commence demain), prend celle de ses propres heures : la plus basse avant midi, la
// plus haute de 8 h à 20 h. Les deux à la même heure (un jour qui ne fait que se refroidir) : la haute seule. `colonne` : celle de
// l'heure, une basse de 23 h est dans la colonne de la veille. Rend leur nombre, -1 si Vigie n'en donne aucune (une Vigie d'avant,
// une autre source) : l'appelant garde alors ses extrêmes et ses points tournants. Même règle que la carte et le site de Vigie.
constexpr int extremes_dits(const Serie &s, const visuel::Previsions &p, std::int64_t maintenant_s, Tournant *sortie,
                            int n_max) noexcept {
    const int nb = p.nb_jours < visuel::PREV_JOURS_MAX ? p.nb_jours : visuel::PREV_JOURS_MAX;
    bool donnes = false;
    for (int d = 0; d < nb; ++d) {
        donnes = donnes || p.jours[d].nuit_basse_s != 0 || p.jours[d].jour_haute_s != 0;
    }
    if (!donnes || sortie == nullptr) {
        return -1;
    }
    int k = 0;
    for (int d = 0; d < nb; ++d) {
        int j = 0;
        while (j < s.n_courbe && (p.jours[d].date_s < s.debut[j] || p.jours[d].date_s >= s.debut[j + 1])) {
            ++j;
        }
        if (j >= s.n_courbe) {
            continue; // un jour que la courbe ne traverse pas
        }
        for (const bool sommet : {true, false}) {
            const std::int64_t t = sommet ? p.jours[d].jour_haute_s : p.jours[d].nuit_basse_s;
            // donnée pour l'heure en cours : ni elle, ni une autre à sa place
            const bool en_cours = t != 0 && t <= maintenant_s && t >= s.heures[0].instant_s;
            int i = t != 0 ? extreme_entre(s, t, t, maintenant_s, sommet) : -1;
            if (i < 0 && !en_cours && s.debut[j] > maintenant_s) {
                i = extreme_entre(s, s.debut[j] + (sommet ? 8 : 0) * 3600, s.debut[j] + (sommet ? 20 : 11) * 3600,
                                  maintenant_s, sommet);
            }
            int rang = k;
            while (rang > 0 && sortie[rang - 1].indice > i) {
                --rang;
            }
            if (i < 0 || k >= n_max || (rang > 0 && sortie[rang - 1].indice == i)) {
                continue;
            }
            for (int m = k; m > rang; --m) {
                sortie[m] = sortie[m - 1];
            }
            int colonne = 0;
            while (colonne + 1 < s.n_colonnes && s.heures[i].instant_s >= s.debut[colonne + 1]) {
                ++colonne;
            }
            sortie[rang] = Tournant{i, sommet, colonne};
            ++k;
        }
    }
    return k;
}

// Prépare `s` pour les `n` colonnes `c` (frises::colonnes_jours, rangées par jour). La dernière finit au minuit du jour suivant de
// `p` ; sans lui, 24 heures après son début. La courbe part de l'heure en cours (`maintenant_s` ; 0, sans heure sûre : du début de
// la première colonne) et s'arrête à la fin de la dernière colonne qu'elle traverse entière. Les nuits au lieu (degrés × 100 000),
// seulement sur ces colonnes-là ; sans lieu, aucune.
constexpr void preparer(Serie &s, const visuel::Previsions *p, const frises::ColonneJour *c, int n,
                        std::int64_t maintenant_s, bool lieu_connu, std::int32_t latitude_e5,
                        std::int32_t longitude_e5) noexcept {
    s.n_heures = 0;
    s.n_tournants = 0;
    s.n_par_jour = 0;
    s.n_colonnes = 0;
    s.n_courbe = 0;
    for (int &k : s.n_nuits) {
        k = 0;
    }
    for (Echelle &e : s.extremes) {
        e = Echelle{INCONNU_DIX, INCONNU_DIX};
    }
    if (p == nullptr || c == nullptr || n <= 0) {
        return;
    }
    s.n_colonnes = n < frises::COLONNES_JOURS_MAX ? n : frises::COLONNES_JOURS_MAX;
    for (int j = 0; j < s.n_colonnes; ++j) {
        s.debut[j] = c[j].date_s;
    }
    const std::int64_t dernier = s.debut[s.n_colonnes - 1];
    std::int64_t fin = dernier + 24 * HEURE_S;
    const int nb = p->nb_jours < visuel::PREV_JOURS_MAX ? p->nb_jours : visuel::PREV_JOURS_MAX;
    for (int i = 0; i < nb; ++i) {
        if (p->jours[i].date_s > dernier) {
            fin = p->jours[i].date_s; // le jour suivant : 23 ou 25 heures plus loin au changement d'heure
            break;
        }
    }
    s.debut[s.n_colonnes] = fin;
    const std::int64_t des = maintenant_s > s.debut[0] ? maintenant_s : s.debut[0];
    const int nh = heures_connues(*p, des, fin, s.heures, POINTS_MAX);
    const int reliees = heures_reliees(s.heures, nh, des);
    const int traversees = colonnes_traversees(s.heures, reliees, s.debut, s.n_colonnes);
    int k = 0;
    while (k < reliees && s.heures[k].instant_s < s.debut[traversees]) {
        ++k; // les heures de la dernière colonne traversée, pas celles d'après
    }
    if (k < 2) {
        return; // aucune colonne traversée, ou une seule heure
    }
    s.n_heures = k;
    s.n_courbe = traversees;
    s.n_tournants = tournants(s.heures, s.n_heures, SEUIL_TOURNANT_DIX, s.tournant, TOURNANTS_MAX);
    s.n_par_jour = extremes_par_jour(s, s.par_jour, 2 * frises::COLONNES_JOURS_MAX);
    const int dits = extremes_dits(s, *p, maintenant_s, s.tournant, 2 * frises::COLONNES_JOURS_MAX);
    if (dits >= 0) {
        s.n_tournants = dits;
        s.n_par_jour = dits;
        for (int i = 0; i < dits; ++i) {
            s.par_jour[i] = s.tournant[i];
        }
    }
    for (int j = 0; j < s.n_courbe; ++j) {
        s.extremes[j] = extremes_de_colonne(s, j);
    }
    if (!lieu_connu) {
        return;
    }
    for (int j = 0; j < s.n_courbe; ++j) {
        const soleil::LeverCoucher lc = soleil::lever_coucher_e5(s.debut[j], latitude_e5, longitude_e5);
        s.n_nuits[j] = nuits_du_jour(s.debut[j], s.debut[j + 1], lc, s.nuit[j]);
    }
}

// La colonne `j` montre-t-elle la courbe ? Il faut que la courbe la traverse et y ait des heures (à 22 h, une série qui commence à
// minuit traverse le jour sans y passer) ; sinon elle garde sa maximale et sa minimale.
constexpr bool sur_la_courbe(const Serie &s, int j) noexcept {
    return j >= 0 && j < s.n_courbe && s.extremes[j].hi_dix != INCONNU_DIX;
}

// L'étendue des températures de la colonne `j` (`c`, la même colonne) pour l'échelle d'une frise : les extrêmes de ses heures sur la
// courbe, sinon sa minimale et sa maximale (une colonne après le trou, ou sans courbe unique).
constexpr Echelle echelle_de_colonne(const Serie &s, const frises::ColonneJour &c, int j) noexcept {
    if (sur_la_courbe(s, j)) {
        return s.extremes[j];
    }
    return Echelle{c.min_dix, c.max_dix};
}

} // namespace ecran::courbe_jours
