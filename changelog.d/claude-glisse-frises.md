### Added

- **Home screen B: both friezes scroll under the finger.** A horizontal drag on the hours frieze scrolls the hour columns
  over everything the source gives (72 hours from Vigie, fewer from other sources); the big "now" column on the left stays
  put. The same drag on the days frieze scrolls the days (14 from Vigie). The frieze follows the finger, snaps to a whole
  column when released (no inertia, no fade) and stops hard at both ends; after 30 s without a touch it jumps back to
  "now" by itself. A short tap still opens the full page ("72 heures", "14 jours"); a drag never does, and a vertical drag
  or a drag elsewhere does nothing new. New forecasts keep the column that was shown (or go back to "now" if it is gone).
  At rest at "now", the home screen is unchanged to the pixel. While dragging, a layer moves: each frieze's whole band is
  prepared in advance in PSRAM (2.4 MB for both on the 7B) when nobody touches the screen, and the temperature curves and
  labels are drawn live on top, so the frieze looks as before; a band not ready yet falls back to redrawing the frieze.
  The serial commands `glisse_a` and `glisse_b` switch live to a mode where the curves are in the band too, at one scale
  for the whole band (B, the live scale, at boot). The serial command `frises` times the drag in both modes and without
  the layer, the preparation of each band and the free memory. See [ADR-0035](../docs/decisions/0035-glisse-des-frises.md). Seen on PC renders with a real LVGL pointer (real
  Vigie answers for Lorient and Fort-de-France, 1280x720 and 1024x600). The redraw was flashed on the 7B on 10/12/2026 for
  two measurement runs ([measurements](../docs/mesures/frises-glisse.md)), then the layer for a third: a move costs 1 panel
  frame for the hours (60 frames per second), 2 for the days in mode B and 1 in mode A, against 3 and 6 for the redraw; both bands
  take 2.43 MB of PSRAM. The owner tried the drag by finger on the 7B in mode B and
  validated it; the Tab5 is not flashed.
