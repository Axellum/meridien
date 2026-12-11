### Added

- **What falls under the cloud, in the window of one day**: drops, drizzle, snowflakes, hail, fog dashes and lightning are now drawn
  under the cloud of the day window ([ADR-0038](../docs/decisions/0038-fenetre-d-un-jour.md), point 7), with the common brick of
  [ADR-0037](../docs/decisions/0037-frises-sans-icones.md): one sign per source step (the weather code of the hour and the rain of the
  step, never hour by hour when the source gives 3- or 6-hour steps); AROME-PI's quarter hours replace the hour where they exist
  (France, the next 5 to 6 hours); the lightning once per step. Beyond 72 hours, from a Vigie without `code_hourly`, the code of the
  **day** is never read (the rain of the step is drawn alone); with `code_hourly` (served since 10/12/2026), each step has its own
  code. Same rules as the friezes of home screen B: a day has the same signs in its column and in its window. Seen on PC renders
  only (Strasbourg today at quarter-hour grain, Lorient on Friday 18 and Strasbourg on Saturday 19 in 6-hour steps, and a real
  Lorient answer with `code_hourly` rendered locally); not tested on a board.

### Changed

- **One rule for the grain of the source**: the window of one day uses `visuel::grain_source_h` from the data batch (ADR-0037); its
  provisional copy is removed.
