### Changed

- **A drawn sky instead of weather icons on home screen B**: the hourly frieze, the "now" column and the days frieze no longer show
  weather icons; the weather is told by the drawn sky of the "72 heures" page (three cloud layers, stars, day and night tint, grey days,
  the rain veil under the cloud, light columns down to the bottom), at the grain the forecast really has (hourly up to +72 h, then 3 h,
  then 6 h, then the day of the source). Wider cases: 6 hours and 5 days visible on the 7B, the rest by dragging. The days frieze gets
  header cases (name, drawn sun, hours of sun), a golden light area with the clear-sky potential dotted, today framed and its past dimmed;
  the hourly frieze gets midnight dashed with the day's name and sunrise and sunset on the horizon. The "72 heures" and "14 jours" pages
  are unchanged. See [ADR-0039](../docs/decisions/0039-ciel-des-frises.md). Tested on: PC renders only (five real Vigie answers,
  1024x600 and 1280x720, 10/12/2026); compiled for the Waveshare 7B; not tested on board.
