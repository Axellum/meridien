# Plan de janvier à mars 2027

> **Summary (EN)** — Meridien is in “fixes only” mode: no new page, no new weather source. Priorities: find the cause of the 7B's brief white flash, try the first installation on a board with no Wi-Fi built in, then publish a test firmware others can install. The voice assistant, calendars and encrypted settings are on hold. The original plan by phases (November 2026) is in the git history (`git show 1e06ccf:docs/plan.md`).

Écrit le 22/12/2026. Méridien est en **corrections seulement** : ni nouvelle page, ni nouvelle source. Une ligne est finie quand l'effet a été vu sur la carte.

| | Quoi | Effort | Risque | Fini quand |
|---|---|---|---|---|
| 1 | **Flash blanc de la 7B** : lancer l'[essai prêt](mesures/flash-blanc-7b.md) | S, puis selon le résultat | faible | l'essai témoin désigne ou écarte l'interruption de la dalle ; ensuite, une semaine sans flash |
| 2 | **Première installation** sur une carte sans Wi-Fi compilé | S | moyen : les réglages de la carte sont remis à zéro | langue, Wi-Fi, ville saisis à l'écran, puis carte débranchée et rebranchée |
| 3 | **Version d'essai installable** : archives de `tools/emballer.py` | S | faible | publiée par l'auteur ; une autre personne l'a installée |
| 4 | **Wi-Fi** : coupure de la box, tentative refusée | S | faible | l'écran revient seul, sans redémarrage |
| 5 | **Page de réglages** : gagner sur les temps de réponse | S | faible | mesuré avant et après sur la carte, sinon abandonné |
| 6 | **MET Norway** : suivre ses règles de rythme (`If-Modified-Since`, Islande) | S | faible | réponse 304 vue au journal |
| 7 | **Version stable** | M | moyen | points 1 à 4 finis, et deux semaines sans redémarrage |

## En attente, sans date

Mise à jour par le réseau, réglages chiffrés ([étude](recherche/07-chiffrement-nvs.md)), assistant vocal, calendrier, essai sur un Tab5. Leur code préparatoire reste dans le noyau, sans être dans le firmware.

## À arrêter

- Les sondes du rétroéclairage : cette piste est écartée.
- Le passage complet des mutations sur le PC : GitHub le fait chaque semaine ; ici, seulement celles des tests touchés.
- Les longs récits datés dans la documentation : un fait, sa preuve, sa date.

## Décisions à prendre par Axel

- Accord de flash pour les points 1 et 2, et accord de publication pour le point 3.
- MET Norway : retirer l'Islande de sa liste (conseillé, Open-Meteo la couvre) ou garder la demande toutes les 30 minutes.
- À la première installation, prévenir à l'écran que la position arrondie part vers Vigie : la phrase reste à choisir.
