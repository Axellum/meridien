# ADR-0045 — Pas de tiret à l'accueil : une valeur inconnue est masquée

> **English summary.** On 20/12/2026 the owner chose, for the home page of the Vigie card for Home Assistant and of the Vigie
> app, "take the dash away" (all four kinds: "Yes, the four"). Méridien follows the same rule on its home screen:
> - **An unknown value is hidden**: no "—", no "–", no "--:--" in its place. What only makes sense with it goes with it (its
>   unit, the line that explains it); a sentence that quoted it takes its short form ("Données périmées").
> - **No dash between two figures**: the gust follows the speed in a small dark chip ("51 [66]", black at 32 %, like the
>   card's `.gch`), no longer "51 –66"; the "now" case keeps "raf. 79".
> - **No min-max bar of the days** (the "clock" layout drew one): in portrait the low and the high now sit side by side.
> - Méridien has no base line under the rain; the thin bar of the rain slices stays (the card keeps it too).
> - **Not concerned**: the "14–22 h" window of an alert (an interval, not an unknown value), the minus sign of a temperature,
>   the settings screen, the "Détails" page, the sea page and the "Bonjour" screen.
> - `test/host/controle_tirets.py` refuses a dash in the strings of the home screen's files.
> Status: **accepted** (the owner's choice); seen on host tests and PC renders, not flashed when written.

- **Statut** : **acceptée**, choix du propriétaire du projet le 20/12/2026 à 11 h 50 (heure de Paris), « Oui, les quatre
  (Recommandé) », sur une planche qui montrait les tirets de l'accueil avant et après, pour la carte Vigie de Home Assistant et
  l'appli ; ses mots plus tôt : « enlève le tiret ». Méridien suit la même règle.
- **Vu sur** : le 20/12/2026, branche `claude/sans-tirets-5da900` depuis `main` `5defdfa`, **aucune carte** : non flashée, non
  vue sur l'écran de la 7B ; tests du noyau sur le PC et contrôle `controle_tirets.py` (il échoue sur `5defdfa` : 18 tirets, et
  passe après) ; rendus du banc PC (`tools\rendre.ps1`).
- **Remplace en partie** : l'ADR-0008 (point 6, « ou remplacée par « — » ») et l'ADR-0032 (point 5, « ou s'écrit « — » ») pour
  l'accueil. La page « Détails » (ADR-0016, `ecran/grandeurs.hpp`) garde son « — » : elle n'est pas l'accueil.
- **Amendée** : par l'[ADR-0048](0048-details-reglages-bonjour-sans-tiret-heures-du-soleil.md) le 21/12/2026 : la page « Détails », l'écran des réglages et l'écran
  « Bonjour » suivent aussi la règle (plus de « — » ni de « -- h -- ») ; `controle_tirets.py` lit leurs fichiers.

## Contexte

Le tiret marquait une valeur inconnue (« — » d'une température, d'une heure, d'une tuile, d'une carte sans prévision) ou
séparait deux chiffres (la rafale « –21 » après la vitesse). Il revenait à chaque retouche. Le 20/12/2026, pour la carte Vigie
de Home Assistant (vigie-api#403) et l'appli, le propriétaire a retiré les quatre sortes de tirets : la barre min-max des jours,
le « – » d'une valeur inconnue, la rafale « 51 –66 » du ciel dessiné et le trait de base sous la pluie.

## Décision

1. **À l'accueil, une valeur inconnue est masquée** : rien à sa place, ni « — », ni « – », ni « --:-- ». Cela vaut pour
   l'accueil B, la disposition « horloge », les frises, les pages « 72 heures » et « 14 jours » qu'elles ouvrent et la fenêtre
   d'un jour. Ce qui n'a de sens qu'avec la valeur part avec elle :
   - une température ou une heure inconnue (`fmt_temp`, `fmt_hhmm`) s'écrit vide ;
   - l'heure inconnue au démarrage (réseau en attente) : les chiffres sont masqués, la phrase d'attente reste à côté ;
   - « Données de 07:52 · périmées » sans heure connue devient « Données périmées » ;
   - les tuiles Vent, Pression, Humidité et Nuages de l'accueil B : la valeur part, le pictogramme et le libellé restent
     (une tuile de `ecran/grandeurs.hpp` vaut « — » quand elle est inconnue : l'accueil ne la lit que par
     `t.connue ? t.valeur : ""`) ;
   - la durée du jour du soleil inconnue : rien ; l'horizon et ses heures restent ;
   - la carte des 12 heures sans prévision : masquée entière, verre compris ;
   - les quatre tuiles de la fenêtre d'un jour : une valeur inconnue part avec sa ligne d'explication (« de soleil »,
     « min · max », l'heure du vent le plus fort) ; la durée du soleil inconnue avec un indice UV connu écrit « UV 5 » à sa
     place.
2. **Pas de tiret entre deux chiffres.** La rafale suit la vitesse dans une petite pastille sombre (noir à 32 %, coins de 5
   unités, 14 de haut au milieu de la bande du vent ; la carte : `.gch`) : « 51 [66] ». Dans la case de maintenant, « raf. 79 »
   ne change pas. La couleur de la pastille est un rôle de la palette du ciel (`ciel_frises::Palette::fond_rafale`).
3. **Plus de barre min-max des jours.** Seule la disposition « horloge » en dessinait une (sous les températures de chaque
   colonne en paysage, entre la minimale et la maximale en portrait) ; en portrait les deux températures se suivent, et une
   minimale inconnue laisse la maximale prendre sa place.
4. **Le trait de base sous la pluie** du style « Nuages » de la carte n'a pas d'équivalent dans Méridien. La barre des tranches
   au pied du ciel des heures (ADR-0043) reste : un segment par tranche, sec en blanc à 12 % ; la carte la garde aussi.
5. **Contrôle** : `test/host/controle_tirets.py` (lancé par `lancer.py`, donc par le crochet de commit et la CI) lit les fichiers
   de l'accueil sans leurs commentaires et refuse dans leurs chaînes « — », « – » (tels quels, en octets UTF-8 ou en `\u`),
   « -- » et un « - » seul hors du signe d'une température, le nom `TIRET` dans le code et la lecture de `.valeur` d'une tuile
   sans son test `connue`. Il ne voit pas un dessin (une barre, un trait) : cette page le dit.

## Pas concernés

- La fenêtre « 14–22 h » d'une alerte (`formater_fenetre`, `ecran/accueil.hpp`) : un intervalle, pas une valeur inconnue. La
  carte de Home Assistant écrit « dès 14 h » quand l'alerte n'a pas commencé et « jusqu'à 22 h » sinon, jamais « 14–22 h » :
  l'écart est connu, il n'est pas tranché ici.
- Le signe moins d'une température (« -3° », « −3° ») : ce n'est pas un tiret.
- L'écran des réglages, la page « Détails », la page de la mer et l'écran « Bonjour » : ils ne sont pas l'accueil.

## Ce qui rouvrirait la décision

Une demande du propriétaire. Une nouvelle valeur de l'accueil qui pourrait être inconnue se masque d'elle-même ; un tiret
remis par erreur fait échouer `controle_tirets.py`.
