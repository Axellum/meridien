# ADR-0048 — Pas de tiret non plus sur la page Détails, les réglages et Bonjour ; les heures du soleil comme à l'accueil

> **English summary.** ADR-0045 hid unknown values on the home screen and left out, on purpose, the "Détails" page, the
> settings screen and the "Bonjour" screen. A comparison of the four Vigie clients on 21/12/2026 found dashes left only there
> on Méridien, and the sun's times written "07:12" where the Vigie card for Home Assistant writes "7 h 12". So:
> - **Détails**: an unknown tile (wind, rain, humidity, pressure, UV, sun, moon) is now empty instead of "—"; its unit and its
>   detail lines were already left out. `ecran/grandeurs.hpp` no longer has the `TIRET` constant.
> - **Settings**: a choice that is not set, a secret that is not set, an empty text show nothing instead of "—".
> - **Bonjour**: the clock shows nothing until the network time comes, instead of "-- h --" (the line under it says it waits).
> - **Hours**: the sunrise and sunset of the Détails page and of the 72-hour page, the day window's, and the "Données de …
>   · périmées" mention (home screen and Détails) are written like the home screen's other hours and the card: "7 h 12",
>   "8 h" in French, "07:12" in the other languages (`accueil::formater_heure_phrase`).
> - `test/host/controle_tirets.py` now reads these pages' files too (rules 1 and 2: no dash in a string, no `TIRET` name).
> Status: **proposed**; host tests and the dash check only, not seen on a board when written.

- **Statut** : **proposée**, le 21/12/2026. Le propriétaire a demandé de reporter sur Méridien les améliorations de la carte
  Vigie de Home Assistant ; une comparaison des quatre clients de Vigie (carte, appli, site, Méridien) le 21/12/2026 a relevé les
  derniers tirets de Méridien et l'écriture « 07:12 » des heures du soleil.
- **Vu sur** : aucune carte ; tests du noyau sur le PC et `controle_tirets.py`, qui refuse les huit tirets de `main` `72a22d1`
  (`grandeurs.hpp` : la constante et ses deux emplois ; `ui_reglages.cpp` : trois ; `ui_bonjour.cpp` : « -- h -- ») et passe après.
- **Amende** : l'ADR-0045 (« Pas concernés : l'écran des réglages, la page Détails, l'écran Bonjour ») et l'ADR-0020 (point 3,
  « une grandeur que la source ne donne pas est « — » »).

## Contexte

L'ADR-0045 a retiré le tiret de l'accueil le 20/12/2026, à la demande du propriétaire (« enlève le tiret »), et a laissé hors de
la règle, faute de les avoir revues, la page Détails, les réglages, la page de la mer et l'écran Bonjour. La carte Vigie de Home
Assistant n'écrit de tiret nulle part et écrit ses heures « 8 h », « 8 h 05 » ; l'accueil de Méridien aussi
(`accueil::formater_heure_phrase`). Il restait sur Méridien :

- la page Détails : « — » pour toute grandeur inconnue (`grandeurs.hpp`, constante `TIRET`), et le lever et le coucher en
  « 07:12 » ;
- les réglages : « — » pour un choix, un secret ou un texte absents (`ui_reglages.cpp`) ;
- l'écran Bonjour : « -- h -- » tant que l'heure du réseau n'est pas arrivée (`ui_bonjour.cpp`) ;
- la page 72 heures : le lever et le coucher en « 07:12 » ; la fenêtre d'un jour en « 8 h 00 » à l'heure pile ;
- la mention « Données de 07:52 · périmées ».

## Décision

1. **Page Détails** : une grandeur inconnue est masquée (valeur vide) ; comme avant, sans unité ni ligne de détail. La lune sans
   heure sûre, le soleil sans lever ni coucher du jour : masqués.
2. **Réglages** : le résumé d'un réglage sans valeur est vide (choix hors de la liste, secret non défini, texte vide).
3. **Bonjour** : sans heure, l'horloge est vide ; la ligne « Heure du réseau en attente » reste dessous. La clé de traduction
   « -- h -- » disparaît des six langues.
4. **Les heures du soleil et l'heure d'un relevé périmé** s'écrivent comme les autres heures de l'accueil : « 7 h 12 », « 8 h »
   en français, « 07:12 » ailleurs, à l'heure du lieu. Cela vaut pour la page Détails, la page 72 heures, la fenêtre d'un jour et la
   mention « Données de … · périmées » (accueil et Détails).
5. **Contrôle** : `controle_tirets.py` lit aussi les fichiers de ces pages (`AUTRES_PAGES`) avec ses règles 1 (aucun tiret dans
   une chaîne) et 2 (pas de nom `TIRET`). Sa règle 3 (une tuile lue sans `t.connue ? t.valeur : ""`) reste propre à l'accueil :
   sur la page Détails la valeur inconnue est vide à la source, et `.valeur` y nomme aussi la police des chiffres.

## Hors du périmètre

- **La page de la mer** : personne ne l'a revue ; elle reste hors de la règle.
- **L'heure de l'en-tête** des pages 72 heures et des frises (« Lyon · 14:32 ») : c'est l'horloge, pas une heure du soleil ; à
  revoir avec la grande horloge si le propriétaire le demande.
- La fenêtre « 14–22 h » d'une alerte (ADR-0045) : inchangée.

## Conséquences

- Une tuile inconnue de la page Détails n'affiche que son nom et son pictogramme ; un réglage sans valeur, que son nom.
- « 7 h 12 » est plus large que « 07:12 » : sur la page 72 heures, l'heure du lever ou du coucher passe déjà de l'autre côté de son
  point quand elle déborde du ciel ; la largeur de la pastille « Données de … · périmées » est mesurée sur son texte.
- Les captures d'écran de la documentation qui montrent « — » sur la page Détails datent d'avant.
