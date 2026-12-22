# Flash blanc de la Waveshare 7B : ce qu'on sait, ce qui est écarté, l'essai suivant

> **English summary.** A few times a day the 7B's panel turns white for about one frame, usually while an HTTPS request is running.
> The films were measured again on 22/12/2026, grey level by grey level: dark areas become 5 to 20 times brighter while light areas barely
> change. A stronger backlight would multiply every level by the same factor, so **the panel itself goes white for about one frame**; the
> earlier conclusion (the backlight jumps) is withdrawn. Leading idea, **not proven**: the panel misses one frame because the interrupt
> that restarts the image DMA arrives too late. The next test is ready (`MERIDIEN_BOITE_NOIRE`, off by default), not run on the board.

**Statut au 22/12/2026 : cause non prouvée, essai suivant prêt, pas encore flashé.** Cette page remplace les conclusions plus anciennes ; le récit est dans le [dépannage](../depannage.md) et l'[ADR-0028](../decisions/0028-7b-code-en-psram-et-cache-l2-256-ko.md).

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

## Piste en tête, non prouvée

ESP-IDF 5.5.5 relance le DMA de l'image **par une interruption à la fin de chaque image** (`mipi_dsi_dma_trans_done_cb`). Il y a 36 lignes de marge, soit 0,94 ms. Si l'interruption attend plus longtemps, la dalle manque une image. ESPHome a corrigé le 11/11/2026 un cas voisin (interruption retenue pendant une écriture en flash) et décrit le même effet : [« a MIPI DSI panel flashes white for a frame »](https://github.com/esphome/esphome/pull/22535). Reste à trouver ce qui retiendrait l'interruption ici, et à expliquer l'absence de message « underrun » dans les journaux gardés.

## L'essai suivant

Binaire de mesure, **désactivé par défaut**, à flasher seulement avec l'accord de l'auteur :

```powershell
.\tools\idf.ps1 -DBOARD=waveshare-7b -DMERIDIEN_BOITE_NOIRE=ON build
```

**1. L'essai témoin, cinq minutes, sans attendre un flash.** Sur la console série, en regardant la dalle : `trou 500`, puis `trou 1500`, `trou 3000`, `trou 10000`. La commande attend la fin d'une image, puis coupe les interruptions du cœur de la dalle pendant ce nombre de microsecondes : 500 ne doit rien faire manquer, au-delà d'environ 1 300 une image est manquée à chaque fois. Chaque essai se lit dans le journal (`trou de … fait`, puis `DMA_ARRETE`) : sans ces deux lignes, il ne compte pas. Faire chaque durée cinq fois.

- La dalle fait **le même flash blanc** : une image manquée suffit à le produire. On règle alors la priorité de cette interruption et on cherche qui la retient.
- Rien, ou un autre défaut (décalage, bleu), alors que `DMA_ARRETE` est écrit : cette piste tombe.

**2. La boîte noire, jusqu'au prochain flash.** Noter l'heure du flash, puis lire les lignes `boite_noire: ANOMALIE` du journal à cette heure :

| Ligne au moment du flash | Cause désignée | Suite |
| --- | --- | --- |
| `INTERRUPTIONS_RETARDEES` ou `DMA_ARRETE` | interruption de l'image servie trop tard | priorité ou cœur de cette interruption |
| `MANQUE_DE_DONNEES` seule | mémoire trop chargée | `priorite 15` (priorité du DMA de l'image), puis comparer |
| `ECLAIR_DANS_LE_TAMPON` | le logiciel a dessiné du blanc | chercher qui dessine |
| `ERREUR_DSI_*` ou `HORLOGE_PERDUE` | la liaison DSI | débit et minutages |
| `RESET_DALLE` | la broche de remise à zéro | sa commande |
| rien, et le `bilan` des 10 s est normal | la dalle ou ses tensions, hors de vue du logiciel | mesure électrique |

La ligne `bilan` sort toutes les dix secondes : sans elle, la boîte noire ne tourne pas et l'absence d'anomalie ne veut rien dire. Elle doit donner environ 604 images et 40 000 échantillons en 10 s.

**Vu sur** : films du 27/11 et du 18/12/2026, Waveshare 7B (EK79007), relus le 22/12/2026. La boîte noire : compilée, **jamais essayée sur la carte**.
