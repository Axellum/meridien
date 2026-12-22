### Fixed

- **Settings page: the weather of the previous choice no longer comes back over the new one**: after changing the city or the weather
  source, a late answer to the earlier request could replace the temperature, the credited service and the fallback message, and the
  retries of that earlier request could end up showing "unavailable". Only the latest request counts now. Tested on: PC only (Playwright
  run-through against the fake device, with an old answer held back and delivered late), not tested on board.
