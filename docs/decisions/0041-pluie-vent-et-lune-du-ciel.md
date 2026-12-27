# ADR-0041 — La pluie, le vent et la Lune du ciel des frises, comme la carte Vigie de Home Assistant

> **English summary.** On 13/12/2026 the Vigie card for Home Assistant (`vigie-card.js`, vigie-api#273 to #279) changed how the
> drawn sky says rain, wind and the Moon. Axel validated, the same day, a board of PC renders of the same changes on this screen.
> In short:
> - **Rain** at the foot of the sky becomes a **veil** by default: a smooth, monotone curve between the middles of the rainy blocks,
>   coloured with the radar steps.
> - **Wind**: a **band coloured by its force** (8 steps) in both friezes and the "now" column, the gust after the speed when it is
>   5 km/h stronger.
> - **Raindrops** under the cloud are **graded** (4 sizes from the rain amount, radar colour) and drizzle becomes **fine dots**.
> - The **days** read Vigie's daily wind direction and gust (`daily[].wind_deg`, `gust_max`).
> - The **Moon** is drawn from Vigie's `moon.passes`: its path, the moonlight under it, its disc in its phase at the top, a point at
>   its rise and set, and its phase in the sun card.
> - Axel's later remarks on the card (vigie-api#285) apply too: the hours frieze no longer writes the sunrise, sunset, moonrise
>   and moonset times (their points stay), and the days curve of home screen B writes the high and the low of each day at their
>   hour, inside its column, instead of its peaks and dips.
> - **Two settings** keep the other drawings of the card: `pluie_ciel` (veil, ribbon, columns) and `vent_ciel` (band, pills). They are
>   available in `/api/display`, the web page and the screen's settings.
>
> The card's wind "curve" is not ported: the 7B has no 12-pixel room for it. Older Vigie answers without these fields draw as before.
> Status: **proposed**. Seen on PC renders only. Not yet flashed when written.

- **Statut** : **proposée**, écrite le 13/12/2026 :
  - d'après les changements du même jour de la carte Vigie de Home Assistant (dépôt `vigie_api`, `vigie-card.js` ; vigie-api#273, #275,
    #276, #277, #278, #279 ; #280 à #282 ne sont que des conseils, sans code) ;
  - d'après la planche de rendus validée par Axel le même jour (« Oui, valide » ; planche
    `brouillons/vigie-carte-ha/meridien/png/planche_meridien_7b.png` du dépôt 00ProjetTab, hors de ce dépôt).
- **Vu sur** : rendus du banc PC (`tools\rendre.ps1 -Scene vigie_point`, LVGL 9.5.0) le 13/12/2026, branche `claude/ciel-carte-ha` sur
  `main` `f56bd8a`, en français, 1024x600 :
  - sur les six vraies réponses de Vigie de `test/host/donnees/` (dont Biarritz, capturée le même jour : la seule qui a la Lune, le vent
    de chaque jour et le code de chaque heure) ;
  - aucun texte ne déborde (contrôle de place).
  - **Aucune carte** quand cette page est écrite.
- **Complétée** : le 27/12/2026, le plus haut et le plus bas de chaque jour deviennent une basse par nuit et une haute par jour, aux
  heures que Vigie donne (`night_low`, `day_high`, son ADR-0142) : une nuit froide à 23 h et plus froide à 3 h était écrite deux fois.
  Sans ces champs, rien ne change.
- **Complétée** : par l'[ADR-0046](0046-report-de-la-carte-du-20-decembre.md) le 20/12/2026 : en pastilles, la rafale est aussi
  orange dès 80 km/h ; la bande ne change pas.

## Contexte

L'accueil B (ADR-0039) dessine ses deux frises comme un ciel. La pluie y est des barres au pied du ciel, le vent un texte. La Lune n'y
est pas, et les jours n'ont ni direction ni rafale venues de Vigie (la direction est déduite des heures, sur 72 heures seulement).

La carte Vigie de Home Assistant fait le même ciel dans un navigateur. Le 13/12/2026, Axel lui a fait changer ces quatre choses, avec
deux réglages pour garder les autres dessins. Vigie sert déjà tous les champs nécessaires (`moon.passes`, `daily[].wind_deg`,
`daily[].gust_max`) : **aucun changement de l'API**.

## Décision

1. **La pluie au pied du ciel, en voile** (par défaut) :
   - **La forme** : sous la courbe du soleil, une aire dont la hauteur suit, au milieu de chaque bloc mouillé, l'échelle des barres
     (au moins 3 pixels), et retombe à zéro aux deux bouts d'une suite de blocs.
   - **Entre les points** : une courbe d'Hermite aux tangentes de Fritsch et Carlson. Elle ne dépasse jamais ses points.
   - **La couleur** : celle des paliers du radar (`ciel_frises::Palette::pluie_ciel`), d'un point à l'autre. Elle va de 90 % en haut de
     sa suite à 35 % sur l'horizon, avec un trait de 1,6 pixel sur son bord.
   - **Le code** : `ciel_frises::rideau_a` et `Supplement::sous_courbe`.
   - **Deux autres dessins** (réglage `pluie_ciel`) : `ruban`, une bande de 7 pixels sous l'horizon ; `colonnes`, les barres à 60 % de
     leur hauteur et 85 % d'opacité.
2. **Le vent en bande colorée par sa force**, dans la frise des heures, celle des jours et la colonne « maintenant » :
   - **La couleur** : celle du palier de sa force (0, 10, 20, 30, 40, 50, 60, 80 km/h), ou de 60 % de sa rafale quand c'est plus fort
     (`teinte_vent`). *Depuis le 23/12/2026 : les six paliers de l'[ADR-0050](0050-le-vent-sur-une-seule-echelle.md).*
   - **La rafale** se dit après la vitesse dès qu'elle la dépasse de 5 km/h (`rafale_a_dire`) : « 25–45 », et « raf. 45 » dans la
     colonne « maintenant ».
   - **Un autre dessin** (réglage `vent_ciel`) : `pastilles`, un verre neutre, la rafale en couleur quand elle est forte.
   - **Pas porté** : la « courbe » du vent de la carte. Il faudrait 12 pixels de plus sous le ciel, que la 7B n'a pas.
3. **Les gouttes graduées** sous le nuage (`sous_nuage::classer`, `pour_chaque_goutte`) :
   - **Quatre tailles** selon la pluie : moins de 1 mm/h, de 1 à 4, de 4 à 16, au-delà.
   - Le code du temps donne au moins sa propre intensité (3 au plus).
   - La couleur est le palier du radar.
   - Plus la pluie est forte, plus les gouttes sont serrées.
   - **La bruine** devient des points fins.
   - Deux créneaux de même nature mais de taille ou de couleur différentes ne font plus une seule suite (`meme_dessin`).
4. **Le vent de chaque jour** :
   - Il vient de Vigie : `daily[].wind_deg` et `daily[].gust_max`, lus tels quels sur les 14 jours.
   - Une Vigie plus ancienne garde la direction déduite des heures, et la rafale du jour reste inconnue.
5. **La Lune** (`moon.passes`, au plus `PREV_LUNE_MAX` = 18 passages) :
   - **Son trajet** : un arc un peu plus bas que celui du soleil, deux demi-paraboles autour de sa culmination (`forme_lune_pm`).
   - **Le clair de lune** : sous le trajet, des points d'argent, autant que sa part éclairée moins 95 % des nuages moyens et bas, la
     nuit seulement (`lune_vue_pm`).
   - **Son disque** au sommet, par-dessus les nappes, dans sa phase tournée vers son limbe éclairé (`part_eclairee_lune`).
   - **Son lever et son coucher** : un point clair sur l'horizon, sans l'heure (point 6).
   - **La carte du soleil** prend sa phase dans le passage de Vigie le plus proche (moins d'un jour), sinon son calcul d'avant.
   - **Une Vigie sans Lune** : rien n'est dessiné.
6. **Les remarques d'Axel sur la carte** (13/12/2026, vigie-api#285, transmises le même jour pour la planche de la 7B) :
   - **Plus d'heure de lever ni de coucher** sur la frise des heures, ni pour le soleil ni pour la Lune, pour une frise moins
     chargée : leurs points sur l'horizon restent.
   - **Les mêmes deux températures chaque jour** : la courbe des jours de l'accueil B écrit le plus haut et le plus bas de chaque jour
     à leur heure (la première qui l'atteint), chacun ramené dans la colonne de son jour (`courbe_jours::extremes_par_jour`), au lieu
     des sommets et des creux (trois un jour, aucun le lendemain). La page « 14 jours » garde ses sommets et ses creux.
   - **Pas repris** : les couvertures « M % » et « B % » (l'écran ne les écrit pas) ; la pluie de maintenant par 5 minutes (sa règle
     viendra de la session du ciel dessiné) ; la hauteur des cases (une affaire de mise en page de la carte).
7. **Deux réglages** (`/api/display`, page web, écran de réglages, NVS) :
   - `pluie_ciel` : `voile`, `ruban`, `colonnes` ;
   - `vent_ciel` : `bande`, `pastilles` ;
   - une valeur inconnue est refusée (422) ;
   - une NVS abîmée revient au défaut ;
   - ni l'un ni l'autre n'est demandé à l'installation.

## Conséquences

- L'écran dit la même chose que la carte de la maison, avec les mêmes paliers de couleur.
- **Mémoire** :
  - `Previsions` et le ciel composé gardent chacun 18 passages de 32 octets (576 octets de plus chacun) ;
  - un bloc de frise passe de 24 à 32 octets.
- **Pas touché** : la page « 72 heures » garde ses barres de pluie. La lumière dans l'arc du soleil (ADR-0040) ne change pas.
- **Les traductions** :
  - neuf textes de réglages et deux erreurs sont ajoutés aux sept langues ;
  - **l'allemand, le néerlandais, l'espagnol, l'italien et le turc sont écrits par l'IA**, sans relecture d'une personne de la langue.
- **Tests** :
  - `test_ciel_frises.cpp` : le voile, la teinte du vent ;
  - `test_visuel_ciel72.cpp` : le trajet, la phase et les passages de la Lune ;
  - `test_visuel_sous_nuage.cpp` : les gouttes ;
  - `test_courbe_jours.cpp` : le plus haut et le plus bas de chaque jour ;
  - `test_vigie_point.cpp` : la capture de Biarritz, la Lune, le vent des jours ;
  - `test_api_reglages.cpp`, `test_registre_reglages.cpp`, `test_hote_appareil.cpp` : les deux réglages.
- **Rouvrir si** :
  - la 7B gagne la place de la courbe du vent ;
  - la carte change encore ses paliers ;
  - Vigie change `moon.passes`.
