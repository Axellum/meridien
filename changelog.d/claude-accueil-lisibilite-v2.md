### Changed

- **Home screen B legibility pass (`75d7954`)**: removes small labels (rain mm figures on hours and days, solar/lunar peak degree labels,
  12 px rain legend), drops the condition text and feels-like line on the "Now" card, enlarges the next-rain annotation (`18 px`), shows
  the current temperature to one decimal place (colored by the temperature ramp), aligns the "Now" card to the full current hour
  `[HH:00, HH+1:00)` with a stronger past-time dimming (`opa_passe` configurable in `ciel_frises::Supplement`), a moving vertical "now"
  bar, and a smooth rain wave instead of rectangular 5-minute bars. On the hourly frieze, consecutive duplicate temperature labels are
  hidden (`24 px` with halo), temperature curves are colored segment by segment using the ramp, and wind gusts are colored on the wind
  band (`>= 60` yellow, `>= 80` orange). The city name is enlarged to `15 px`.
- **Phenomenon icons in warning badges (`179c2be`)**: adds five `INFO` icon pieces (`eclair_info`, `montagne`, `vagues`, `flamme`,
  `brume_info`) aligned with the Home Assistant / Vigie phenomenon glyphs and regenerates `main/assets/icones_meteo.bin` (`58` pieces,
  `184` images, `373,348` bytes). Adds `visuel::piece_pour_phenomene` (exhaustive over `vigie::Phenomene`), propagates `Phenomene` in
  `vigie::Bandeau`, and draws the phenomenon icon centered inside every warning badge (`badge_alerte_frise`).
- **Simultaneous active and upcoming warnings (`782a605`)**: adds `vigie::pistes_alertes` (up to `3` non-overlapping ribbon tracks;
  subsequent overlapping warnings share track `2`) and `vigie::alertes_actives_sur` (deduplicated by phenomenon, highest level kept).
  Draws stacked ribbons and side-by-side phenomenon badges on the "Now" card, the hourly frieze, and the daily frieze, with enlarged
  touch targets.
- Seen on: full host test suite under ASan/UBSan (`2,424` tests, `0` failures), PC LVGL renders (`1024 × 600` and `600 × 1024`, `0`
  overflows, `0` `ICONE_ABSENTE`), and Waveshare 7B (`782a605`, 2026-12-21: `0` restarts, `0` panics, `0` `ICONE_ABSENTE`, Vigie HTTP 200
  with `2` concurrent yellow alerts received; visual check on screen pending).
