### Fixed

- **A passing error at start-up no longer erases the settings.** The settings memory is reformatted only in the two cases
  ESP-IDF provides for, confirmed by a second try. For any other error the screen starts without settings, says that nothing
  has been erased, and offers to restart. Tested on: not tested on board.
