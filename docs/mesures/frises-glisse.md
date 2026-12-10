# Le glissé des frises de l'accueil B : ce que coûte un mouvement sur la 7B

> **Summary (EN)** — The serial command `frises` (`main/mesure_frises.cpp`) times forced repaints of each frieze of home screen B on the
> board. First run on the 7B, 10/12/2026, firmware `feeb663` (PR #69): every repaint lands on a whole number of panel frames of 16.5 ms
> (direct mode waits for the end of the scan). The frieze at rest costs 1 frame (hours) and 3 frames (days). The live drawing used during
> the drag (ADR-0035, point 7) was **not measured directly**: its upper bound, the frieze rect with all its shapes drawn live, costs 3 and 5
> frames (20 and 12 frames per second). The two "layer" lines of that run **redrew the frieze beneath the layer** (in LVGL 9.5 an
> `lv_image` never declares itself covering), so they say nothing about a real layer. Re-baking the whole background takes 154 ms. A second
> run (the real drag path with a simulated finger, and a layer that hides the frieze) is in the command and **waits for the owner's go to
> flash**.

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
| `glisse_debut`, `glisse_mouvement`, `glisse_lever` | (second passage) le vrai chemin du glissé, doigt simulé : voir plus bas |
| `calque_rgb565_couvrant` | (second passage) l'image opaque qui cache la frise : seul le calque est repeint |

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
| borne haute du glissé (`redessin_formes_directes`) | 49,7 ms : 3 images (20 i/s) | 82,8 ms : 5 images (12 i/s) |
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
3. **Le glissé tel qu'il est fait n'a pas été mesuré directement.** Pendant le glissé (ADR-0035, point 7), le verre de la carte reste cuit
   et seules les formes de la frise sont dessinées en direct ; `redessin_formes_directes` dessine en plus le verre de la carte (un grand
   rectangle translucide arrondi). C'est une borne haute : **entre 1 et 3 images pour les heures (20 à 60 i/s), entre 3 et 5 pour les
   jours (12 à 20 i/s)**.
4. **Les deux lignes « calque » ne mesurent pas un calque.** Dans LVGL 9.5, une `lv_image` ne se déclare jamais couvrante : le test de
   couverture de `lv_obj` échoue sur son fond transparent (`lv_obj.c`, `bg_opa`), et celui de l'image ne fait que l'affaiblir
   (`lv_image.c`, `draw_image`). LVGL a donc repeint toute la frise sous l'image, puis l'image : la frise au repos plus une image, d'où
   une image de plus que `redessin_cuit` dans les deux frises. Le prix d'un vrai calque (la frise cachée dessous) n'est pas dans ce
   passage : en conclure que « le calque ne gagne rien » serait faux.
5. **Recuire toute l'image du fond à chaque mouvement est exclu** : 154 ms de cuisson, avant même de repeindre (≈ 10 images).

## Second passage (prêt, pas encore sur la carte)

La commande mesure aussi, sur la même branche :

- `glisse_debut`, `glisse_mouvement`, `glisse_lever` : le vrai chemin du glissé, par un doigt simulé qui passe par `glisse_poser`,
  `glisse_bouger` et `glisse_lever` (le toucher sans l'anneau ni l'ouverture d'une page). Quatre glissés au milieu de la frise : le geste
  reconnu (la carte recuite sans la frise, le premier dessin), trois mouvements de 9 px vers la gauche puis trois pour revenir, et le
  lâcher (alignement, carte recuite avec la frise). Chaque temps compte le geste (géométrie et formes de la frise) **et** le repeint. La
  ligne `glisse decalage avant=… apres=…` vérifie que la frise est revenue où elle était.
- `calque_rgb565_couvrant` : la même image RGB565 opaque, déclarée couvrante (`LV_EVENT_COVER_CHECK`) : seul le calque est repeint, ce
  que ferait un vrai calque. Ce qui n'y est pas : le dessin de la bande entière dans le calque au début du glissé.

Commit `54c5832`, compilé pour la 7B ; **pas flashé** : le flash attend l'accord d'Axel.
