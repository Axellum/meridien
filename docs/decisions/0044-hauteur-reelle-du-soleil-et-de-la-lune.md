# ADR-0044 — La hauteur réelle du soleil et de la Lune dans les frises de l'accueil B

> **English summary.** On 15/12/2026 the Vigie card for Home Assistant (`vigie-card.js`, vigie-api#297 and #299) started to draw the
> real height of the sun and of the Moon, and Axel validated it on screen. Axel chose "B days, D hours" for home screen B. In short:
> - **The scale**: `ref` = min(90, 90 − |latitude| + 23.44)°, the height of the highest day of the year at the place. A height is its
>   elevation over `ref`, kept between 0 and 1. The sun arc is that height, no longer a parabola of a fixed height.
> - **Two dotted lines** behind each arc: the 21 June sun (gold) and the 21 December sun (blue) on the same clock, midnight to
>   midnight, one point every quarter hour; the other way round south of the equator (the colour follows the role, high or low).
> - **Hours frieze only**: the band is 62 units high (it was 34), the sun curve of the temperatures moved up by 28 to leave it room;
>   a line at 30° and 60° with its figure when the sun can reach it; the day's maximum in degrees at the top of the arc.
> - **The Moon** (already read and drawn since ADR-0041, so this is a change of height, not an addition): `moon.passes[].altitude_deg`
>   is the height at the transit; the path between rise and set follows sin h = sin alt · (cos H − cos H0) / (1 − cos H0) with
>   H = 14.49°/h; same scale as the sun, held at 1.2 of the band at most; the disc is exactly on the top of its arc, at the transit
>   instant, at any height (a Moon higher than the sun's highest day goes up to a tenth over the band: held inside it, the disc sat
>   under its arc, vigie-api#300, 15/12/2026); its degrees are written beside it in the hours frieze. Without `altitude_deg` the old
>   drawing stays.
> - **The light area** (ADR-0040) follows the new arc by itself: it was already "share of sun × height of the curve".
> - **Not changed**: the "72 heures" page and the day window keep the parabola (they do not get the heights); the rain bar keeps its
>   28 units. Status: **proposed**. Seen on host tests and PC renders; not flashed when written.

- **Statut** : **proposée**, écrite le 15/12/2026 :
  - d'après la carte Vigie de Home Assistant (dépôt `vigie_api`, `vigie-card.js`, fonctions `skyModel`, `sunElevation`,
    `sunReferences`, `skyPaint`, `moonHeight` et `moonPaint` ; vigie-api#297, `main` `3dc0193`, puis #299, `81b183b`) ;
  - d'après le choix d'Axel du 15/12/2026 pour Méridien : « B jours, D heures ».
- **Vu sur** : le 15/12/2026, branche `claude/soleil-hauteur-reelle` depuis `main` `78417cb`, **aucune carte** : non flashée, non vue sur
  l'écran de la 7B ;
  - tests du noyau sur le PC (`test_ciel_hauteurs`, 16 tests, avec `test_ciel_frises`, `test_visuel_ciel72` et toute la suite),
    compilés et exécutés avec AddressSanitizer et UBSan ;
  - rendus du banc PC (`tools\rendre.ps1 -Scene vigie_point`, 1024x600, en français) des vraies réponses de Vigie de Lorient,
    Biarritz, Adélaïde, Fort-de-France, Oslo et Strasbourg : on y voit les arcs à leur vraie hauteur, les deux pointillés, les
    graduations de 30° et 60° et la Lune avec ses degrés ; 0 texte qui déborde ;
  - compilée pour la 7B ; le coût du calcul sur le P4 n'est pas mesuré.

## Contexte

Les frises de l'accueil B dessinaient l'arc du soleil comme une parabole de hauteur fixe : la même en juin et en décembre. La carte de
Vigie pour Home Assistant montre depuis le 15/12/2026 la vraie hauteur, et Axel a demandé la même chose sur Méridien. À Lorient
(47,7483 N, 3,37 W), le soleil de midi culmine à 18,9° le 21 décembre et à 65,7° le 21 juin : l'arc doit le dire.

Méridien lisait déjà `moon.passes` et dessinait déjà la Lune (ADR-0041), avec `altitude_deg` rangée dans `PassageLune::hauteur_dix_deg`
mais sans s'en servir : la Lune montait toujours aux quatre cinquièmes de la bande.

## Décision

1. **Une échelle** : `ref = min(90, 90 − |latitude| + 23,44)°` (`ciel_hauteurs::ref_dix`), la hauteur du jour le plus haut de l'année au
   lieu. La hauteur du soleil est son élévation sur `ref`, bornée entre 0 et 1, puis multipliée par la hauteur de la bande ; celle de la Lune est bornée
   à 1,2 (voir le point 5).
2. **Le soleil** : un tableau d'élévations au quart d'heure, calculé une fois par composition du ciel (`ciel_hauteurs::composer`, dans
   `ciel_frises::composer`), jour par jour : l'élévation sur le modèle d'un jour (déclinaison de son midi solaire, angle horaire de 15°
   par heure) entre le lever et le coucher de la NOAA (`ecran/soleil.hpp`), qui donnent le midi solaire. L'arc est nul au lever et au
   coucher, il culmine à midi. Un jour sans lever ni coucher (nuit ou jour polaire) n'a pas d'arc.
3. **Deux jours de référence** : le 21 juin et le 21 décembre de l'année du ciel, sur la même horloge (minuit à minuit, avec le
   décalage du fuseau du début du ciel), un point par quart d'heure, élévation de la NOAA (`soleil::hauteur_deg`). Au sud, le plus
   haut de l'année est le 21 décembre : la couleur suit le rôle (or pour le plus haut, bleu pour le plus bas), comme la carte.
   Dessin : derrière l'arc, pointillé de 2 unités de trait pour 3 de vide accroché à l'axe (il ne glisse pas), 1,1 unité d'épaisseur,
   60 % d'opacité, rien sous 4 ‰ de l'échelle.
4. **La frise des heures seule** a une bande plus haute (62 au lieu de 34), des graduations à 30° et 60° quand le soleil y monte (un
   trait blanc à 20 %, les chiffres sur le bord gauche) et le maximum du jour en degrés au sommet de l'arc. La courbe des températures
   descend de 140 à 112 en haut (de 207 à 179 en bas) : la place prise par la bande. La frise des jours ne reçoit que l'arc et les
   pointillés (pas de place pour des chiffres).
5. **La Lune** : un tableau par passage, 33 points (16 pas du lever au transit, 16 du transit au coucher : le transit n'est pas au
   milieu), `sin h = sin alt · (cos H − cos H0) / (1 − cos H0)` avec `H = 14,49°/h` et `H0` l'angle horaire du lever ; même échelle
   que le soleil, bornée à 1,2 de la bande (la Lune monte à 28,6° de l'équateur, le soleil à 23,44° : une pleine Lune d'hiver dépasse la
   bande d'un dixième, jusqu'à 1,08 à 48° N) ; le disque est **exactement sur le sommet de son arc**, à l'instant du transit (pas au milieu
   du lever et du coucher : les deux demi-passes ont des durées différentes) et à toute hauteur, il n'est plus tenu dans la bande ; ses
   degrés sont écrits à côté dans la frise des heures.
   *Corrigé le 15/12/2026 (vigie-api#300) :* tenu dans la bande et l'arc bloqué à 1, le disque restait sous le sommet de l'arc et la Lune
   semblait descendre par rapport à sa parabole (constat d'Axel sur Home Assistant) ; l'arc n'est plus aplati. Sans `altitude_deg`, l'ancien dessin (quatre cinquièmes de la bande au sommet).
6. **Le calcul** : en nombres à virgule, une seule fois par composition ; au dessin, des entiers seulement (le P4 n'a pas de double
   matériel). Le noyau reste pur (`components/core/include/ecran/ciel_hauteurs.hpp`).
7. **Pages inchangées** : « 72 heures » et la fenêtre d'un jour ne posent pas `Trame::hauteurs` : parabole d'avant, au pixel.

## Conséquences

- L'aire de lumière (ADR-0040), « part de soleil × hauteur de la courbe », suit l'arc réel sans autre changement.
- La barre de pluie du pied du ciel garde ses 28 unités ; la carte la fait grandir avec la bande. À regarder sur la dalle.
- `Frises` pèse environ 4,7 Ko de plus (`ciel_hauteurs::Hauteurs`) : à vérifier avec `tools/pile_statique.py` et sur la carte.
- Le coût du calcul sur le P4 (un jour par jour du ciel, 33 points par passage de Lune, 194 points de référence) n'est **pas mesuré**.

## Ce qui rouvrirait la décision

- Le coût mesuré du calcul sur le P4 si une composition dépasse le budget du fil d'interface.
- Une carte Vigie qui change l'échelle ou la formule de la Lune.
- Axel qui voudrait les degrés ou les graduations sur la frise des jours, ou la hauteur sur la page « 72 heures » et la fenêtre d'un jour.

## Alternatives écartées

- **Garder la parabole et ne dessiner que les pointillés** : l'arc de décembre aurait continué à monter aussi haut que celui de juin.
- **Un tableau d'élévations par jour de référence calculé au dessin** : des doubles à chaque colonne, trop lourd sur le P4.
- **Les graduations et les degrés sur la frise des jours** : pas de place ; le choix d'Axel est « B jours, D heures ».
