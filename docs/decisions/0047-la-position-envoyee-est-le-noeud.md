# ADR-0047 — La position qui quitte l'écran : le nœud de 0,05 ° vers Vigie, deux décimales vers les tiers, aucune dans les journaux

> **English summary.** The screen knows the chosen city to the metre and keeps it: sunrise and sunset are computed on the device.
> What leaves it is now coarser. **Vigie** (`/v1/point`, `/v1/vigilances`, `/v1/climate/normals`) receives the **node of the
> 0.05 degree grid** nearest to the place (about 5 km), the node of Vigie's own forecast, written with two decimals, and
> `cell=0.05` on `/v1/point`, the only one of these routes that knows it (vigie-api ADR 0092: with `cell`, the API refuses a
> position that is not a node). Before, Vigie received three decimals (about 110 m). **Open-Meteo, MET Norway and the NWS**
> receive **two decimals** (about 1 km), rounded, half away from zero; before, five decimals for Open-Meteo (about 1 m) and four,
> truncated, for MET Norway and the NWS. The serial log no longer writes any coordinate. Two places of the same cell send exactly
> the same addresses (`test_position_envoyee.cpp`). Compared on 21/12/2026 at about 03:13 (Paris time) on the public instance, at
> the place and at the node, for Chamonix, Brest and Strasbourg: the hours, the 14 days hour by hour, the short term, the
> probabilities, the storm levels and the alert level were identical; a day's UV maximum differed once (0.3 and 0.2); the radar's
> rain of the coming hour differed in two towns, and in Strasbourg it said "rain within the hour" at the node and not at the place
> (at most 0.36 and 0.48 mm/h); the air quality index differed by 1 or 2. The radar is read at the node, up to 3.4 km from the
> place at 45° of latitude. Amends ADR-0009, ADR-0014 and ADR-0031. The sea spot is not changed (its
> position is the spot's, not the user's). Status: **proposed**; seen on host tests and on the public API, not flashed when written.

- **Statut** : **proposée**, écrite le 21/12/2026 à la demande de la session pilote, dans l'ordre de PR qu'elle a fixé (« 2) la
  confidentialité (le nœud) »), d'après son audit de confidentialité du 20/12/2026 (constat « Méridien n'applique pas la règle du
  nœud ») et l'ADR 0092 de vigie-api. Vue sur les tests du noyau et sur l'API publique de Vigie ; pas flashée quand elle est écrite.
- **Contexte** :
  - Le site de Vigie n'envoie jamais la position du visiteur : il envoie le nœud de la grille de 0,05 ° le plus proche et garde la
    position dans le navigateur ; l'appli envoie un nœud de 0,01 ° avec `cell=0.01`. L'ADR 0092 de vigie-api (18/12/2026, amendé le
    20/12) en fait la règle : un client dit que sa position est le nœud d'une maille par `cell` (0,01 ou 0,05) sur `/v1/point`,
    `/v1/avalanches` et `/v1/drought`, et l'API refuse alors toute position qui n'est pas un nœud (HTTP 422, relu le 21/12/2026 :
    `lat=45.92&lon=6.85&cell=0.05`).
  - Méridien envoyait à Vigie la ville au millième de degré (environ 110 m) sur trois routes périodiques (la météo toutes les
    10 minutes, les alertes toutes les 15, les normales une fois par jour), à Open-Meteo à cinq décimales (environ 1 m) dès que
    Vigie ne répond pas (le repli est automatique), à MET Norway et au NWS à quatre décimales tronquées. Le journal série écrivait la
    position en e5 à chaque requête des alertes et des normales ; un journal se copie dans un rapport de bogue.
  - Sans `forecast_grid`, la prévision de `/v1/point` est déjà celle de la maille de 0,05 ° : seuls quelques blocs étaient lus au
    lieu exact (le radar de l'heure, le court terme, l'air, les dangers proches).
- **Décision** :
  1. **Une seule règle, dans le noyau pur** : `components/core/include/ecran/position_envoyee.hpp`. Arrondi au multiple le plus
     proche, la moitié loin de zéro (`arrondir_e5`) ; `noeud_vigie_e5` (pas de 0,05 °) ; `pour_tiers_e5` (pas de 0,01 °) ;
     `ecrire_centiemes` écrit deux décimales, sans « -0.00 ». Toutes les requêtes qui portent la position passent par elle.
  2. **Vers Vigie, le nœud de 0,05 °**, écrit avec deux décimales (« 45.90 », « -4.50 ») : `/v1/point` avec `cell=0.05` ;
     `/v1/vigilances` et `/v1/climate/normals` sans `cell` (ces routes ne le connaissent pas ; un nœud reste une position valable).
     C'est la maille de la prévision de Vigie : la météo affichée ne change pas.
  3. **Vers les tiers, deux décimales** : Open-Meteo (la source « Automatique » quand Vigie ne répond pas, et les modèles choisis),
     MET Norway et le NWS. MET Norway en accepte quatre au plus ; le NWS répond sans redirection à deux décimales, zéros finaux
     compris (`/points/39.70,-105.00`, HTTP 200, relevé le 21/12/2026). La troncature de l'[ADR-0014](0014-met-norway-et-nws-comme-sources.md)
     devient un arrondi.
  4. **Aucune coordonnée dans le journal série** : les lignes « requête Vigie » des alertes et des normales ne gardent que l'adresse
     de base, la langue et le nombre d'échecs.
  5. **Une preuve par test** : deux lieux de la même maille de 0,05 ° donnent exactement les mêmes trois adresses vers Vigie, et deux
     lieux de la même maille de 0,01 ° les mêmes adresses vers les tiers ; toute une maille, bords compris, donne les adresses de son
     nœud ; un pas au-delà, celles du nœud voisin (`test/host/test_position_envoyee.cpp`). Les scripts de capture refont la même
     règle en lisant les constantes de l'en-tête (`test/host/position_envoyee.py`), et Vigie a répondu 200 aux dix adresses au nœud
     des lieux des tests d'alertes le 21/12/2026 (`capturer_vigie.py --noeuds`).
- **Mesure du 21/12/2026** (API publique `vigie.auxfilsdesidees.fr`, vers 03 h 13 heure de Paris, une requête de `/v1/point`
  toutes les 8 secondes) : Chamonix (45,9237 ; 6,8694 → nœud 45,90 ; 6,85), Brest (48,3904 ; -4,4861 → 48,40 ; -4,50), Strasbourg
  (48,5734 ; 7,7521 → 48,55 ; 7,75), chaque ville demandée à l'adresse d'avant (trois décimales) puis au nœud avec `cell=0.05` :
  - **identiques** dans les trois villes (comparaison bloc par bloc des deux réponses) : le service relayé (Météo-France AROME et
    ARPEGE), le niveau d'alerte local, la météo du moment hors qualité de l'air (température, ressentie, vent, rafale, direction,
    pluie de l'heure, code), les 72 heures (`hourly`), les 14 jours heure par heure (`rain_hourly`, `sky_hourly`, `temp_hourly`,
    `code_hourly`), les probabilités, les dangers proches ; le court terme AROME-PI (à Brest son horizon a perdu une minute entre les
    deux requêtes, faites à 8 s d'écart) ; le niveau d'orage de chaque heure (à Chamonix, la densité d'éclairs de trois heures varie
    d'un centième par 100 km², sans changer de niveau) ;
  - **jours** : identiques, sauf l'UV maximum du jour à Chamonix (0,3 au lieu, 0,2 au nœud) ;
  - **différents** : la pluie de l'heure qui vient au radar à Chamonix (fin de série 0,12 / 0,36 / 0,6 mm/h au lieu, 0 / 0,6 /
    0,48 au nœud) et à Strasbourg, où **Vigie annonçait de la pluie dans l'heure au nœud et pas au lieu** (`rain_expected_60m`
    faux au lieu, vrai au nœud ; au plus 0,36 et 0,48 mm/h) ; la qualité de l'air (indice européen 20 et 19 à Chamonix, 27 et 25 à
    Strasbourg) ; le débit de la rivière ; les passages de la lune, à quelques secondes près ; rien d'autre à Brest ;
  - `/v1/vigilances` et `/v1/climate/normals` au nœud : HTTP 200 dans les trois villes.
- **Alternatives écartées** :
  - *Le nœud de 0,01 ° avec `cell=0.01`, comme l'appli* : plus fin que la prévision de Vigie sans `forecast_grid`, donc plus de
    position envoyée pour la même météo. À rouvrir si l'écran demande un jour la prévision fine.
  - *Garder trois décimales vers Vigie* : 110 m désignent une maison ; la règle de Vigie est le nœud.
  - *Le nœud de 0,05 ° vers les tiers aussi* : Open-Meteo et MET Norway calculent au point demandé (interpolation) ; deux décimales
    gardent une prévision proche du lieu sans le désigner. À rouvrir si le propriétaire le veut.
  - *Chiffrer ou masquer la position dans le journal* : rien à y lire ; elle ne sert à aucun diagnostic.
- **Hors de cette décision** : le **spot de surf** part tel quel vers Open-Meteo marine (`surf_requete.hpp`, cinq décimales) : sa
  position est celle d'un spot public choisi dans la liste, pas celle de l'utilisateur. La recherche de ville n'envoie que le texte
  tapé, aucune coordonnée.
- **Conséquences** :
  - Le radar de l'heure, l'air et les dangers proches de Vigie sont lus au nœud, jusqu'à 3,4 km du lieu à 45° de latitude (la
    demi-diagonale d'une maille de 0,05 °, 3,9 km à l'équateur) : une pluie faible au bord d'une averse peut être annoncée au nœud
    et pas au lieu, ou l'inverse (Strasbourg le 21/12/2026), et l'arrivée de la pluie quelques minutes plus tôt ou plus tard.
  - Les normales choisissent leur station dans un rayon de 50 km autour du nœud : la station ne change que pour un lieu au bord de
    ce rayon.
  - Les adresses deviennent plus courtes : la plus longue d'Open-Meteo passe de 897 à 891 octets, sa première ligne de 885 à 879
    (`buffer_size_tx` reste 1024).
  - Les réponses gardées pour les tests ont été capturées avec les adresses d'avant ; leurs notes (`test/host/donnees/LISEZMOI*.md`)
    le disent, et une recapture prendra les nouvelles.
- **Amende** : l'[ADR-0009](0009-alertes-officielles-par-vigie.md) (la position arrondie à 10⁻³ °),
  l'[ADR-0014](0014-met-norway-et-nws-comme-sources.md) (la troncature à quatre décimales) et
  l'[ADR-0031](0031-vigie-source-meteo-de-l-ecran.md) (la position au millième de degré).
