# ADR-0052 — Une météo qui a vieilli le dit, partout de la même façon

> **English summary.** Old weather must never pass for the current one. (1) When Vigie says in its provider name that it serves an old
> answer ("(stale cache)"), the weather is outdated once its data are more than 30 minutes old, or at once when their age is unknown,
> and it is not written to the cache. (2) Without a network, it becomes
> outdated after 30 minutes, as after three failed requests, instead of 2 hours. (3) An outdated "now" is replaced by the forecast of the
> current hour; without one it is hidden, never shown next to today's time. (4) Rain "in N minutes" is not announced from data older than
> 30 minutes. (5) One sentence everywhere: "Data from 07:52 · outdated"; from 24 hours on, the date. Status: **proposed**; seen on host tests and PC
> renders, not on a board.

- **Statut** : **proposée**, écrite le 25/12/2026 après un audit de logique ; corrections demandées par Axel, le détail attend son avis.
  Vue sur les tests du noyau et les rendus du PC, **pas sur une carte**.
- **Amende** : l'[ADR-0016](0016-accueil-aere-pluie-et-alerte-en-bandeau.md) (point 4, données périmées) et
  l'[ADR-0045](0045-pas-de-tiret-a-l-accueil.md) (une valeur périmée sans prévision est masquée comme une valeur inconnue).

## Contexte

Quatre façons d'afficher une vieille météo comme celle du moment :

- Vigie sert son dernier cache quand ses sources ne répondent plus, et l'écrit dans le nom du service, « (stale cache) ». L'écran
  effaçait ces mots pour le crédit, sans rien en garder.
- La règle « périmée après 30 minutes » comptait des requêtes ratées. Wi-Fi coupé, aucune requête ne part : rien n'était compté, et la
  météo restait « actuelle » 2 heures.
- Après une longue coupure, la dernière température mesurée restait en grand à côté de l'heure, sous « Données périmées » sans dire de quand.
- « Pluie dans 10 min » s'appuyait sur la série des prévisions sans regarder son âge ; seule la météo du moment avait une limite de 30 minutes.

## Décision

1. **La source est crue.** `Releve::ancienne` ; le relevé est périmé dès que ses données ont plus de 30 minutes, ou tout de
   suite si leur âge est inconnu. Depuis le 25/12/2026 au soir (vigie-api#522), Vigie le donne : `current_age_s` date la météo. `daily_age_s`
   seul (des jours vieux, un moment frais) ne la vieillit que passé 6 h, et seulement si le nom du service dit aussi « (stale cache) » : en
   France, cette source ne donne qu'une part des jours. Avec une Vigie plus ancienne, l'âge se déduit du premier quart d'heure de pluie quand il vient d'un modèle et a
   plus de 45 minutes, ou de la dernière réponse à jour du même service pour le même lieu (la vieille est au moins aussi récente). Vigie
   met cette mention dès que son cache a dépassé 15 minutes : griser tout de suite aurait caché une mesure de 19 minutes. Un tel relevé n'est
   pas écrit dans le cache de la NVS, qui garde le dernier relevé à jour.
2. **L'absence de réseau** depuis une minute vaut trois échecs pour l'âge (`meteo::AttenteReseau`), aussi entre deux essais espacés (NWS, MET
   Norway). Si un essai était dû, c'est retenu jusqu'à la réponse suivante. Le compteur d'échecs, qui règle le rythme des essais, n'est pas touché.
3. **Le moment périmé devient la prévision de l'heure en cours** (température, temps, vent), grisée comme le reste
   (`frises::actualiser_moment`). Ce que la prévision ne donne pas (ressenti, humidité, pression) est masqué, et tout l'est quand
   aucune heure prévue ne couvre le moment. Tant que l'heure n'est pas connue (démarrage), la météo du cache reste, grisée. La page Détails garde les dernières valeurs mesurées : elle dit leur date à côté.
4. **La pluie proche se tait après 30 minutes** (`frises::pluie_proche_sure`). « Pluie vers 14 h », tirée des heures, reste ; la pluie que
   le radar vient de mesurer aussi.
5. **Une phrase, une fonction** : `age_meteo::phrase_perimee`. « Données de 7 h 52 · périmées » ; à partir de 24 heures, « Données du 24
   décembre · périmées » ; « Données périmées » sans heure connue, ou quand la place manque ; dans le
   thème horloge, aussi dès qu'une alerte occupe le milieu de la barre.

## Écarté

- **Demander l'âge à Vigie par un champ neuf** : écarté le 25/12 au midi, il fallait un changement de l'API ; elle l'a fait le soir même, repris le 26/12.
- **Garder la mesure et écrire son heure à côté** : deux heures côte à côte sur l'accueil, et toujours un chiffre faux en grand.
- **Compter une coupure comme des échecs** : le retour du réseau attendrait un délai de réessai allongé.

## Ce qui la remettrait en cause

Un autre sens de `current_age_s` ou de `daily_age_s`, ou un autre mot que « (stale cache) » : la lecture du point 1 en dépend.
