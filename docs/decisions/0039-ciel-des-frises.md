# ADR-0039 — Les frises de l'accueil B sans icônes : le temps qu'il fait raconté par un ciel dessiné

> **English summary.** The two friezes of home screen B no longer show weather icons: the weather is told by a **drawn sky**, the one of
> the "72 heures" page (ADR-0033) made generic — three cloud layers, stars at night, day and night tint, grey days, light columns down to
> the bottom, the rain veil under the cloud — behind the hourly frieze, the "now" column and the days frieze. Wider cases: **6 hours**
> visible on the 7B (7 on the Tab5) and **5 days**, the rest by dragging (ADR-0035). The sky is built once, hour by hour, from today's
> local midnight to the end of the last day (`components/core/include/ecran/ciel_frises.hpp`, tested), **at the grain of its source**:
> hourly up to +72 h, then 3 h up to +144 h, then 6 h (clouds go from one native hour to the next, light and rain by block), and, where
> no hourly series exists at all (a source of 39 h, Fort-de-France), the day of the source (its sunshine duration, its rain total): never
> an invented clear sky. At rest each sky is an image with its own rounded corners (RGB565 + alpha), baked with the shapes; while dragging,
> each slice of the band rasters the same sky on the band's axis, so the band and the image at rest are the same pixels. The days frieze
> has header cases (name, drawn sun, hours of sun), the light area scaled to the day's clear-sky noon with the clear-sky potential dotted,
> today framed and its past dimmed; the hourly frieze has the rain bars on the horizon, midnight dashed with the day's name, sunrise and
> sunset on the horizon. The "72 heures" page and the "14 jours" page are unchanged to the pixel. Status: **proposed**; seen on PC renders
> only (five real Vigie answers, 1024x600 and 1280x720); compiled for the 7B; **never flashed**. The quarter hours of AROME-PI, the weather
> code hour by hour and the signs under the cloud (drops, snow, fog, lightning…) come with the "données" batch (ADR-0037), not yet merged.

- **Statut** : **proposée**, écrite le 10/12/2026 d'après le choix d'Axel du même jour : refaire les frises de l'accueil B sans icônes
  météo, accueil « B · cases plus larges », le temps raconté par un ciel dessiné comme la page « 72 heures » (esquisse
  `brouillons/meridien-refonte/ciel-frises/` du dépôt 00ProjetTab, hors de ce dépôt).
- **Vu sur** : rendus du banc PC (`tools\rendre.ps1 -Scene vigie_point,ciel72`), le 10/12/2026, LVGL 9.5.0, 1024x600 et 1280x720, sur les
  vraies réponses de Vigie enregistrées dans `test/host/donnees/` (Lorient à 13 h 29, de jour ; Strasbourg et Oslo à 17 h 40, de nuit ;
  Adélaïde à 3 h 11, été austral ; Fort-de-France, 39 heures seulement) : l'accueil, la frise des heures glissée (en cours, au bout, de
  3 colonnes), la frise des jours glissée (en cours, au bout, de 2 colonnes), le retour à l'accueil. Les 44 autres rendus de ces scènes
  (page « 72 heures », page « 14 jours », gestes) sont **identiques au pixel** à ceux de `main` (`354bad5`) ; après la fusion de la
  fenêtre d'un jour (ADR-0038, `c11902e`), ses 18 rendus aussi. **Aucune carte** : compilée
  pour la Waveshare 7B, jamais flashée. Captures : `docs/captures/ecran/vigie_point-<lieu>-accueil-<taille>.png` (cinq lieux, deux
  tailles) et `vigie_point-lorient-jours-glisses-1024x600.png` (la frise des jours sous le doigt).

## Contexte

Les frises de l'accueil B (ADR-0032) posaient une icône météo par heure et par jour sur des cases de verre. Axel a choisi le 10/12/2026 de
dire le temps autrement : un ciel dessiné continu, celui de la page « 72 heures » (ADR-0033) qu'il aime, avec sous le nuage de petits
signes du temps qu'il fait (gouttes, bruine, neige, grêle, mélange, brouillard, éclair). Les cases s'élargissent pour que le ciel se lise :
six heures et cinq jours sur la 7B, le reste au glissé (ADR-0035).

Le grain réel de la source (Vigie, Lorient, 10/12/2026) : nuages, lumière et pluie à l'heure jusqu'à environ +72 h, puis toutes les 3 h
jusqu'à +144 h, puis toutes les 6 h ; seul AROME-PI (`short_term`, environ 5 h) donne des quarts d'heure. Une source d'outre-mer
(Fort-de-France, AROME Outre-mer) ne donne que 39 heures, puis seulement des jours.

Le travail est coupé en trois lots : les données (quarts d'heure, code du temps heure par heure, règle du grain, signes sous le nuage :
branche `claude/frises-donnees`, ADR-0037), la fenêtre d'un jour (ADR-0038) et ce lot, les frises.

## Décision

1. **La mise en page** (`components/core/include/ecran/accueil_b.hpp`) : une colonne d'heure de 91 unités au lieu de 52, donc **6 heures**
   visibles sur la 7B (7 sur le Tab5) ; **5 jours** au lieu de 7. La première colonne (« maintenant », 128 unités, la pluie de l'heure par
   pas de 5 minutes, ADR-0032) ne change pas de taille.
2. **Le ciel, une seule composition, dans le noyau pur** (`components/core/include/ecran/ciel_frises.hpp`, testé par
   `test/host/test_ciel_frises.cpp`, mutations dans `test/host/mutations_ciel_frises.py`) : heure par heure, du minuit local d'aujourd'hui à
   la fin du dernier jour de la frise (384 heures au plus), **au grain de sa source** :
   - les prévisions riches d'abord (les 72 premières heures, étages de nuages ou couverture totale, lumière, pluie) ;
   - puis la série de 14 jours : à l'heure, puis par 3 h et 6 h ; les nuages vont d'une heure native à la suivante, la lumière d'un bloc est
     le ciel clair de chaque heure multiplié par la part de ciel clair mesurée sur le bloc, la pluie est un bloc à sa durée ;
   - hors de toute série horaire, **le jour de la source** (`GRAIN_JOUR`) : sa durée d'ensoleillement sur sa durée du jour fait la couche de
     nuages et la lumière, son cumul une pluie égale sur le jour ; un jour sans durée d'ensoleillement reste inconnu. Jamais un ciel clair
     inventé (Fort-de-France le dessinait clair au-delà de 39 heures avant ce repli) ;
   - une valeur inconnue reste inconnue ; les blocs de pluie sont rangés et ne se recouvrent jamais (un bloc s'arrête où la source change
     de grain).
3. **Le dessin du ciel, celui de la page « 72 heures » rendu générique** (`visuel_ciel72.hpp`, `visuel_ciel72_trame.hpp`) : le ciel est un
   modèle (`ciel72::CielDe<heures, jours>`), la trame dessine les colonnes d'un **axe** (l'instant de chaque bord de colonne de la bande de
   la frise, `glisse::bord`) et reçoit ce que la frise ajoute (`Supplement` : le voile de la pluie avant les nappes ; après, l'horizon
   d'or, l'aire de la lumière, le passé éteint). Le tramage suit la colonne de l'axe : une fenêtre au repos est au pixel de la même fenêtre
   dans la bande. Deux options de la trame, pour les frises seulement : les nappes **ardoise la nuit** (`nappes_de_nuit`, blanches le jour,
   comme l'esquisse) et les nappes des jours **lissées sur trois heures** (une heure y fait 6 pixels). Le tampon de travail de la trame
   (3,8 ko) vit dans l'état de l'accueil, en PSRAM, pas sur la pile de la tâche LVGL. La page « 72 heures » est inchangée au pixel.
4. **Ce que montre chaque frise** (`main/ui_frises.cpp`, `main/ui_principal_b.cpp`) :
   - **la colonne « maintenant »** : le ciel de l'heure qui vient, la phrase de la pluie en haut à gauche (« Pluie », « dans 16 min »), les
     barres de 5 minutes sur l'horizon, la température, le vent ; plus d'icône ;
   - **la frise des heures** : le ciel continu, les barres de pluie posées sur l'horizon au grain de leur bloc, les repères de quart
     d'heure là où la source en donne (aucun tant que le lot « données » n'est pas fusionné), minuit en pointillé avec le nom du jour, le
     lever et le coucher en points d'or sur l'horizon avec leur heure, l'aire de la lumière et le pointillé du ciel clair, la courbe des
     températures, le vent et ses rafales (« raf. 45 »), l'heure ;
   - **la frise des jours** : sous chaque jour, une case d'en-tête (le nom, un petit soleil dessiné et ses heures de soleil « 7,0 h »,
     dans l'or si le jour est ensoleillé) ; un ciel continu de minuit à minuit, la limite des jours en pointillé fin, les étoiles et la
     course du soleil, les colonnes de lumière jusqu'en bas ; l'aire dorée de la lumière à l'échelle du ciel clair du midi du jour (comme
     avant, `sommet_lumiere`) avec le potentiel par ciel clair en pointillé ; la courbe des températures (ADR-0036), le cumul de pluie et le
     vent ; aujourd'hui encadré, son passé éteint (au quart d'heure près).

   Les textes posés sur le ciel ont un liseré sombre, comme la page « 72 heures ». Aucune couleur écrite en dur dans l'interface : les
   teintes du ciel sont des rôles de `ciel72::Palette` et `ciel_frises::Palette`.
5. **Au repos, une image par ciel** : le ciel de la colonne « maintenant », celui des heures et celui des jours sont tramés une fois en
   images RGB565 + alpha (A8) en PSRAM. L'alpha est la **couverture** du rectangle arrondi du ciel (`calque::couverture`, testée), donc
   chaque image porte ses propres coins anticrénelés : les heures arrondies aux quatre coins (10 unités, concentriques à la carte), les
   jours sous leurs en-têtes avec les deux coins du bas arrondis (14 unités). L'image est posée comme une forme cuite avec les autres
   (`Forme::IMAGE`) ; sa clé (tout ce qu'elle montre : données, axe, décalage, échelle, passé au quart d'heure, sommet de la lumière)
   décide quand la refaire.
6. **Au glissé (ADR-0035)** : chaque tranche de la bande trame le même ciel sur l'axe de la bande, directement dans la bande ; les coins
   fixes posés sur la bande sont le fond (et le verre de la carte des heures) avec un masque égal à `255 − couverture` : la bande glissée
   est au pixel de l'image au repos, coins compris. La bande des jours garde le fond de l'écran au-dessus du ciel, sous les en-têtes. Le
   **redessin en direct**, quand une bande n'est pas prête, n'a pas de ciel : la frise glisse sur le verre de la carte, comme avant ce lot,
   le temps que la bande se prépare.
7. **Le jour sous le doigt**, pour la fenêtre d'un jour (ADR-0038) : `glisse::colonne_sous` (noyau, testée) et
   `ui_principal_jour_sous(x, y)` donnent le rang du jour sous un point de la frise des jours, glissé compris, ou -1 : un seul calcul de la
   géométrie des colonnes pour le dessin et le toucher.
8. **La mémoire** (calculée sur la 7B, non mesurée sur la carte) : la bande des heures passe d'environ 1,38 Mo (11 colonnes visibles) à
   2,53 Mo au plus (6 visibles, 72 colonnes : 6 588 × 192 pixels) ; celle des jours d'environ 1,01 Mo à 1,42 Mo (1 926 × 368) ; les trois
   images au repos ajoutent environ 1,05 Mo (heures 549 × 192 pixels, 316 ko ; jours 688 × 322, 665 ko ; « maintenant » 128 × 192, 74 ko ; 3 octets par pixel). Au total, environ 2,6 Mo de PSRAM de
   plus ; rien de plus dans la mémoire interne. La composition du ciel (`ciel_frises::Frises`, 15 064 octets) et le tampon de la trame
   vivent dans l'état de l'accueil B, en PSRAM.
9. **Pile et taille**, mesurées le 10/12/2026 sur l'ELF de la 7B (ESP-IDF 5.5.5, `8f16579`, comparé à `main` `354bad5` compilé de même) :
   `tools/pile_statique.py` dit que toutes les chaînes tiennent ; la pire de la tâche LVGL (ses minuteurs, 5 776 o au pire, marge
   1 904 o sur 8 192) ne change pas ; une tranche de la bande du calque passe de 4 144 à 4 496 o (la trame du ciel), le toucher vers la
   page « 72 heures » de 5 456 à 5 568 o, les dessins de l'accueil de 4 816 à 4 864 o. Le binaire de la 7B passe de 2 837 328 à
   2 887 648 octets (+50 320, +1,8 %). La marge réelle de la pile sur la carte n'est pas mesurée.

## Alternatives écartées

- **Garder les icônes sur le ciel** : deux langages pour la même chose ; Axel a choisi le ciel seul.
- **Un ciel par case** (un rectangle par heure et par jour) : le ciel de l'esquisse est continu de minuit à minuit, et les nuages qui
  passent d'une case à l'autre se lisent mieux.
- **Interpoler au-delà du grain de la source** (des nuages heure par heure au-delà de 72 h) : ce serait inventer ce que la source ne dit
  pas. Les nuages vont d'une heure native à la suivante (le trait le plus simple entre deux valeurs connues), la lumière et la pluie
  restent par bloc.
- **Un ciel clair quand rien n'est connu** : c'est ce que faisait la première version de ce lot à Fort-de-France au-delà de 39 heures ;
  remplacé par le jour de la source, ou un ciel inconnu.
- **Dessiner le ciel sous le doigt en direct** : la trame d'une frise entière ne tient pas une image de la dalle ; le calque (ADR-0035)
  la prépare d'avance par tranches.
- **Copier la trame de la page « 72 heures »** : une seule trame, rendue générique et testée, pour la page et les frises.

## Ce qui n'est pas fait ou pas vérifié

- **Le lot « données » (ADR-0037)** n'est pas fusionné : les quarts d'heure d'AROME-PI (pluie, type, brouillard, rafales au quart
  d'heure), le code du temps heure par heure (`serie_code`) et **les signes sous le nuage** ne sont pas branchés. `ciel_frises::Frises`
  a la place (`quarts_fin_s`, les repères de quart d'heure) ; la neige garde la couleur de la pluie. À faire par la branche fusionnée la
  seconde.
- **Sur une carte** : jamais flashée. Le temps de trame d'une image au repos et d'une tranche de la bande sur le P4 (il tient la tâche
  LVGL), la fluidité du glissé, la PSRAM libre et la marge de pile réelle ne sont pas mesurés ; l'aspect n'a été vu que sur le PC.
- **Le thème clair** : le ciel est le même image de nuit et de jour, sans esquisse claire.
- **Les signes au-delà de 72 h** : ils suivront les blocs (un signe par bloc de 3 ou 6 h, jamais par heure).

## Ce qui la remettrait en cause

Un glissé qui ne tiendrait plus une image par mouvement à cause de la bande plus large (alors : moins de colonnes de la bande gardées, ou
la bande des heures en deux) ; une trame au repos trop lente sur la carte pour suivre les données (alors : le ciel des jours refait moins
souvent, le passé au quart d'heure seulement à l'heure) ; une PSRAM trop juste (alors : les images au repos sans alpha, coins posés comme au
glissé).
