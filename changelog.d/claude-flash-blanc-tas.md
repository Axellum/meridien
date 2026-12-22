### Fixed

- **White flash of the Waveshare 7B**: the panel now waits 2.4 ms between two images instead of 0.94, still at 60 Hz, so a late
  interrupt no longer makes it miss one; the firmware also stops walking the whole PSRAM heap around every request. Not tested on
  board. *La dalle de la 7B attend 2,4 ms entre deux images au lieu de 0,94, toujours à 60 Hz, et le firmware ne parcourt plus toute
  la PSRAM à chaque requête. Non testé sur la carte.* [Details](../docs/mesures/flash-blanc-7b.md).
