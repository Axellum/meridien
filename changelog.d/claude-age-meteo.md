### Fixed

- **Old weather served by Vigie is no longer shown as fresh.** Vigie says so in the name of its source; the screen erased that mention.
  The weather is now greyed and marked as outdated once its data are more than 30 minutes old, or when their age is unknown. Tested on: not tested on board.
- **Without Wi-Fi, the weather becomes outdated after 30 minutes**, no longer after 2 hours. Tested on: not tested on board.
- **After a long cut, the large temperature is the forecast for the current hour**, not the last one measured; it is hidden when there is no
  forecast for that hour. Tested on: not tested on board.
- **"Rain in 10 min" is no longer announced from a forecast more than 30 minutes old.** Tested on: not tested on board.

### Changed

- **Every screen says when outdated data is from, in the same words**: "Data from 07:52 · outdated", or "Data from 24 December · outdated"
  after a day (home, clock theme, Details, 72 hours, 14 days, one day). Tested on: not tested on board.
