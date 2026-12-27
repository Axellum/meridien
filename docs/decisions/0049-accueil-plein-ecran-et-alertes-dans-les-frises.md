# ADR-0049 — Accueil B plein écran (Variante A) : sans colonne de gauche, soleil et pluie rehaussés, vigilances officielles dans les frises

> **English summary.** On 2026-12-21 Axel asked to remove the left column of home screen B (wind/pressure/humidity/cloud tiles and the
> separate sun/moon card), enlarge the "Now" card to hold the time and temperature prominently with only a short next-rain note, raise the
> sun and rain for far-distance legibility, drop UV on the home screen, keep local derived alerts graphical only, and draw official Vigie
> warnings directly inside the friezes. He chose **Variante A** from a 4-variant interactive board (1024 × 600). In short:
> - **Full-width layout** (`accueil_b.hpp`): on the 7B (1024 × 600, 1000 × 576 usable), hours take 296 px ("Now" 254 px + **7 hours**
>   of ~106.5 px; 8 hours on the Tab5), followed by a 20 px central bar (city pin/name, optional state pills, rain legend), then **6 days**
>   on 252 px. Portrait stacks Now (190 px), hours (296 px), central bar (22 px), and 5 days. The old `carte`, `tuiles`, `bloc_tuiles`,
>   and `soleil` rects stay in `Disposition` as empty rects.
> - **"Now" card** (`main/ui_principal_b.cpp`): full-height sky backdrop with the current hour's clouds and under-cloud signs
>   (`signes_du_ciel_heures`), top-right active warning badge above the clouds, then below the clouds and signs the 50 px clock, short
>   date, 58 px temperature + condition + feels-like, discrete next-rain annotation (in progress, within the hour, or first rainy hour
>   within 24 h via `frises::prochaine_pluie_24h`; empty when dry), 52 px 5-min radar bars (34 px in portrait), wind band at the foot.
>   No UV, no W/m². The hourly temperature curve starts at the right edge of the card so it never crosses the clock or temperature.
> - **Higher sun and rain** (`main/ui_frises.h`): hours `soleil_h = 112`, `barre = 80`, temperature text `22 px` with halo; days
>   `soleil_h = 84`, `barre = 70`, `t_haut = 108` (landscape) / `114` (portrait) and rain/snow drops raised to `52..72` so they stay clear
>   of the daily temperature labels.
> - **Official Vigie alerts in the friezes** (`vigie_bandeau.hpp`, `main/ui_frises.cpp`): `vigie::composer_frises` keeps non-finished
>   alerts (including upcoming ones); ribbons (6 units), compact triangle + phenomenon badges, and Orange/Red case frames are drawn on
>   the exact `[debut_s, fin_s)` window (and the active alert badge appears on the "Now" card in both landscape and portrait).
>   Short-clicking an alert ribbon/badge opens the alerts page.
> Status: **accepted** (chosen by Axel on the interactive board; **111 suites / 2,421 host tests / 0 failures** under ASan/UBSan,
> **43/43 mutations** detected on `test_accueil_b` + `test_accueil_bande_pluie`, PC LVGL renders inspected with 0 text overflow;
> **flashed and validated on screen on the Waveshare 7B**, `7c0996f`, 2026-12-21: 0 restarts, 0 panics, Vigie HTTP 200).

- **Statut** : **acceptée**, écrite le 21/12/2026 d'après la demande d'Axel et son choix « A » sur la planche interactive des quatre variantes (`1024 × 600`), validée à l'écran sur la Waveshare 7B le 21/12/2026.
- **Remplace / amende** : l'[ADR-0032](0032-accueil-b-la-colonne-de-gauche.md) (colonne de gauche retirée, pastilles déplacées dans la barre centrale) et l'[ADR-0042](0042-frises-en-cases.md) (dimensions des cases et hauteurs du soleil/pluie).
- **Vu sur** : tests du noyau sur le PC en ASan/UBSan (**111 suites, 2 421 tests, 0 échec** ; mutations `test_accueil_b` + `test_accueil_bande_pluie` : **43/43 détectées, 0 problème**), rendus PC LVGL (`1024 × 600` et `600 × 1024`, `0` débordement de texte), et **Waveshare 7B (`7c0996f`, le 21/12/2026)** : validée à l'écran par Axel, 0 redémarrage, 0 panique, seule ligne `E (` connue (`0 mac type is incorrect`), Vigie `/v1/point` et alertes HTTP 200, interne libre après requête météo 287 531 o (plus grand bloc 225 280 o, min 270 200 o), PSRAM 18 690 268 o après tampons alertes.

## Contexte

Sur la Waveshare 7B (`1024 × 600`), la colonne de gauche de l'accueil B (`300 px` + marge) laissait `688 px` aux frises, où le soleil d'hiver (`62 px` heures / `36 px` jours) et la pluie (`28 px` / `30 px`) restaient bas et peu visibles de loin. Axel a demandé le 21/12/2026 :

1. retirer la partie gauche (petites tuiles vent, pression, humidité, nuages, et carte soleil séparée) ;
2. utiliser la case « Maintenant » agrandie pour l'heure et la température en grand, avec une petite annotation de la prochaine pluie seulement ;
3. ne pas afficher les UV sur l'accueil ;
4. faire monter le soleil et la pluie beaucoup plus haut ;
5. laisser les alertes locales déduites en graphique uniquement, et incorporer graphiquement les **vigilances officielles Vigie** directement dans les frises.

## Décision

1. **Mise en page plein écran** (`components/core/include/ecran/accueil_b.hpp`) :
   - Paysage (`1024 × 600`, marge 12 → utile `1000 × 576`) : case « Maintenant » de `254` unités + `7` colonnes d'heures (~106,5 unités chacune ; `8` au Tab5 `1280 × 720`) sur `296` unités de haut ; écart de `4`, barre centrale de `20` unités (ville, pastilles d'état éventuelles, légende pluie), écart de `4` ; `6` jours pleine largeur sur `252` unités de haut.
   - Portrait (`600 × 1024`, `720 × 1280`) : « Maintenant » en haut (`190` unités), heures (`296` unités), barre centrale (`22` unités), `5` jours.
   - Les champs `carte`, `tuiles`, `bloc_tuiles` et `soleil` de `Disposition` restent présents mais vides pour compatibilité des symboles.
2. **Case « Maintenant »** (`main/ui_principal_b.cpp`) :
   - Ciel de l'heure en cours sur toute la hauteur de la case (sans en-tête séparé), **avec ses signes sous le nuage** (gouttes, bruine, flocons, grêle, éclair, brouillard via `fu::signes_du_ciel_heures`) alignés sur les heures suivantes en paysage (et nuages/signes compactés en haut en portrait).
   - Badge compact d'alerte officielle tout en haut à droite au-dessus des nuages (paysage et portrait) si une vigilance couvre l'heure en cours.
   - Sous les nuages et les signes : heure en grand (`50 px`, `base_h = 125` en paysage / `100` en portrait), date courte, température actuelle en grand (`58 px`, colorée), libellé météo et ressenti (`ressenti %s`, valeur colorée), et annotation discrète de prochaine pluie (`Il pleut · fin …`, `Pluie dans … min`, ou première heure pluvieuse dans les 24 h via `frises::prochaine_pluie_24h` : `Pluie vers …` / `Neige vers …` ; rien par temps sec).
   - Barres radar 5 min montées à `52` unités (`34` en portrait) sur l'horizon doré ; bande de vent en pied.
   - Ni UV ni W/m². La courbe horaire démarre au bord droit de la case (`col.x + col.w - 6`) en paysage pour ne jamais barrer les gros chiffres.
3. **Soleil et pluie rehaussés** (`main/ui_frises.h`, `main/ui_frises.cpp`) :
   - Heures : `soleil_h = 112`, `barre = 80`, températures en `22 px` avec halo, signes sous le nuage de `62` à `86` unités.
   - Jours : `soleil_h = 84`, `barre = 70`, `t_haut = 108` (`114` en portrait), signes sous le nuage de `52` à `72` unités (éclairs `50..70`) pour rester dégagés au-dessus des températures maximales (ajustement après inspection visuelle des PNG LVGL de Lorient, Strasbourg et Biarritz).
   - Case « Maintenant » : halo fin (`1 px`) sur les petits textes (date, libellé, ressenti, prochaine pluie) et badge compact d'alerte officielle affiché en paysage comme en portrait pour l'alerte la plus grave qui chevauche l'heure en cours.
4. **Vigilances officielles Vigie dans les frises** (`components/core/include/ecran/vigie_bandeau.hpp`, `main/ui_frises.cpp`) :
   - `vigie::composer_frises` conserve toutes les alertes non terminées (en cours **et à venir**) avec leur phénomène et leur fenêtre `[debut_s, fin_s)`, triées de la plus grave à la moins grave.
   - Dans chaque frise : ruban continu de `6` unités en haut du ciel, badge compact (`⚠` dessiné + mot du phénomène), et cadre coloré (`2` unités) sur les cases touchées par une vigilance Orange ou Rouge.
   - Un appui court sur la zone de ruban/badge ouvre la page des alertes.
5. **Barre centrale** (`dessiner_legende`) : icône épingle + nom de ville à gauche, pastilles d'état compactes (`normale`, `périmées`, `Exemple`, `Auto en pause`) au centre, légende pluie (`0,1 · 1 · 4 · 16 · 32+ mm/h`) à droite.

## Révision v2 (lisibilité et alertes multi-phénomènes, 21/12/2026)

Après validation de la Variante A sur la Waveshare 7B (`7c0996f`), une passe de lisibilité et d'alertes multi-phénomènes a été ajoutée (`75d7954`, `179c2be`, `782a605`) :

- **Épuration et précision** : suppression des micro-écritures (mm sur heures et jours, degrés d'arc `21°`/`28°`, légende pluie `12 px`), retrait du libellé météo et du « ressenti » sur la case « Maintenant », température courante affichée au dixième (`58 px`, colorée selon la rampe), prochaine pluie agrandie (`18 px`), ville en `15 px`.
- **Case « Maintenant » alignée sur l'heure entière** `[HH:00, HH+1:00)` : grisé renforcé sur le passé (`opa_passe = 148` dans `ciel_frises::Supplement` + voile additionnel), barre verticale blanche avançant avec la minute (point d'accent sur l'horizon), vague de pluie lisse remplaçant les bâtonnets rectangulaires.
- **Frises** : courbes de température colorées segment par segment selon la rampe, températures horaires répétées masquées (`24 px` avec halo), rafales colorées sur la bande de vent (`≥ 60` jaune, `≥ 80` orange).
- **Icônes de phénomène et multi-alertes** : ajout de 5 pièces `INFO` (`eclair_info`, `montagne`, `vagues`, `flamme`, `brume_info` ; `58` pièces / `184` images dans `icones_meteo.bin`), correspondance exhaustive `visuel::piece_pour_phenomene`, propagation de `Phenomene` dans `vigie::Bandeau`, rubans empilés jusqu'à **3 pistes sans chevauchement** (`vigie::pistes_alertes`) et badges icônes côte à côte sur « Maintenant », les heures et les jours (`vigie::alertes_actives_sur`), avec zones tactiles élargies.
- **Vu sur** : `2 424` tests du noyau ASan/UBSan (`0` échec), rendus PC LVGL `1024 × 600` et `600 × 1024` (`0` débordement, `0` `ICONE_ABSENTE`), et **Waveshare 7B (`782a605`, 21/12/2026)** : `0` redémarrage, `0` panique, `0` `ICONE_ABSENTE`, Vigie `/v1/point` `66 967 o` en `699 ms`, alertes Vigie `3 660 o` JSON en `620 ms` (2 alertes jaunes reçues : `Pluie-inondation` et `Orages`), interne libre `287 571 o` (plus grand bloc `225 280 o`, min `274 300 o`), PSRAM `18 595 712 o` après tampons alertes (`+0 o` sur la requête) ; écran non vu par moi (en attente du retour d'Axel).

## Alerte sans fin communiquée (27/12/2026)

Des sources n'écrivent pas la fin d'une alerte (Vigicrues : ni début ni fin). L'accueil la dessinait jusqu'au bout des deux frises : son ruban couvrait toutes les heures et tous les jours, encadrés en orange ou en rouge. Choix fait sur rendu : elle se dessine **30 heures** à partir du plus tardif entre l'heure en cours et son début, tant que la source la donne (`vigie::borner_sans_fin`). Une alerte à venir ne disparaît donc pas avant de commencer, et la limite ne recule pas quand elle commence. C'est une limite de dessin, jamais une heure annoncée : la page des alertes écrit toujours « Fin : Non communiquée ». Une fin connue ne change pas, même au-delà de 30 heures.

**Vu sur** : rendus PC `1024 × 600` et `720 × 1280` seulement ; non testé sur carte.

## Ce qui n'est pas retiré ni vérifié

- Les fonctions de dessin de l'ancienne colonne gauche dans `main/ui_principal_b.cpp` (`dessiner_lieu`, `dessiner_horloge_b`, `dessiner_maintenant_b`, `dessiner_tuiles`, `dessiner_soleil`) ne sont plus appelées par les zones mais restent compilées jusqu'à validation physique sur dalle.
- **Non vérifié sur le Tab5** : essai physique sur Tab5 `1280 × 720` non effectué (validée sur Waveshare 7B `1024 × 600`).
- Traductions `Pluie vers %s` / `Neige vers %s` (de, nl, es, it, tr) non relues par des locuteurs natifs.

## Ce qui rouvrirait la décision

Un essai sur la 7B qui montrerait un conflit visuel entre les arcs d'été et les températures, une cuisson trop lente sur l'ESP32-P4, ou un retour d'Axel demandant une variante différente (ex. rail dédié ou cadran sans courbe).
