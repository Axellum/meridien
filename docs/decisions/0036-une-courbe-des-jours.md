# ADR-0036 — La frise des jours : une seule courbe, la température heure par heure

> **English summary.** The days frieze of home screen B and the "14 jours" page no longer draw two curves (one point per day for the
> high, one for the low): **one curve goes through the temperature of every hour** that Vigie forecasts (`temp_hourly` of `/v1/point`,
> 336 hours, read into `Previsions::serie_temp_dix`), so the screen shows **when** the day is coldest and warmest. It is drawn like the
> hourly curve: a green line with a veil under it; a circled point and a label only at the **turning points** of the curve (zigzag: the
> curve must move away by at least 1.5 °C), at their real hour; a dark band behind the curve for each **night** (sunset to sunrise at the
> place, day by day). The curve covers the **whole days** the series gives, from the current hour to the first hole of more than three
> unknown hours; the days after keep their high and low, as before. Without a series (a Vigie from before 10/12/2026, the Open-Meteo
> fallback, a series that does not reach the end of today) the frieze is the one from before, **to the pixel**. Nothing is guessed from a
> day's high and low (measured on Paris on 10/12/2026: up to 3.9 °C off, and 3 days out of 7 had their extreme at midnight or 11 pm).
> The curve is built once over the whole series at the band's column edges, so it is the same at rest, while dragging (ADR-0035, modes A
> and B) and in any slice of the layer. Status: **proposed**; seen on PC renders, first with a **rebuilt** Paris series, then on the
> **real** series of Paris and Lorient once Vigie served it (deployed on 10/12/2026); flashed on the Waveshare 7B on
> 10/12/2026 (`d23409b`): it starts and reads the series, stack and drag cost measured; **Axel looked at it on the 7B and approved it** (« c'est bon sur
> la 7B, merge la 70 »).

- **Statut** : **proposée**, écrite le 10/12/2026 après le choix d'Axel du même jour (« Oui, 1 avec A ») : la solution 1 (la vraie courbe,
  fournie par Vigie) et le dessin A de la planche (`brouillons/meridien-refonte/une-courbe/planche_une_courbe.png` du dépôt 00ProjetTab,
  hors de ce dépôt). Le 10/12, après l'avoir regardée sur la 7B : « c'est bon sur la 7B, merge la 70 ».
- **Vu sur** : rendus du banc PC (`tools\rendre.ps1`) le 10/12/2026, LVGL 9.5.0, 1024x600 et 1280x720, sur la vraie réponse de Vigie pour
  Paris du 10/12/2026 à 10 h 49 dont la série `temp_hourly` est **reconstituée** (les 71 heures de `hourly`, puis les relevés toutes les
  3 heures de `medium_hourly` : 104 heures connues sur 169, sept jours) : l'accueil, la frise glissée, sous le doigt et à sa butée, la page
  « 14 jours ». Puis, Vigie déployée, sur de **vraies** séries : la réponse de Paris du 10/12/2026 à 13 h 18 (336 heures connues : la
  courbe traverse les 14 jours) et Lorient, recapturée à 13 h 29 dans `test/host/donnees/` (scène `vigie_point`, 56 rendus). Les quatre
  autres réponses enregistrées datent d'avant `temp_hourly` et rendent les deux courbes, comme avant. **Flashée sur la 7B** le 10/12/2026 (voir « Sur une
  carte » plus bas) ; **Axel l'a regardée sur la 7B et l'a validée** (« c'est bon sur la 7B »).
- **Côté Vigie** : `temp_hourly` est ajoutée par vigie-api#265 (fusionnée le 10/12/2026), **déployée** sur le serveur public le
  10/12/2026 à 13 h 17 (`ff2f225`). Un écran sans ce firmware garde ses deux courbes ; ce firmware sur une Vigie plus ancienne aussi.

## Contexte

La frise des jours de l'accueil B (ADR-0032) et la page « 14 jours » (ADR-0034) traçaient deux courbes, par la maximale et la minimale de
chaque jour. Axel voulait une seule courbe, « comme dans la prévision par heure » : plus légère, plus lisible, et surtout plus précise, pour
lire **quand** dans la journée il fera le plus froid et le plus chaud. Meridien n'avait la température heure par heure que sur 72 heures.
Vigie l'a sur 14 jours (elle la télécharge chez Open-Meteo) mais n'en gardait au-delà de 72 heures que la pluie, les nuages et la lumière.

Une courbe devinée à partir du minimum et du maximum (le plus froid au lever, le plus chaud à 14 h), comparée à la vraie courbe de Paris le
10/12/2026 : 0,3 à 1,8 °C d'écart moyen selon le jour, jusqu'à 3,9 °C, et 3 jours sur 7 ont leur extrême à minuit ou à 23 h (vendredi : 10 °C
à minuit, 6 °C à 23 h, la température baisse toute la journée).

## Décision

1. **La donnée** : Vigie envoie `temp_hourly` (336 températures heure par heure, la même forme courte que `rain_hourly`) ; Meridien la lit
   dans `visuel::Previsions::serie_temp_dix`, alignée sur les autres séries. Rien n'est reconstruit si elle manque.
2. **Le calcul est dans le noyau pur** (`components/core/include/ecran/courbe_jours.hpp`, testé par `test/host/test_courbe_jours.cpp`,
   mutations dans `test/host/mutations_courbe_jours.py`) :
   - les heures connues de l'heure en cours à la fin de la dernière colonne (`heures_connues`) ;
   - la courbe les relie jusqu'au premier trou de plus de trois heures inconnues de suite (`heures_reliees`) et ne garde que les jours
     qu'elle traverse **entiers** (`colonnes_traversees` : la fin du jour n'est pas plus loin que trois heures inconnues après sa dernière
     heure) ; les jours suivants gardent leur maximale et leur minimale (`sur_la_courbe`) ;
   - les sommets et les creux : une alternance (zigzag), un extrême n'est dit que si la courbe s'en éloigne ensuite d'au moins 1,5 °C
     (`tournants`, `SEUIL_TOURNANT_DIX`) ; la température du moment (le premier point) n'est jamais étiquetée ;
   - l'échelle : au moins 6 °C d'amplitude, comme les deux courbes ; chaque heure est placée dans la colonne de son jour, à sa part de la
     durée du jour (un jour de 23 ou 25 heures au changement d'heure garde ses heures dans sa colonne) ;
   - les nuits du coucher au lever, au lieu, **chaque jour avec son propre soleil** (`soleil::lever_coucher_e5`), coupées au jour de la
     colonne ; ni nuit dans un jour polaire, une nuit entière dans une nuit polaire ;
   - les étiquettes rangées dans l'ordre des heures : ramenées dans la frise, une étiquette qui en chevaucherait une autre n'est pas
     posée, ni son point (`ranger_etiquettes`) ;
   - la courbe lissée sans bosse (monotone par morceaux) : la courbe monotone des frises, rendue générique
     (`accueil::CourbeMonotoneDe<N>`), sur 336 points au lieu de 16.
3. **Le dessin, celui de la planche A** (`main/ui_frises.cpp`) : un trait de 3,2 unités dans la couleur de la courbe des maximales ; dessous,
   un voile de sa couleur, 26 % au haut de l'échelle et rien 26 unités sous son bas ; un point cerclé à chaque sommet et chaque creux, la
   température au-dessus d'un sommet (police des maximales), au-dessous d'un creux (police des minimales), dans la couleur de la
   température ; derrière la courbe, chaque nuit est une bande sombre, un nouveau rôle de la palette des frises, `PaletteFrises::nuit`
   (thèmes sombres : `#0A1120` à 30 %, la planche ; thème clair : `#12171C` à 7 %, sans esquisse claire). Les jours que la courbe ne
   traverse pas sont dessinés comme avant (deux courbes, leurs points, leur bande).
4. **Avec le glissé (ADR-0035)** : la courbe est construite **une fois sur toute la série**, aux bords des colonnes de la bande
   (`glisse::bord`) décalés comme la fenêtre ; elle est donc la même au repos, sous le doigt et dans chaque tranche de la bande du calque,
   et n'est tracée qu'entre les bords de la fenêtre. L'échelle d'une fenêtre se calcule comme avant sur les extrêmes de ses colonnes : les
   extrêmes des heures pour les jours que la courbe traverse (`echelle_de_colonne`), la maximale et la minimale pour les autres ; le
   mélange entre deux fenêtres pendant le glissé ne change pas. En mode B, la courbe, son voile et ses étiquettes sont dessinés en direct
   par-dessus la bande ; en mode A, dans la bande, par tranches, les étiquettes bornées à la bande. Les nuits sont des formes de la bande.
   La clé de la bande (`cle_bande`) comprend les heures et les nuits. Seules les étiquettes dont le point est dans la frise sont posées :
   en glissant, une étiquette part avec son point.
5. **La page « 14 jours »** prend la même série et le même dessin (`main/ui_jours14.cpp`), à l'échelle de ses quatorze colonnes.
6. **La mémoire** : la série (6 648 octets) et la trace d'une courbe (environ 9,1 ko : 336 points, la courbe, les étiquettes) vivent dans
   l'état de l'accueil B (`malloc`, en PSRAM au-delà de 256 octets ; une série et deux traces, la seconde pour une tranche du calque,
   environ 24 ko) et dans celui de la page « 14 jours » (`lv_malloc`, une série et une trace, environ 15 ko) ; rien de gros sur la pile de
   la tâche LVGL. Le voile de la courbe est cuit dans **sa propre image** (`VOILE_COURBE_JOURS` sur l'accueil, une autre pour les tranches
   du mode A, une autre sur la page) : LVGL pose une image après le rappel qui l'a demandée, et un voile qui partagerait l'image de celui
   des deux courbes (une fenêtre qui montre les deux sortes de jours) la referait sous son dessin. Au banc, avant de les séparer : un
   accès à une mémoire rendue, 9 rendus sur 15 en mode A par tranches de 173 px ; après, aucun sur 40. Une fenêtre mêlée a donc trois
   images de voile au lieu de deux.

## Alternatives écartées

- **Lire les relevés toutes les 3 heures de Vigie en se présentant comme un client « web »** : rien à changer côté Vigie, mais seulement
  sept jours sur quatorze, 12 Ko de plus par requête, et un détournement. Bien pour un essai, pas pour durer.
- **Deviner la courbe sur l'écran** à partir du minimum, du maximum et du lever du soleil : elle invente l'heure du plus haut et du plus
  bas (mesuré ci-dessus). Écartée, même en secours : sans heures, la frise garde ses deux courbes.
- **Le dessin A2** (la même courbe, avec la maximale et la minimale de chaque jour) : plus de chiffres, qui se tassent aux changements de
  jour. **Le dessin B** (la courbe devinée) : voir ci-dessus.
- **Revenir aux deux courbes partout dès qu'un jour manque d'heures** : avec quatorze jours à glisser, la série de la plupart des sources
  s'arrête avant le dernier ; la courbe unique aurait presque toujours disparu.

## Ce qui n'est pas fait ou pas vérifié

- **Les autres réponses enregistrées** : seule Lorient a été recapturée avec `temp_hourly` ; Strasbourg, Oslo, Adélaïde et
  Fort-de-France gardent la météo du 09/12/2026, dont les tests vérifient des cas précis (pluie au radar, demi-heure), et servent de cas
  réel d'une Vigie d'avant le champ. Une série qui s'arrête avant la fin des 14 jours (Open-Meteo hors de France, outre-mer) n'a été vue
  qu'au banc, sur la série de Paris reconstituée (sept jours, puis les deux courbes).
- **Sur une carte** : flashée sur la Waveshare 7B (ESP32-P4 v3.2) le 10/12/2026 à 14 h 07, `d23409b` (`…-566-gd2340`). Elle démarre et
  lit Vigie (72 heures, 14 jours, série de 336 heures, celle des températures sans erreur) ; le journal n'a que les deux erreurs connues
  (`swap_xy`, `mac type`). Pile : `tools/pile_statique.py` donne 5 776 o au pire pour la chaîne des minuteurs LVGL (comme `main` avec
  #71) ; au journal, `taskLVGL` garde 2 440 o jamais utilisés au plus bas pendant la commande `frises`, `main` 3 300 o. Glissé des jours
  (`frises`, `calque_b_glisse_mouvement`) : 2 images de la dalle par mouvement en mode B (médiane 33,1 ms, une fois 3), 1 en mode A,
  comme avant la courbe unique (ADR-0035). **Vu par Axel** sur la dalle : « c'est bon sur la 7B ». La compilation pour la
  carte a trouvé ce que le banc ne voyait pas : GCC refusait un tampon de 8 octets pour « -12° » (`d23409b`).
- **Le thème clair** : la teinte des nuits n'a pas d'esquisse.
- **L'application aux autres écrans** (Tab5, carte Vigie de Home Assistant, site) : plus tard, sur la même donnée.

## Ce qui la remettrait en cause

Une courbe trop chargée pour être lue sur la 7B (alors : un seuil des sommets et des creux plus grand, ou un pas de 3 heures) ; un mode B
qui ne tiendrait plus trente images par seconde en glissant (alors : la courbe dans la bande, comme le mode A) ; une source sans heures sur
la plupart des jours (alors : la frise garde ses deux courbes, comme aujourd'hui).
