### Changed

- **Home screen, friezes**: the sun and the Moon are drawn at their real height, like the Vigie card for Home Assistant. The
  sun arc is its elevation over the highest day of the year at the place (90° − latitude + 23.44°, at most 90°), so a December arc
  is low and a June arc fills the band; it was a parabola of fixed height. Two dotted lines behind each arc show the 21 June sun
  (gold) and the 21 December sun (blue), the other way round south of the equator. The hours frieze gets a taller band (62 units
  instead of 34; the temperature curve moves up to leave room), lines at 30° and 60° with their figures, and the day's maximum in
  degrees at the top of the arc. The Moon takes the height of its transit from Vigie (`altitude_deg`), on the same scale, the disc
  sitting exactly on the top of its arc and its degrees written beside it; without that height the old drawing stays. The "72 heures" page and the
  day window are unchanged. New in the pure core: `ecran/ciel_hauteurs.hpp`; tested on the host with mutation tests
  ([ADR-0044](../docs/decisions/0044-hauteur-reelle-du-soleil-et-de-la-lune.md)). Seen on: PC renders (LVGL 9.5.0, 1024x600, French);
  not tested on board.
