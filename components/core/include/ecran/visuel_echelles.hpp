// Noyau pur : tout ce que l'écran principal calcule avant de dessiner. Échelles des barres (températures de la semaine, pluie),
// couleur d'une température, catégories (UV, vent de Beaufort, tendance de la pression), alertes visuelles (gel, forte chaleur,
// pluie forte, orage, vent), phrase « pluie dans N minutes », ambiance du ciel, formats de nombres. C++17 standard, aucun
// include ESP-IDF ni LVGL, entiers seulement : évaluable à la compilation (test/host/test_visuel_echelles.cpp).
//
// Convention des valeurs inconnues (celle de main/ui_principal.h) : entier -1 ; la température, elle, est en dixièmes de
// degré et son inconnue est INCONNU_DIX (valeur impossible), jamais 0. L'écran cache ce qu'il ne connaît pas.
#pragma once

#include <cstddef>
#include <cstdint>

#include "ecran/meteo_wmo.hpp"

namespace ecran::visuel {

inline constexpr int INCONNU = -1;
inline constexpr int INCONNU_DIX = -32768; // dixièmes (°C, hPa, km/h, mm...) : hors de toute plage vraisemblable

constexpr bool connu(int dixiemes) noexcept { return dixiemes != INCONNU_DIX; }

constexpr int borner(int v, int bas, int haut) noexcept { return v < bas ? bas : (v > haut ? haut : v); }

// Arrondi à l'entier le plus proche d'une valeur en dixièmes, la moitié vers le haut comme `Math.round` sur la carte Vigie de
// Home Assistant et le site (ADR-0046) : 0,5 -> 1, -0,5 -> 0, -1,5 -> -1. Le même degré écrit et la même couleur sur les trois écrans.
constexpr int arrondi_dix(int dixiemes) noexcept {
    const int n = dixiemes + 5;
    return n >= 0 ? n / 10 : -((-n + 9) / 10);
}

// ---- ambiance du ciel ----

// Sert à choisir les couleurs du fond (thème « ciel ») et l'alerte principale. Une valeur par grande famille de temps.
enum class Ambiance : std::uint8_t { CLAIR, NUAGEUX, COUVERT, BRUME, PLUIE, NEIGE, ORAGE, NOMBRE };

constexpr Ambiance ambiance_pour(meteo::Icone icone) noexcept {
    switch (icone) {
    case meteo::Icone::Soleil:
    case meteo::Icone::Lune:
    case meteo::Icone::PeuNuageuxJour:
    case meteo::Icone::PeuNuageuxNuit:
        return Ambiance::CLAIR;
    case meteo::Icone::NuageuxJour:
    case meteo::Icone::NuageuxNuit:
        return Ambiance::NUAGEUX;
    case meteo::Icone::Couvert:
    case meteo::Icone::Inconnue:
        return Ambiance::COUVERT;
    case meteo::Icone::Brouillard:
        return Ambiance::BRUME;
    case meteo::Icone::Bruine:
    case meteo::Icone::PluieVerglacante:
    case meteo::Icone::Pluie:
    case meteo::Icone::PluieForte:
    case meteo::Icone::Averses:
    case meteo::Icone::AversesViolentes:
        return Ambiance::PLUIE;
    case meteo::Icone::Neige:
    case meteo::Icone::NeigeForte:
    case meteo::Icone::GrainsDeNeige:
    case meteo::Icone::AversesDeNeige:
        return Ambiance::NEIGE;
    case meteo::Icone::Orage:
    case meteo::Icone::OrageGrele:
        return Ambiance::ORAGE;
    case meteo::Icone::Nombre:
        break;
    }
    return Ambiance::COUVERT;
}

constexpr Ambiance ambiance_pour_code(int code_wmo, bool jour) noexcept {
    return ambiance_pour(meteo::decrire(code_wmo, jour).icone);
}

// ---- ciel stable ----

// Changer d'ambiance repeint TOUT l'écran (le fond du ciel et le verre des cartes). Le code du temps est relu à chaque relevé
// (toutes les 15 min) et oscille souvent entre deux familles voisines (peu nuageux / nuageux, couvert / bruine) : le ciel ne
// change donc que quand DEUX relevés successifs le confirment. Le premier relevé connu s'applique tout de suite ; sans météo,
// le ciel est neutre (COUVERT) comme avant. Coût : un vrai changement de temps arrive au ciel un relevé plus tard (15 min).
struct CielStable {
    Ambiance affichee = Ambiance::COUVERT;
    bool depuis_un_releve = false; // l'ambiance affichée vient d'un relevé connu
    Ambiance candidate = Ambiance::COUVERT;
    std::int64_t releve_candidate_s = 0; // `instant_s` du relevé où la candidate est apparue
    bool a_candidate = false;
};

// `connue` et `instant_s` : ceux de la vue météo (`instant_s` change à chaque relevé neuf) ; `observee` : l'ambiance du dernier
// relevé. Rend l'ambiance à afficher.
constexpr Ambiance stabiliser_ciel(CielStable &s, bool connue, Ambiance observee, std::int64_t instant_s) noexcept {
    if (!connue) {
        s = CielStable{};
        return s.affichee;
    }
    if (!s.depuis_un_releve) {
        s.affichee = observee;
        s.depuis_un_releve = true;
        s.a_candidate = false;
    } else if (observee == s.affichee) {
        s.a_candidate = false;
    } else if (!s.a_candidate || observee != s.candidate) {
        s.candidate = observee;
        s.releve_candidate_s = instant_s;
        s.a_candidate = true;
    } else if (instant_s != s.releve_candidate_s) {
        s.affichee = observee; // confirmée par un second relevé
        s.a_candidate = false;
    }
    return s.affichee;
}

// ---- catégories ----

enum class CategorieUv : std::uint8_t { INCONNU, FAIBLE, MODERE, ELEVE, TRES_ELEVE, EXTREME };

// Échelle de l'OMS : 0-2 faible, 3-5 modéré, 6-7 élevé, 8-10 très élevé, 11 et plus extrême. `uv_dix` en dixièmes d'indice.
constexpr CategorieUv categorie_uv(int uv_dix) noexcept {
    if (!connu(uv_dix) || uv_dix < 0)
        return CategorieUv::INCONNU;
    if (uv_dix < 30)
        return CategorieUv::FAIBLE;
    if (uv_dix < 60)
        return CategorieUv::MODERE;
    if (uv_dix < 80)
        return CategorieUv::ELEVE;
    if (uv_dix < 110)
        return CategorieUv::TRES_ELEVE;
    return CategorieUv::EXTREME;
}

// Degré de l'échelle de Beaufort (0 à 12) d'une vitesse en km/h, bornes basses 1, 6, 12, 20, 29, 39, 50, 62, 75, 89, 103, 118.
constexpr int beaufort(int vitesse_dix_kmh) noexcept {
    constexpr int BORNES[] = {10, 60, 120, 200, 290, 390, 500, 620, 750, 890, 1030, 1180}; // dixièmes de km/h
    if (!connu(vitesse_dix_kmh) || vitesse_dix_kmh < 0)
        return INCONNU;
    int degre = 0;
    for (int b : BORNES) {
        if (vitesse_dix_kmh >= b)
            ++degre;
    }
    return degre;
}

enum class TendancePression : std::uint8_t { INCONNUE, BAISSE, STABLE, HAUSSE };

// Variation sur 3 heures, en dixièmes d'hectopascal : au moins 1,0 hPa = tendance (la météo parle de « rapide » à 1,6 hPa).
constexpr TendancePression tendance_pression(int variation_dix_hpa_3h) noexcept {
    if (!connu(variation_dix_hpa_3h))
        return TendancePression::INCONNUE;
    if (variation_dix_hpa_3h >= 10)
        return TendancePression::HAUSSE;
    if (variation_dix_hpa_3h <= -10)
        return TendancePression::BAISSE;
    return TendancePression::STABLE;
}

// Direction du vent (d'où il vient, degrés) -> secteur de 45 degrés : 0 nord, 1 nord-est, 2 est, 3 sud-est, 4 sud, 5 sud-ouest,
// 6 ouest, 7 nord-ouest ; -1 si inconnue. Le secteur sert à une phrase, la flèche est dessinée avec l'angle exact.
constexpr int secteur_vent(int degres) noexcept {
    if (degres < 0 || degres > 360)
        return INCONNU;
    return ((degres * 2 + 45) / 90) % 8;
}

// La force du vent, UNE échelle partout où elle a une couleur (choix d'Axel du 20/12/2026, « variante C », ADR-0050) : les forces 4 à 9
// de Beaufort. Le palier : 0 sous 20 km/h, puis 1 à 6 ; un vent inconnu : 0. La vitesse EXACTE décide, au dixième, comme la
// carte de Vigie (`windStep`) : 28,6 km/h s'écrit « 29 » et reste au premier palier. Une rafale se lit sur la même échelle, avec sa propre
// valeur. Les teintes : `couleur_vent` (visuel_themes.hpp) pour un chiffre ou une flèche, `ciel_frises::teinte_vent` pour la bande.
inline constexpr int NB_PALIERS_VENT = 6;
inline constexpr int PALIERS_VENT_KMH[NB_PALIERS_VENT] = {20, 29, 39, 50, 62, 75};
constexpr int palier_vent(int vitesse_dix_kmh) noexcept {
    if (!connu(vitesse_dix_kmh)) {
        return 0;
    }
    int palier = 0;
    while (palier < NB_PALIERS_VENT && vitesse_dix_kmh >= PALIERS_VENT_KMH[palier] * 10) {
        ++palier;
    }
    return palier;
}

// Angle vers lequel la flèche pointe : le vent souffle VERS le côté opposé à celui d'où il vient.
constexpr int angle_fleche_vent(int degres_d_ou_il_vient) noexcept {
    return degres_d_ou_il_vient < 0 ? INCONNU : (degres_d_ou_il_vient + 180) % 360;
}

// ---- alertes visuelles ----

enum class Alerte : std::uint8_t { AUCUNE, GEL, CHALEUR, VENT_FORT, PLUIE_FORTE, ORAGE };

struct EntreesAlerte {
    int min_dix = INCONNU_DIX;           // minimum du jour
    int max_dix = INCONNU_DIX;           // maximum du jour
    int code_wmo = INCONNU;              // code de l'instant ou du jour
    int proba_pluie_pct = INCONNU;       // probabilité de pluie
    int pluie_jour_dix_mm = INCONNU_DIX; // cumul de pluie du jour (dixièmes de mm)
    int rafales_dix_kmh = INCONNU_DIX;   // rafales maximales
};

inline constexpr int SEUIL_GEL_DIX = 0;          // minimum à 0 °C ou moins
inline constexpr int SEUIL_CHALEUR_DIX = 320;    // maximum à 32 °C ou plus
inline constexpr int SEUIL_RAFALES_DIX = 600;    // rafales à 60 km/h ou plus (tempête : Beaufort 8 à partir de 62)
inline constexpr int SEUIL_PLUIE_JOUR_DIX = 200; // 20 mm dans la journée

// Une seule alerte, la plus grave : orage, pluie forte, vent fort, forte chaleur, gel. Rien d'inventé : une donnée inconnue
// ne déclenche rien.
constexpr Alerte alerte_principale(const EntreesAlerte &e) noexcept {
    const bool orage = e.code_wmo == 95 || e.code_wmo == 96 || e.code_wmo == 97 || e.code_wmo == 99;
    if (orage)
        return Alerte::ORAGE;
    const bool pluie_forte =
        e.code_wmo == 65 || e.code_wmo == 67 || e.code_wmo == 82 || e.code_wmo == 86 ||
        (connu(e.pluie_jour_dix_mm) && e.pluie_jour_dix_mm >= SEUIL_PLUIE_JOUR_DIX && e.proba_pluie_pct >= 60);
    if (pluie_forte)
        return Alerte::PLUIE_FORTE;
    if (connu(e.rafales_dix_kmh) && e.rafales_dix_kmh >= SEUIL_RAFALES_DIX)
        return Alerte::VENT_FORT;
    if (connu(e.max_dix) && e.max_dix >= SEUIL_CHALEUR_DIX)
        return Alerte::CHALEUR;
    if (connu(e.min_dix) && e.min_dix <= SEUIL_GEL_DIX)
        return Alerte::GEL;
    return Alerte::AUCUNE;
}

// ---- pluie dans N minutes ----

enum class PluieProche : std::uint8_t { INCONNUE, AUCUNE, EN_COURS, BIENTOT };

// `minutes` : minutes avant la prochaine pluie (contrat de la demande à meteo-appareil : 0 il pleut, -1 rien dans les 2 h,
// -2 donnée absente pour ce lieu). Toute autre valeur négative est traitée comme inconnue.
constexpr PluieProche pluie_proche(int minutes) noexcept {
    if (minutes == 0)
        return PluieProche::EN_COURS;
    if (minutes > 0)
        return PluieProche::BIENTOT;
    if (minutes == -1)
        return PluieProche::AUCUNE;
    return PluieProche::INCONNUE;
}

// ---- échelles ----

// Échelle de température commune aux sept jours : chaque barre min-max est placée sur la même règle, sinon deux jours ne se
// comparent pas. Au moins `ETENDUE_MIN_DIX` de large (une semaine à 12-13 °C partout ne doit pas donner des barres pleines),
// aux dizaines de degrés entiers pour que les repères ne bougent pas à chaque mise à jour.
struct Echelle {
    int mini_dix;
    int maxi_dix;
};

inline constexpr int ETENDUE_MIN_DIX = 100; // 10 °C

constexpr Echelle echelle_semaine(const int *mins_dix, const int *maxs_dix, std::size_t n) noexcept {
    int bas = INCONNU_DIX;
    int haut = INCONNU_DIX;
    for (std::size_t i = 0; i < n; ++i) {
        if (connu(mins_dix[i]) && (!connu(bas) || mins_dix[i] < bas))
            bas = mins_dix[i];
        if (connu(maxs_dix[i]) && (!connu(haut) || maxs_dix[i] > haut))
            haut = maxs_dix[i];
    }
    if (!connu(bas) && !connu(haut))
        return {0, ETENDUE_MIN_DIX};
    if (!connu(bas))
        bas = haut;
    if (!connu(haut))
        haut = bas;
    // arrondi vers l'extérieur au degré entier
    int b = (bas >= 0 ? bas / 10 : -((-bas + 9) / 10)) * 10;
    int h = (haut >= 0 ? (haut + 9) / 10 : -((-haut) / 10)) * 10;
    if (h - b < ETENDUE_MIN_DIX) {
        const int manque = ETENDUE_MIN_DIX - (h - b);
        b -= manque / 2;
        h += manque - manque / 2;
    }
    return {b, h};
}

// Position (0 à `largeur`) d'une valeur sur l'échelle, bornée.
constexpr int position_sur_echelle(int valeur_dix, const Echelle &e, int largeur) noexcept {
    if (!connu(valeur_dix) || e.maxi_dix <= e.mini_dix)
        return 0;
    const long long v = static_cast<long long>(borner(valeur_dix, e.mini_dix, e.maxi_dix) - e.mini_dix) * largeur;
    return static_cast<int>(v / (e.maxi_dix - e.mini_dix));
}

// Hauteur d'une barre de pluie : `pct` (0 à 100) de `hauteur_max`, au moins 2 pixels dès que `pct` > 0 (une pluie à 5 % doit
// se voir), 0 si inconnu.
constexpr int hauteur_barre_pct(int pct, int hauteur_max) noexcept {
    if (pct <= 0)
        return 0;
    const int h = borner(pct, 0, 100) * hauteur_max / 100;
    return h < 2 ? 2 : h;
}

// ---- couleur d'une température ----

struct Rgb {
    std::uint8_t r, g, b;
};

constexpr Rgb melanger(Rgb a, Rgb b, int pour_mille) noexcept {
    const int t = borner(pour_mille, 0, 1000);
    const auto mix = [t](int x, int y) { return static_cast<std::uint8_t>((x * (1000 - t) + y * t + 500) / 1000); };
    return {mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b)};
}

constexpr std::uint32_t en_hex(Rgb c) noexcept {
    return (static_cast<std::uint32_t>(c.r) << 16) | (static_cast<std::uint32_t>(c.g) << 8) | c.b;
}

constexpr Rgb depuis_hex(std::uint32_t h) noexcept {
    return {static_cast<std::uint8_t>(h >> 16), static_cast<std::uint8_t>(h >> 8), static_cast<std::uint8_t>(h)};
}

// Le gel (20/12/2026, la carte Vigie de Home Assistant, vigie-api#401, `TEMP_SCALE` et `tempColour`) : ses couleurs à lui, de 0 °C à
// -30 °C, d'autant plus profondes qu'il fait froid (lavande, violet, puis magenta), et une cassure à 0 °C. Une valeur ÉCRITE « 0° »
// ou en dessous est du gel ; une valeur écrite « 1° » ne l'est pas. Une couleur par degré entier, celle que la carte écrit (sa table,
// déjà rendue lisible à 4,5:1 sur ses fonds) : `GEL_SOMBRE` pour les thèmes sombres, `GEL_CLAIR` pour le thème clair. Indice 0 :
// -30 °C ; indice 30 : 0 °C ; plus froid que -30 : la couleur de -30.
inline constexpr int GEL_DEGRES = 31;
inline constexpr std::uint32_t GEL_SOMBRE[GEL_DEGRES] = {
    0xFF6FB8, 0xFB6FBE, 0xF76EC4, 0xF36EC9, 0xEF6DCF, 0xEC6DD5, 0xE86DDB, 0xE46CE1, 0xE06CE6, 0xDC6BEC, 0xDA72F3,
    0xD574F4, 0xD075F6, 0xCC77F6, 0xC779F7, 0xC27BF9, 0xBD7CFA, 0xB87EFB, 0xB380FC, 0xAE81FE, 0xAA83FF, 0xAC88FF,
    0xAB88FF, 0xAD8FFF, 0xB095FF, 0xB39BFF, 0xBAA4FF, 0xC0ACFF, 0xC7B5FF, 0xCDBDFF, 0xD4C6FF};
// Le thème Ciel pose ses cartes de verre sur un ciel parfois clair (le jour) : la table sombre y descend à 3,8:1. Mêmes repères que
// la carte (-30 °C FF6FB8, -20 D86BF2, -10 A57CFF, -5 B39BFF, 0 D4C6FF), chaque degré éclairci vers le blanc par pas de 5 % jusqu'à
// 4,5:1 sur chaque carte de ses 28 ciels (la règle `readableOn` de la carte, sur les fonds de Méridien ; test_visuel_themes.cpp).
inline constexpr std::uint32_t GEL_CIEL[GEL_DEGRES] = {
    0xFF7DBF, 0xFB7DC5, 0xF87DCA, 0xF584D1, 0xF183D6, 0xEF83DB, 0xEB83E0, 0xE882E6, 0xE582EA, 0xE389F0, 0xE089F5,
    0xDC8AF5, 0xD88BF7, 0xD48DF8, 0xD08EF9, 0xCC90FA, 0xC791FB, 0xC392FC, 0xBF94FD, 0xBB95FE, 0xB796FF, 0xB595FF,
    0xB89AFF, 0xB59AFF, 0xB49AFF, 0xB39BFF, 0xBAA4FF, 0xC0ACFF, 0xC7B5FF, 0xCDBDFF, 0xD4C6FF};
inline constexpr std::uint32_t GEL_CLAIR[GEL_DEGRES] = {
    0xB5176F, 0xB31775, 0xB0187A, 0xAE1880, 0xAB1885, 0xA9198B, 0xA71990, 0xA41996, 0xA2199B, 0x9F1AA1, 0x9D1AA6,
    0x991BA8, 0x941CAA, 0x901DAB, 0x8B1EAD, 0x871FAF, 0x8220B1, 0x7E21B3, 0x7922B4, 0x7523B6, 0x7024B8, 0x6D27BB,
    0x6A2ABE, 0x682CC2, 0x652FC5, 0x6232C8, 0x6438CA, 0x663ECC, 0x6943CD, 0x6B49CF, 0x6D4FD1};

// Au-dessus de 0 °C, une couleur par degré elle aussi, de 1 à 35 °C ; plus chaud : celle de 35. La gamme choisie par Axel le
// 27/12/2026, la même sur la carte Vigie de Home Assistant, le site et l'appli : bleu, blanc à 14 °C, vert de 18 à 20, jaune
// jusqu'à 24, puis rouge à 35. Les repères sont dans test/host/donnees/temperature-scale.json, copie de docs/temperature-scale.json
// de vigie-api ; test/host/controle_temperature.py refuse une table qui s'en écarte.
inline constexpr int CHAUD_DEGRES = 35;
struct Rampe {
    std::uint32_t teinte[CHAUD_DEGRES]; // indice 0 : 1 °C ; indice 34 : 35 °C
    const std::uint32_t *gel = GEL_SOMBRE;
};

// Les thèmes sombres : la gamme telle quelle. Le thème Ciel : les bleus et les rouges éclaircis vers le blanc jusqu'à 4,5:1 sur ses
// 28 ciels et sous l'horizon des frises (test_visuel_ciel72.cpp), comme GEL_CIEL. Le thème clair : les teintes foncées de la même famille.
inline constexpr Rampe RAMPE_SOMBRE = {{0x2F6BFF, 0x3A6FFF, 0x4573FF, 0x4F77FF, 0x5A7BFF, 0x6C8AFF, 0x7F98FF,
                                        0x91A7FF, 0xA3B6FF, 0xB6C4FF, 0xC8D3FF, 0xDAE2FF, 0xEDF0FF, 0xFFFFFF,
                                        0xC7F7D6, 0x8FF0AD, 0x57E883, 0x1FE05A, 0x1FE05A, 0x1FE05A, 0x8FE32D,
                                        0xFFE600, 0xFFE600, 0xFFE600, 0xFFD100, 0xFFBC00, 0xFFA700, 0xFF9200,
                                        0xFF7D00, 0xFF6900, 0xFF5400, 0xFF3F00, 0xFF2A00, 0xFF1500, 0xFF0000},
                                       GEL_SOMBRE};
inline constexpr Rampe RAMPE_CIEL = {{0x789FFF, 0x7FA1FF, 0x7D9DFF, 0x84A0FF, 0x839CFF, 0x829CFF, 0x859DFF,
                                      0x91A7FF, 0xA3B6FF, 0xB6C4FF, 0xC8D3FF, 0xDAE2FF, 0xEDF0FF, 0xFFFFFF,
                                      0xC7F7D6, 0x8FF0AD, 0x57E883, 0x1FE05A, 0x1FE05A, 0x1FE05A, 0x8FE32D,
                                      0xFFE600, 0xFFE600, 0xFFE600, 0xFFD100, 0xFFBC00, 0xFFA700, 0xFF9200,
                                      0xFF7D00, 0xFF781A, 0xFF7633, 0xFF794D, 0xFF7559, 0xFF7366, 0xFF7373},
                                     GEL_CIEL};
inline constexpr Rampe RAMPE_CLAIR = {{0x0068B4, 0x0768AC, 0x0E66A5, 0x176AA5, 0x1F699E, 0x276895, 0x2F678E,
                                       0x396A8C, 0x416984, 0x49687B, 0x526673, 0x5A656A, 0x626362, 0x6A6259,
                                       0x52684E, 0x3B6E44, 0x237439, 0x0A742C, 0x0A742C, 0x0A742C, 0x437017,
                                       0x7A6500, 0x7A6500, 0x7A6500, 0x805F04, 0x865808, 0x8D520C, 0x934B10,
                                       0x994514, 0x9F3E19, 0xA5381D, 0xAB3121, 0xB22B25, 0xB82429, 0xBE1E2D},
                                      GEL_CLAIR};

// Une rampe des thèmes sombres ? Ses teintes sont claires : un trait posé sur le ciel a besoin d'un liseré sombre.
constexpr bool rampe_de_theme_sombre(const Rampe &r) noexcept { return r.gel != GEL_CLAIR; }

// Une température telle qu'elle est écrite : au degré (`au_dixieme` faux, « -3° », arrondi_dix) ou au dixième (« 0,4° », et la
// courbe : entre deux degrés, le mélange de leurs couleurs). Écrite « 0° » ou en dessous : la couleur du gel de son degré ;
// au-dessus, la rampe, jamais sous 1 °C (« 0,4° » a la couleur de 1 °C, comme sur la carte : la cassure du gel se voit).
constexpr std::uint32_t couleur_temperature(int temperature_dix, const Rampe &r, bool au_dixieme = false) noexcept {
    constexpr int NEUTRE = 13; // 14 °C : la teinte sans couleur de la rampe
    if (!connu(temperature_dix))
        return r.teinte[NEUTRE];
    const int degre = arrondi_dix(temperature_dix);
    if (au_dixieme ? temperature_dix <= 0 : degre <= 0)
        return r.gel[borner(degre, -(GEL_DEGRES - 1), 0) + GEL_DEGRES - 1];
    if (!au_dixieme)
        return r.teinte[borner(degre, 1, CHAUD_DEGRES) - 1];
    const int t = borner(temperature_dix, 10, CHAUD_DEGRES * 10);
    const int bas = t / 10;
    if (t % 10 == 0)
        return r.teinte[bas - 1];
    return en_hex(melanger(depuis_hex(r.teinte[bas - 1]), depuis_hex(r.teinte[bas]), (t % 10) * 100));
}

// La ligne du gel d'une frise (la carte : `crosses0`) : parmi les températures connues (dixièmes), au moins une sous 0 °C et une
// au-dessus ; une courbe qui touche 0 sans le franchir n'en a pas.
constexpr bool traverse_zero(const int *temperatures_dix, int n) noexcept {
    bool dessous = false;
    bool dessus = false;
    for (int i = 0; i < n; ++i) {
        if (!connu(temperatures_dix[i]))
            continue;
        dessous = dessous || temperatures_dix[i] < 0;
        dessus = dessus || temperatures_dix[i] > 0;
    }
    return dessous && dessus;
}

// ---- heure locale d'un instant de prévision ----

constexpr std::int64_t plancher_div(std::int64_t a, std::int64_t b) noexcept {
    return (a >= 0 ? a / b : -((-a + b - 1) / b));
}

// Heure (0 à 23) d'un instant UTC pour un décalage local en secondes (Open-Meteo : utc_offset_seconds).
constexpr int heure_locale(std::int64_t epoch_s, int decalage_s) noexcept {
    const std::int64_t local = epoch_s + decalage_s;
    const std::int64_t jours = plancher_div(local, 86400);
    return static_cast<int>((local - jours * 86400) / 3600);
}

// Jour de la semaine (0 dimanche ... 6 samedi) d'un instant UTC pour un décalage local ; le 1er janvier 1970 était un jeudi.
constexpr int jour_semaine_locale(std::int64_t epoch_s, int decalage_s) noexcept {
    const std::int64_t jours = plancher_div(epoch_s + decalage_s, 86400);
    return static_cast<int>(((jours % 7) + 4 + 7) % 7);
}

// ---- formats ----

// Température entière avec le vrai signe moins (U+2212, présent dans Roboto Bold) : « 12 », « −3 ». Écrit un zéro final ;
// rend le nombre d'octets écrits (sans le zéro), 0 si le tampon est trop petit ou la valeur inconnue.
constexpr std::size_t formater_entier_signe(int valeur, char *sortie, std::size_t capacite) noexcept {
    if (sortie == nullptr || capacite < 2)
        return 0;
    char chiffres[12] = {};
    int nb = 0;
    unsigned int v =
        valeur < 0 ? static_cast<unsigned int>(-static_cast<long long>(valeur)) : static_cast<unsigned int>(valeur);
    do {
        chiffres[nb++] = static_cast<char>('0' + v % 10);
        v /= 10;
    } while (v > 0 && nb < 11);
    std::size_t n = 0;
    const std::size_t besoin = static_cast<std::size_t>(nb) + (valeur < 0 ? 3 : 0) + 1;
    if (besoin > capacite) {
        sortie[0] = '\0';
        return 0;
    }
    if (valeur < 0) { // U+2212 = E2 88 92
        sortie[n++] = static_cast<char>(0xE2);
        sortie[n++] = static_cast<char>(0x88);
        sortie[n++] = static_cast<char>(0x92);
    }
    while (nb > 0)
        sortie[n++] = chiffres[--nb];
    sortie[n] = '\0';
    return n;
}

// Température en dixièmes -> « 12 », « −3 » (arrondie) ; rend 0 si inconnue.
constexpr std::size_t formater_temperature(int temperature_dix, char *sortie, std::size_t capacite) noexcept {
    if (!connu(temperature_dix)) {
        if (sortie != nullptr && capacite > 0)
            sortie[0] = '\0';
        return 0;
    }
    return formater_entier_signe(arrondi_dix(temperature_dix), sortie, capacite);
}

} // namespace ecran::visuel
