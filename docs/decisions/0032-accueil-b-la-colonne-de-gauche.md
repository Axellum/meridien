# ADR-0032 — Accueil B, « la colonne de gauche » : une carte du moment, des tuiles, le soleil, la frise des heures et celle des jours

> **English summary.** The home screen (themes *Ciel*, *Tableau sombre* and *Clair*; the *Horloge* theme is unchanged) is redrawn
> after the sketch « B · left column » the owner validated on 2026-12-09. **Left column**: a « now » card (place, a small clock and the
> date, the weather icon, the temperature, the label, the feels-like), four tiles (wind, pressure with its gauge, humidity, clouds) and
> a sun card (arc with the sun's position, sunrise, sunset, UV, the moon's phase). **Right**: the frieze of the next hours, whose
> first, wider column is **the rain of the hour** (one bar per 5 min step, « It is raining · moderate », « ends around 11:20 »); it
> **replaces the rain strip of [ADR-0027](0027-accueil-bande-de-pluie-sur-la-ligne-centrale.md)**; under it, the frieze of seven days
> (name, icon, clouds by 3 h, max and min curves with the band between them, a dotted light line, hours of sunshine, rain hour by hour,
> the day's total, wind). The sketch is drawn in 7B units (1024 x 600, portrait 600 x 1024) and scaled by `min(W/1024, H/600)`; the
> extra room goes to the friezes, never to bigger text. Data come from the rich forecasts of
> `visuel_previsions.hpp`; without them, from the home screen's weather (`visuel_vue.hpp`); a value nobody gave is not drawn. The
> friezes are **reusable bricks** (`main/ui_frises.cpp` + the pure core `accueil_frises.hpp`, both on the common scales of
> `visuel_frises.hpp`) for the future 72-hour and 14-day pages, which are **not** built here. Shapes (glass, frames, column glows,
> cloud strokes, light dots, rain bars) are baked once into the background image. The mode pill, the « normal » pill, the stale-data
> pill and the official alert are kept and moved (nothing is hidden in the pill row for now, no font is shrunk); two pills are removed
> (« Nothing to report », « Rain from 3 pm »), and so are the code of the big rain card (ADR-0015 rule 2) and, in the enlarged alert
> layout, the small rain tile and the reduced strip of days: the big alert card takes the place of the four tiles. Status:
> **proposed**; seen on PC renders at four sizes only, compiled for the boards, **never flashed, never run on a board**.

- **Statut** : **proposée**, écrite le 09/12/2026 d'après l'esquisse B validée par Axel le même jour
  (`brouillons/meridien-refonte/`, planche `planche_3_b_tailles.png`, hors dépôt). **Remplace l'ADR-0027** (la bande de pluie sur la
  ligne centrale) : il n'y a plus de ligne centrale.
- **Vu sur** : rendus du banc PC (LVGL 9.5.0, clang 23.1.5) en 1024 x 600, 1280 x 720, 720 x 1280 et 600 x 1024, avec les données de
  l'esquisse (`tools/rendu/scenes/scene_principal_previsions.hpp`, recopiées de `donnees.js`) et sans prévisions ; tests du noyau sur le
  PC (ASan/UBSan) ; branche `claude/accueil-b-4244b1`. **Jamais flashée, jamais regardée sur une dalle ni touchée au doigt.** Mesures :
  [docs/mesures/accueil-b.md](../mesures/accueil-b.md).

## Contexte

L'accueil de l'[ADR-0016](0016-accueil-aere-pluie-et-alerte-en-bandeau.md) (grande heure, courbe de 12 h, bandeau, cinq jours) disait peu
de choses de la journée qui vient : ni les nuages, ni la lumière, ni la pluie heure par heure des jours. L'appli Vigie (Android) a un
accueil en frises qu'Axel aime ; des esquisses de Méridien dans cet esprit lui ont été montrées le 09/12/2026 (A, B, C, à quatre tailles),
il a choisi **B, « la colonne de gauche »**, avec ces consignes : garder les tailles de texte de l'esquisse (13 à 15 unités pour les plus
petits ; 10 pour le « N » de la boussole et les lettres H, M, B de la tuile des nuages, comme l'esquisse), l'horloge petite, ni animation ni fondu, et dessiner en formes ce que la police `roboto_700.ttf` n'a pas (↑ ↓ ↗ → ☀ ⚠ ✓).
Le contrat des données ([visuel_previsions.hpp](../../components/core/include/ecran/visuel_previsions.hpp)) et les échelles communes
des frises ([visuel_frises.hpp](../../components/core/include/ecran/visuel_frises.hpp), rôles du thème `radar`, `pluie_claire`,
`lueur_*`, `texte_4`, `creux`) ont été posés avant par la coordinatrice : cet accueil les lit, il ne les change pas.

## Décision

1. **La mise en page est un calcul du noyau pur** (`accueil_b::disposer`, [accueil_b.hpp](../../components/core/include/ecran/accueil_b.hpp),
   testé sur le PC) : l'esquisse en unités de la 7B (paysage 1024 x 600, portrait 600 x 1024), mise à l'échelle par
   `k = min(largeur / 1024, hauteur / 600)` (portrait : `/ 600` et `/ 1024`). La place en plus va aux frises (plus de colonnes d'heures,
   des jours plus larges ou plus hauts), jamais aux textes. Paysage : la colonne de gauche (maintenant, tuiles 2 x 2, soleil) et, à
   droite, les heures puis les jours. Portrait : la colonne de gauche passe en haut, puis les heures et les jours.
2. **La pluie de l'heure** est la première colonne de la frise des heures, plus large ; elle **remplace la bande de pluie** de
   l'ADR-0027 et la pastille « Pluie dès 15 h ». Ce qu'elle dit vient, dans l'ordre : des pas de 5 min de la pluie proche (prévisions
   riches), sinon des quarts d'heure de l'accueil, sinon de « pluie dans N min » de l'appareil (`VueMeteo::pluie_dans_min`, sans pas :
   la phrase seule), sinon de rien : « Pas de pluie dans l'heure » seulement quand l'une de ces sources le dit, « Pluie — » quand aucune ne sait. Un pas inconnu n'est ni sec ni
   pluvieux : il coupe la recherche de la fin, la colonne ne dit jamais « fin vers … » sur un trou. La force (faible, modérée, forte) ne
   s'écrit que si une intensité est connue. Règles et tests : `pluie_de_l_heure`, `pluie_sans_pas`
   ([accueil_frises.hpp](../../components/core/include/ecran/accueil_frises.hpp)).
3. **Les frises sont des briques réutilisables** : le noyau ([accueil_frises.hpp](../../components/core/include/ecran/accueil_frises.hpp))
   passe les prévisions, ou à défaut la météo de l'accueil, à des colonnes neutres (`ColonneHeure`, `ColonneJour`) ; les briques LVGL
   ([main/ui_frises.cpp](../../main/ui_frises.cpp)) en tirent la géométrie, les formes et le texte d'une frise posée dans n'importe quel
   rectangle. Hauteur et couleur d'un bâtonnet, lueur d'une colonne, opacité d'un trait de nuages, couleur de la ligne de lumière : une
   seule source, `visuel_frises.hpp`, avec les rôles du thème. La lueur d'une heure suit **sa lumière sur le ciel clair** du milieu
   de l'heure (`ciel_clair_wm2`, `part_ciel_clair_pm`) ; sans lieu, la nuit ou sans lumière, la part de soleil est inconnue et la
   lueur prend 300 ‰ comme l'esquisse. Le sommet de la ligne de la lumière est le ciel clair du midi solaire au lieu. Les pages
   « 72 heures » et « 14 jours » (et le glissement qui les ouvrirait) ne sont **pas** faites ici ; un appui court sur la frise des
   heures appelle `ui_principal_sur_toucher_heures(rappel)` ; `main/ecran_principal.cpp` y branche la page « 72 heures »
   (`ui_ciel72_ouvrir`, ADR-0033) avec les prévisions que l'écran affiche. Un glissé ou un appui hors de la frise n'ouvre rien.
4. **Les formes sont cuites dans l'image du fond** (verre des cartes, cadres des tuiles, lueurs des colonnes, traits des nuages, points
   de la lumière, bâtonnets) : peintes une fois quand leurs données changent, elles ne coûtent plus rien au repeint des zones. Tant
   qu'elles ne sont pas cuites (premier rendu, image absente), le même dessin est fait en direct à la fin du dessin du fond ; le banc
   vérifie que les deux donnent les mêmes pixels (`BANC_VERRE_DIFFERE`). Un dégradé à trois arrêts est dessiné en deux dégradés à deux
   arrêts découpés (`CONFIG_LV_GRADIENT_MAX_STOPS=2`). Au plus 2 400 formes, en PSRAM ; au-delà, le journal le dit.
5. **Rien n'est inventé** : une valeur inconnue n'est pas dessinée (ni trait, ni point, ni bâtonnet) ; elle ne s'écrit plus « — »
   depuis le 20/12/2026 ([ADR-0045](0045-pas-de-tiret-a-l-accueil.md)). Écarts voulus
   à l'esquisse pour cette raison : la lune est la phase calculée pour la date ; le libellé vient du code du temps ; la tuile humidité
   ne dit pas « humide » ou « sec » ; le vent des jours n'est jamais coloré par les rafales (le contrat n'a pas de rafales par jour) ;
   la pluie d'une heure est **un** bâtonnet (l'esquisse en dessinait quatre, inventés) ; le texte d'une alerte est le titre donné par
   Vigie (et sa fenêtre), jamais réécrit.
6. **Une météo périmée est grisée**, comme avant : le thème (`accueil::theme_grise`, qui grise aussi les rôles des frises) et la
   palette propre à l'accueil (`frises::palette_grisee`) ; la pastille « Données de 07:52 · périmées » le dit (« Données périmées » quand la place manque).
7. **Glyphes absents de la police** : les flèches du vent, de la tendance, du lever et du coucher, le petit soleil et le triangle
   d'avertissement sont dessinés en formes. Les icônes du temps gagnent une taille de 60 px (`tools/icones/generer_icones.py`, +21 648 octets dans
   `icones_meteo.bin`). Onze textes de plus dans la table des sept langues ; **l'allemand, le néerlandais, l'espagnol, l'italien et le
   turc sont écrits par l'IA, sans relecteur de langue maternelle**.

### Ce qui est gardé, déplacé ou retiré

| Élément de l'ancien accueil | Devenir |
|---|---|
| Pastille du mode automatique « Auto · … » ([ADR-0023](0023-accueil-mode-automatique-branche.md)) | **déplacée** : rangée des pastilles, en bas de la carte du moment (paysage) ou sur la ligne du lieu (portrait), et une deuxième rangée quand une ne suffit pas ; jamais masquée, « Auto · Météo » compris |
| Composition d'alerte agrandie (orange, rouge) de l'ADR-0023 | **gardée** : une grande carte d'alerte prend la place des **quatre tuiles** (la carte du soleil reste) |
| Tuile de pluie et bande réduite des cinq jours de cette composition | **retirées** (la colonne de la pluie et la frise des jours restent visibles à côté de la carte d'alerte) |
| Grande carte « Pluie en cours » (ADR-0015 règle 2, ADR-0023) | plus choisie depuis l'ADR-0027 ; **son code est retiré** (commit à part) : contenu `CartePluie`, `composer_carte_pluie`, barres et repères du noyau, dessin de la carte et de la tuile. Le drapeau `Presentation::carte_pluie` du noyau, la règle 2 de `decider()` et `Composition::CartePluie` **restent** (l'écran la ramène à la composition normale) |
| Alerte officielle de Vigie ([ADR-0009](0009-alertes-officielles-par-vigie.md)) | **déplacée** : pastille pleine en haut à droite de la carte du moment, « +N » pour les autres alertes |
| Alerte déduite de la météo | **déplacée** : même place, pastille pleine de la couleur de l'alerte |
| « Sur la normale » ([ADR-0029](0029-accueil-est-ce-normal-et-page-sources.md)) | **déplacée** : rangée des pastilles |
| « Données de 07:52 · périmées » et « Exemple » | **déplacées** : rangée des pastilles |
| Bande de pluie de la ligne centrale ([ADR-0027](0027-accueil-bande-de-pluie-sur-la-ligne-centrale.md)) | **retirée**, remplacée par la colonne « pluie de l'heure » |
| Pastille « Rien à signaler » | **retirée** (la colonne de la pluie et les frises disent le calme) |
| Pastille « Pluie dès 15 h » | **retirée** (la colonne de la pluie et la frise des heures la disent) |
| Roue d'appui long ([ADR-0021](0021-roue-d-appui-long-sur-l-ecran-principal.md)), toucher, écran figé sous le doigt | **gardés**, inchangés |
| Thème *Horloge* | **inchangé** (il garde sa composition) |
| Le « fondu » dessiné par l'esquisse | **omis** (transitions instantanées, consigne d'Axel) |

La rangée des pastilles agrandit la carte du moment de 34 unités quand elle a quelque chose à dire, au détriment de la carte du
soleil (162 unités au lieu de 196, paysage) ; en portrait elle suit le lieu sur sa ligne. **Rien n'y est masqué et aucune police n'y
est réduite.** **Quand les pastilles ne tiennent pas sur une ligne, elles passent sur une deuxième rangée** (choix d'Axel du
09/12/2026, sur les images du pire cas) : 32 unités de plus, prises sur la carte du soleil en paysage (130 unités), sur les sept
jours en portrait, où la deuxième rangée est sous la ligne du lieu et où l'heure et la météo descendent d'autant. Le noyau
(`accueil_b::ranger`, testé sur le PC) décide qui va où : le mode et « Auto en pause » restent en haut ; la normale, les données
périmées et « Exemple » vont là où il reste le moins de texte coupé ; à égalité, une ligne plutôt que deux, la forme longue des
données périmées (elle dit l'heure), le moins de pastilles déplacées, les dernières d'abord. Ce qui ne tient toujours pas est coupé
par « … » comme avant (la forme courte des données périmées, puis le mode et la normale au prorata, puis les données périmées ;
jamais « Auto en pause » ni « Exemple »). **Deux rangées ne suffisent pas toujours** : le pire cas (mode en pause, record de chaleur,
« Exemple », données périmées) prend 618 pixels en français pour deux rangées de 280 à la 7B ; il reste 52 pixels coupés en
français (« Auto · Mét… », « Record de chal… ») et 12 en allemand (« Hitzerekord gebroc… »), rien en portrait
([mesures](../mesures/accueil-b.md)). Une troisième rangée ôterait ces coupures au prix de 32 unités de plus sur la carte du soleil
(98 unités) : non faite, à trancher par Axel.

Le reste du code de l'ancien accueil (bande de pluie, bande des jours de la composition d'alerte, colonnes et courbe d'avant) n'est
plus atteint par ces trois thèmes ; le bandeau sert encore au thème Horloge. À retirer avec ses tests une fois l'accueil B validé sur
une carte.

## Amendement du 10/12/2026 : la pluie de l'heure entre dans la première heure

> **English.** The « rain of the hour » column becomes **the first hour itself**, from now to one hour later: narrower (128 units
> instead of 156, so the 7B shows 11 hours instead of 10), drawn like an hour column (weather icon, cloud strokes, temperature and
> the temperature curve, which now **starts inside it** and runs on into the frieze, wind, the time of « now » in the accent colour),
> with its 12 bars of 5 min taller than an hour's bar (they take the place of the light line in that column). When it rains or will
> rain within the hour, the icon moves left and a short sentence sits beside it (« Il pleut » / « fin 11 h 20 », « Pluie » /
> « dans 40 min »); otherwise the icon is centred and nothing is said. Clouds stay one stroke per layer for the hour: no source gives
> them finer than the hour (checked on 2026-12-10: Open-Meteo's 15-minute clouds for AROME are interpolated from the hour).

Demande d'Axel du 10/12/2026, en regardant la 7B : la grande case de la pluie, **avant** les heures, devient la case de la première
heure, un peu plus large que les autres mais pas plus que celle d'avant, avec la détection de la pluie dedans, la courbe des
températures qui y passe, l'icône et les nuages. Trois largeurs dessinées (104, 128, 156 unités, planche
`brouillons/meridien-refonte/premiere-heure/png/planche_premiere_heure.png`, hors dépôt) ; **choix d'Axel : 128 (P2)**.

- **Mise en page** (`accueil_b::disposer`) : la colonne « maintenant » fait `COLONNE_MAINTENANT` = 128 unités de cadre, puis
  `ECART_MAINTENANT` = 3 unités jusqu'à la frise ; cet écart est **dans** sa zone, qui touche celle de la frise : la courbe passe de
  l'une à l'autre sans trou. La frise commence à 459 (paysage) ou 147 (portrait) au lieu de 490 et 162 : 11 heures sur la 7B au lieu
  de 10 ; le Tab5 en garde 11 en paysage et 8 en portrait.
- **Données** (`frises::colonne_maintenant`, noyau pur, testé) : l'heure des prévisions qui contient maintenant donne les nuages, la
  lumière et la lueur ; la météo du moment, quand elle les sait, donne l'icône, la température et le vent, **les mêmes que la carte de
  gauche**. Une valeur que personne ne donne n'est pas dessinée.
- **Nuages** : une seule tranche pour l'heure. Axel demandait la découpe plus fine « si on l'a » : on ne l'a pas. La documentation
  d'Open-Meteo ne range pas les nuages parmi les variables d'AROME au quart d'heure (pluie, température, humidité, vent, visibilité,
  CAPE), et ce qu'elle sert au quart d'heure pour les nuages est lissé entre les heures (vérifié sur six villes le 10/12/2026 : aucun
  aller-retour à l'intérieur d'une heure). Une découpe serait inventée.
- **Courbe** : quand la frise montre sa colonne 0 (au repos ou en glissant), son échelle compte la température de maintenant et sa
  courbe part de deux points de la colonne « maintenant » (à 10 unités de son bord gauche, puis en son milieu) : un palier, puis la
  pente vers la première heure. La colonne dessine sa part de cette courbe telle qu'elle est **au repos à la colonne 0** (les deux
  points et les deux premières heures, dont seul dépend le morceau qui la traverse) : au repos, elle se raccorde au pixel. Frise
  glissée ([ADR-0035](0035-glisse-des-frises.md), au calque ou en redessin), la colonne ne garde que son palier, dans son cadre :
  les heures montrées ne sont plus les siennes et leur échelle a changé, une courbe qui continuerait mentirait. Le glissé ne
  repasse pas par les empreintes des zones : la colonne se repeint quand la frise quitte sa colonne 0 ou y revient.
- **Pluie** : les mêmes règles qu'au point 2 (`pluie_de_l_heure`, `pluie_sans_pas`) ; 12 bâtonnets de 5 min (ou 4 de 15 min) hauts
  d'au plus 36 unités, sur la ligne de base des heures. La phrase est plus courte (nouvelle clé « fin %s », sept langues) ; « Pas de
  pluie dans l'heure » et « Pluie — » ne sont plus écrits : la ligne de base vide (ou absente quand on ne sait rien) le dit
  (choix d'Axel du 10/12/2026, la 7B allumée sur ce firmware : « Laisser sans texte »).
- **Vu sur** : tests du noyau et rendus du banc PC, puis la 7B, flashée le 10/12/2026 à 13 h 25 avec `1eaaded` (version lue sur
  l'appareil, journal sans redémarrage, marges de pile et commande `frises`), puis avec le correctif de pile qui a suivi :
  « Quatrième passage » des [mesures du glissé](../mesures/frises-glisse.md). Le Tab5 : non flashé.

## Alternatives écartées

- **A** et **C** des esquisses du 09/12/2026 : non choisies par Axel.
- **Garder la bande de pluie** au-dessus des frises : elle redisait ce que dit la colonne de la pluie, sur une ligne que l'esquisse B
  n'a pas.
- **Textes mis à l'échelle de l'écran** (plus gros sur le Tab5) : refusé par la consigne ; la place en plus va aux frises.
- **Dessiner les formes à chaque repeint** : mesuré plus coûteux (voir les mesures), d'où leur cuisson dans le fond.
- **Garder des copies locales des échelles** (pluie, lueur, nuages, lumière) : refusé, `visuel_frises.hpp` est la seule source.

## À valider par Axel (choix de l'auteur, pas de la consigne)

La place des pastilles (rangée en bas de la carte du moment, deuxième rangée quand une ne suffit pas), « raf. 41 » quand « O · Rafales 41 » ne tient pas, le libellé sur deux
lignes quand il ne tient pas sur une, la largeur d'un bâtonnet d'heure (au plus 14 unités), les retraits de « Rien à signaler » et de
« Pluie dès 15 h ».

## À prouver (non vérifié)

Sur une carte (la 7B, puis le Tab5) : la lisibilité à un mètre des textes de 13 à 15 unités, la durée de dessin et de cuisson, la
mémoire (PSRAM des formes, RAM interne libre), la colonne de la pluie pendant une vraie pluie, le passage aux prévisions riches quand
l'appareil les reçoit (le client qui les remplit n'est pas dans ce changement). Au banc du PC, le repeint complet est
plus rapide qu'avant (−8 à −18 %) mais la construction de l'écran plus lente (+1 à +2,6 ms, +34 à +85 %) : la durée de construction
sur l'ESP32-P4 est à mesurer ([mesures](../mesures/accueil-b.md)).

## Ce qui la remettrait en cause

Des textes illisibles sur la 7B à un mètre, une cuisson du fond trop longue (écran figé visible), ou une frise qui ment (pluie dite
finie pendant un trou de données, bâtonnet sans pluie).
