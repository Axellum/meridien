### Fixed

- **"72 hours" page, the rain label no longer leaves the screen**: when a shower falls in the very first or the very last hour, the
  "2.6 mm/h" written above its bar sat in a column against the card's edge and was clipped by the edge of the screen. It is now shifted
  inwards (never cropped), on the left and on the right, at 1280x720 and at 1024x600; the rule is a tested, mutated function of the pure
  core (`cadrer_libelle`). Seen on PC renders (LVGL 9.5.0) on invented forecasts, two new bench variants `pluie-debut` and `pluie-fin`;
  **the ESP-IDF build and the picture on a board are not checked; not flashed, not tested on board**. *Le libellé de la pluie de la première
  ou de la dernière heure ne sort plus de l'écran : il est décalé vers l'intérieur.*
