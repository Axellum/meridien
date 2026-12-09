// Ressources d'interface partagées par toutes les pages (LVGL pur, aucun include ESP-IDF : compilé aussi par le banc de rendu PC).
//
// Les polices TrueType : UNE instance TinyTTF par (fichier, taille en pixels) pour tout l'appareil. Avant, chaque page créait les siennes
// (l'accueil, Détails, Mer, Réglages, Alertes, l'écran de démarrage) : une même taille existait jusqu'à trois fois, chacune avec son cache
// de glyphes à remplir à froid. Désormais un « 36 px » rastérisé par l'accueil sert tel quel à Détails et aux réglages. Mêmes octets TTF,
// même taille, même crénage : les glyphes sont identiques au pixel.
//
// Une police n'est jamais détruite (TinyTTF se libère mal et les pages se rouvrent) : la table ne fait que grandir, d'au plus une entrée
// par taille réellement utilisée. À n'appeler que dans la tâche LVGL (verrou d'affichage pris), comme tout le reste de l'interface.
#pragma once

#include <cstddef>
#include <cstdint>

#include "lvgl.h"

namespace ecran::ressources {

// Glyphes gardés en cache par police (métriques et images A8). Mesuré au banc (scène « ouvertures », docs/mesures/ouverture-des-pages.md) :
// accueil, Détails, Mer, Réglages et Alertes, sept langues, trois tailles d'écran : une police partagée en sert au plus 72 ; 128 laisse de
// la marge sans qu'un glyphe chassé ne soit rastérisé à nouveau à chaque image. Même valeur que CONFIG_LV_TINY_TTF_CACHE_GLYPH_CNT : rien
// ne change pour une page seule, et la PSRAM des images de glyphes baisse (une taille n'est plus rastérisée deux fois).
inline constexpr std::size_t kGlyphesEnCache = 128;

// La police `ttf` (octets TrueType embarqués, gardés par l'appelant pour toute la vie du programme) à `px` pixels. Nulle si TinyTTF ne
// peut pas la créer (mémoire) ou si `px` < 1 ; un appel suivant réessaie.
lv_font_t *police(const std::uint8_t *ttf, std::size_t ttf_taille, int32_t px);

// Inventaire, pour la mesure (banc, diagnostic) : nombre de polices créées et la n-ième (ordre de création).
struct PoliceCreee {
    const std::uint8_t *ttf = nullptr;
    int32_t px = 0;
    lv_font_t *f = nullptr;
};
int nombre_polices();
PoliceCreee police_n(int n);

// Les images des glyphes de TinyTTF vont en PSRAM (lv_malloc : la PSRAM d'abord, main/lvgl_memoire.cpp), sinon la RAM interne, la seule
// qui manque, les paie (mesure du 07/11/2026 : ui_reglages_ouvrir.cpp). Le gestionnaire est GLOBAL (toutes les polices de l'appareil) ;
// l'appeler plusieurs fois ne fait rien de plus. La page « 14 jours » s'en sert ; Détails, Réglages et « 72 heures » en ont encore chacune
// une copie.
void glyphes_en_psram();

} // namespace ecran::ressources
