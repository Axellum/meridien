### Fixed

- **Waveshare 7B: one cause of the white flash addressed, still to be confirmed on the board.** The home screen can take
  close to 5 s to update without a break; past 5 s the task watchdog writes its report from an interrupt, which holds the
  panel's interrupt for about 10 ms. The update now pauses on the way, so it should no longer trigger that report, and logs
  its duration ([docs/mesures/flash-blanc-7b.md](../docs/mesures/flash-blanc-7b.md)). Tested on:
  `waveshare-7b`, 2026-12-23, commit `b1a0901` (starts, under observation).
