### Changed

- **Home screen B, rain slice by slice like the Vigie card for Home Assistant (13/12/2026)**:
  - **The slices**: the hours frieze draws the rain from now at the finest step Vigie gives: the radar by 5 minutes, then
    AROME-PI by quarter hour, then the hours.
  - **One rule for "it rains"**: a radar step if it is not zero, an AROME-PI quarter if its kind is not "none" or it gives 0.05 mm,
    an hour from 0.1 mm. The drops, the veil, the ribbon, the columns, the bar and the amount all follow it.
  - **Drops** fall only on the wet slices, widened to one drop when a slice is too narrow. Nothing falls in the past of the current
    hour.
  - **Under each hour** but the current one, the amount of its rain from 0.05 mm ("0,6 mm").
  - **At the foot of the sky**, a thin bar with one segment per slice, in the rain colour when it rains. It replaces the
    quarter-hour ticks.
  - **The lightning** of a storm sits in the cloud.

  No Vigie API change. See ADR-0043. Seen on: host tests and PC renders (LVGL 9.5.0, 1024x600, real Vigie answers of
  Strasbourg, Lorient and Biarritz); not tested on board when written.
