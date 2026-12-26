# ADR-0053 — Le brouillard mesuré près d'ici

> **English summary.** The home screen says "Fog measured / 6 km away, 08:24" while a nearby ground station measures fog
> (`measured_fog` of Vigie, vigie-api ADR 0123). Weather models often miss radiation fog. The distance and the time always stay
> with it: it is a measure made elsewhere, not the weather of the place. It is silent past the age given by Vigie (30 minutes),
> with any other status, and with the other providers. The distance is worked out on the device, from the chosen place.
> Status: **proposed**; the owner has yet to judge the drawing.

- **Statut** : proposée le 26/12/2026 ; le rendu attend le choix du propriétaire du projet.

## Le constat

Le soir du 25/12/2026, il y avait du brouillard et l'écran n'en disait rien. Le 26/12/2026 à 8 h 25, Vigie donnait pour Toulouse un ciel
couvert (code 3), alors que la station de Blagnac, à 6 km, mesurait 250 m de visibilité. Vigie donne cette mesure depuis la veille ; Méridien
ne la lisait pas.

## La décision

1. Une ligne sous l'heure de l'accueil, dans la case « Maintenant » : « Brouillard mesuré », puis « à 6 km, 8 h 24 ». Sous la pluie quand il
   y en a une, à sa place sinon. En portrait, à droite de la température.
2. Seulement si `status` vaut `fog`, avec la position de la station, l'heure et l'âge permis. « Pas de brouillard », « pas de mesure » ou un
   champ absent : rien à l'écran (ADR-0045).
3. Elle se tait passé `max_age_minutes`, y compris pendant une coupure, et si la mesure est datée de plus de 5 minutes après l'horloge.
4. La distance est calculée sur l'appareil, depuis le lieu choisi : `distance_km` part du nœud de la grille demandé, jusqu'à 3,5 km du lieu
   (ADR-0047). Sous 500 m, « à moins de 1 km ».
5. Le ciel dessiné et l'icône ne changent pas : une station à 15 km ne dit pas qu'il y a du brouillard ici.

## Ce que cela ne fait pas

France métropolitaine seulement, là où une station qui mesure la visibilité est assez proche. Pas d'alerte ni de prévision de brouillard.
