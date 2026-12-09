### Added

- **"14 days" page, opened by a tap on the days frieze**: a short tap on the seven-day frieze of home screen B now opens a full-screen
  page with fourteen day columns, drawn by the same code as the home screen frieze (golden glow on sunny days, today's frame, icon and
  cloud layers, max and min curves joined by a tinted band, the light curve with the hours of sun under it, rain bars, the day's total and
  the wind), laid out as sketch D2, under the header of the "72 hours" page ("‹ Accueil", the title, place and time). When the weather
  source gives fewer days (seven on the Open-Meteo fallback) the page shows them and the title says so ("7 days"). A drag on the frieze
  opens nothing, and "‹ Accueil" brings the home screen back unchanged. Two phrases are added to the seven-language table (**German,
  Dutch, Spanish, Italian and Turkish are written by the AI, not checked by a native speaker**). See
  [ADR-0034](../docs/decisions/0034-page-14-jours.md). Seen on PC renders (LVGL 9.5.0, 1280x720 and 1024x600) on the real Vigie answers
  for five places, with a real LVGL pointer; built for the Waveshare 7B and the Tab5; **not flashed, not tested on board**.
