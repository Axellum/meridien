# ADR-0035 — Le glissé des frises de l'accueil B : la frise suit le doigt, s'aligne au lâcher, revient seule

> **English summary.** On home screen B, a horizontal drag on the hours frieze scrolls the hour columns over everything the source gives
> (72 hours from Vigie); the big "now" column on the left stays put. The same drag on the days frieze scrolls the days (14 from Vigie).
> The frieze follows the finger from where the drag is recognised (it does not jump by the drag threshold), snaps to the nearest whole
> column when released, with no inertia and no fade, and stops hard at both ends. After 30 s without a touch, a moved frieze jumps back to
> "now" by itself. A short tap still opens the full page; a drag never does; a vertical drag or a drag elsewhere does nothing new. New data
> keep the column shown under the left edge (found again by its time), or bring the frieze back to "now" if that column is gone. At rest a
> frieze shows exactly the window of columns the fixed frieze would show if it started there, so at "now" the home screen is unchanged to
> the pixel (whole PC bench compared with `main`). While the finger moves, the visible columns and their two neighbours are drawn at a
> temperature scale blended between the two windows the frieze is between, so nothing jumps; the frieze's shapes leave the baked
> background (its card is re-baked without them) and are drawn live, and its card is re-baked with them when it snaps. This drawing
> choice is **still provisional**. A first run of the serial command `frises` on the 7B (10/12/2026) shows that each repaint costs whole
> panel frames of 16.5 ms: the frieze at rest costs 1 frame (hours) and 3 frames (days), and the live drawing during the drag at most 3
> and 5 frames (20 and 12 frames per second). The drag itself was not timed directly. The "layer" lines of that run redrew the frieze
> beneath the layer, so they do not give the price of a real layer. A second run (the real drag path, a covering layer) is ready and
> waits for the owner's go to flash. If the drag is too slow, only the drawing during the drag changes. The gesture,
> the snapping, the stops, the 30 s return, the anchor and the scale are a pure, tested core file (`ecran/frises_glisse.hpp`). Status:
> **proposed**; seen on PC renders with a real LVGL pointer (real Vigie answers, Lorient and Fort-de-France, 1280x720 and 1024x600);
> flashed on the 7B on 10/12/2026 for the measurement; the drag under a real finger is not reported yet.

- **Statut** : **proposée**, écrite le 10/12/2026. Axel a choisi le 09/12/2026 « Voir plus : les deux » : une frise se glisse au doigt ET
  s'ouvre en page pleine au toucher (le toucher est fait : ADR-0033, ADR-0034). Le 10/12 : « fais le glissé des frises », la fin du lot 3.
- **Vu sur** : rendus du banc PC (`tools\rendre.ps1`) le 10/12/2026, LVGL 9.5.0, 1280x720 et 1024x600, scène `vigie_point` (vraies réponses
  de Vigie du 09/12/2026, Lorient et Fort-de-France), un vrai pointeur LVGL qui glisse ; tout le banc comparé au pixel à `main` (ed884ec).
  Compilé pour la 7B et le Tab5 (ESP-IDF 5.5.5). Waveshare 7B (dalle EK79007, MAC non écrite ici), `feeb663` (version lue sur
  l'appareil `jalon-1a-tab5-st7121-546-gfeeb6`), flashé le 10/12/2026 à la demande d'Axel : premier passage de la commande `frises`,
  journal de 07 h 37 ([mesures/frises-glisse.md](../mesures/frises-glisse.md)) ; aucun plantage. Le glissé au doigt sur la dalle n'est
  **pas encore rapporté**. Le Tab5 n'est pas flashé.

## Contexte

L'accueil B (ADR-0032) montre dix heures (sur la 7B ; le nombre suit la largeur de la frise, une colonne de 52 unités) et sept jours ;
les prévisions riches en donnent 72 et 14 (ADR-0031), moins sur le repli d'Open-Meteo ou en Outre-mer (39 heures à Fort-de-France). Les
formes des frises (lueurs, traits des nuages, points de la lumière, bâtonnets de pluie) sont cuites dans l'image du fond, plein écran ;
le texte, les icônes, les courbes et le voile des jours sont dessinés par chaque zone (ADR-0032). Sur la 7B l'écran est en mode direct, deux
tampons plein écran synchronisés (ADR-0030) : seul ce qui change est repeint. Axel veut tout instantané, sans fondu ni élan.

## Décision

1. **Le geste** (noyau pur `components/core/include/ecran/frises_glisse.hpp`, testé : `test/host/test_frises_glisse.cpp`, 25 mutations).
   Le doigt se pose ; tant qu'il reste dans le seuil de glissement (`roue::glissement`, 19 px sur la 7B), rien n'est décidé. Au-delà, une
   seule fois : glissé s'il est parti à l'horizontale (|dx| > |dy|), posé sur une frise qui a plus de colonnes que sa fenêtre ; sinon
   « autre », qui ne fait rien de neuf. La frise suit le doigt à partir du point où le glissé est reconnu : elle ne saute pas de la
   longueur du seuil. Un appui court (qui ouvre la page pleine) est un doigt qui n'a jamais quitté le seuil : un glissé revenu à son point
   de départ n'ouvre rien. L'appui long n'ouvre pas la roue pendant un glissé.
2. **La bande** : les colonnes de la frise immobile, prolongées. Même largeur de colonne, même arrondi des bords
   (`x + (w·i + n/2) / n`) : toute fenêtre alignée fait exactement la largeur de la frise. Butées : de « maintenant » à la dernière
   fenêtre. Une source qui ne donne pas plus de colonnes que la fenêtre ne défile pas (elle s'élargit comme avant).
3. **Au lâcher**, la frise s'aligne sur la colonne entière la plus proche (à mi-chemin : la suivante), d'un coup. Ni élan, ni fondu.
4. **Le retour** : après 30 s sans toucher l'écran (le doigt levé), une frise déplacée revient à « maintenant », d'un coup. C'est vérifié à
   chaque passage de l'écran (deux fois par seconde) : pas de minuteur de plus.
5. **De nouvelles données** (l'heure passe, une nouvelle réponse) : la frise garde la colonne de son bord gauche, retrouvée par son instant,
   et le reste du décalage (même sous le doigt) ; si cette colonne n'y est plus, elle revient à « maintenant ». Une frise à « maintenant »
   y reste : elle suit l'heure, pas une colonne. Jamais une colonne fausse.
6. **Ce qui est posé.** Au repos, exactement la fenêtre visible : la frise immobile qui commencerait à cette colonne (courbe et ligne de la
   lumière du milieu de la première colonne au milieu de la dernière ; échelle des températures sur ces colonnes). Au décalage 0 c'est la
   frise d'avant, au pixel : tout le banc est comparé à `main`. Pendant le glissé, les colonnes visibles et leurs deux voisines : la courbe
   et la ligne de la lumière continuent jusqu'aux bords. L'échelle est mêlée entre celles des deux fenêtres entre lesquelles la frise se
   trouve (au prorata du chemin fait) : elle ne saute jamais, et elle est celle de la fenêtre quand la frise est alignée. Le voile des jours
   est borné à la frise.
7. **Le dessin pendant le glissé.** La frise qui suit le doigt quitte l'image du fond : sa carte y est recuite sans elle au début du glissé
   (seulement son rectangle : `remplir_fond_zone`, le même tramage au même pixel), ses formes sont dessinées en direct à chaque mouvement,
   bornées à la frise, et seule sa zone est repeinte. Au lâcher, sa carte est recuite avec elle, alignée. Une autre carte ou le ciel qui
   auraient changé entre-temps font recuire toute l'image, comme avant.
8. **La mesure sur la carte : un premier passage, un second prêt.** La commande série `frises` (`main/mesure_frises.cpp`) chronomètre
   sur la carte des repeints forcés de chaque frise ([mesures/frises-glisse.md](../mesures/frises-glisse.md)). Premier passage sur la
   7B, le 10/12/2026 :
   - chaque repeint coûte un nombre entier d'images de la dalle (16,5 ms), parce qu'il attend la fin du balayage ;
   - la frise au repos coûte 1 image pour les heures et 3 pour les jours : c'est le plancher de tout redessin ;
   - le dessin du point 7 coûte **au plus 3 images pour les heures et 5 pour les jours** (20 et 12 images par seconde). C'est une borne
     haute : la mesure dessinait aussi en direct le verre de la carte, que le glissé garde cuit ;
   - les deux lignes « calque » de ce passage ont repeint la frise sous l'image : dans LVGL 9.5, une `lv_image` ne se déclare jamais
     couvrante. Elles ne donnent donc pas le prix d'un vrai calque ;
   - recuire toute l'image du fond coûte 154 ms, avant même de repeindre.

   Le second passage mesure le vrai chemin du glissé (un doigt simulé passe par `glisse_poser`, `glisse_bouger` et `glisse_lever` : le
   début du geste, chaque mouvement, le lâcher) et un calque qui cache la frise. Il est compilé, pas flashé : il attend l'accord d'Axel.
   Le dessin du point 7 reste donc **provisoire**. Si le glissé saccade sur la dalle, seul le dessin pendant le glissé changera ; le
   geste, l'alignement, les butées, le retour, l'ancre et la frise au repos restent.
9. **La pile** : trois chemins rejoignent le garde statique (`tools/pile_statique.py`) : le doigt qui bouge, le doigt qui se lève, le dessin
   des formes de la frise qui glisse ; deux autres pour la commande `frises` (le doigt simulé, le repeint qu'elle force). Les formes en
   direct (1 400 au plus) sont dans l'état de l'accueil, en PSRAM.

## Alternatives écartées

- **Un calque** (la bande entière dessinée une fois dans une image, déplacée sous le doigt) : 1,4 Mo pour 72 heures et 1 Mo pour
  quatorze jours en RGB565 sur la 7B ; une seule échelle pour toute la bande, donc soit la frise au repos change (plus celle d'avant), soit
  l'échelle saute au début et à la fin du glissé ; et l'image entière est à dessiner quand le doigt commence. Pas retenu pour
  l'instant : le premier passage de la mesure ne donne pas son prix, puisque la frise était repeinte sous l'image (point 8). Le second
  passage le donnera (`calque_rgb565_couvrant`), sans le dessin de la bande au début du glissé.
- **Recuire toute l'image du fond à chaque mouvement** : le tramage de l'écran entier et toutes ses formes, pour une frise. Mesuré sur
  la 7B : 154 ms de cuisson avant le repeint, soit environ 10 images de la dalle.
- **Une échelle figée pendant le glissé** : les températures des colonnes qui entrent sortent de la frise, et l'échelle saute au lâcher.
- **Une échelle sur les 72 heures** : la frise au repos ne serait plus celle d'avant ; une journée à peine variable deviendrait plate.
- **Un élan, une animation d'alignement** : refusés (préférence d'Axel : transitions instantanées).
- **Glisser par pages entières** : la frise ne suivrait pas le doigt.

## Ce qui n'est pas fait ou pas vérifié

- **Le coût exact d'un mouvement sur la 7B** (point 8) : seulement borné (au plus 3 images pour les heures, 5 pour les jours) ; le
  second passage est prêt, pas flashé.
- **Le glissé sur une dalle** : la fluidité, la déchirure, le doigt réel. Flashé sur la 7B le 10/12/2026 ; l'essai au doigt n'est pas
  encore rapporté. Le Tab5 n'est pas flashé.
- **L'anneau sous le doigt** suit le doigt pendant le glissé, comme pour tout appui sur l'accueil (inchangé) ; à retirer pendant un glissé
  si Axel le trouve gênant à l'écran.
- **Le banc signale** les textes de la colonne coupée pendant le glissé des jours (« sort de l'écran », `lorient-jours-en-cours`) : la
  frise les rogne, c'est attendu.
- **La marge de pile réelle** de la tâche LVGL pendant un glissé au doigt : le garde statique la calcule. Le journal l'a dite après la
  mesure seulement (3 000 o libres au plus bas sur 8 192, commande `piles`), pas après un glissé au doigt.

## Ce qui la remettrait en cause

Un glissé qui saccade sur la 7B (alors : un calque pendant le mouvement, au prix d'une échelle fixe) ; Axel qui préfère, à l'écran, une
courbe qui s'arrête au milieu des colonnes même pendant le glissé, ou un retour plus lent ou plus rapide que 30 s.
