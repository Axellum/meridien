### Added

- **The Waveshare 7B firmware can be built by GitHub on demand** (Actions tab, by hand). The archive, kept for one day, holds the images,
  the flash command and the licence texts. A firmware with a Wi-Fi network compiled in is refused. Tested on: not tested on board.

### Fixed

- **`tools/emballer.py` checks more**: the whole version (a long one was cut, which could hide a modified repository) and the flash
  address of each image, a repository changed since the build, and the other test options. `--boite-noire` accepts a measuring build and
  says so in the name of the archive.
- **Installation guide**: the chip revision needed (v3.1 or later) and where to find Waveshare's factory firmware.
