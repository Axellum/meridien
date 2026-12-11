### Added

- **What falls under the cloud, in both friezes of home screen B**: drops, drizzle dots, snowflakes, hail, mixed rain and snow, fog
  dashes on the horizon and the lightning bolt are now drawn under the sky of the hourly frieze and of the days frieze, from the weather
  code of each hour (`code_hourly` of Vigie, or the code of each of the 72 rich hours); the code of a whole day is never drawn as an
  hour's, the rain amount alone then says it rains. In France, the 15-minute steps of AROME-PI take the place of the hour they cover in
  the hourly frieze (rain, kind, fog, hail, quarter-hour ticks), and the gust of such an hour is the strongest of its four quarters.
  Nothing is drawn in today's past. The "72 heures" page and the day window are unchanged. See
  [ADR-0039](../docs/decisions/0039-ciel-des-frises.md), point 10. Seen on: PC renders only (LVGL 9.5.0, 1024x600 and 1280x720, five
  recorded Vigie answers and one live answer with `code_hourly`, 11/12/2026); built for the Waveshare 7B; not tested on board.
