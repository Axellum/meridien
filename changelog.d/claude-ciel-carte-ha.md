### Added

- **Home screen B, the Moon in the drawn sky**: from Vigie's `moon.passes`, the friezes draw the Moon's path, the moonlight to
  expect under it (its lit share, less the middle and low clouds, at night only) and its disc in its phase at the top. A point marks
  its rise and set on the hours frieze, and the sun card takes its phase from Vigie. An older Vigie without the Moon draws as before.
  See ADR-0041.
- **Two display settings, `pluie_ciel` and `vent_ciel`**: how the friezes draw the rain (veil, ribbon or columns) and the wind (band
  or pills), in `/api/display`, the web page and the screen's settings; defaults: veil and band. Nine settings texts and two errors
  are added to the seven languages (**German, Dutch, Spanish, Italian and Turkish are written by the AI, not checked by a native
  speaker**).

### Changed

- **Home screen B, rain, wind and drops like the Vigie card for Home Assistant (13/12/2026)**:
  - **Rain**: at the foot of the sky, a smooth veil in the radar colours instead of bars.
  - **Wind**: a band coloured by its force (8 steps), with the gust after the speed when it is 5 km/h stronger, in both friezes and
    the "now" column.
  - **Drops**: the raindrops under the cloud come in four sizes from the rain amount, and drizzle becomes fine dots.
  - **Days**: each day reads its wind direction and gust from Vigie (`daily[].wind_deg`, `gust_max`).
  - **Less written on the sky** (Axel's remarks on the card, vigie-api#285): the hours frieze no longer writes the sunrise, sunset,
    moonrise and moonset times (their points stay); the days curve writes the high and the low of each day at their hour, inside
    its column, instead of its peaks and dips (the "14 days" page keeps them).

  No Vigie API change. Seen on: PC renders (LVGL 9.5.0, 1024x600, six real Vigie answers); not tested on board when written.
