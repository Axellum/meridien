# ADR-0043 — La pluie tranche par tranche dans le ciel des heures, une seule règle de la pluie

> **English summary.** On 13/12/2026 the Vigie card for Home Assistant (`vigie-card.js`, vigie-api#286, #287 and #288) started
> drawing the rain of its hour cases slice by slice, at the finest step the answer gives. Axel chose this drawing (sketch B) and asked
> for the screen's graphs to look almost like the card's. In short:
> - **The slices**: from now, the radar by 5 minutes, then AROME-PI by quarter hour from where the radar ends, then the hours.
> - **One rule for "it rains"**: a radar step rains if it is not zero; an AROME-PI quarter if its kind is not `none` or it gives at
>   least 0.05 mm; an hour from 0.1 mm. The drops, the veil, the ribbon, the columns, the bar and the amount all follow it. A wet
>   slice is drawn at 0.1 mm/h at least.
> - **Drops** fall only on wet slices; a run too narrow for its first drop is widened around its middle. Nothing falls before the
>   first slice: the past of the current hour. A case wholly in the hours keeps the sign of its weather code. Fog and lightning
>   cover the whole case.
> - **Under each hour case** but the current one: the amount of its wet slices, from 0.05 mm ("0,6 mm").
> - **At the foot of the sky**: a 3-pixel bar, one segment per slice, in the rain colour if it rains, white at 12 % if dry. It
>   replaces the quarter-hour ticks.
> - **The lightning** sits in the cloud, between the middle and low layers.
>
> Not ported: the radar's measured "now" (`rain_nowcast.wet_now`, vigie-api#284), and the sentence "it rains" still reads the radar
> from 0.1 mm/h. Status: **proposed**. Seen on host tests and PC renders of real Vigie answers; not flashed when written.

- **Statut** : **proposée**, écrite le 13/12/2026 :
  - d'après la carte Vigie de Home Assistant du même jour (dépôt `vigie_api`, `vigie-card.js`, fonctions `rainSlices`, `rainsAt` et
    `hoursSky` ; vigie-api#286, #287 et #288, `main` `98a71d2`) ;
  - d'après le choix d'Axel de l'esquisse B (planche `brouillons/vigie-carte-ha/ciel-dessine/png/v14/planche15_tranches_720.png` du
    dépôt 00ProjetTab, hors de ce dépôt) et sa demande du 13/12/2026 : « je veux les graph quasiment comme sur l'intégration HA ».
- **Vu sur** : le 13/12/2026, branche `claude/pluie-tranches` fusionnée avec `main` `69c1673` (les cases, ADR-0042), non flashée :
  - tests du noyau sur le PC (`test_ciel_frises`, `test_visuel_sous_nuage`), compilés et exécutés avec AddressSanitizer et UBSan ;
  - rendus du banc PC (`tools\rendre.ps1 -Scene vigie_point`, LVGL 9.5.0, 1024x600, en français) des vraies réponses de Vigie de
    Strasbourg (il pleut à la capture : radar par 5 minutes, puis AROME-PI), Lorient et Biarritz. On y voit la barre des tranches,
    les quantités « 0,2 mm » et « 0,1 mm » sous les cases qui pleuvent, et les gouttes sur les seules tranches mouillées ;
    0 texte qui déborde. Les mêmes rendus après la fusion avec les cases (ADR-0042), plus Strasbourg en ruban et glissée de trois
    heures : la barre est entre l'horizon et le vent, la quantité au-dessus de l'horizon, sur le voile, lisible par son halo.
- **Amendée** : par l'[ADR-0046](0046-report-de-la-carte-du-20-decembre.md) le 20/12/2026 : le « maintenant » mesuré du radar
  (`wet_now`) est reporté ; la force de la phrase passe à 2 et 8 mm/h ; « Il neige » et « 0,5 mm ».

## Contexte

Avant cette décision, le ciel des heures de l'accueil B posait la pluie au grain de l'heure, et au quart d'heure là où AROME-PI le
donne (ADR-0037). Le radar par 5 minutes ne servait qu'à la phrase « Il pleut » de la colonne du moment (ADR-0032). Trois règles
disaient où il pleut : le seuil de 0,1 mm/h des barres et du voile, le genre d'AROME-PI pour les gouttes, la quantité seule pour les
heures. Un quart d'heure qu'AROME-PI dit pluvieux à 0,02 mm n'avait ni goutte ni voile.

Le 13/12/2026, la carte Vigie de Home Assistant a dessiné la pluie tranche par tranche, puis unifié sa règle de la pluie. Axel a
posé la question : « pourquoi on n'a pas la même chose sur la détection de la pluie ? ». Puis il a demandé les mêmes graphiques sur
cet écran.

## Décision

1. **Les tranches** (`ciel_frises::composer`) : à partir du premier pas du radar (`rain_nowcast`, source radar, pas de 5 minutes),
   ses pas de 5 minutes ; puis les quarts d'heure d'AROME-PI, à partir de la fin du radar ; puis l'heure, à partir de la fin
   d'AROME-PI. Chaque source commence où la précédente finit. La pluie proche d'un modèle (pas de 15 minutes) n'est pas une tranche :
   AROME-PI la donne déjà. Un pas inconnu laisse la place à la source suivante.
2. **Une seule règle de la pluie** (`Bloc::mouille`) :
   - un pas du radar pleut si son débit n'est pas nul ;
   - un quart d'heure d'AROME-PI pleut si son genre n'est pas « aucun » ou s'il donne au moins 0,05 mm ;
   - une heure, ou un bloc de 3 ou 6 heures, pleut dès 0,1 mm/h.

   Un quart d'heure qui pleut se classe à 0,1 mm/h au moins : il a ses gouttes même sous le seuil. Une tranche qui pleut se
   dessine à 0,1 mm/h au moins (`Bloc::cent_mm_h` : la couleur, le voile) ; sa quantité reste la sienne
   (`Bloc::cent_quantite`). Le voile, le ruban, les colonnes, la barre et la quantité suivent tous `mouille`.
3. **Ce qui tombe**, dans une heure qui a des tranches fines :
   - les gouttes ne tombent que sur les tranches qui pleuvent, à la taille de leur débit ;
   - la bruine reste de la bruine si le code de l'heure le dit ; la neige et la grêle de l'heure gardent leur signe partout dans
     l'heure ;
   - rien ne tombe avant la première tranche (le passé de l'heure en cours) ;
   - le brouillard et l'éclair de l'heure couvrent toute la case.

   Une heure sans tranche fine garde le signe de son code. La frise des heures lit les signes par 5 minutes là où le radar a des
   pas (`ZonesSignes::pas_s`). Une suite de gouttes trop étroite pour sa première goutte est élargie autour de son milieu, dans sa
   colonne (`sous_nuage::largeur_min_goutte_px`, la `need` de la carte).
4. **La quantité sous chaque case** des heures, sauf la case du moment : la somme de ses tranches qui pleuvent (débit × durée dans
   la case, `ciel_frises::quantite_milli_mm`), écrite dès 0,05 mm (« 0,6 mm », « 12 mm » ; la virgule de la langue). Elle est
   centrée au pied du ciel, au bleu de la pluie, avec un halo.
5. **La barre des tranches** au pied du ciel des heures (`ciel_frises::pour_chaque_tranche`) :
   - 3 pixels de haut, un segment par tranche à partir de maintenant ;
   - 1 pixel entre deux segments ; un segment de moins de 1,5 pixel est omis ;
   - la couleur du radar de sa pluie si elle pleut, blanc à 12 % si elle est sèche.

   Elle remplace les repères des quarts d'heure. Le ruban (réglage `pluie_ciel`) descend sous elle.
6. **L'éclair** d'un orage passe dans le nuage, centré entre la nappe moyenne et la basse (vigie-api#287). Sa zone garde sa
   hauteur.

## Conséquences

- **Mémoire** : `Bloc` garde ses 32 octets (un `int16` et un booléen dans le bourrage). `Frises` gagne trois instants. Le radar
  ajoute au plus 12 blocs ; le test de place pose le radar, AROME-PI et toutes les heures pluvieuses : sous `BLOCS_MAX`.
- **Pas touché** :
  - la phrase « Il pleut » de la colonne du moment lit toujours le radar dès 0,1 mm/h (`accueil_frises::pluvieux`) ; une pluie
    radar de 0,05 mm/h dessine des gouttes sans la phrase ;
  - la mesure du radar « maintenant » (`rain_nowcast.wet_now`, vigie-api#284) n'est pas lue : elle demande la lecture d'un champ de
    plus dans `vigie_point.hpp`. C'est une suite.
  - la fenêtre d'un jour garde sa règle : un quart d'heure sous 0,1 mm/h n'y dessine rien (`sous_nuage::classer` ne change pas).
    La carte a porté la règle unique à ses quarts d'heure de la page Détails et à sa tuile de la pluie (vigie-api#289) : la porter
    à la fenêtre d'un jour est une suite ;
  - la frise des jours garde ses blocs et ses signes à l'heure, la page « 72 heures » ses barres.
- **Tests** : `test_ciel_frises.cpp` (`la_pluie_tranche_par_tranche`, `les_tranches_de_la_barre`, `le_signe_d_une_tranche` ; la
  règle des quarts d'heure mise à jour) et `test_visuel_sous_nuage.cpp` (la largeur d'une goutte), avec
  leurs mutations.
- **Rouvrir si** : Vigie change le pas ou l'horizon de `rain_nowcast` ; la carte change sa règle de la pluie ; Axel juge la barre
  ou les quantités trop chargées sur l'écran réel.
