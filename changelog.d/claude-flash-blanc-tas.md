### Fixed

- **White flash of the Waveshare 7B**: the panel now waits 2.2 ms between two images instead of 0.94, at 56 Hz instead of 60, so a late
  interrupt no longer makes it miss one; the firmware also stops walking the whole PSRAM heap around every request. Not tested on
  board. *La dalle de la 7B attend 2,2 ms entre deux images au lieu de 0,94, à 56 Hz au lieu de 60, et le firmware ne parcourt plus toute
  la PSRAM à chaque requête. Non testé sur la carte.* [Details](../docs/mesures/flash-blanc-7b.md).
