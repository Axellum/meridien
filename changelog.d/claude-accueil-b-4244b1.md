### Changed

- **Home screen redrawn, « B · left column »** (themes Ciel, Tableau sombre and Clair; the Horloge theme is unchanged): on the left a
  « now » card (place, a small clock and the date, the weather icon, the temperature, the label, the feels-like), four tiles (wind,
  pressure with its gauge, humidity, clouds) and a sun card (arc with the sun's position, sunrise, sunset, UV, the moon's phase); on
  the right the frieze of the next hours and the frieze of seven days (icon, cloud strokes, max and min curves, a dotted light line,
  hours of sunshine, rain hour by hour, the day's total, wind). The first, wider column of the hours is **the rain of the hour** (bars
  by 5 min, « It is raining · moderate », « ends around 11:20 »); a step without a value never says the rain stops. Text keeps the
  sketch's sizes; a bigger screen gets more hours and wider days, not bigger text. A value nobody gave is not drawn. Stale weather is
  greyed, as before. The glow of an hour follows its light against a clear sky (the shared `ciel_clair_wm2`). The pill row hides
  nothing and shrinks no font: when the pills do not fit on one line they **wrap to a second row** (the sun card gives up 32 units in
  landscape, the seven days in portrait, where the clock and the weather move down). In the worst case (paused mode, record heat,
  « Example », stale data) some text is still cut by « … » in landscape (52 px in French, 12 px in German at 1024 x 600); nothing is
  cut in portrait. In the enlarged orange or red alert layout, the big alert card takes the place of the
  four tiles. A short tap on the hours frieze opens the 72-hour page, and « ‹ Accueil » brings the home screen back; a swipe or a tap
  elsewhere opens nothing (on a board the page says « Météo indisponible » until the rich forecasts are filled on the device). Eleven phrases are added to the seven-language table (**German, Dutch, Spanish, Italian and Turkish are written
  by the AI, not checked by a native speaker**). See [ADR-0032](../docs/decisions/0032-accueil-b-la-colonne-de-gauche.md) and
  [the measures](../docs/mesures/accueil-b.md). Seen on: PC renders (LVGL 9.5.0) at 1024 x 600, 1280 x 720, 720 x 1280 and 600 x 1024,
  2026-12-09; **not flashed, not tested on board**.

### Removed

- **Home screen, the rain strip of the central line** ([ADR-0027](../docs/decisions/0027-accueil-bande-de-pluie-sur-la-ligne-centrale.md))
  and the « Nothing to report » and « Rain from 3 pm » pills: the rain of the hour column and the friezes say the same. The automatic
  mode pill, the « normal » pill, the stale-data pill and the official alert pill are kept and moved into the « now » card. Not tested
  on board.
- **Home screen, the big « Rain soon » card** (ADR-0015 rule 2, not shown since ADR-0027): its code is removed (content, bars and
  marks of the core, drawing of the card and of the small rain tile of the alert layout, with their tests). The core flag and rule of
  the automatic mode stay. Not tested on board.
