# ADR-0035 — Le glissé des frises de l'accueil B : la frise suit le doigt, s'aligne au lâcher, revient seule

> **English summary.** On home screen B, a horizontal drag on the hours frieze scrolls the hour columns over everything the source gives
> (72 hours from Vigie); the big "now" column on the left stays put. The same drag on the days frieze scrolls the days (14 from Vigie).
> The frieze follows the finger from where the drag is recognised (it does not jump by the drag threshold), snaps to the nearest whole
> column when released, with no inertia and no fade, and stops hard at both ends. After 30 s without a touch, a moved frieze jumps back to
> "now" by itself. A short tap still opens the full page; a drag never does; a vertical drag or a drag elsewhere does nothing new. New data
> keep the column shown under the left edge (found again by its time), or bring the frieze back to "now" if that column is gone. At rest a
> frieze shows exactly the window of columns the fixed frieze would show if it started there, so at "now" the home screen is unchanged to
> the pixel (whole PC bench compared with `main`). While the finger moves, the visible columns and their two neighbours are drawn at a
> temperature scale blended between the two windows the frieze is between, so nothing jumps. Two runs of the serial command `frises` on
> the 7B (10/12/2026) timed redrawing the frieze at every move: 3 panel frames of 16.5 ms per move for the hours (20 frames per second),
> 6 for the days (about 10), against 1 frame (60 frames per second) for moving an opaque layer that hides the frieze. **The owner chose
> the layer (10/12/2026, "Oui, au calque").** Each frieze that scrolls has a BAND, an RGB565 image of all its columns (sky, card glass,
> shapes, icons and texts that do not depend on the temperature scale), prepared in advance in PSRAM, slice by slice, by a timer that
> only works when nobody touches the screen; it is redone when what it shows changes (new data, the hour, theme, language, sky,
> layout), never on touch. While dragging, the band is moved in a frame over the frieze, opaque and declared covering, so LVGL repaints
> only it; the fixed corners of the card glass and the temperature scale (curves, points, temperatures, veil, drawn live at the blended
> scale, as before) go on top. On release the band snaps; 40 ms later the aligned frieze comes back underneath and the layer hides.
> Rendering is the same as before, except the sky dither phase in the moving band (one level) and the fixed card corners (6 pixels on
> the PC bench). A band that is not ready falls back to the redraw. That is mode B, the default. Mode A puts everything in the band,
> at one temperature scale for the whole band (nothing drawn live, but the curve rescales when the drag starts and when the fixed
> frieze comes back); the serial commands `glisse_a` and `glisse_b` switch between them live, not saved (B at boot), so the owner can
> try both under his finger on the same firmware. The gesture, the snapping, the stops, the 30 s return, the anchor,
> the scale and the band's slices and corners are pure, tested core files (`ecran/frises_glisse.hpp`, `ecran/frises_calque.hpp`).
> Status: **proposed**; seen on PC renders with a real LVGL pointer (real Vigie answers, Lorient and Fort-de-France, 1280x720 and
> 1024x600). The layer was flashed on the 7B and measured (10/12/2026, third run of `frises`): a move costs 1 panel frame for the hours
> in both modes, 2 for the days in mode B (the live scale adds one) and 1 in mode A; both bands take 2.43 MB of PSRAM and no internal
> memory; a preparation slice holds the LVGL task up to 40 ms (hours) and 76 ms (days) in mode B. The owner then tried the drag by
> finger on the 7B in mode B and validated it ("oui fusionne la 69", 10/12/2026); mode A was not tried by finger.

- **Statut** : **proposée**, écrite le 10/12/2026. Axel a choisi le 09/12/2026 « Voir plus : les deux » : une frise se glisse au doigt ET
  s'ouvre en page pleine au toucher (le toucher est fait : ADR-0033, ADR-0034). Le 10/12 : « fais le glissé des frises », la fin du lot 3.
  Le 10/12 à 10 h 38, après les deux passages de mesure : « Oui, au calque » (le dessin pendant le glissé, point 7). Le 10/12, après
  son essai au doigt en mode B sur la 7B : « oui fusionne la 69 ».
- **Vu sur** : rendus du banc PC (`tools\rendre.ps1`) le 10/12/2026, LVGL 9.5.0, 1280x720 et 1024x600, scène `vigie_point` (vraies réponses
  de Vigie du 09/12/2026, Lorient et Fort-de-France), un vrai pointeur LVGL qui glisse ; tout le banc comparé au pixel à `main` (ed884ec).
  Compilé pour la 7B et le Tab5 (ESP-IDF 5.5.5). Waveshare 7B (dalle EK79007, MAC non écrite ici), `feeb663` (version lue sur
  l'appareil `jalon-1a-tab5-st7121-546-gfeeb6`), flashé le 10/12/2026 à la demande d'Axel : premier passage de la commande `frises`,
  journal de 07 h 37 ([mesures/frises-glisse.md](../mesures/frises-glisse.md)) ; puis `7d4912e` (version lue
  `jalon-1a-tab5-st7121-548-g7d491`), flashé à la demande d'Axel : second passage, journal de 08 h 21. Aucun plantage. Le glissé au
  doigt : essayé avec le calque (ligne suivante). Le Tab5 n'est pas flashé.
- **Vu sur, le calque** : rendus du banc PC le 10/12/2026 (1280x720 et 1024x600, `vigie_point`) : tout le banc au pixel de `main`
  (rendus communs) ; le glissé au calque B comparé au glissé redessiné (`BANC_SANS_CALQUE=1`) : voir le point 7 ; le mode A
  (`BANC_GLISSE_A=1`) ne diffère de B que sous le doigt ; en A comme en B, des tranches de 173 px donnent le même pixel que celles du
  mode (pas de couture). Waveshare 7B (MAC non écrite ici), `5c5d237` (version lue `jalon-1a-tab5-st7121-555-g5c5d2`), flashé le
  10/12/2026 à la demande d'Axel : troisième passage de `frises`, journal de 12 h 42, mode B au démarrage
  ([mesures/frises-glisse.md](../mesures/frises-glisse.md)). Aucun plantage. Puis le glissé essayé au doigt par Axel sur cette 7B, en
  mode B : **validé** (« oui fusionne la 69 », 10/12/2026). Le mode A n'a pas été essayé au doigt.

## Contexte

L'accueil B (ADR-0032) montre dix heures (sur la 7B ; onze depuis la colonne « maintenant » de son amendement du 10/12/2026 ; le
nombre suit la largeur de la frise, une colonne de 52 unités) et sept jours ;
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
7. **Le dessin pendant le glissé : le calque** (choix d'Axel du 10/12/2026, « Oui, au calque » ; `main/ui_principal_b.cpp`, noyau
   `components/core/include/ecran/frises_calque.hpp`, testé : `test/host/test_frises_calque.cpp`, 11 mutations).
   - **La bande.** Chaque frise qui défile a la sienne : une image RGB565 de toutes ses colonnes, aussi haute que la frise, en PSRAM. Elle
     montre le ciel (tramé comme l'écran au décalage 0 : `remplir_fond_ailleurs`), le verre de la carte des heures (plein sur toute la
     bande), les formes et ce qui ne dépend pas de l'échelle des températures (`frises_ui::Parties::SansEchelle` : icônes, noms, heures,
     vent, soleil, cumuls). Sur la 7B : 1,4 Mo pour 72 heures et 1,0 Mo pour 14 jours, gardées prêtes toutes les deux (2,4 Mo).
   - **Préparée d'avance, jamais au toucher.** Une minuterie (40 ms) dessine une tranche à la fois, de la largeur de la frise, avec les
     colonnes qui la touchent et une voisine de chaque côté (la ligne de la lumière et les étiquettes qui débordent restent entières) :
     8 tranches pour 72 heures sur la 7B, 2 pour 14 jours. Elle ne travaille ni sous le doigt, ni pendant que le calque est affiché, ni
     quand une autre page est à l'écran, et s'arrête quand les deux bandes sont prêtes. Une empreinte de tout ce que la bande montre
     (colonnes, noms, langue, thème, ciel, disposition) dit quand la refaire : une réponse de Vigie, l'heure qui passe, un autre thème, une
     autre langue, une rotation. Le doigt qui se pose n'attend pas la bande ; s'il tombe pendant une tranche, il attend sa fin (sur la
     7B, en B : au plus 40 ms pour les heures, 76 ms pour les jours ; point 8).
   - **Le glissé.** Si la bande est prête et à jour, elle est posée dans un cadre sur la frise, décalée, opaque et déclarée couvrante
     (`LV_EVENT_COVER_CHECK`) : LVGL ne repeint qu'elle. La frise immobile reste dessous, cachée, telle qu'au début du glissé (l'image du
     fond n'est pas recuite ; sa zone est cachée). Par-dessus : les coins du verre de la carte (fixes), puis l'**échelle**, dessinée en
     direct à chaque mouvement exactement comme avant (`Parties::Echelle` : la courbe et les températures des heures ; les courbes, les
     points, les températures et le voile des jours ; colonnes visibles et voisines, échelle mêlée du point 6). Rien de ce qui dépend de
     l'échelle ne croise autre chose que les formes du fond : la bande puis l'échelle donnent le pixel du dessin entier.
   - **Le lâcher.** La bande s'aligne d'un coup (comme au point 3). 40 ms plus tard, l'image du lâcher étant à l'écran, la frise immobile
     alignée revient dessous (sa carte recuite avec elle) et le calque se cache : même image. Un nouveau glissé de la même frise avant
     ce retour repart du calque ; un doigt sur l'autre frise le fait revenir tout de suite.
   - **Le repli.** Bande pas prête (au démarrage, juste après une nouvelle réponse), plus à jour (l'empreinte a changé pendant le
     glissé : le calque se cache), ou pas de mémoire : le dessin d'avant, la frise sortie de l'image du fond et redessinée à chaque
     mouvement, sa carte recuite sans elle au début et avec elle au lâcher.
   - **Ce qui change à l'écran**, comparé au banc au glissé redessiné : le tramage du ciel de la bande, fait au décalage 0, a une autre phase
     pendant le mouvement (un niveau de couleur au plus, invisible) ; les coins du verre de la carte des heures restent fixes, là où la
     frise redessinée les recouvrait (6 pixels du coin haut droit au banc, 1024x600) ; au lâcher, la ligne de la lumière va jusqu'au bord
     40 ms de plus. Au repos, rien : tout le banc est au pixel de `main`.
   - **L'échelle, A ou B, basculée à chaud** (accord de la session de coordination du 10/12/2026 : « B par défaut et A gardé », le
     choix final revient à Axel au doigt). Ce qui précède est **B**, au démarrage. **A** met tout dans la bande, l'échelle comprise, à
     **une échelle pour toute la bande** (les extrêmes de ses 72 heures ou de ses 14 jours) : rien n'est dessiné en direct pendant le
     glissé, mais la courbe, les points et les températures changent d'échelle d'un coup quand le glissé commence (la bande remplace la
     frise immobile) et quand la frise immobile revient. Les tranches de A sont deux fois plus étroites et posent trois voisines de chaque
     côté : la pente de la courbe lissée en une colonne dépend de ses voisines, et une tranche reste sous ses 16 points ; le voile des
     jours y est posé sur une grille qui part du milieu de la colonne 0 de la bande, la même d'une tranche à l'autre. Les commandes
     série `glisse_a` et `glisse_b` basculent de l'un à l'autre sans compiler ni redémarrer (ligne `GLISSE mode=…` dans le journal) :
     la frise revient sous un calque affiché et les deux bandes sont refaites ; d'ici là, un glissé redessine la frise. Le réglage n'est
     pas gardé : au démarrage, B. Au banc, `BANC_GLISSE_A=1`.
   - **Pas de couture.** Une bande dessinée par d'autres tranches donne le même pixel : au banc, `BANC_PAS_TRANCHE=173` (des tranches de
     173 px) contre la largeur du mode, en A et en B. Ce contrôle a trouvé un point de la ligne de la lumière coupé à une couture : les
     points (et les lunes) étaient écartés d'une zone d'après leurs bornes arrondies, alors qu'ils sont dessinés autour de leur centre
     arrondi, un pixel plus loin ; la zone qui s'arrêtait là perdait leur bord. `dessiner_formes` les écarte maintenant d'après la boîte
     où ils sont vraiment dessinés.
8. **La mesure sur la carte.** La commande série `frises` (`main/mesure_frises.cpp`) chronomètre sur la carte des repeints forcés de
   chaque frise, et le vrai chemin du glissé par un doigt simulé ([mesures/frises-glisse.md](../mesures/frises-glisse.md)). Depuis le
   calque, elle chronomètre aussi la préparation de chaque bande (chaque tranche, et la bande entière), relève la PSRAM et la mémoire
   interne libres avant et après, et mesure le glissé au calque, en B puis en A (`calque_b_glisse_*` et `calque_a_glisse_*` : `_debut`,
   `_mouvement`, `_lever`, et `_rendu`, le retour de la frise sous le calque), à côté du glissé redessiné (`glisse_*`). Elle remet ensuite
   le mode d'avant. **Troisième passage, sur la 7B, le 10/12/2026 (`5c5d237`, journal de 12 h 42)** :
   - **au calque, un mouvement coûte 1 image pour les heures (60 i/s), en A comme en B ; pour les jours, 2 images en B (30 i/s) et 1 en
     A (60 i/s)**. En B, l'échelle des jours dessinée en direct ajoute une image au calque seul ;
   - reconnaître le glissé coûte autant qu'un mouvement (4 et 7 images au redessin) ; un glissé reconnu sur quatre coûte plus (57 à
     82 ms), non expliqué ;
   - la frise qui revient sous le calque, 40 ms après le lâcher, coûte ce que coûtait le lâcher redessiné : 4 images (heures), 7 (jours) ;
   - les deux bandes prennent 2,43 Mo de PSRAM (coins compris), rien dans la mémoire interne ;
   - les préparer prend 0,28 s (heures, 7 tranches d'environ 40 ms) et 0,15 s (jours, 2 tranches de 76 ms) en B, 0,31 s et 0,21 s en A
     (tranches de 22 et 55 ms) ; une tranche tient la tâche LVGL ;
   - la tâche LVGL descend au plus bas à 2 712 o libres sur 8 192, avant la mesure ; la mesure n'y ajoute rien.

   Les deux passages d'avant, sur la 7B, le 10/12/2026 :
   - chaque repeint coûte un nombre entier d'images de la dalle (16,5 ms), parce qu'il attend la fin du balayage ;
   - la frise au repos coûte 1 image pour les heures et 3 pour les jours : c'est le plancher de tout redessin ;
   - **le dessin du point 7 coûte 3 images par mouvement pour les heures (20 i/s) et 6 pour les jours (≈ 10 i/s)** ;
   - reconnaître le glissé et le lâcher coûtent chacun 4 images (heures) et 7 (jours), une fois par geste ;
   - **un calque opaque qui cache la frise se déplace en 1 image pour les deux (60 i/s)**. Le dessin de la bande dans le calque n'est
     pas mesuré ;
   - recuire toute l'image du fond coûte 154 ms, avant même de repeindre.

   Le premier passage avait pris `redessin_formes_directes` pour une borne haute du glissé (5 images pour les jours) : le vrai glissé en
   coûte 6. Ses lignes « calque » repeignaient la frise sous l'image : dans LVGL 9.5, une `lv_image` ne se déclare jamais couvrante.

   Le redessin à chaque mouvement (aujourd'hui le repli du point 7) était fluide pour les heures (20 i/s), saccadé pour les jours (≈ 10
   i/s) : Axel a choisi le calque.
9. **La pile** : des chemins rejoignent le garde statique (`tools/pile_statique.py`) : le doigt qui se pose (la frise sous le calque qui
   revient), qui bouge, qui se lève ; le dessin des formes de la frise redessinée ; la minuterie des tranches de bande, celle du retour sous
   le calque, l'échelle dessinée sur la bande ; la commande `frises` (le doigt simulé et les bandes, le repeint qu'elle force, au calque ou
   non). La couche de dessin des bandes s'ouvre et se vide par des appels directs, sans rappel, pour que le garde suive tout le chemin. Les
   formes en direct et celles d'une tranche (1 400 au plus chacune) et la géométrie de travail sont dans l'état de l'accueil, en PSRAM.

## Alternatives écartées

- **Redessiner la frise à chaque mouvement** (le point 7 d'avant le choix, gardé en repli) : 3 images par mouvement pour les heures
  (20 i/s), 6 pour les jours (≈ 10 i/s), mesuré sur la 7B. Saccadé pour les jours.
- **Un seul tampon de calque, dessiné quand le doigt se pose** (1,4 Mo au lieu de 2,4) : estimé à 0,2 à 0,3 s pour 72 heures (mesuré
  depuis sur la 7B : 0,28 s pour la bande des heures en B), une attente au début de chaque glissé. Axel veut les deux bandes préparées d'avance.
- **Tout dans la bande, l'échelle comprise, et la frise au repos à cette échelle** : la frise au repos ne serait plus celle d'avant (une
  journée à peine variable deviendrait plate sur une échelle de 72 heures). Écarté. Le mode A garde la frise au repos et accepte le saut
  d'échelle au début et à la fin du glissé ; il reste à l'essai à côté de B (point 7).
- **Une bande à la phase du tramage de chaque décalage** : il faudrait redessiner le ciel de la bande à chaque mouvement ; l'écart de
  phase coûte un niveau de couleur au plus.
- **Recuire toute l'image du fond à chaque mouvement** : le tramage de l'écran entier et toutes ses formes, pour une frise. Mesuré sur
  la 7B : 154 ms de cuisson avant le repeint, soit environ 10 images de la dalle.
- **Une échelle figée pendant le glissé** : les températures des colonnes qui entrent sortent de la frise, et l'échelle saute au lâcher.
- **Une échelle sur les 72 heures** : la frise au repos ne serait plus celle d'avant ; une journée à peine variable deviendrait plate.
- **Un élan, une animation d'alignement** : refusés (préférence d'Axel : transitions instantanées).
- **Glisser par pages entières** : la frise ne suivrait pas le doigt.

## Ce qui n'est pas fait ou pas vérifié

- **Le mode A au doigt** : le calque est mesuré (point 8) et validé au doigt en B ; A n'a pas été essayé au doigt, et le choix entre
  A et B revient à Axel. Dans la mesure, un glissé reconnu sur quatre coûte 57 à 82 ms au lieu d'une ou deux images : non expliqué. Un lâcher entre
  deux colonnes (la bande déplacée pour l'alignement) n'est pas mesuré : le glissé simulé revient à son point de départ.
- **Le glissé sur une dalle** : validé au doigt par Axel sur la 7B en mode B ; rien de plus n'est rapporté (déchirure, ressenti des
  jours à 30 i/s). Le Tab5 n'est pas flashé ; ses bandes calculées : 2,0 Mo pour 72 heures et 1,6 Mo pour 14 jours en 1280x720.
- **L'anneau sous le doigt** suit le doigt pendant le glissé, comme pour tout appui sur l'accueil (inchangé) ; à retirer pendant un glissé
  si Axel le trouve gênant à l'écran.
- **Le banc signale** les textes de la colonne coupée pendant le glissé des jours (« sort de l'écran », `lorient-jours-en-cours`) : la
  frise les rogne, c'est attendu.
- **La marge de pile réelle** de la tâche LVGL pendant un glissé au doigt : le garde statique la calcule. Le journal ne l'a dite
  qu'après la mesure : 2 744 o libres au plus bas sur 8 192 au second passage, soit 5 448 o utilisés, sous les 5 520 o que le garde
  compte au pire pour la commande `frises` ; au troisième passage (le calque), 2 712 o au plus bas (5 480 o utilisés), atteint avant la
  mesure. Rien n'a été relevé après un glissé au doigt.

## Ce qui la remettrait en cause

Le glissé au calque qui reste saccadé à l'écran en B (l'échelle redessinée en direct par-dessus la bande coûte plus que le calque
d'essai) : alors A, ou l'échelle des jours dans une image à elle. Axel qui préfère A au doigt : A par défaut, B gardé ou retiré. Une PSRAM trop juste pour les deux bandes : un seul tampon, dessiné au
toucher. Axel qui préfère, à l'écran, une courbe qui s'arrête au milieu des colonnes même pendant le glissé, ou un retour plus lent ou
plus rapide que 30 s.
