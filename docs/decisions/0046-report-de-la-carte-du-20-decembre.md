# ADR-0046 — Le report de la carte Vigie du 20/12/2026 : le froid, l'orage, les chiffres par palier, les en-têtes, la pluie de maintenant

> **English summary.** On 20/12/2026 the Vigie card for Home Assistant gained six improvements (vigie-api#401, #403, #404,
> #408, #410). The owner chose to bring them to Méridien ("Variante 2", the rain at 2 and 8 mm/h). In short:
> - **The cold** has colours of its own (pink at -30 °C to lavender at 0 °C, one per degree), apart from 1 °C; a dashed line at
>   0 °C, labelled "0°", when a frieze's temperatures cross it (the "now" case included).
> - **The storm** follows the card's rule in the three places (hours, days, the day window): AROME's level where it covers the
>   hour (1 possible, 2 likely, 3 strong), else a code 95 to 99 (likely). The bolt takes the colour of its level (pale, yellow,
>   orange). In the days, one bolt per day, at its strongest hour.
> - **Figures by step**: the wind band keeps the drawn sky's eight steps (ADR-0041, like the card's drawn sky); in the glass
>   pills, the gust is yellow from 60 km/h and now orange from 80 (the card's `gustColour`). "UV" is written in the colour of its
>   level. Written rain takes the radar class of its rate (a day's total: that of its wettest hour). One wind scale for every
>   screen is a later, separate decision.
> - **The headers** go from the glass to a darker gold, `#8A680F`, with every label in white (the "now" one too: its ring is
>   enough).
> - **The rain of now**: light under 2 mm/h, moderate under 8, heavy above (the API's bounds); what the radar measured at the
>   place (`wet_now`, image at most 20 minutes old) replaces the forecast of the current step; "Il neige" / "Neige dans N min"
>   when what falls is snow; a day's total of 0.5 mm is written "0,5 mm", not "1 mm".
> Amends ADR-0043 (the measured "now" was not ported). Status: **accepted** (the owner's choices);
> seen on host tests and PC renders, not flashed when written. **Amended on 21/12/2026** after Fable's review of #91: the
> days' 0 °C line on the curve's own scale, half a degree rounded up like the card, no "light" rain without a measured rate,
> no radar image from the future, the card aligned on 2 and 8 mm/h since 21/12/2026 (vigie-api `ea68025`, site `ee8bdec`), the
> "Pluie forte" pill that can sit under "Il neige".

- **Statut** : **acceptée**, choix du propriétaire du projet le 20/12/2026, relayés mot pour mot par la session pilote :
  - à 17 h 21 (heure de Paris), pour les bornes de la pluie : « C : 2 et 8 mm/h (Recommandé) » (vigie-api#410, ADR 0101 de
    vigie-api) ;
  - à 19 h 20, pour le report : « Variante 2 (Recommandé) », dont l'option disait aussi « Plus la pluie à 2 et 8 mm/h et « Il
    neige » » ;
  - pour le vent, la session pilote a corrigé sa consigne le même soir : la bande du vent de Méridien est déjà celle du ciel
    dessiné de la carte (`WIND_FORCE`, la règle « le vent, ou 60 % de sa rafale ») ; elle reste, et seule la rafale orange dès
    80 km/h est ajoutée. Une échelle du vent unique pour la carte, l'appli, le site et Méridien (choix d'Axel de 19 h 33, « C,
    6 paliers Beaufort ») viendra par un lot à part, après celui de la carte.
- **D'après** : la carte Vigie de Home Assistant, dépôt `vigie_api`, `custom_components/vigie/www/vigie-card.js` de `main`
  `2c7829a` (fonctions `tempColour`, `freezeLine`, `stormByHour`, `stormPeakIn`, `stripTone`, `dayRainTone`, `gustColour`,
  `measuredNow`, `nowcastBars`, `kindAt`, `mmText`).
- **Vu sur** : le 20/12/2026, branche `claude/report-carte-ha` depuis `main` `b165312`, **aucune carte** : non flashée, non vue
  sur l'écran de la 7B ; tests du noyau sur le PC (compilés et exécutés avec AddressSanitizer et UBSan) et rendus du banc PC
  (`tools\rendre.ps1`, LVGL 9.5.0, 1024x600) de vraies réponses de l'API publique Vigie.
- **Amende** : l'ADR-0043 (« Pas reporté : le « maintenant » mesuré du radar », et la force de la phrase à 1 et 3 mm/h).
- **Amendée** le 21/12/2026 (branche `claude/suivi-report-carte`, après la revue adverse de Fable de #91, points tranchés par la
  session pilote) : voir « Amendement du 21/12/2026 » en fin de page. Vu sur : tests du noyau sur le PC, aucune carte.

## Contexte

Le 20/12/2026, la carte Vigie de Home Assistant a reçu le froid en couleurs, l'orage dans ses trois styles, les chiffres colorés
par palier, des en-têtes plus lisibles, « il pleut » mesuré par le radar et l'intensité de la pluie lue au radar. L'audit des
écarts du même jour a relevé ce que Méridien disait autrement : la force de la pluie à 1 et 3 mm/h (l'API est à 2 et 8 ;
la carte était encore à 1 et 3 ce jour-là, alignée sur 2 et 8 depuis le 21/12/2026 : vigie-api `ea68025`, site `ee8bdec`), `wet_now` jamais lu, ni « Il neige » ni « 0,5 mm », la rafale sans orange, « UV » écrit dans la couleur des rafales. Axel a demandé de reporter ces améliorations sur Méridien.

## Décision

1. **Le froid.** Une température écrite de 0 °C ou moins prend une couleur du gel, une par degré de -30 à 0 °C, du rose au
   lavande (`visuel::GEL_SOMBRE`, `GEL_CLAIR`, `GEL_CIEL`) ; 1 °C garde celle de la rampe. Sur le ciel dessiné, la table est
   éclaircie par pas de 5 % jusqu'à 4,5:1 sur les 28 ciels. Quand les températures d'une frise passent par 0 °C
   (`traverse_zero`), une ligne de tirets à 0 °C, « 0° » à son bout gauche, coupée sous les chiffres ; dans les heures elle part
   de la case « maintenant ». Le ressenti de la tuile d'accueil : le chiffre dans sa couleur.
2. **L'orage**, une seule règle (`sous_nuage::niveau_orage`) : sur les heures qu'AROME couvre (`storms.hours`, une heure ronde
   avec un nombre d'éclairs lisible), son niveau ; au-delà, un code de 95 à 99 vaut « probable ». La règle sert au signe des
   blocs, des tranches et des pas de la fenêtre d'un jour. L'éclair prend la couleur de son niveau (`teintes_eclair` : pâle,
   jaune, orange). Dans les jours, un seul éclair par jour, à la première de ses heures les plus fortes (`eclair_de_colonne`),
   et un petit éclair après le nom du jour.
3. **Les chiffres par palier.**
   - La bande du vent ne change pas : les huit paliers du ciel dessiné, le vent ou 60 % de sa rafale (ADR-0041 ; la carte :
     `WIND_FORCE`, `windBand`), la rafale en blanc dessus. *Remplacé le 23/12/2026 par l'[ADR-0050](0050-le-vent-sur-une-seule-echelle.md) : six paliers partout, la bande
     comme les chiffres et les rafales.*
   - En pastilles de verre (réglage `vent_ciel`), la rafale écrite est jaune dès 60 km/h et maintenant orange dès 80 (la carte :
     `gustColour`, `gustAfter` ; `visuel::couleur_rafale`, les teintes des alertes officielles), à 4,5:1 sur sa petite pastille
     sombre ; la valeur écrite décide (« 60 » est jaune).
   - « UV » s'écrit dans la couleur de son niveau.
   - La pluie écrite en chiffres prend la classe du radar de son intensité (0,1 0,5 1 2 4 8 16 32 mm/h, `teinte_quantite`) :
     la quantité d'une case d'heure celle de son heure, le cumul d'un jour celle de son heure la plus pluvieuse (la carte :
     `stripTone`, `dayRainTone`), les teintes de la carte, à 7:1 au moins sur le halo des chiffres.
4. **Les en-têtes, version C.** Le verre des en-têtes va vers un or plus foncé, `#8A680F` (avant `#A27A12`) ; le texte des
   en-têtes est blanc, y compris l'heure de la case « maintenant », que son anneau signale.
5. **La pluie de maintenant.**
   - **La force** : faible sous 2 mm/h, modérée sous 8 mm/h, forte au-delà (`force_pluie`). Valeurs limites : 1,9 faible ; 2,0 et
     7,9 modérée ; 8,0 forte.
   - **« Il pleut » mesuré** (`mesure_de`, `pluie_de_l_heure`) : quand Vigie donne `wet_now` d'une source « radar » avec une image
     de 20 minutes au plus, le pas en cours est celui du radar. Mouillé : il pleut, au débit mesuré (`radar_mm_h`, sinon le plus
     fort à moins d'un kilomètre), 0,1 mm/h au moins. Sec : le pas en cours ne pleut pas, et la pluie à venir commence après lui.
     Les bâtonnets de la case « maintenant » suivent. Les gouttes, le voile et les tranches du ciel (ADR-0043) ne changent pas,
     comme sur la carte.
   - **« Il neige »** (`sous_nuage::neige_a`) : quand ce qui tombe est de la neige (le genre du pas d'AROME-PI s'il précipite :
     neige, neige mouillée, neige roulée ; sinon le code de l'heure ; sinon le temps qu'il fait), la phrase dit « Il neige » ou
     « Neige » / « dans 20 min ».
   - **Le cumul d'un jour** : « 0,5 mm » sous 1 mm, avec une décimale ; « 4 mm » au-delà ; « sec » sous 0,5 mm
     (`ecrire_cumul`).

## Ce qui n'est pas repris

- Les paliers de la probabilité de pluie, des heures de soleil et de la neige fraîche : le ciel dessiné ne les écrit pas.
- La tuile d'orage de la carte (« Orage probable demain de 9 h à 16 h ») : pas demandée.
- Les alertes du jour propres à Méridien (Gel, Forte chaleur, Vent fort, Pluie forte) restent telles quelles (choix d'Axel :
  la carte et l'appli les recevront). **Lacune** : la pastille « Pluie forte » ne regarde pas ce qui tombe. Sous la neige
  (Chamonix, code 73, 24,2 mm prévus), l'écran peut maintenant afficher « Il neige » et « Pluie forte » ensemble. La règle de la
  neige se décidera sur la planche des alertes du jour, puis viendra sur Méridien par une petite PR.
- Le niveau de pluie des autres dispositions (`accueil::niveau_pluie`, 1 et 3 mm) : il n'est pas sur l'accueil B.

## Alternatives écartées

- **Passer la bande du vent sur les quatre paliers des chiffres de la carte** (20, 30, 40, 60 km/h, `SCALES.wind`) : ce sont
  les paliers des styles Classique et Nuages de la carte, pas de son ciel dessiné ; le ciel dessiné de la carte garde
  `WIND_FORCE`, comme Méridien. Une échelle unique pour tous les écrans est un lot à part.

## Ce qui rouvrirait la décision

- Une nouvelle borne de la force de la pluie dans l'API Vigie, ou l'échelle unique du vent (lot à part, après la carte).
- Un essai sur l'écran de la 7B qui montre une teinte ou un chiffre illisible.

## Amendement du 21/12/2026 (la revue de Fable de #91)

La revue adverse de #91, faite après sa fusion, a relevé des écarts avec la carte et deux valeurs inventées. Les points ont été
tranchés par la session pilote ; ils changent ceci :

1. **La ligne du gel des jours** est à 0 °C sur l'échelle de la courbe unique (`courbe_jours::ordonnee_du_gel`, qui reprend
   `ordonnee`), au pixel près. Avant, l'écran prolongeait la droite de deux heures voisines dont les points étaient arrondis au
   pixel : 6 pixels d'écart dans l'exemple mesuré par le test, 3,1 puis 2,9 °C (162 au lieu de 156).
   La courbe et la ligne reçoivent un seul `courbe_jours::Cadre` (l'échelle, le haut et le bas) : l'écran ne peut plus leur
   en donner deux différents ni inverser le haut et le bas de l'une (la revue de Fable de #95 ; test hôte
   `la_ligne_du_gel_coupe_la_courbe_a_zero_degre`).
2. **L'arrondi au degré** (`visuel::arrondi_dix`) va vers le haut à la moitié, comme `Math.round` sur la carte et le site :
   -0,5 °C s'écrit « 0° » (avant : « -1° »), -1,5 °C « -1° », 0,5 °C « 1° ». La couleur du gel suit le degré écrit.
3. **Le radar mouillé sans débit lu** fait dire « Il pleut », sans force. Avant, le plancher de 0,1 mm/h faisait dire « faible »
   sans mesure. La barre garde ses 0,1 mm/h ; un débit lu, même nul, garde sa force. Le site fait pareil depuis vigie-web #425
   (`w.rainSomeNoRate`), et la carte de Home Assistant depuis le 21/12/2026 (vigie-api#418, `ea68025` : un pas mouillé sans
   débit est dessiné en pointillé et dit « Il pleut » sans force ; copiée dans le site à `ee8bdec`).
4. **Une image du radar datée après l'horloge de l'appareil** n'est prise que jusqu'à 5 minutes d'avance
   (`MESURE_AVANCE_MAX_S`, un pas du radar, pour une horloge un peu en retard) ; au-delà, pas de mesure. Avant, seule la borne
   des 20 minutes existait.
5. **Les bornes de la force** restent à 2 et 8 mm/h. La phrase « l'API et la carte sont à 2 et 8 » était fausse le 20/12 : la
   carte était encore à 1 et 3. Elle est alignée sur 2 et 8 depuis le 21/12/2026 (vigie-api#418, `ea68025`, fusionnée à
   5 h 00 ; copiée dans le site à `ee8bdec`) : la carte et Méridien disent la même force.
6. **La barre de pluie des jours** (choix d'Axel : « C, jours mouillés seulement (Recommandé) », tranché pour le site, la carte
   n'en a pas). Méridien l'a déjà : l'accueil B n'a pas de barre par jour, il écrit le cumul (« 0,5 mm », « 4 mm », « sec ») ; les
   autres dispositions ne dessinent la gélule de pluie que les jours mouillés. Un jour sec y garde son petit trait pâle (il n'y a
   pas de texte « sec » sous cette disposition), qui le distingue d'un jour inconnu, sans rien.
7. **La lacune « Pluie forte » sous la neige** est écrite plus haut, dans « Ce qui n'est pas repris ».
