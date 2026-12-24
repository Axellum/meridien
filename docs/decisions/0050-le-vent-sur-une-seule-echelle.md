# ADR-0050 — Le vent sur une seule échelle, celle de Beaufort

> **English summary.** Wherever the strength of the wind has a colour, it now takes one scale of six steps, forces 4 to 9 of Beaufort
> (from 20, 29, 39, 50, 62 and 75 km/h), instead of four different rules. The band under the sky takes the darker tones, with white
> text on it; the glass pills, the days and the "72 hours" and "day" pages take the lighter ones for the figure and its arrow. A gust
> is read on the same scale, with its own speed. The exact speed decides, not the rounded figure: 28.6 km/h is written "29" and stays at
> the first step. Under 20 km/h: the colour of the text. Same steps, tones and rule as the Vigie card for Home Assistant (vigie-api#493,
> its version 1.8.0). Status: **accepted** (Axel's choice of 2026-12-20, "variant C"; first step grey-blue instead of teal, 2026-12-23);
> seen on the Waveshare 7B on 2026-12-24 (`d0312ba`), the six steps not one by one.

- **Statut** : **acceptée**, choix d'Axel du 20/12/2026 (« variante C » d'une planche de trois) ; le premier palier en gris-bleu au lieu du turquoise, choix du 23/12/2026. Vue sur la 7B le 24/12/2026.
- **Amende** : l'[ADR-0033](0033-page-72-heures-ciel-dessine.md) (rafale jaune dès 60 km/h sur la page « 72 heures »),
  l'[ADR-0041](0041-pluie-vent-et-lune-du-ciel.md) (huit paliers de la bande) et
  l'[ADR-0046](0046-report-de-la-carte-du-20-decembre.md) (rafale jaune dès 60 km/h, orange dès 80).
- **Vu sur** : Waveshare 7B, `d0312ba`, 24/12/2026 : affichage approuvé par Axel ; la force du vent ce soir-là n'a pas été relevée, donc les six paliers n'ont été vus un par un que sur le rendu du PC. Tests du noyau.

## Contexte

Le même vent avait une couleur différente selon l'endroit : 20, 30, 40 et 60 km/h (turquoise, bleu, violet, magenta) pour les chiffres
et le fond de la bande, une rafale jaune dès 60 km/h sur les pages « 72 heures » et « jour », une flèche bleue ailleurs, et la frise des heures sans bande suivait la même rafale. Le noyau gardait
aussi deux règles que plus rien ne dessinait : huit paliers de bande et une rafale jaune puis orange. Le bleu disait à la fois « vent »
et « pluie », et rien ne séparait 60 de 90 km/h.

## Décision

Une échelle, `visuel::PALIERS_VENT_KMH` et `visuel::palier_vent` (`visuel_echelles.hpp`). La vitesse exacte décide, au dixième, et non le chiffre
arrondi : 28,6 km/h s'écrit « 29 » et reste au premier palier. C'est la règle de la carte, du site et de l'appli de Vigie : la même heure a
ainsi la même couleur partout.

| km/h | Beaufort | chiffre, thème du ciel | chiffre, thème clair | bande |
|---|---|---|---|---|
| moins de 20 | 0 à 3 | couleur du texte | couleur du texte | `#2E3A4E` |
| 20 à 28 | 4 | `#A6C8C4` | `#476B72` | `#4C6266` |
| 29 à 38 | 5 | `#E3CF63` | `#8A6A00` | `#6D6330` |
| 39 à 49 | 6 | `#F4A64A` | `#B45309` | `#845A28` |
| 50 à 61 | 7 | `#F68D73` | `#C42B2B` | `#9C4D3A` |
| 62 à 74 | 8 | `#F58AA2` | `#B3123F` | `#A83E55` |
| 75 et plus | 9 et plus | `#E18FD3` | `#A21CAF` | `#99448A` |

1. **Les chiffres et leur flèche** (`visuel::couleur_vent`, `ThemePrincipal::vent_force`) : les pastilles de verre, les jours, la page
   « 72 heures » et la fenêtre d'un jour. Les deux autres thèmes sombres gardent les teintes choisies ; dans le thème du ciel, les trois
   dernières (`#F4795A`, `#F0587A` et `#D45FC0`) sont éclaircies par pas de 5 % jusqu'à 4,5:1 sur ses cartes, comme le fait la carte de
   Home Assistant (`readableOn`). Le verre des pastilles est sombre dans tous les thèmes : ses chiffres sont ceux du thème du ciel.
2. **La bande** (`ciel_frises::teinte_vent`) : les mêmes teintes, assombries, sur le vent ou 60 % de sa rafale quand elle est plus
   forte. Tout ce qui est écrit dessus est blanc (5,9:1 au moins).
3. **La rafale** se lit sur la même échelle, avec sa propre valeur.
4. **Une valeur inconnue** n'a ni texte ni couleur ([ADR-0045](0045-pas-de-tiret-a-l-accueil.md)). Une météo périmée grise le vent écrit sur les cartes, avec le
   thème ; pas la bande, les pastilles ni les pages « 72 heures » et « jour », qui gardent leurs teintes comme le ciel où elles sont posées.

## Ce qui ne change pas

- Le bleu qui nomme la grandeur « vent » (l'icône des tuiles de la page Détails et de la fenêtre d'un jour, la flèche des anciennes
  dispositions) : il ne dit pas une force.
- L'alerte de l'écran « vent fort » (rafale à 60 km/h) : c'est un seuil d'alerte, pas une couleur de l'échelle.

## Conséquences

- Sur les pages « 72 heures » et « jour », et dans la frise des heures sans bande, une rafale de 60 km/h ne teinte plus le chiffre du vent, qui n'a que sa propre force ; la
  rafale n'y est pas écrite heure par heure.
- Le premier palier est un gris-bleu discret : proche du gris d'un vent de moins de 20 km/h, il s'en distingue encore. Écart ΔE2000
  calculé le 23/12/2026 (sous 5, deux couleurs se confondent) : 12,7 au moins dans les thèmes sombres, 16,2 dans le thème clair et
  16,9 sur la bande ; 10,6 avec le gris d'une météo périmée du thème clair. L'œil sur l'écran réel reste à juger.

## Ce qui rouvrirait la décision

Un changement de l'échelle de Vigie : les deux doivent rester les mêmes.
