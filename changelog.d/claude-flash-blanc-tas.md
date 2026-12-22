### Fixed

- **White flash of the Waveshare 7B**: the panel now has 2.2 ms between two images instead of 0.94, at 56 Hz instead of 60. It missed
  one when an interrupt was 1.45 ms late; it now takes about 2.7 ms. The firmware also stops walking the whole PSRAM heap around every
  request. Tested on: `waveshare-7b`, 2026-12-22, commit `9ec7f12` (provoked delays; days of normal use remain to be seen). *La dalle
  de la 7B a 2,2 ms entre deux images au lieu de 0,94, à 56 Hz au lieu de 60 : elle supporte un retard d'environ 2,6 ms au lieu de
  1,4. Le firmware ne parcourt plus toute la PSRAM à chaque requête. Essayé sur la carte le 22/12/2026, en provoquant les retards ;
  plusieurs jours de service restent à observer.* [Details](../docs/mesures/flash-blanc-7b.md).
