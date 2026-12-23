# Flash blanc de la Waveshare 7B : ce qu'on sait, ce qui est écarté, l'essai suivant

> **English summary.** A few times a day the 7B's panel turns white for about one frame, usually while an HTTPS request is running.
> The films were measured again on 22/12/2026, grey level by grey level: dark areas become 5 to 20 times brighter while light areas barely
> change. A stronger backlight would multiply every level by the same factor, so **the panel itself goes white for about one frame**; the
> earlier conclusion (the backlight jumps) is withdrawn. **Mechanism proven on the board on 22/12/2026**: when the interrupt that
> restarts the image DMA is held for 1.45 ms or more, the panel shows the same white flash (12 out of 12); at 1.40 ms or less, never.
> **What holds it in normal use is not proven**; walking the whole PSRAM heap around every request (removed) held it for up to 1.44 ms.
> The fix gives the panel 2.2 ms between two images instead of 0.94, at 56 Hz instead of 60: on the board, 20 holds of
> 1.5 to 2.6 ms no longer gave any flash (from 2.7 ms on, they still do). Days without a flash in normal use remain to be seen.
> **One holder found on 23/12/2026**: the task watchdog report, written from an interrupt (10 to 11 ms) when the home screen takes more
> than 5 s to update without a break. It now pauses on the way: over the next 7 h on the board, no such report and no hold above
> 0.37 ms. The flash filmed on 22/12/2026 at 16:49 remains unexplained.

**Statut au 22/12/2026 : mécanisme prouvé sur la carte, coupable en service non prouvé, correction essayée sur la carte : elle supporte presque deux fois plus de retard. Reste à voir plusieurs jours de service sans flash.** Cette page remplace les conclusions plus anciennes ; le récit est dans le [dépannage](../depannage.md) et l'[ADR-0028](../decisions/0028-7b-code-en-psram-et-cache-l2-256-ko.md).

## Établi

- **C'est la dalle qui passe au blanc, pas la lumière qui augmente.** Rapport entre l'image du flash et la précédente, en lumière linéaire, selon le gris de départ :

  | Zone au départ | Film du 18/12 (un flash) | Film du 27/11 (sept flashs) |
  | --- | --- | --- |
  | sombre | × 8 à × 24 | × 5 à × 9 |
  | moyenne | × 3 à × 4 | × 2 à × 4 |
  | claire | × 1,2 à × 1,4 | × 1,1 à × 1,6 |
  | presque blanche | × 1,1 | × 0,9 à × 1,1 |

  Un rétroéclairage plus fort donnerait le même rapport partout. L'ancienne image reste visible en fantôme. Réserves : le téléphone applique sa propre courbe de tons et écrête le blanc, ce qui rapproche de 1 le rapport des zones claires. Une partie de l'écart peut donc venir du téléphone, mais à 100 % de luminosité le rétroéclairage ne pouvait plus monter, et le flash existe aussi. C'est une lecture de films, pas une mesure électrique.
- **Durée** : très clair pendant une seule image du film (60 par seconde), puis un reste qui s'efface en deux ou trois images.
- **Moment** : le plus souvent pendant une requête HTTPS (sept flashs sur huit le 27/11), quel que soit le serveur ou la taille de la réponse. De longues périodes sans flash : une heure sans rien ne prouve rien.
- Jamais vu avec le firmware ESPHome sur la même carte (observation de l'auteur).

## Écarté

Par des films et des journaux de l'auteur, gardés hors du dépôt :

- Le signal du rétroéclairage : le flash existe aussi à 100 % de luminosité, où ce signal est fixe (film de 90 minutes du 27/11).
- L'alimentation 5 V (deux sources, sept flashs sur une matinée puis aucun sur les deux l'après-midi, 27/11), l'appareil de mesure en ligne, un redémarrage, la durée sans redémarrage, le trafic Wi-Fi sans chiffrement.
- La coupure du cache pendant une écriture en flash : ce binaire exécute son code depuis la PSRAM.

**Rouvert** : « ce n'est pas l'image » et « ce n'est pas la liaison DSI ». La sonde du 13/11 qui lisait la liaison n'a jamais tourné pendant un flash vu par quelqu'un.

## Le mécanisme, prouvé le 22/12/2026

ESP-IDF 5.5.5 relance le DMA de l'image **par une interruption à la fin de chaque image** (`mipi_dsi_dma_trans_done_cb`). Si elle attend trop longtemps, la dalle manque une image et blanchit. La commande `trou` coupe exprès les interruptions du cœur de la dalle, environ 0,3 ms avant la fin d'une image ; le film donne le nombre de flashs :

| Coupure | Arrêt du DMA mesuré | Flashs filmés |
| --- | --- | --- |
| 0,5 ms | sous 0,5 ms | 0 sur 5 |
| 0,9 à 1,4 ms (six durées) | 0,58 à 1,11 ms | 0 sur 30 |
| 1,45 ms | 1,13 à 1,15 ms | 4 sur 4 |
| 1,5 et 1,6 ms | 1,18 à 1,30 ms | 8 sur 8 |
| 1,5, 3 et 10 ms (premier essai) | | 15 sur 15 |

Le seuil est donc un **arrêt du DMA d'environ 1,12 ms** : les 36 lignes sans image (0,94 ms) et un peu de réserve. Le flash provoqué ressemble à celui filmé le même jour en service (voile sur 94 à 100 % de la dalle, une à deux images).

## Ce qui retient l'interruption en service : un suspect, pas une preuve

`heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM)` parcourt tout le tas de la PSRAM, interruptions coupées. Le firmware l'appelait **trois fois par requête**, pour une ligne de journal. FrameOS a corrigé une panne voisine, même cause, sur une autre carte ([PR 1380](https://github.com/FrameOS/frameos/pull/1380)). Commandes `tas_dalle` et `tas_autre`, sur l'un et l'autre cœur, environ 3 000 à 3 400 blocs :

- le parcours retient les interruptions du cœur de la dalle **jusqu'à 1,44 ms**, même lancé sur l'autre cœur (il suffit que LVGL demande de la mémoire à ce moment) : assez pour un flash s'il commence pile à la fin d'une image ;
- environ 5 800 parcours forcés : arrêt du DMA de 1,00 ms au plus, **aucun flash filmé**. Avec trois parcours par requête, il n'explique donc pas à lui seul un flash toutes les dix requêtes.

Le parcours est retiré. D'autres retards existent : une interruption partagée s'exécute elle aussi interruptions coupées ([esp-idf 19472](https://github.com/espressif/esp-idf/issues/19472), même mécanisme avec le PPA, flash bleu).

## Un coupable trouvé dans la nuit du 22 au 23/12/2026 : le rapport du chien de garde

Écoute de `9ec7f12` du 22/12 à 18 h 51 au 23/12 à 7 h 40, sans flash provoqué : six retards au-dessus du seuil, de **10,0 à 11,2 ms**. Tous tombent sur `task_wdt: Task watchdog got triggered`, et il n'y a pas eu d'autre de ces messages.

| Heure | Retard | Arrêt du DMA | Flash |
| --- | --- | --- | --- |
| 02:53:08 | 10,2 ms | 9,3 ms | très probable, personne devant |
| 03:34:20 | 10,1 ms | aucun | peu probable |
| 03:55:22 | 11,2 ms | aucun | peu probable |
| 04:00:06 | 10,9 ms | 5,1 ms | très probable, personne devant |
| 07:26:03 | 10,0 ms | 0,3 ms | peu probable |
| 07:36:16 | 10,5 ms | 3,2 ms | **signalé par l'auteur** à cette heure, non filmé |

- **Le retard vient du rapport, pas du dessin.** ESP-IDF l'écrit sur la console depuis une interruption du cœur 0 (`task_wdt_isr`), celui de la dalle : l'interruption de l'image attend la fin.
- **Le rapport vient d'une mise à jour trop longue de l'accueil.** Elle se termine 4,5 à 4,8 s après la réponse météo (douze cas du journal, attente du minuteur comprise), puis l'écran est repeint. À 5 s sans repos du cœur 0, le chien de garde parle. Cinq des six cas suivent un relevé de près ; celui de 04:00 suit sans doute le changement d'heure, qui refait aussi les ciels.
- **Ce qui est long, c'est le calcul, pas les ciels.** Mesuré sur la carte le 23/12 à 8 h 06 (`b1a0901`), après un relevé : 4 380 ms, dont 3 115 de calcul (colonnes et composition), 485 pour tramer les trois ciels, 695 pour le reste de la préparation. Le suspect est la hauteur du soleil, refaite pour chaque heure des quatorze jours en `double`, que le P4 calcule par logiciel ; pas encore mesuré à part.
- **N'explique pas tout** : le flash filmé le 22/12 à 16:49 n'a pas ce message à côté de lui. Celui de 17:18:51 le même jour, sur `d481cd1`, l'a.

**Correction** : une pause de deux millisecondes au plus tous les 200 ms pendant le dessin des ciels, et une avant le repeint. Le chien de garde reste actif et inchangé. **Sur la carte depuis le 23/12 à 8 h 05** (`b1a0901`).

**Résultat de l'écoute, le 23/12 de 8 h 05 à 15 h 07** : 41 relevés météo, 70 mises à jour longues (4,3 s en général, 4,4 s au plus), aucun rapport du chien de garde. Dans les 2 533 bilans de la boîte noire : aucune image manquée, aucun arrêt du DMA, attente la plus longue 0,37 ms, pour un flash à partir d'environ 2,7 ms. La nuit d'avant, six retards de 10 ms et plus en 13 h. C'est la boîte noire qui le dit : la dalle n'a pas été filmée pendant ces 7 h, et il faut encore plusieurs jours de service.

Le plus long tronçon sans pause est maintenant le calcul, environ 3,1 s. Pas couvert : un autre travail qui garderait le cœur 0 plus de 5 s ; les pages « 72 heures » et « jour » dessinent leur ciel sans pause, durée non mesurée. La durée elle-même, pendant laquelle l'écran ne répond pas au doigt, reste à réduire.

## La correction : plus de temps entre deux images

Plutôt que de chasser chaque retard, la dalle attend plus longtemps : porche avant vertical 60 lignes au lieu de 12. **2,19 ms entre deux images au lieu de 0,94, à 56 Hz au lieu de 60.** La [fiche EK79007AD](https://dl.espressif.com/dl/schematics/display_driver_chip_EK79007AD_datasheet.pdf) donne 1 à 127 lignes et 750 au total en 4 voies (page 34) ; pour nos 2 voies (page 37) le minimum et la valeur courante sont les mêmes, mais **aucun maximum lisible**. C'est donc l'essai sur la carte qui valide ce réglage, pas la fiche. Un retard de plus de 2,2 ms environ donnerait encore un flash (3,6 ms vues une fois au démarrage, pendant un long dessin).

Même essai qu'avant, sur `9ec7f12`, filmé :

| Coupure | Arrêt du DMA mesuré | Flashs filmés |
| --- | --- | --- |
| 1,5 à 2,6 ms (cinq durées) | 1,19 à 2,28 ms | 0 sur 20 |
| 2,7, 2,8 et 3 ms | 2,38 à 2,70 ms | 12 sur 12 |

**Essai raté, à ne pas refaire** (`2c11a96`, 22/12/2026 à 18 h 34) : porche avant vertical 78, et ligne raccourcie (porche avant horizontal 40 au lieu de 160) pour garder 60 Hz. La carte s'est bloquée au démarrage, deux fois sur deux, juste après « image : 2 tampons d'image en PSRAM ». Le P4 n'a pas 52 MHz mais 48 (240 / 5), et ESP-IDF raccourcit la ligne du pont DSI pour compenser : le porche avant y vaut 56 pixels avec 160, et **−55 avec 40**, une ligne plus courte que son contenu. Déduit du code ; avec la ligne d'origine, la carte démarre. `ws7b_bridge_hfp()` refait ce calcul et `test_carte_7b` le vérifie.

## Refaire l'essai

Binaire de mesure, **désactivé par défaut**, à flasher seulement avec l'accord de l'auteur :

```powershell
.\tools\idf.ps1 -DBOARD=waveshare-7b -DMERIDIEN_BOITE_NOIRE=ON build
```

**1. L'essai témoin, cinq minutes, sans attendre un flash.** Sur la console série, en regardant la dalle : `trou 500`, puis `trou 1500`, `trou 2600`, `trou 2800`. La commande attend la fin d'une image, puis coupe les interruptions du cœur de la dalle pendant ce nombre de microsecondes : avec l'ancienne marge, 1400 ne faisait rien et 1450 faisait flasher à chaque fois ; avec la nouvelle, 2600 ne fait rien et 2700 fait flasher à chaque fois. Chaque essai se lit dans le journal (`trou de … fait`, puis `DMA_ARRETE`) : sans ces deux lignes, il ne compte pas. Faire chaque durée cinq fois.

- Pas de flash à 1500 ni à 2600, alors que `DMA_ARRETE` est écrit : la nouvelle marge fait son travail.
- Un flash à 1500 : le binaire a encore l'ancienne marge, ou la dalle ne la suit pas.

**2. La boîte noire, jusqu'au prochain flash.** Noter l'heure du flash, puis lire les lignes `boite_noire: ANOMALIE` du journal à cette heure :

| Ligne au moment du flash | Cause désignée | Suite |
| --- | --- | --- |
| `INTERRUPTIONS_RETARDEES` ou `DMA_ARRETE` | interruption de l'image servie trop tard | priorité ou cœur de cette interruption |
| `MANQUE_DE_DONNEES` seule | mémoire trop chargée | `priorite 15` (priorité du DMA de l'image), puis comparer |
| `ECLAIR_DANS_LE_TAMPON` | le logiciel a dessiné du blanc | chercher qui dessine |
| `ERREUR_DSI_*` ou `HORLOGE_PERDUE` | la liaison DSI | débit et minutages |
| `RESET_DALLE` | la broche de remise à zéro | sa commande |
| rien, et le `bilan` des 10 s est normal | la dalle ou ses tensions, hors de vue du logiciel | mesure électrique |

La ligne `bilan` sort toutes les dix secondes : sans elle, la boîte noire ne tourne pas et l'absence d'anomalie ne veut rien dire. Elle doit donner environ 561 images (604 avec l'ancienne marge) et 40 000 échantillons en 10 s.

**Vu sur** : écoute du 23/12/2026 de 8 h 05 à 15 h 07, Waveshare 7B, `b1a0901`. Écoute du 22/12 à 18 h 51 au 23/12/2026 à 7 h 40, Waveshare 7B, `9ec7f12`. Films du 27/11 et du 18/12/2026, Waveshare 7B (EK79007), relus le 22/12/2026. Durées du 23/12/2026 : même carte, `b1a0901`. Essais du 22/12/2026, Waveshare 7B, filmés : `trou` 500, 1500, 3000 et 10000 sur `d481cd1`, le reste sur `8bd3b8b`. La nouvelle marge : `9ec7f12`, même carte, même jour, 18 h 47 à 18 h 51.
