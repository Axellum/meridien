### Fixed

- **"Add a spot" on the screen now knows every beach of Vigie.** It kept the first 64, from north to south, while Vigie now has 171: every beach
  south of Royan was missing. The search finds them all; the screen shows 64 lines at a time. Tested on: not tested on board.
- **Old weather served by Vigie is dated with the age Vigie gives** (`current_age_s`, new in vigie-api). Before, 20-minute-old weather was
  greyed at once and marked as outdated without a time. Tested on: not tested on board.
- **One old answer from Vigie no longer leaves the weather greyed until a restart.** The next up-to-date answer clears the mark. Tested on: not
  tested on board.
