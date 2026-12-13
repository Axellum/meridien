# ADR-0042 — Les frises de l'accueil B en cases, comme la carte Vigie de Home Assistant

> **English summary.** On 13/12/2026 Axel asked for the two friezes of home screen B "almost like the Home Assistant integration"
> (the "drawn sky" style of the Vigie card, vigie-api main `3ff1afa`), with balanced heights for the hours and the days. He chose
> proposal **A · 6 h, 5 days** on a board of four PC renders. In short:
> - **One case per hour and per day**, 2 px apart, rounded corners (9 px for the hours, 10 px for the days and for "now"); the sky
>   runs under a small header down to the wind, and the curve, the figures, the sun's arc and the Moon sit on it.
> - **Each header is tinted gold by the sunshine**: an hour by its light against a clear sky (nothing under 30 %, full from 80 %)
>   times its share of ten-minute steps with the sun up; a day by its sunshine hours over its daylight; no more "☀ x h" in the days'
>   headers (`ecran/entete_soleil.hpp`).
> - **A new day in the hours**: its first hour's header says the day ("Thu") in the accent colour, with a dashed line before it.
> - **The "now" case** (two columns wide): the exact time in its header, the temperature to a tenth, the light in W/m² in gold, the
>   wind and its gust, an accent frame around the whole case.
> - **The days start tomorrow** (today is in the hours); a tap on a day still opens that day.
> - **A rain legend** above the days: the eight radar steps, "0.1 · 1 · 4 · 16 · 32+ mm/h".
> - **Heights on the 7B (1024x600)**: hours 276 px, legend 18 px, days 274 px.
>
> The rain amounts under each hour case (H6) belong to the rain lot (ADR-0041), not to this one. Status: **proposed**. Seen on PC
> renders only; not flashed when written.

- **Statut** : **proposée**, écrite le 13/12/2026 :
  - d'après la demande d'Axel du même jour (« je veux les graphes quasiment comme sur l'intégration HA, et rééquilibre les hauteurs
    des prévisions heures et jours ») et la carte Vigie de Home Assistant (dépôt `vigie_api`, `vigie-card.js`, `main` `3ff1afa`) ;
  - d'après le choix d'Axel « A · 6 h, 5 jours » parmi quatre propositions rendues sur la 7B (planche
    `brouillons/vigie-carte-ha/meridien-b/png/` du dépôt 00ProjetTab, hors de ce dépôt).
- **Remplace** dans l'ADR-0039 : le verre de la carte des heures, aujourd'hui encadré dans la frise des jours et son passé éteint,
  les heures de soleil écrites dans l'en-tête des jours, les coins fixes de la bande du glissé (ADR-0035) posés sur la frise.
- **Vu sur** : rendus du banc PC (`tools\rendre.ps1`, LVGL 9.5.0) le 13/12/2026, branche `claude/frises-cases` sur le travail de
  l'ADR-0041, en français :
  - scène `vigie_point` (six vraies réponses de Vigie de `test/host/donnees/`, glissés compris) en 1024x600 et en 600x1024 ;
  - scène `toucher_heures` en 1024x600 (le jour touché est celui de la colonne, ses contrôles passent) ;
  - esquisse `principal -Variante refonte` en 600x1024 et en 1280x720 ;
  - aucun texte ne déborde (contrôle de place).
  - **Aucune carte** quand cette page est écrite.

## Contexte

L'accueil B (ADR-0039, ADR-0041) dessine ses deux frises comme un ciel continu : la frise des heures sur le verre d'une carte, la
colonne « maintenant » à sa gauche, la frise des jours à fleur de son rectangle, aujourd'hui en premier et encadré. Sur la 7B, la
frise des jours (environ 365 px) prend presque le double de celle des heures (environ 195 px).

La carte Vigie de Home Assistant fait le même ciel découpé en cases, une par heure et par jour, chacune avec son en-tête teinté par
le soleil. Axel veut le même dessin sur l'écran, et les deux frises à peu près de la même hauteur.

## Décision

1. **La disposition** (`ecran/accueil_b.hpp`, noyau pur) :
   - la frise des heures fait 276 unités de haut ; la case « maintenant » prend deux colonnes ; une colonne d'heure fait au moins
     84 unités : 6 heures visibles sur la 7B, 5 en 600x1024, 7 en 1280x720 ;
   - sous elle, 8 unités d'écart, puis la légende de la pluie (18 unités), puis la frise des jours, jusqu'en bas (274 px sur la 7B) ;
     5 jours visibles, le reste au glissé (ADR-0035).
2. **Les cases** : chaque colonne est une case, à 2 unités de ses voisines de chaque côté, coins de 9 (heures) ou 10 (jours,
   « maintenant ») ; en haut un en-tête opaque de 19 (heures) ou 22 (jours) unités, coins de 7 ou 8 ; le ciel dessous, jusqu'en bas de
   la case. Sans ciel (pas de prévisions), chaque case a son verre. La carte des heures n'a plus de verre.
   - **Au repos**, l'image de chaque ciel est masquée case par case (`calque::couverture_case`, testé dans `test_frises_calque.cpp`).
   - **Au glissé**, chaque tranche de la bande trame son ciel, puis le fond de l'écran revient entre les cases et se fond dans leurs
     coins, par le même calcul ; la bande n'a plus de coins fixes : les coins des cases glissent avec elles.
3. **La teinte des en-têtes** (`ecran/entete_soleil.hpp`, testé dans `test_entete_soleil.cpp`) : un verre sombre qui tire vers l'or
   avec la part du soleil (la carte : `headGlass`, `hourSun`) :
   - une heure : sa lumière sur celle d'un ciel clair, lue comme du soleil (rien sous 30 %, plein dès 80 %), fois la part de ses six
     pas de dix minutes où le soleil est levé ;
   - un jour : ses heures de soleil sur la durée du jour ; plus de « ☀ x h » dans les en-têtes des jours.
4. **Le changement de jour dans les heures** : l'en-tête de sa première heure dit le jour (« Jeu ») dans l'accent, et un trait
   pointillé blanc à 35 % le précède, de l'en-tête au bas de la case.
5. **La case « maintenant »** : l'heure exacte dans son en-tête (teinté par le soleil de l'heure en cours), la température au dixième,
   la lumière en W/m² en or au pied du ciel (dès 1 W/m²), le vent et sa rafale, un cadre de l'accent à 80 % autour de toute la case.
   La courbe des températures part de son milieu, comme la carte (un point au milieu de chaque case).
6. **Les jours commencent demain** : la frise des heures montre déjà aujourd'hui. Un appui sur un jour ouvre toujours ce jour-là
   (`ui_principal_jour_sous` rend sa colonne plus un ; la scène `toucher_heures` le vérifie).
7. **La légende de la pluie**, au-dessus des jours, à droite : un carré par palier du radar (`ciel_frises::Palette::pluie_ciel`) et
   ses seuils « 0,1 · 1 · 4 · 16 · 32+ mm/h » (la virgule ou le point selon la langue).

## Conséquences

- La frise des jours perd environ 90 px sur la 7B et celle des heures en gagne environ 80 : la courbe des heures a la place de la
  carte, les jours gardent la leur.
- La pluie de chaque heure écrite sous sa case (« 0,2 mm », écart H6) reste au lot de la pluie (ADR-0041) : elle n'est pas dans ce
  lot.
- Non vérifié : l'effet sur une carte (aucun flash quand cette page est écrite), le temps de préparation des images au repos et
  des tranches du glissé avec le découpage en cases.
