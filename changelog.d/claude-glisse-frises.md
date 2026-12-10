### Added

- **Home screen B: both friezes scroll under the finger.** A horizontal drag on the hours frieze scrolls the hour columns
  over everything the source gives (72 hours from Vigie, fewer from other sources); the big "now" column on the left stays
  put. The same drag on the days frieze scrolls the days (14 from Vigie). The frieze follows the finger, snaps to a whole
  column when released (no inertia, no fade) and stops hard at both ends; after 30 s without a touch it jumps back to
  "now" by itself. A short tap still opens the full page ("72 heures", "14 jours"); a drag never does, and a vertical drag
  or a drag elsewhere does nothing new. New forecasts keep the column that was shown (or go back to "now" if it is gone).
  At rest at "now", the home screen is unchanged to the pixel. See
  [ADR-0035](../docs/decisions/0035-glisse-des-frises.md). Seen on PC renders with a real LVGL pointer (real Vigie
  answers for Lorient and Fort-de-France, 1280x720 and 1024x600). Flashed on the 7B on 10/12/2026 for two measurement runs
  of the drawing cost (serial command `frises`, [measurements](../docs/mesures/frises-glisse.md)); the drag under a real
  finger is not reported yet, and the Tab5 is not flashed.
