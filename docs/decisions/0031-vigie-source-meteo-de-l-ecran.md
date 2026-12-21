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
- **Amendée** : par l'[ADR-0047](0047-la-position-envoyee-est-le-noeud.md) le 21/12/2026 : la position part au nœud de 0,05 ° le plus proche avec `cell=0.05` (ADR 0092 de vigie-api), et plus au millième de degré ; Open-Meteo, en repli, la reçoit à deux décimales.
- **Vu sur** : tests du noyau sur le PC (cinq réponses réelles du 09/12/2026, recapturées à 16:40 UTC après le correctif de datation
  de Vigie, contrôle indépendant en Python), compilation pour la 7B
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

Relevé le 09/12/2026 sur l'instance publique (cinq lieux, deux fois, détail dans la page de mesures) : 30,8 à 63,1 Ko de JSON, **5,5
à 11,4 Ko sur le fil** (gzip), 0,15 à 0,7 s d'aller-retour depuis le PC, `Cache-Control: public, max-age=450, s-maxage=900`.

## Décision

1. **« Automatique » = Vigie d'abord.** Pour la source « Automatique » (le défaut), l'appareil demande
   `GET <adresse>/v1/point?lat=…&lon=…&compact=false`, position au millième de degré (depuis l'[ADR-0047](0047-la-position-envoyee-est-le-noeud.md) : le
   nœud de 0,05 ° le plus proche, avec `&cell=0.05`), `User-Agent: Meridien/ESP32-P4 (meteo)`, à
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
   vigie_api) : chaque heure de `hourly` et de `rain_hourly` est datée par son **début**, quel que soit le service relayé
   (`weather_provider`) : les valeurs de l'heure (pluie, probabilité, rafale, UV, lumière, code du temps) portent sur l'heure qui
   commence à l'étiquette, les valeurs instantanées sont celles de l'étiquette (ADR 0080 de vigie_api, vigie-api `f785b5b`, en
   service sur l'instance publique depuis le 09/12/2026 vers 16:37 UTC, décision d'Axel du même jour). Tout est lu tel quel, **rien
   n'est recalé**. La dernière heure d'une réponse peut n'avoir aucune valeur de l'heure (`null`, la Martinique) : elles y restent
   inconnues, jamais 0. `rain_hourly` a le nombre de pas que Vigie donne (335 pour les 14 jours d'Open-Meteo). `sky_hourly` donne le
   rayonnement de l'heure qui commence ; `RainNowcast.start_utc` est le début du premier pas. La pluie proche est toujours une
   **intensité** (mm/h × 100) : un cumul de 15 min est multiplié par 4.
   Jusqu'à ce correctif, Vigie recopiait ces valeurs à la fin de leur heure (sauf son secours MET Norway) et le lecteur les recalait
   d'une heure, selon `weather_provider` ; ce recalage est retiré, les captures et leurs attendus refaits depuis la production
   (09/12/2026, 16:40 UTC). Rien n'a été flashé entre les deux.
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
- Un changement du schéma de `/v1/point` ou de ses conventions. Aucun champ de la réponse ne dit comment une instance date ses
  heures : une Vigie d'avant `f785b5b` (une instance qu'on hébergerait soi-même sans ce correctif) serait montrée une heure en
  retard, sans que l'écran le sache. Les tests comparent aux captures du 09/12/2026 à 16:40 UTC, pas au service vivant. Aucune vraie
  réponse du secours MET Norway n'a été capturée : le lecteur la lit comme les autres (un test vérifie que le nom du service relayé
  ne change que le crédit).
- Une mesure sur la carte : durée d'analyse, pic de RAM interne pendant la requête, ou un repli qui dure.

## Reste ouvert

- **Crédit de la qualité de l'air** : `weather_attribution` cite CAMS (« Air quality: CAMS ENSEMBLE data provider ») ; aucune phrase de
  `credits.hpp` ne le nomme encore. À ajouter quand l'accueil montrera l'indice européen (`Previsions::aqi_eu`).
- **Lien de la Licence Ouverte 2.0 sur la page web** : le nom n'y est pas un lien (adresse du texte de la licence non vérifiée).
