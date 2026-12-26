### Added

- **The Waveshare 7B firmware can be built by GitHub on demand** (Actions tab, by hand). The archive, kept for one day, holds the images,
  the flash command and the licence texts. A firmware with a Wi-Fi network compiled in is refused. Tested on: not tested on board.

### Fixed

- **`tools/emballer.py` checks more**: the whole version (a long one was cut, which could hide a modified repository) and the flash
  address of each image. `--boite-noire` accepts a measuring build and says so in the name of the archive.
