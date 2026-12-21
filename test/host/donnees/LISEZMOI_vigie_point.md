# Réponses réelles de Vigie (météo d'un point)

Captures de `GET /v1/point?lat=…&lon=…&compact=false` faites le 09/12/2026 entre 16:40:40 et 16:41:13 UTC (Lorient : recapturée le
10/12/2026 à 12:29:25 UTC) sur l'instance publique `https://vigie.auxfilsdesidees.fr`, **sans modification** (octet pour octet, décompressées), par `test/host/capturer_vigie_point.py`.
L'instance avait trois minutes de service : vigie-api `f785b5b`, qui date chaque heure de `hourly` et de `rain_hourly` par son début
(ADR 0080 de vigie_api). Lorient a été recapturée sur vigie-api `ff2f225`, la première qui donne `temp_hourly` (la température de
chaque heure sur 14 jours, vigie-api#265) ; les quatre autres ne l'ont pas : elles restent le cas d'une Vigie plus ancienne. Elles servent d'échantillons à `test_vigie_point.cpp` et au contrôle indépendant
`test/host/controle_python_vigie_point.py` ([ADR-0031](../../../docs/decisions/0031-vigie-source-meteo-de-l-ecran.md)).

| Fichier | Lieu demandé | Service relayé (`weather_provider`) | Octets (JSON / sur le fil en gzip) | Cas |
|---|---|---|---|---|
| `vigie_point_lorient.json` / `.inc` | 47,748 / -3,370 | Météo-France (AROME, ARPEGE) | 62 845 / 10 905 | France : pluie proche PIAF, douze pas de 5 min ; 335 heures de pluie, 336 de ciel, 336 de température (`temp_hourly`) |
| `vigie_point_strasbourg.json` / `.inc` | 48,580 / 7,750 | Météo-France (AROME, ARPEGE) | 62 512 / 11 094 | France, il pleut à la capture : une intensité PIAF non nulle |
| `vigie_point_oslo.json` / `.inc` | 59,914 / 10,752 | Open-Meteo | 49 479 / 8 449 | hors de France : pluie proche d'Open-Meteo par quarts d'heure (sèche) ; jour court de décembre |
| `vigie_point_adelaide.json` / `.inc` | -34,929 / 138,601 | Open-Meteo | 47 025 / 7 742 | fuseau à la demi-heure (UTC+10:30) ; dernière valeur de `sky_hourly` nulle ; 3 heures seulement du dernier jour |
| `vigie_point_fort_de_france.json` / `.inc` | 14,616 / -61,059 | Météo-France (AROME Outre-mer) | 32 441 / 5 562 | outre-mer : 39 heures dont la dernière sans valeur de l'heure (`null`), pas de série du ciel, radar prolongé par Vigie (six pas de 5 min) |

Les captures du matin (08:57 UTC, Vigie d'avant `f785b5b`, qui datait les valeurs de l'heure par sa fin) ont été remplacées par
celles-ci ; elles sont dans l'historique de git. Aucune vraie réponse du secours MET Norway de Vigie n'a été capturée : Vigie ne le
relaie que quand Open-Meteo ne lui répond pas.

**Biarritz** (43,483 / -1,559, Météo-France AROME et ARPEGE, 66 880 / 12 144 octets, 12 pas de 5 min de pluie proche, 334 heures de ciel)
a été capturée le 13/12/2026 à 14:15:55 UTC sur l'instance publique, pour porter sur l'écran la carte Vigie de Home Assistant : c'est la
seule capture qui a la Lune (`moon.passes`, 16 passages, vigie-api#279), la direction et la rafale de chaque jour (`daily[].wind_deg`,
`daily[].gust_max`, vigie-api#277) et le code de chaque heure (`code_hourly`) ; les cinq autres restent le cas d'une Vigie plus
ancienne, sans ces champs.

Ces captures ont été faites à l'adresse du firmware d'alors, au millième de degré. Depuis ADR-0047 (21/12/2026), le firmware et
`capturer_vigie_point.py` demandent le nœud de 0,05 ° le plus proche avec `cell=0.05` : la prévision est la même (celle de la
maille de 0,05 °), seuls le radar de l'heure, l'air et les dangers proches sont lus au nœud. Une recapture le prendra.

`vigie_point_captures.json` garde, pour chaque lieu, l'adresse, l'instant du serveur (`server_utc`, que les tests prennent pour
« maintenant »), le fuseau IANA donné au lecteur, les tailles, la durée et les en-têtes utiles (`Cache-Control: public, max-age=450,
s-maxage=900`). Les `.inc` sont les mêmes octets en littéral brut C++ pour `#include` dans un test ; `attendu_vigie_point_*.inc` et
`lieux_vigie_point.inc` sont écrits par le contrôle Python, jamais à la main. Une recapture change tous les attendus : les
régénérer, puis relire l'écart avant de commiter. Les données gardent la licence du service qui les a produites
([THIRD_PARTY.md](../../../THIRD_PARTY.md)).

## `short_term` et `code_hourly` (ADR-0037, 10/12/2026)

- Lorient (19 pas), Strasbourg (22 pas) et Biarritz (19 pas) ont `short_term` (AROME-PI, quarts d'heure, France) ; Oslo, Adélaïde et Fort-de-France l'ont à `null`. Les attendus (`attendu_vigie_point_*.inc`) portent ces pas, écrits par `controle_python_vigie_point.py` (jamais à la main).
- **Seule Biarritz a `code_hourly`** (capturée le 13/12/2026) ; les cinq autres ne l'ont pas : leur série de codes est le repli (code de chaque heure de `hourly`, puis code du jour). Le chemin `code_hourly` est testé sur la vraie réponse de Biarritz et sur une variante FABRIQUÉE de la capture de Lorient (un `code_hourly` inventé glissé dans la vraie réponse), dite telle dans `test_vigie_point.cpp`.
