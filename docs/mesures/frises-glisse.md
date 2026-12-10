# Le glissé des frises de l'accueil B : ce que coûte un mouvement sur la 7B

> **Summary (EN)** — The serial command `frises` (`main/mesure_frises.cpp`) times forced repaints of each frieze of home screen B on the
> board. Three runs on the 7B on 10/12/2026. Every repaint lands on a whole number of panel frames of 16.5 ms, because direct mode waits
> for the end of the scan. The frieze at rest costs 1 frame (hours) and 3 frames (days). **The drag as built (ADR-0035, point 7), timed on
> its real path with a simulated finger, costs 3 frames per move for the hours (20 frames per second) and 6 for the days (about 10 frames
> per second).** Recognising the drag and releasing it cost 4 frames (hours) and 7 (days). **Moving an opaque layer that hides the frieze
> costs 1 frame for both friezes (60 frames per second).** Drawing the layer itself was not measured. The "layer" lines of the first run
> redrew the frieze beneath the layer (in LVGL 9.5 an `lv_image` never declares itself covering), so they gave no layer price. Re-baking
> the whole background takes 154 ms. **The owner then chose the layer (ADR-0035, point 7).** The command now also times the
> preparation of each band (each slice and the whole band), reads the free PSRAM and internal memory before and after, and times the
> drag with the layer next to the redraw. **Third run, with the layer (`5c5d237`, 7B, 10/12/2026): a move costs 1 frame for the hours
> in both modes (60 frames per second), 2 frames for the days in mode B (30, the live temperature scale adds one) and 1 in mode A,
> against 3 and 6 for the redraw.** Recognising the drag costs as much as a move. The frieze coming back under the layer 40 ms after the
> release costs what the redrawn release cost (4 and 7 frames). Both bands take 2.43 MB of PSRAM and no internal memory; preparing them
> takes 0.28 s (hours) and 0.15 s (days) in mode B, in slices that hold the LVGL task up to 40 and 76 ms. The owner then tried the drag
> by finger on the same 7B in mode B and validated it.

## La commande

`frises` sur la console série, l'accueil B affiché. Chaque mode repeint le rectangle d'une frise 24 fois par `lv_refr_now` et chronomètre
chaque passage : le rendu, la copie des zones vers l'autre tampon d'image et, sur la 7B, l'attente de la fin du balayage. C'est le temps
qu'un mouvement coûterait vraiment. Résultats : lignes « FRISES … » du journal (min, médiane, 90ᵉ centile, max, en µs).

| Ligne | Ce qui est repeint |
| --- | --- |
| `ecran un_pixel` | un pixel : le coût fixe d'un passage |
| `redessin_cuit` | la frise telle qu'elle est au repos (formes cuites dans l'image du fond) |
| `redessin_formes_directes` | la frise, plus toutes les formes de son rectangle dessinées en direct (dont le verre de la carte) |
| `redessin_formes_directes_voile_recuit` | (jours) la même chose, le voile entre les courbes recuit à chaque dessin |
| `calque_rgb565_opaque`, `calque_argb8888_fondu` | une image deux fois plus large que la frise, déplacée de 9 px par passage ; **la frise est repeinte dessous** (voir la lecture) |
| `toutes cuisson_des_formes` | toutes les formes recuites dans l'image du fond (4 fois, sans repeint) |
| `glisse_debut`, `glisse_mouvement`, `glisse_lever` | (second passage) le vrai chemin du glissé, par un doigt simulé : voir plus bas |
| `calque_rgb565_couvrant` | (second passage) l'image opaque déclarée couvrante : seul le calque est repeint, la frise cachée ne l'est pas |
| `mode_glisse avant=…` | (depuis le calque) le mode de l'échelle avant la mesure (`A` ou `B`), remis à la fin |
| `memoire sans_bandes`, `memoire avec_bandes`, `memoire avec_bandes_a` | (depuis le calque) PSRAM et mémoire interne libres (et le plus grand bloc interne) : les deux bandes rendues, refaites en B, puis refaites en A |
| `bande_preparation_b`, `bande_tranche_b` ; `_a` | (depuis le calque) la bande de la frise préparée tranche par tranche, en B puis en A : le total, puis chaque tranche (le plus long qu'un passage de la minuterie tient l'écran) |
| `calque_b_glisse_debut`, `_mouvement`, `_lever`, `_rendu` | (depuis le calque) le vrai glissé au calque, mode B : la bande posée, chaque mouvement (la bande déplacée, l'échelle redessinée par-dessus), le lâcher (l'alignement), puis le retour de la frise immobile sous le calque ; `calque=4/4` dit que les quatre glissés ont bien pris le calque |
| `calque_a_glisse_*` | (depuis le calque) le même glissé, mode A : la bande seule déplacée (l'échelle est dedans) |
| `glisse_*` | (depuis le calque) le même glissé, calque interdit : la frise redessinée à chaque mouvement, le repli |

Les commandes `glisse_a` et `glisse_b` basculent l'échelle du calque à chaud (ligne `GLISSE mode=A …` ou `GLISSE mode=B …`) : pour
essayer les deux au doigt sur le même firmware. Au démarrage, B.

## Premier passage, le 10/12/2026

**Vu sur** : Waveshare ESP32-P4 7B (l'exemplaire de l'auteur, MAC non écrite ici), dalle EK79007 1024 × 600, firmware de la PR #69 au
commit `feeb663` (version lue sur l'appareil `jalon-1a-tab5-st7121-546-gfeeb6`), flashé à la demande de l'auteur par la session de
coordination ; commande tapée 90 s après le démarrage, accueil B affiché, données de Vigie chargées ; journal du 10/12/2026 à 07 h 37.
Lignes brutes recopiées telles quelles :

```text
FRISES ecran un_pixel min_us=8498 mediane_us=16549 p90_us=16550 max_us=16550 n=24
FRISES heures rect x=490 y=16 w=518 h=192
FRISES heures redessin_cuit min_us=15518 mediane_us=16543 p90_us=16544 max_us=16545 n=24
FRISES heures redessin_formes_directes min_us=49148 mediane_us=49668 p90_us=49669 max_us=49669 n=24
FRISES heures calque_rgb565_opaque min_us=33034 mediane_us=33047 p90_us=33050 max_us=33051 n=24
FRISES heures calque_argb8888_fondu min_us=33033 mediane_us=33040 p90_us=33042 max_us=49598 n=24
FRISES jours rect x=324 y=220 w=688 h=368
FRISES jours redessin_cuit min_us=49545 mediane_us=49662 p90_us=49664 max_us=49665 n=24
FRISES jours redessin_formes_directes min_us=82426 mediane_us=82786 p90_us=82788 max_us=82789 n=24
FRISES jours redessin_formes_directes_voile_recuit min_us=81967 mediane_us=82787 p90_us=82788 max_us=82789 n=24
FRISES jours calque_rgb565_opaque min_us=66157 mediane_us=66164 p90_us=66167 max_us=66168 n=24
FRISES jours calque_argb8888_fondu min_us=82721 mediane_us=82727 p90_us=82728 max_us=99282 n=24
FRISES toutes cuisson_des_formes min_us=152942 mediane_us=153850 p90_us=154063 max_us=154063 n=4
FRISES fin (13573 ms)
```

Médianes, en images de la dalle (une image = 16,5 ms) et en images par seconde si chaque mouvement coûtait autant :

| Mode | Heures (518 × 192) | Jours (688 × 368) |
| --- | --- | --- |
| un pixel (coût fixe) | 16,5 ms : 1 image | |
| la frise au repos (`redessin_cuit`) | 16,5 ms : 1 image (60 i/s) | 49,7 ms : 3 images (20 i/s) |
| toutes les formes de la frise en direct (`redessin_formes_directes`) | 49,7 ms : 3 images (20 i/s) | 82,8 ms : 5 images (12 i/s) |
| avec le voile recuit à chaque dessin | | 82,8 ms : 5 images (12 i/s) |
| image RGB565, frise repeinte dessous | 33,0 ms : 2 images | 66,2 ms : 4 images |
| image ARGB8888, frise repeinte dessous | 33,0 ms : 2 images | 82,7 ms : 5 images |
| toutes les formes recuites (sans repeint) | 153,9 ms | |

Piles relevées après la mesure (commande `piles`, 170 s après le démarrage) : tâche LVGL au plus bas 3 000 o libres sur 8 192 ; tâche
main 3 556 o libres au démarrage ; données 7 444 o libres sur 12 288 ; console série 2 552 o. Aucun plantage ; les mêmes avertissements
au démarrage qu'avec `ed884ec`.

### Lecture

1. **Les temps tombent sur des images entières de la dalle** (16,5 ms, 60,4 Hz) : en mode direct, sur la 7B, chaque repeint attend la fin
   du balayage. Un travail de T ms coûte le nombre entier d'images au-dessus : « 1 image » veut dire moins de 16,5 ms de travail, « 3
   images » entre 33 et 49,6 ms. Le minimum du pixel seul (8,5 ms) est un départ au milieu d'un balayage.
2. **La frise au repos est le plancher de tout redessin** : 1 image pour les heures, 3 pour les jours (texte, icônes, courbes et voile de
   sept colonnes, sur 688 × 368).
3. **Le glissé tel qu'il est fait n'a pas été mesuré directement.** `redessin_formes_directes` dessine en direct toutes les formes du
   rectangle de la frise, dont le verre de la carte, que le glissé garde cuit. Ce passage en faisait une borne haute : au plus 3 images pour les
   heures, 5 pour les jours. **Le second passage l'a démentie pour les jours** : le vrai glissé en coûte 6. Il refait aussi la géométrie
   et les formes de la frise à chaque mouvement, et il dessine deux colonnes voisines de plus.
4. **Les deux lignes « calque » ne mesurent pas un calque.** Dans LVGL 9.5, une `lv_image` ne se déclare jamais couvrante : le test de
   couverture de `lv_obj` échoue sur son fond transparent (`lv_obj.c`, `bg_opa`), et celui de l'image ne fait que l'affaiblir
   (`lv_image.c`, `draw_image`). LVGL a donc repeint toute la frise sous l'image, puis l'image : la frise au repos plus une image, d'où
   une image de plus que `redessin_cuit` dans les deux frises. Le prix d'un vrai calque (la frise cachée dessous) n'est pas dans ce
   passage : en conclure que « le calque ne gagne rien » serait faux.
5. **Recuire toute l'image du fond à chaque mouvement est exclu** : 154 ms de cuisson, avant même de repeindre (≈ 10 images).

## Second passage, le 10/12/2026

La commande mesure aussi deux choses :

- `glisse_debut`, `glisse_mouvement`, `glisse_lever` : le vrai chemin du glissé. Un doigt simulé passe par `glisse_poser`,
  `glisse_bouger` et `glisse_lever` : c'est le toucher, sans l'anneau ni l'ouverture d'une page. Quatre glissés au milieu de la frise,
  chacun en trois temps :
  - le geste reconnu : la carte recuite sans la frise, puis le premier dessin ;
  - trois mouvements de 9 px vers la gauche, puis trois pour revenir ;
  - le lâcher : l'alignement, puis la carte recuite avec la frise.

  Chaque temps compte le geste (la géométrie et les formes de la frise) **et** le repeint. La ligne `glisse decalage avant=… apres=…`
  vérifie que la frise revient où elle était : chaque glissé revient à son point de départ, et le lâcher l'aligne.
- `calque_rgb565_couvrant` : la même image RGB565 opaque, déclarée couvrante (`LV_EVENT_COVER_CHECK`). Seul le calque est repeint, comme
  pour un vrai calque. Ce qui n'y est pas : le dessin de la bande entière dans le calque.

**Vu sur** : la même Waveshare 7B (MAC non écrite ici), firmware de la PR #69 au commit `7d4912e` (qui contient `54c5832` ; version lue
sur l'appareil `jalon-1a-tab5-st7121-548-g7d491`), flashé à la demande de l'auteur par la session de coordination ; commande tapée 90 s
après le démarrage, accueil B affiché, données de Vigie chargées ; journal du 10/12/2026 à 08 h 21. Lignes brutes recopiées telles
quelles :

```text
FRISES ecran un_pixel min_us=11788 mediane_us=16549 p90_us=16550 max_us=16550 n=24
FRISES heures rect x=490 y=16 w=518 h=192
FRISES heures redessin_cuit min_us=15782 mediane_us=16539 p90_us=16540 max_us=16540 n=24
FRISES heures glisse_debut min_us=65990 mediane_us=66247 p90_us=66247 max_us=66247 n=4
FRISES heures glisse_mouvement min_us=49682 mediane_us=49686 p90_us=49688 max_us=49688 n=24
FRISES heures glisse_lever min_us=66252 mediane_us=66252 p90_us=66253 max_us=66253 n=4
FRISES heures glisse decalage avant=0 apres=0
FRISES heures redessin_formes_directes min_us=46409 mediane_us=49664 p90_us=49665 max_us=49666 n=24
FRISES heures calque_rgb565_opaque min_us=33032 mediane_us=33039 p90_us=33040 max_us=33041 n=24
FRISES heures calque_argb8888_fondu min_us=33031 mediane_us=33038 p90_us=33040 max_us=49594 n=24
FRISES heures calque_rgb565_couvrant min_us=16470 mediane_us=16484 p90_us=16487 max_us=16488 n=24
FRISES jours rect x=324 y=220 w=688 h=368
FRISES jours redessin_cuit min_us=49541 mediane_us=49659 p90_us=49660 max_us=49660 n=24
FRISES jours glisse_debut min_us=115581 mediane_us=115932 p90_us=115932 max_us=115932 n=4
FRISES jours glisse_mouvement min_us=99372 mediane_us=99374 p90_us=99375 max_us=99376 n=24
FRISES jours glisse_lever min_us=115935 mediane_us=115936 p90_us=115936 max_us=115936 n=4
FRISES jours glisse decalage avant=0 apres=0
FRISES jours redessin_formes_directes min_us=79637 mediane_us=82784 p90_us=82785 max_us=82786 n=24
FRISES jours redessin_formes_directes_voile_recuit min_us=82139 mediane_us=82784 p90_us=82787 max_us=99344 n=24
FRISES jours calque_rgb565_opaque min_us=66142 mediane_us=66160 p90_us=66164 max_us=66164 n=24
FRISES jours calque_argb8888_fondu min_us=82709 mediane_us=82725 p90_us=82726 max_us=99272 n=24
FRISES jours calque_rgb565_couvrant min_us=16468 mediane_us=16474 p90_us=16476 max_us=33025 n=24
FRISES toutes cuisson_des_formes min_us=154041 mediane_us=154359 p90_us=154388 max_us=154388 n=4
FRISES fin (19639 ms)
```

Médianes, en images de la dalle (16,5 ms). Les lignes reprises du premier passage donnent les mêmes images :

| Mode | Heures (518 × 192) | Jours (688 × 368) |
| --- | --- | --- |
| la frise au repos (`redessin_cuit`) | 16,5 ms : 1 image (60 i/s) | 49,7 ms : 3 images (20 i/s) |
| **le glissé, chaque mouvement** (`glisse_mouvement`) | **49,7 ms : 3 images (20 i/s)** | **99,4 ms : 6 images (≈ 10 i/s)** |
| le glissé reconnu (`glisse_debut`) | 66,2 ms : 4 images | 115,9 ms : 7 images |
| le lâcher (`glisse_lever`) | 66,3 ms : 4 images | 115,9 ms : 7 images |
| **un calque qui cache la frise, déplacé** (`calque_rgb565_couvrant`) | **16,5 ms : 1 image (60 i/s)** | **16,5 ms : 1 image (60 i/s)**, une fois 33,0 ms |
| image RGB565, frise repeinte dessous | 33,0 ms : 2 images | 66,2 ms : 4 images |
| toutes les formes recuites (sans repeint) | 154,4 ms | |

Aucun avertissement « la frise ne suit pas le doigt ». Piles : tâche LVGL 3 072 o libres avant la mesure, **2 744 o au plus bas juste
après « FRISES fin »** (sur 8 192, soit 5 448 o utilisés ; la garde statique compte 5 520 o au pire sur ce chemin, réserve non comprise) ;
tâche main 3 556 o libres au démarrage ; données 7 444 o libres sur 12 288 ; console série 2 496 o. Aucun plantage, les mêmes
avertissements au démarrage qu'avec `ed884ec`.

### Lecture

1. **Le glissé tel qu'il est fait coûte 3 images par mouvement pour les heures (20 i/s) et 6 pour les jours (≈ 10 i/s).** Pour les jours,
   c'est deux fois le prix de la frise au repos : la géométrie et les formes refaites, les formes dessinées en direct, deux colonnes de
   plus.
2. **Reconnaître le glissé et le lâcher coûtent chacun 4 images (heures) et 7 (jours)**, une fois par geste : la carte de la frise recuite
   (sans elle, puis avec elle), puis le repeint.
3. **Déplacer un calque qui cache la frise coûte 1 image pour les deux frises (60 i/s).** C'est le prix du mouvement seul. Le dessin de
   la bande dans le calque n'est pas mesuré.
4. **La frise revient où elle était** (`avant=0 apres=0` pour les deux) : chaque glissé simulé revient à son point de départ, et le
   lâcher l'aligne sur la colonne 0.
5. **La garde statique de la pile tient sur la carte** : 5 448 o utilisés au plus bas, sous les 5 520 o qu'elle compte au pire pour la
   commande `frises`. Le glissé au doigt passe par des chemins moins profonds (2 608 et 2 816 o au pire).

## Le calque choisi

Axel a choisi le calque le 10/12/2026 à 10 h 38 (« Oui, au calque » ; ADR-0035, point 7). Les deux bandes sont gardées prêtes : la
minuterie les prépare par tranches de la largeur de la frise, quand personne ne touche. Pendant le glissé, la bande est déplacée et
l'échelle (courbes, points, températures, voile) est redessinée par-dessus (mode B, au démarrage) : un mouvement coûtera donc plus que
le calque d'essai `calque_rgb565_couvrant` (1 image), et moins que le redessin (3 et 6 images). En mode A (`glisse_a`), l'échelle est
dans la bande (une seule pour toute la bande) : rien n'est redessiné, le mouvement devrait coûter le prix du calque d'essai. Le
troisième passage de `frises` (plus bas) l'a mesuré sur la 7B : 1 image par mouvement pour les heures en A et en B, 2 pour les jours en
B, 1 en A.

Ce qui est vu au banc du PC (rendus du 10/12/2026, 1024x600 et 1280x720, `vigie_point`, vraies réponses de Vigie de Lorient et de
Fort-de-France) : tout le banc (1 926 rendus) est au pixel de `main` ; les variantes lâchées du glissé sont au pixel du glissé
redessiné ; sous le doigt (`lorient-heures-en-cours`, `lorient-jours-en-cours`), le calque diffère du redessin d'un niveau de couleur au
plus dans le ciel de la bande (la phase du tramage), sauf 6 pixels du coin haut droit de la carte des heures en 1024x600 (le coin fixe du
verre, que la frise redessinée recouvrait). Le mode A (`BANC_GLISSE_A=1`) ne diffère de B que sous le doigt (la courbe à l'échelle de
toute la bande) ; en A comme en B, des tranches de 173 px (`BANC_PAS_TRANCHE=173`) donnent le même pixel que celles du mode.

Mémoire des bandes en RGB565, calculée par `accueil_b::disposer` et `glisse::bord`, avec la colonne « maintenant » de 128 unités
(amendement du 10/12/2026 de l'ADR-0032 : la frise des heures de la 7B fait 549 px pour 11 heures) :

| Écran | Heures (72) | Heures (39) | Jours (14) | Les deux (72 h et 14 j) |
| --- | --- | --- | --- | --- |
| 7B, 1024 × 600 | 3 593 × 192 px : 1 379 712 o | 747 264 o | 1 376 × 368 px : 1 012 736 o | 2 392 448 o (2,4 Mo) |
| Tab5, 1280 × 720 | 4 647 × 231 px : 2 146 914 o | 1 162 854 o | 1 754 × 442 px : 1 550 536 o | 3 697 450 o (3,7 Mo) |
| Tab5, 720 × 1280 | 4 725 × 231 px : 2 182 950 o | 1 182 258 o | 1 384 × 491 px : 1 359 088 o | 3 542 038 o (3,5 Mo) |

Avant cette colonne (frise de 518 px pour 10 heures sur la 7B), les heures de 72 h faisaient 3 730 × 192 px (1 432 320 o) sur la 7B,
4 405 × 231 px (2 035 110 o) et 4 563 × 231 px (2 108 106 o) sur le Tab5 ; les mesures de cette page qui citent une frise de 518 px
ont été faites sur celle-là.

## Troisième passage : le calque, le 10/12/2026

**Vu sur** : la même Waveshare 7B (MAC non écrite ici), firmware de la PR #69 au commit `5c5d237` (version lue sur l'appareil
`jalon-1a-tab5-st7121-555-g5c5d2`), flashé à la demande de l'auteur (« oui flashe la 7b ») par la session de coordination ; commande
tapée 90 s après le démarrage (12 h 42), accueil B affiché, données de Vigie chargées, mode B au démarrage et remis en B par la commande
à la fin. Lignes brutes recopiées telles quelles :

```text
FRISES ecran un_pixel min_us=5586 mediane_us=16549 p90_us=16550 max_us=16550 n=24
FRISES mode_glisse avant=B
FRISES memoire sans_bandes psram_libre=26425800 interne_libre=288183 interne_plus_grand_bloc=225280
FRISES heures bande_preparation_b total_us=276208 tranches=7
FRISES heures bande_tranche_b min_us=38846 mediane_us=39616 p90_us=39978 max_us=39978 n=7
FRISES jours bande_preparation_b total_us=148992 tranches=2
FRISES jours bande_tranche_b min_us=72713 mediane_us=76277 p90_us=76277 max_us=76277 n=2
FRISES memoire avec_bandes psram_libre=23999956 interne_libre=288183 interne_plus_grand_bloc=225280
FRISES heures rect x=490 y=16 w=518 h=192
FRISES heures redessin_cuit min_us=16531 mediane_us=16541 p90_us=16542 max_us=32530 n=24
FRISES heures calque_b_glisse_debut min_us=16092 mediane_us=16556 p90_us=16556 max_us=16556 n=4
FRISES heures calque_b_glisse_mouvement min_us=16559 mediane_us=16562 p90_us=16562 max_us=16563 n=24
FRISES heures calque_b_glisse_lever min_us=16561 mediane_us=16562 p90_us=16562 max_us=16562 n=4
FRISES heures calque_b_glisse_rendu min_us=66251 mediane_us=66252 p90_us=66252 max_us=66252 n=4
FRISES heures calque_b_glisse decalage avant=0 apres=0 calque=4/4
FRISES heures glisse_debut min_us=62388 mediane_us=62405 p90_us=62405 max_us=62405 n=4
FRISES heures glisse_mouvement min_us=49682 mediane_us=49686 p90_us=49688 max_us=49688 n=24
FRISES heures glisse_lever min_us=66253 mediane_us=66254 p90_us=66254 max_us=66254 n=4
FRISES heures glisse decalage avant=0 apres=0 calque=0/4
FRISES heures redessin_formes_directes min_us=49660 mediane_us=49666 p90_us=49666 max_us=59344 n=24
FRISES heures calque_rgb565_opaque min_us=33019 mediane_us=33028 p90_us=33030 max_us=33031 n=24
FRISES heures calque_argb8888_fondu min_us=33016 mediane_us=33023 p90_us=33025 max_us=49584 n=24
FRISES heures calque_rgb565_couvrant min_us=16362 mediane_us=16473 p90_us=16475 max_us=16476 n=24
FRISES jours rect x=324 y=220 w=688 h=368
FRISES jours redessin_cuit min_us=49544 mediane_us=49662 p90_us=49664 max_us=49665 n=24
FRISES jours calque_b_glisse_debut min_us=33117 mediane_us=33120 p90_us=82407 max_us=82407 n=4
FRISES jours calque_b_glisse_mouvement min_us=33122 mediane_us=33124 p90_us=33125 max_us=49686 n=24
FRISES jours calque_b_glisse_lever min_us=33121 mediane_us=33122 p90_us=33122 max_us=33122 n=4
FRISES jours calque_b_glisse_rendu min_us=115937 mediane_us=115938 p90_us=115939 max_us=115939 n=4
FRISES jours calque_b_glisse decalage avant=0 apres=0 calque=4/4
FRISES jours glisse_debut min_us=105237 mediane_us=112599 p90_us=121116 max_us=121116 n=4
FRISES jours glisse_mouvement min_us=99353 mediane_us=99374 p90_us=99375 max_us=99377 n=24
FRISES jours glisse_lever min_us=115938 mediane_us=115939 p90_us=115941 max_us=115941 n=4
FRISES jours glisse decalage avant=0 apres=0 calque=0/4
FRISES jours redessin_formes_directes min_us=82778 mediane_us=82784 p90_us=82786 max_us=85735 n=24
FRISES jours redessin_formes_directes_voile_recuit min_us=82263 mediane_us=82785 p90_us=82785 max_us=82785 n=24
FRISES jours calque_rgb565_opaque min_us=66128 mediane_us=66147 p90_us=66149 max_us=66149 n=24
FRISES jours calque_argb8888_fondu min_us=82694 mediane_us=82710 p90_us=82712 max_us=99267 n=24
FRISES jours calque_rgb565_couvrant min_us=16444 mediane_us=16460 p90_us=16461 max_us=33010 n=24
FRISES heures bande_preparation_a total_us=308220 tranches=14
FRISES heures bande_tranche_a min_us=20833 mediane_us=22016 p90_us=22569 max_us=22857 n=14
FRISES jours bande_preparation_a total_us=211093 tranches=4
FRISES jours bande_tranche_a min_us=49925 mediane_us=55428 p90_us=55587 max_us=55587 n=4
FRISES memoire avec_bandes_a psram_libre=23850144 interne_libre=288183 interne_plus_grand_bloc=225280
FRISES heures calque_a_glisse_debut min_us=16554 mediane_us=16555 p90_us=56853 max_us=56853 n=4
FRISES heures calque_a_glisse_mouvement min_us=16545 mediane_us=16561 p90_us=16562 max_us=16564 n=24
FRISES heures calque_a_glisse_lever min_us=4044 mediane_us=4050 p90_us=4066 max_us=4066 n=4
FRISES heures calque_a_glisse_rendu min_us=62188 mediane_us=62206 p90_us=62207 max_us=62207 n=4
FRISES heures calque_a_glisse decalage avant=0 apres=0 calque=4/4
FRISES jours calque_a_glisse_debut min_us=16555 mediane_us=16556 p90_us=62629 max_us=62629 n=4
FRISES jours calque_a_glisse_mouvement min_us=16560 mediane_us=16561 p90_us=16562 max_us=33121 n=24
FRISES jours calque_a_glisse_lever min_us=10610 mediane_us=10631 p90_us=10661 max_us=10661 n=4
FRISES jours calque_a_glisse_rendu min_us=105275 mediane_us=105314 p90_us=105327 max_us=105327 n=4
FRISES jours calque_a_glisse decalage avant=0 apres=0 calque=4/4
FRISES toutes cuisson_des_formes min_us=151813 mediane_us=151979 p90_us=152094 max_us=152094 n=4
FRISES fin (24766 ms)
```

Médianes, en images de la dalle (16,5 ms). « Au plus » : le plus long des passages, quand il sort de la médiane.

| Heures (518 × 192) | Calque B | Calque A | Redessin (le repli) |
| --- | --- | --- | --- |
| **chaque mouvement** (`_mouvement`) | **16,6 ms : 1 image (60 i/s)** | **16,6 ms : 1 image (60 i/s)** | 49,7 ms : 3 images (20 i/s) |
| le glissé reconnu (`_debut`) | 16,6 ms : 1 image | 16,6 ms : 1 image, au plus 56,9 ms | 62,4 ms : ≈ 4 images |
| le lâcher (`_lever`) | 16,6 ms : 1 image | 4,1 ms : rien à repeindre | 66,3 ms : 4 images |
| la frise qui revient sous le calque (`_rendu`) | 66,3 ms : 4 images | 62,2 ms | |

| Jours (688 × 368) | Calque B | Calque A | Redessin (le repli) |
| --- | --- | --- | --- |
| **chaque mouvement** (`_mouvement`) | **33,1 ms : 2 images (30 i/s)**, au plus 49,7 ms | **16,6 ms : 1 image (60 i/s)**, au plus 33,1 ms | 99,4 ms : 6 images (≈ 10 i/s) |
| le glissé reconnu (`_debut`) | 33,1 ms : 2 images, au plus 82,4 ms | 16,6 ms : 1 image, au plus 62,6 ms | 112,6 ms : ≈ 7 images |
| le lâcher (`_lever`) | 33,1 ms : 2 images | 10,6 ms : rien à repeindre | 115,9 ms : 7 images |
| la frise qui revient sous le calque (`_rendu`) | 115,9 ms : 7 images | 105,3 ms | |

Les lignes reprises des passages d'avant donnent les mêmes images (`redessin_cuit`, `redessin_formes_directes`, les calques d'essai) ;
le calque d'essai couvrant coûte toujours 1 image pour les deux frises.

| La bande préparée | Tranches | Chaque tranche (médiane, au plus) | Toutes, à la suite |
| --- | --- | --- | --- |
| heures, B (tranches de 518 px) | 7 | 39,6 ms, 40,0 ms | 276 ms |
| jours, B (688 px) | 2 | 76,3 ms | 149 ms |
| heures, A (259 px) | 14 | 22,0 ms, 22,9 ms | 308 ms |
| jours, A (344 px) | 4 | 55,4 ms, 55,6 ms | 211 ms |

| Mémoire libre | PSRAM | Interne | Plus grand bloc interne |
| --- | --- | --- | --- |
| sans les bandes | 26 425 800 o | 288 183 o | 225 280 o |
| avec les deux bandes (B) | 23 999 956 o | 288 183 o | 225 280 o |
| avec les deux bandes refaites en A | 23 850 144 o | 288 183 o | 225 280 o |

Aucun avertissement « la frise ne suit pas le doigt » ; `calque=4/4` partout au calque, `calque=0/4` au redessin. Piles : tâche LVGL
2 844 o libres au démarrage, **2 712 o au plus bas** (sur 8 192, soit 5 480 o utilisés), atteint 34 s après le démarrage, avant la
mesure, et rien de plus bas ensuite (`PILE libre_min=2712` à 240 s) ; tâche main 3 280 o libres au démarrage (3 556 avec `7d4912e`) ;
données 7 576 o libres sur 12 288 ; console série 2 552 o. Aucun plantage, les mêmes avertissements au démarrage qu'avec `ed884ec`.

### Lecture

1. **Au calque, un mouvement coûte 1 image pour les heures (60 i/s), en A comme en B. Pour les jours, 2 images en B (30 i/s) et 1 en A
   (60 i/s).** Le redessin en coûte 3 et 6 (20 et ≈ 10 i/s). Le calque seul coûte 1 image pour les deux frises : en B, l'échelle des
   jours dessinée en direct (deux courbes, leurs points, les températures, le voile) ajoute une image ; celle des heures (une courbe et
   ses températures) tient dans la même.
2. **Reconnaître le glissé coûte autant qu'un mouvement** (la bande est posée, rien n'est recuit), contre 4 et 7 images au redessin. Un
   glissé reconnu sur quatre coûte plus (56,9 à 82,4 ms), sauf en B pour les heures : non expliqué.
3. **Le lâcher** : en B, l'échelle redessinée (1 et 2 images). En A, rien n'est repeint dans cette mesure : chaque glissé simulé revient
   à son point de départ, déjà aligné ; restent 4,1 et 10,6 ms de calcul. Un lâcher entre deux colonnes déplace la bande : sans doute 1
   image, comme un mouvement (pas mesuré).
4. **La frise qui revient sous le calque, 40 ms après le lâcher, coûte ce que coûtait le lâcher redessiné** : 4 images pour les heures,
   7 pour les jours (en A, 62 et 105 ms, le départ ne tombant pas sur une fin de balayage). Ce prix n'a pas disparu : il vient quand
   l'image alignée est déjà à l'écran. Un doigt posé pendant ce retour attend sa fin, comme après un lâcher redessiné.
5. **Les deux bandes prennent 2 425 844 o de PSRAM** (2,43 Mo, coins du verre de la carte compris), **rien dans la mémoire interne**
   (libre et plus grand bloc inchangés). À 12 h 42, la bande des heures tenait en 7 tranches de 518 px, donc au plus 3 626 px : moins
   d'heures que les 72 du tableau (8 tranches). Les 149 812 o de moins après les bandes de A ne sont pas attribués : les glissés et les
   repeints de B ont eu lieu entre les deux relevés.
6. **Préparer les bandes prend 0,28 s (heures) et 0,15 s (jours) en B, 0,31 s et 0,21 s en A, tranches à la suite.** À l'écran, la
   minuterie en passe une au plus toutes les 40 ms : la bande des heures de A (14 tranches) demande donc plus d'une demi-seconde. **Une tranche
   tient la tâche LVGL** : un doigt qui se pose pendant une tranche attend sa fin, au plus 40 ms (heures) et 76 ms (jours) en B, 23 et
   56 ms en A. Les tranches ne passent que quand personne ne touche et qu'une bande est à refaire (nouvelle réponse, heure qui passe,
   thème, langue, rotation).
7. **La pile tient** : la tâche LVGL descend au plus bas avant la mesure (5 480 o utilisés), sous les 5 776 o que la garde statique
   compte au pire (les minuteurs) ; la mesure au calque n'y ajoute rien. La tâche main a 276 o libres de moins qu'avec `7d4912e`, dans
   la garde (5 584 o au pire sur 8 192).

**Au doigt** : après ce passage, Axel a essayé le glissé sur cette 7B (`5c5d237`), en mode B, et l'a validé (« oui fusionne la 69 »,
10/12/2026). Le mode A n'a pas été essayé au doigt.

## Quatrième passage : la colonne « maintenant », le 10/12/2026

**Vu sur** : la même Waveshare 7B, firmware de la PR #71 (la pluie de l'heure dans la première heure, ADR-0032 amendé), d'abord
`1eaaded` (13 h 25), puis le même code avec `preparer_colonnes` hors ligne (13 h 35, chaîne de version inchangée), flashés sur
« Oui, flashe » d'Axel ; accueil B affiché, mode B. Commandes `piles`, `frises`, `piles`. Lignes brutes recopiées telles quelles, avec
`1eaaded` :

```text
PILE nom=taskLVGL base=0x4ffbc6d8 libre_min=1656 priorite=4
FRISES memoire sans_bandes psram_libre=26268248 interne_libre=288375 interne_plus_grand_bloc=225280
FRISES memoire avec_bandes psram_libre=23875160 interne_libre=288375 interne_plus_grand_bloc=225280
FRISES heures rect x=459 y=16 w=549 h=192
FRISES heures redessin_cuit min_us=19085 mediane_us=33101 p90_us=33103 max_us=33105 n=24
FRISES heures calque_b_glisse_debut min_us=16552 mediane_us=16554 p90_us=32584 max_us=32584 n=4
FRISES heures calque_b_glisse_mouvement min_us=16558 mediane_us=16562 p90_us=16566 max_us=33123 n=24
FRISES heures calque_b_glisse_lever min_us=16558 mediane_us=16558 p90_us=16559 max_us=16559 n=4
FRISES heures calque_b_glisse_rendu min_us=66251 mediane_us=66253 p90_us=66254 max_us=66254 n=4
PILE nom=taskLVGL base=0x4ffbc6d8 libre_min=1656 priorite=4
```

Avec le correctif :

```text
PILE nom=taskLVGL base=0x4ffbc658 libre_min=2872 priorite=4
FRISES memoire sans_bandes psram_libre=26419272 interne_libre=288331 interne_plus_grand_bloc=225280
FRISES memoire avec_bandes psram_libre=24026192 interne_libre=287947 interne_plus_grand_bloc=225280
FRISES heures redessin_cuit min_us=16540 mediane_us=33096 p90_us=33101 max_us=33102 n=24
FRISES heures calque_b_glisse_mouvement min_us=16558 mediane_us=16562 p90_us=16566 max_us=33123 n=24
PILE nom=taskLVGL base=0x4ffbc658 libre_min=2760 priorite=4
```

### Lecture

1. **Le glissé au calque coûte ce qu'il coûtait** : 1 image par mouvement pour les heures (60 i/s), 2 pour les jours ; le glissé
   reconnu, le lâcher et le retour de la frise sous le calque, aux mêmes images que le troisième passage.
2. **Le repeint de la frise des heures à l'arrêt (`redessin_cuit`) prend 2 images au lieu de 1** (médiane 33,1 ms contre 16,5 ms) :
   la frise est plus large (549 px contre 518) ; la cause exacte n'est pas cherchée. Ce repeint n'a pas lieu pendant le glissé au
   calque ; il vient quand les données ou l'heure changent.
3. **Les deux bandes prennent 2 393 088 o de PSRAM** (2 393 080 o avec le correctif), contre 2 425 844 o avec #69 : le tableau des
   tailles (plus haut) donnait 2 392 448 o.
4. **La pile de la tâche LVGL était descendue à 1 656 o libres** (contre 2 712 o avec #69), avant la mesure. La garde statique le
   voyait : `preparer_b` passait de 912 à 1 440 o, la préparation des colonnes (celles des heures, des jours et de « maintenant ») y
   étant mise en ligne, et sa trame restait prise pendant la descente dans les formes et la géométrie des frises (chaîne
   « minuteurs » : 6 208 o au pire contre 5 776 o). **Correctif** : `preparer_colonnes` n'est plus jamais mise en ligne. La garde
   statique revient à 5 776 o (marge 1 904 o) et la tâche main à 5 584 o ; sur la carte, 2 872 o libres avant la mesure et 2 760 o
   après.

## Ce que coûterait un calque pendant le glissé (calculé avant le choix)

La bande entière en RGB565, sur la 7B. Une colonne d'heures fait 51,8 px (10 dans 518 px), une colonne de jours 98,3 px (7 dans 688 px).
Depuis la colonne « maintenant » (10/12/2026) : 49,9 px (11 dans 549 px), et la bande de 72 heures 3 593 × 192 px, 1 379 712 o (1,4 Mo) ;
les ordres de grandeur ci-dessous ne changent pas.

| Bande | Taille | Mémoire |
| --- | --- | --- |
| 72 heures (Vigie) | 3 730 × 192 px | 1 432 320 o (1,4 Mo) |
| 39 heures (Fort-de-France) | 2 020 × 192 px | 775 680 o (0,8 Mo) |
| 14 jours | 1 376 × 368 px | 1 012 736 o (1,0 Mo) |

Une seule frise glisse à la fois : un tampon de 1,4 Mo en PSRAM suffit pour les deux, s'il est dessiné quand le doigt se pose. Garder
les deux bandes prêtes coûte 2,4 Mo. La PSRAM libre de la 7B avec ce firmware n'était **pas relevée** (relevée depuis : troisième passage, plus haut).

Le temps de dessiner une bande n'était pas mesuré (il l'est depuis : troisième passage, plus haut). Une estimation à partir de `glisse_mouvement`, qui dessine 12 colonnes d'heures et 9
de jours en 3 et 6 images, attente du balayage comprise : environ 0,2 à 0,3 s pour 72 heures, 0,13 à 0,16 s pour 14 jours.
