### Changed

- **Graded raindrops over the whole sky**: on home screen B, the drops now fall through the whole sky of the hourly and daily friezes and
  of the "Now" card, fading out towards the ground, instead of staying in a thin band under the cloud. They are 50 % larger, with a
  sharper tip, and drizzle is drawn as short slanted strokes. Flashed on: `waveshare-7b`, 2026-12-22, commit `a5a6b26` (120 s of serial
  log without a restart or a panic); the look on the panel is not confirmed yet.

### Fixed

- **Raindrops keep their size and radar colour**: the friezes dropped both values on the way to the drawing, so every drop looked the
  same whatever the intensity.
