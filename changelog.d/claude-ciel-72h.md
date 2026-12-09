### Added

- **"72 hours" page, one drawn sky for three days**: a new full-screen page shows the next 72 hours on one continuous sky, time running
  left to right: the sun's path between the real sunrise and sunset of each day (a small, low parabola; its disc paler behind thick cloud,
  from the measured light compared with a clear sky; at night the line carries on in a shallow dashed trough under the horizon, to show how far
  the sun goes down), stars at night, dawn and dusk glow, three cloud bands (high, middle, low) that follow the forecast cover in a compact sky
  whose day or night tint runs down to the bottom of the page, one rain bar per hour on a baseline at the bottom (coloured by strength, the peak
  of each shower written above its bar), the temperature curve, a dotted light curve, and every three hours the wind (arrow and speed, gusts
  of 60 km/h or more in yellow) and the hour. A value the weather source does not give is drawn as nothing, never as a clear sky, a dry hour or
  0 km/h. The sky is computed once per series of forecasts into one picture in PSRAM; the rules are in two tested pure-core files
  (`visuel_ciel72.hpp`, `visuel_ciel72_trame.hpp`). A source that gives fewer than 72 hours (24 hours on the fallback providers, 35 in the French overseas departments) gets a title that says so ("24 hours"). Seven phrases are added to the seven-language table (**German, Dutch, Spanish, Italian and
  Turkish are written by the AI, not checked by a native speaker**). See ADR-0033. A short tap on the hours frieze of the home screen opens it;
  seen on PC renders (LVGL 9.5.0, 1280x720 and 1024x600, French, English, Turkish) on invented forecasts; **the ESP-IDF build, the drawing
  time and the picture on a board are not checked; not flashed, not tested on board**.
