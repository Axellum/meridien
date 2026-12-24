### Fixed

- **A Wi-Fi connection that goes silent is now restarted.** Ordinary cuts were already repaired. If the screen has no address and no
  sign of life for 90 seconds, it now leaves the network and joins it again, then less and less often (10 minutes at most), without
  restarting. An address that could not be renewed is no longer shown as a working connection. A precaution read in the code, not a
  failure seen. Tested on: not tested on board.
