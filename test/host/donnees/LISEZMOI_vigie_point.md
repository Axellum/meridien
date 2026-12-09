# Réponses réelles de Vigie (météo d'un point)

Captures de `GET /v1/point?lat=…&lon=…&compact=false` faites le 09/12/2026 entre 08:57:25 et 08:57:58 UTC sur l'instance publique
`https://vigie.auxfilsdesidees.fr`, **sans modification** (octet pour octet, décompressées), par `test/host/capturer_vigie_point.py`.
Elles servent d'échantillons à `test_vigie_point.cpp` et au contrôle indépendant `test/host/controle_python_vigie_point.py`
([ADR-0031](../../../docs/decisions/0031-vigie-source-meteo-de-l-ecran.md)).

| Fichier | Lieu demandé | Service relayé (`weather_provider`) | Octets (JSON / sur le fil en gzip) | Cas |
|---|---|---|---|---|
| `vigie_point_lorient.json` / `.inc` | 47,748 / -3,370 | Météo-France (AROME, ARPEGE) | 62 821 / 10 612 | France : pluie proche PIAF, douze pas de 5 min |
| `vigie_point_strasbourg.json` / `.inc` | 48,580 / 7,750 | Météo-France (AROME, ARPEGE) | 62 694 / 11 350 | France, il pleut à la capture : intensités PIAF non nulles |
| `vigie_point_oslo.json` / `.inc` | 59,914 / 10,752 | Open-Meteo | 49 532 / 8 495 | hors de France : pluie proche d'Open-Meteo par quarts d'heure ; jour court de décembre |
| `vigie_point_adelaide.json` / `.inc` | -34,929 / 138,601 | Open-Meteo | 47 000 / 7 663 | fuseau à la demi-heure (UTC+10:30) ; dernière valeur de `sky_hourly` nulle |
| `vigie_point_fort_de_france.json` / `.inc` | 14,616 / -61,059 | Météo-France (AROME Outre-mer) | 30 843 / 5 500 | outre-mer : 35 heures seulement, pas de série du ciel, radar prolongé par Vigie (six pas de 5 min) |

**Une réponse MODIFIÉE, pas réelle** : `vigie_point_oslo_metno_modifiee.inc` (et son `attendu_…`) est la capture d'Oslo dont seul
`"weather_provider":"Open-Meteo"` devient `"weather_provider":"MET Norway (fallback)"` (11 octets de plus, rien d'autre). Elle n'a
pas de `.json` : le contrôle Python la fabrique à partir de `vigie_point_oslo.json` (`MODIFIEES`). Aucune vraie réponse du secours
MET Norway de Vigie n'a été capturée : Vigie ne le relaie que quand Open-Meteo ne lui répond pas. Elle vérifie une seule chose, la
convention de ses cumuls horaires, lue dans le code de vigie_api le 09/12/2026 (`MetNorwayCollector`, `next_1_hours`) : la valeur
de l'étiquette t porte sur l'heure qui COMMENCE à t, donc rien n'est recalé. Une vraie réponse MET Norway n'aurait ni probabilité,
ni UV, ni lumière, ni `sky_hourly`, et sa `rain_hourly` s'arrêterait avec ses heures : ces valeurs-là ne sont pas les siennes.

**Captures à refaire** quand Vigie datera chaque heure de `hourly` et `rain_hourly` par son début (décision d'Axel du 09/12/2026) :
celles-ci portent l'ancienne datation (les cumuls à la fin de l'heure, sauf MET Norway), que le lecteur recale
([ADR-0031](../../../docs/decisions/0031-vigie-source-meteo-de-l-ecran.md), point 5).

`vigie_point_captures.json` garde, pour chaque lieu, l'adresse, l'instant du serveur (`server_utc`, que les tests prennent pour
« maintenant »), le fuseau IANA donné au lecteur, les tailles, la durée et les en-têtes utiles (`Cache-Control: public, max-age=450,
s-maxage=900`). Les `.inc` sont les mêmes octets en littéral brut C++ pour `#include` dans un test ; `attendu_vigie_point_*.inc` et
`lieux_vigie_point.inc` sont écrits par le contrôle Python (`--ecrire`), jamais à la main. Une recapture change tous les attendus : les
régénérer, puis relire l'écart avant de commiter. Les données gardent la licence du service qui les a produites
([THIRD_PARTY.md](../../../THIRD_PARTY.md)).
