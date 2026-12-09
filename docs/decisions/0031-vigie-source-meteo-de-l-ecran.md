# ADR-0031 — Vigie, source météo de l'écran

> **English summary.** With the « Automatique » weather source (the default), the screen now asks Vigie, the author's own service,
> `GET /v1/point?lat=…&lon=…&compact=false` (the request of Vigie's Android app), every 10 minutes, at the address of the alert
> settings (the public instance when empty). One answer fills both the current weather contract (`Meteo`, `MeteoDetail`, the
> cache) **and** the rich forecasts of the new home screen (`visuel::Previsions`: 72 hours, 14 days, clouds by layer, light, air
> quality, rain of the coming hour from Météo-France's 5-minute nowcast or from the model). When Vigie does not answer (or after a 429/503), Open-Meteo answers as
> before, and the rich forecasts are then derived from its 24 hours and 7 days (the rest stays unknown). Explicit choices (a national
> model, MET Norway, NWS) are unchanged. The credit names the service Vigie relays (« Météo-France (AROME, ARPEGE) » with Licence
> Ouverte 2.0 and Open-Meteo, or Open-Meteo) « via Vigie ». The reader is pure integer C++ in the core, tolerant section by section,
> checked against five real answers and an independent Python reading. Status: **proposed**; seen in PC tests and compiled for the
> 7B and the Tab5, never flashed or run on a board.

- **Statut** : **proposée**, écrite le 09/12/2026 à la demande de la session qui coordonne le nouvel accueil (pour Axel).
- **Vu sur** : tests du noyau sur le PC (cinq réponses réelles du 09/12/2026, contrôle indépendant en Python), compilation pour la 7B
  et le Tab5 ; **jamais flashée ni lancée sur une carte**. Mesures : [docs/mesures/vigie-meteo.md](../mesures/vigie-meteo.md).

## Contexte

Le nouvel accueil dessine des frises (72 heures, 14 jours, nuages par étage, lumière, qualité de l'air, pluie de l'heure qui vient)
que la requête Open-Meteo de l'écran ne ramène pas : elle donne 24 heures, 7 jours et quatre quarts d'heure de pluie
([ADR-0003](0003-reglages-par-page-web-et-meteo-open-meteo.md), [ADR-0010](0010-source-meteo-par-pays-et-client-reseau-commun.md)).
Le contrat de ces frises, `visuel::Previsions` (`components/core/include/ecran/visuel_previsions.hpp`, 7 800 octets), est commun à
l'écran et au banc de rendu du PC.

Vigie, le service de l'auteur, sert déjà les alertes ([ADR-0009](0009-alertes-officielles-par-vigie.md)) et les normales
([ADR-0029](0029-accueil-est-ce-normal-et-page-sources.md)). Sa route `GET /v1/point` (celle de l'application Android de Vigie, avec
`compact=false`) donne en une réponse tout ce que les frises demandent : courant, `hourly` (72 heures), `daily` (14 jours),
`sky_hourly` (nuages par étage et rayonnement, 14 jours), `rain_hourly`, `rain_nowcast` (pluie de l'heure qui vient : par pas de 5 min
quand Météo-France couvre le lieu — prévision immédiate PIAF en métropole, image radar déplacée par Vigie outre-mer —, sinon par quarts
d'heure du modèle) et la qualité de l'air
(`air_hourly`, données CAMS). Pour la France et l'outre-mer
Vigie relaie Météo-France (AROME, ARPEGE, AROME Outre-mer) ; ailleurs, Open-Meteo. Elle dit lequel dans `weather_provider` et
`weather_attribution`.

Relevé le 09/12/2026 sur l'instance publique (cinq lieux, détail dans la page de mesures) : 30,8 à 62,8 Ko de JSON, **5,5 à 11,4 Ko
sur le fil** (gzip), 0,2 à 0,7 s d'aller-retour depuis le PC, `Cache-Control: public, max-age=450, s-maxage=900`.

## Décision

1. **« Automatique » = Vigie d'abord.** Pour la source « Automatique » (le défaut), l'appareil demande
   `GET <adresse>/v1/point?lat=…&lon=…&compact=false`, position au millième de degré, `User-Agent: Meridien/ESP32-P4 (meteo)`, à
   l'adresse de Vigie des réglages des alertes (l'instance publique si elle est vide), avec le client HTTPS commun (gzip, tampons en
   PSRAM, borne de 160 Ko). Les choix explicites (un modèle national d'Open-Meteo, MET Norway, le NWS : [ADR-0014](0014-met-norway-et-nws-comme-sources.md))
   ne changent pas : celui qui choisit un service l'obtient. Vigie ne dépend pas de l'interrupteur « Alertes officielles » : il ne
   coupe que les alertes.
2. **Rythme : une requête toutes les 10 minutes**, plus au plus un dixième d'aléa (`vigie_point_requete.hpp`). Justification : Vigie
   déclare sa réponse fraîche 7,5 min (`max-age=450`), 15 min pour un cache partagé (`s-maxage=900`) ; demander plus souvent
   risque de ne rien ramener de neuf, et 10 min suffisent à la pluie de l'heure qui vient (pas de 5 à 15 min). 144 requêtes par jour
   et par écran. Après un échec, Vigie est redemandée dans 5, 10, 20 puis 30 minutes
   (30 au moins après un HTTP 429 ou 503) ; **pendant ce temps la météo vient d'Open-Meteo**, à son propre rythme.
3. **Repli : Open-Meteo, comme avant.** Vigie absente, en pause, réponse refusée ou mémoire manquante : la requête Open-Meteo
   « Automatique » d'aujourd'hui part dans le même pas. Les prévisions riches sont alors **tirées de la météo publiée**
   (`ecran/previsions_repli.hpp`) : 24 heures, 7 jours, nuages totaux, et la pluie des quatre quarts d'heure ramenée à une intensité
   (mm/h) ; étages de nuages, lumière, qualité de l'air et séries de 14 jours restent **inconnus**, jamais 0. Même chose pour MET
   Norway, le NWS et le relevé du cache relu au démarrage. Les couches de nuages et le rayonnement d'Open-Meteo ne sont pas ajoutés
   à sa requête dans ce lot : il faudrait toucher son lecteur, le cache v2 et leurs contrôles Python ; à rouvrir si le repli dure.
4. **Un seul lecteur, pur, en entiers** (`components/core/include/ecran/vigie_point.hpp`, `json_mini.hpp`) : une lecture remplit la
   météo de l'écran actuel (`Meteo` : courant, 24 heures, 7 jours, quarts d'heure, d'où `MeteoDetail`, `VueMeteo` et le cache NVS) **et**
   `Previsions`. Tolérant section par section : une section absente ou invraisemblable est vidée seule et dit pourquoi (dix
   diagnostics, journalisés) ; un `null` reste inconnu ; sans `current` lisible rien n'est publié. Mémoire de travail 3,7 Ko et
   prévisions 7,8 Ko en PSRAM (≈ 11,7 Ko alloués à la première requête, jamais libérés), hors de la pile de la tâche.
5. **Conventions de Vigie, appliquées telles quelles** (recoupées sur les cinq réponses, dans le contrôle Python et dans le code de
   vigie_api) : le sens des cumuls de `hourly` (pluie, probabilité, UV, lumière) et de `rain_hourly` dépend du service relayé,
   que `weather_provider` nomme. Open-Meteo et Météo-France (servi au format d'Open-Meteo) couvrent l'heure qui **précède** leur
   étiquette, même si le schéma de Vigie écrit « start of the hour » : ils sont recalés d'une heure. Le secours MET Norway
   (« MET Norway (fallback) », `next_1_hours`) couvre l'heure qui **commence** à l'étiquette : rien n'est recalé. Le suffixe
   « (stale cache) » ne change rien. `sky_hourly` est déjà recalé ; `RainNowcast.start_utc` est le début du premier pas. La pluie
   proche est toujours une **intensité** (mm/h × 100) : un cumul de 15 min est multiplié par 4.
   **Ce recalage est provisoire** : il est juste pour la Vigie en service le 09/12/2026, mais Axel a décidé le même jour que Vigie
   datera elle-même chaque heure par son début. Quand cette correction sera en service, le recalage disparaîtra du lecteur et du
   contrôle Python, et il faudra refaire les captures de `test/host/donnees/vigie_point_*` et leurs attendus (celles d'aujourd'hui
   portent l'ancienne datation). Rien ne sera flashé entre les deux.
6. **Publication** : `meteo_etat_publier(meteo, origine, previsions)` garde les prévisions (7,8 Ko, PSRAM) avec la météo, sous le
   même verrou et le même numéro de version ; l'écran les lit par `meteo_previsions_lire()` (copie seulement quand la version change) et
   passe `entrees.previsions` (nul s'il n'y a rien : l'accueil se rabat sur la météo du moment).
7. **Crédit** : l'origine est une famille à part, `Famille::Vigie` (jamais dans la table des choix). La phrase nomme le service relayé,
   « via Vigie » : « Données météo : Météo-France (AROME, ARPEGE) (Licence Ouverte 2.0) et Open-Meteo (licence CC BY 4.0), via
   Vigie » quand Vigie relaie Météo-France (sa `weather_attribution` cite aussi Open-Meteo) ; « Données météo : MET Norway
   (licences CC BY 4.0 et NLOD 2.0, données adaptées), via Vigie » quand elle relaie son secours MET Norway (mot pour mot la
   licence du crédit direct de MET Norway, [ADR-0014](0014-met-norway-et-nws-comme-sources.md), lien vers api.met.no) ; sinon
   « Données météo : Open-Meteo (licence CC BY 4.0), via Vigie ». Le nom montré n'a jamais les mots que Vigie ajoute pour dire
   comment elle a eu la météo, « (fallback) » et « (stale cache) » (`nom_relaye_affiche`, appliqué à la lecture) ; les parenthèses
   qui nomment des modèles restent. Le nom relayé est gardé en NVS avec le relevé, pour créditer juste dès le redémarrage. Page
   « Sources », page de réglages de l'écran et page web disent la même chose (`credits.hpp`, `api_reglages.hpp`, `app.js`).

## Alternatives écartées

- **Garder Open-Meteo et y ajouter ce qui manque** (72 heures, 14 jours, étages, rayonnement, plus l'API de qualité de l'air) : deux
  requêtes au lieu d'une, pas de pluie proche par pas de 5 min (PIAF), Météo-France seulement si on choisit le modèle à la main, et un
  lecteur Open-Meteo plus gros. Gardé comme **repli** seulement.
- **Vigie pour toutes les sources** : retirerait un choix explicite de l'utilisateur ; et si Vigie tombe, tous les écrans perdent la
  météo en même temps. Non.
- **Passer par l'interrupteur des alertes** : couper les alertes couperait la météo de Vigie sans le dire. La source se choisit
  dans « Source météo » ; l'adresse, elle, est partagée (une seule instance à régler).
- **Une requête toutes les 5 minutes** (pour la pluie par pas de 5 min) : Vigie déclare sa réponse fraîche 7,5 à 15 min, elle ne
  serait donc pas forcément plus récente ; le double de charge pour l'instance publique.

## Ce qui remettrait la décision en cause

- Une limite de l'instance publique plus basse que 144 requêtes par jour et par écran, ou des 429 relevés au journal.
- Un changement du schéma de `/v1/point` ou de ses conventions. C'est prévu pour les cumuls de `hourly` et de `rain_hourly`,
  que Vigie datera par le début de leur heure (point 5) : ce jour-là le recalage du lecteur décalerait d'une heure de trop, il
  faut le retirer et refaire les captures. Un service relayé renommé décalerait aussi d'une heure de trop ou pas assez. Les tests
  comparent aux captures du 09/12/2026, pas au service vivant. Le cas MET Norway n'est testé que sur une réponse **modifiée**
  (la capture d'Oslo renommée), aucune vraie réponse de ce secours n'ayant été capturée.
- Une mesure sur la carte : durée d'analyse, pic de RAM interne pendant la requête, ou un repli qui dure.

## Reste ouvert

- **Retirer le recalage des cumuls horaires** quand Vigie datera ses heures par leur début (décision d'Axel du 09/12/2026) :
  `detail::cumuls_en_fin_d_heure()` et ses usages dans `vigie_point.hpp`, la même règle dans `controle_python_vigie_point.py`, la
  réponse modifiée MET Norway (elle n'aura plus d'objet), puis refaire les captures et leurs attendus.
- **Crédit de la qualité de l'air** : `weather_attribution` cite CAMS (« Air quality: CAMS ENSEMBLE data provider ») ; aucune phrase de
  `credits.hpp` ne le nomme encore. À ajouter quand l'accueil montrera l'indice européen (`Previsions::aqi_eu`).
- **Lien de la Licence Ouverte 2.0 sur la page web** : le nom n'y est pas un lien (adresse du texte de la licence non vérifiée).
