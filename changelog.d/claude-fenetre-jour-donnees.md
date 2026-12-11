### Added

- **What falls under the cloud, in the window of one day**: drops, drizzle, snowflakes, hail, fog dashes and lightning are now drawn
  under the cloud of the day window ([ADR-0038](../docs/decisions/0038-fenetre-d-un-jour.md), point 7), with the common brick of
  [ADR-0037](../docs/decisions/0037-frises-sans-icones.md): one sign per source step (the weather code of the hour and the rain of the
  step, never hour by hour when the source gives 3- or 6-hour steps); AROME-PI's quarter hours replace the hour where they exist
  (France, the next 5 to 6 hours); the lightning once per step. Beyond 72 hours, from a Vigie without `code_hourly`, the code of the
  **day** only gives the kind of a measured rain (drizzle, snow), never fog, a storm or hail; with `code_hourly` (served since
  10/12/2026), each step has its own code. Seen on PC renders only (Strasbourg today
  at quarter-hour grain, Strasbourg on Saturday 19 under snow, Lorient on Friday 18 under drizzle); not tested on a board.

### Changed

- **One rule for the grain of the source**: the window of one day uses `visuel::grain_source_h` from the data batch (ADR-0037); its
  provisional copy is removed.
