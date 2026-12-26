### Added

- **"Warnings not received" next to the town on the home screen** when no official warning could be read; it goes away as soon as an
  answer arrives. Nothing is said during the first five minutes after a start or a change of town. Tested on: not tested on board.

### Changed

- **A warning whose end is known now stays on screen until that end, even without news from Vigie.** Before, every warning vanished
  after 6 hours without an answer, so a storm that cut the network also removed the storm warning. The page then says when the
  warning was received. The 6 hours still apply to a warning without an end. Tested on: not tested on board.

### Fixed

- **The warnings page no longer says "No warning in force" when nothing could be read.** It says that warnings are not available and
  why, or that the list is incomplete, and it can be opened even before the first answer. Tested on: not tested on board.
- **Tomorrow's warnings are on the warnings page**, under "Upcoming"; a tap on their ribbon on the home screen opens it. Tested on:
  not tested on board.
