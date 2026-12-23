### Fixed

- **Waveshare 7B: one cause of the white flash removed, still to be confirmed on the board.** After a weather update the
  home screen redraws its skies for 4.5 to 4.8 s without a break; past 5 s the task watchdog writes its report from an
  interrupt, which holds the panel's interrupt for about 10 ms. The drawing now pauses every 200 ms, so the watchdog has
  nothing to report ([docs/mesures/flash-blanc-7b.md](../docs/mesures/flash-blanc-7b.md)). Tested on: not tested on board.
