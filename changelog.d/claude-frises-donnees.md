### Added

- **Weather icons off the home screen frieze, step 1 (data and drawing brick)**: nothing changes on screen yet. The weather data now
  carries what the next screens need to draw rain, drizzle, snow, hail, fog and storms **under the clouds** instead of with icons
  (ADR-0037): the 15-minute steps of AROME-PI (`short_term` of `/v1/point`, France only: visibility, rain, gusts, hail, kind of
  precipitation), and one weather-type code per hour over 14 days (`code_hourly` when Vigie sends it, otherwise the code of each of
  the 72 hours, then the code of the day, flagged as such). `Previsions` grows from 8 472 to 9 136 bytes. A pure-core classifier
  (`ecran/visuel_sous_nuage.hpp`) says what to draw for a slot (kind, intensity 0 to 3, fog, storm; never a sign without data) and
  where to put the symbols; a drawing brick (`main/ui_sous_nuage.cpp`) draws drops, dots, snowflakes, hail grains, the lightning
  bolt and the fog dashes with the theme colours. Tested with mutation tests. Seen on: PC renders (LVGL 9.5.0, 1024x600, scene
  `sous_nuage`, five variants); built for the Waveshare 7B; not tested on board.
