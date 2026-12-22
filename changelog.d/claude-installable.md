### Added

- **Installation guide** ([docs/installer.md](../docs/installer.md)) and `tools/emballer.py`, which makes the archive to share: images, flash
  command, licence texts, checksums. It refuses a firmware with a Wi-Fi password built in.

### Fixed

- **Wi-Fi**: when the radio refuses a connection attempt outright, the device tries again (after 2 s, then less and less often, at most every
  minute) instead of staying offline until a restart. Not tested on board.
- **Settings page**: no more firmware file chooser on a device that cannot update itself from the page (it always ended in an error).
- **Status line of the welcome screen**: a Wi-Fi chip that does not answer is now reported as such on a board with no known network. Not
  tested on board.
