# ADR-0054 — Trois styles de frises sur l'accueil

> **English summary.** The hours and days strips of home screen B can be drawn in three styles, those of the Vigie app: the *drawn sky*
> (unchanged, the default), *Clouds* (icon, clouds by layer, temperature curve, light and rain) and *Classic* (one tile per hour and per
> day, no curve). One setting, `style_frises`, for both strips, on the screen and on the settings page. Same tiles, golden headers, wind
> band, warning ribbons and badges in the three. The "now" box and the "72 hours", "day" and "14 days" pages do not change. Outside the
> drawn sky, its two pictures are given back. Status: **proposed**; seen on host tests and PC renders, not on a board.

- **Statut** : **proposée**. Axel a accepté le 27/12/2026 qu'on développe les deux styles, sans les mettre en service ; il n'a pas encore jugé le rendu final.
- **Complète** : l'[ADR-0039](0039-ciel-des-frises.md) (le ciel dessiné), qui reste le réglage de départ.
- **Vu sur** : tests du noyau et rendus du PC ; aucune carte.

## Contexte

L'appli Vigie laisse choisir entre plusieurs dessins des heures et des jours. L'écran n'en avait qu'un, le ciel dessiné. La règle donnée par
Axel : reprendre ce qui existe dans l'appli, ne rien inventer, et garder l'accueil actuel comme réglage de départ.

## Décision

1. **Un seul réglage**, `style_frises` (`ciel`, `nuages`, `classique`), pour les heures et les jours : écran de réglages, page web et
   `PUT /api/display`. En NVS, l'indice de `ciel_choix::Style` ; une valeur abîmée revient au ciel dessiné.
2. **« Nuages »** reprend les briques des frises d'avant le ciel (ADR-0032) et de la page « 14 jours » : l'icône, les nuages par étage, la
   courbe, la ligne de la lumière et la pluie. La lumière s'écrit une fois par jour, à l'heure la plus claire de ce jour parmi toutes les
   heures connues, pas parmi celles à l'écran : elle ne saute pas quand la frise glisse.
3. **« Classique »** : une tuile par heure et par jour (icône, température, pluie, soleil, vent), sans courbe.
4. **Commun aux trois** : les cases, leurs en-têtes, le vent, les rubans, badges et cadres d'alerte, l'éclair d'orage. La case
   « Maintenant » et les pages « 72 heures », « jour » et « 14 jours » ne changent pas.
5. **Rien de plus lourd que le ciel** : aucune image propre à ces styles. Hors du ciel dessiné, les images du ciel des heures et des jours
   sont rendues à la mémoire.

## Ce qui n'est pas repris de l'appli

La chance de pluie, l'indice UV et la neige en centimètres : l'écran ne les reçoit pas pour chaque heure et chaque jour.
« Pluie du ciel » n'a d'effet que sous le ciel dessiné.
