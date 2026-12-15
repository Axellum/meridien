### Fixed

- **Home screen, friezes, the Moon**: the disc sits exactly on the top of its arc, at the transit instant, at any height, as on the
  Vigie card for Home Assistant (vigie-api#300). A Moon higher than the sun's highest day of the year (a full Moon in winter) used
  to be held inside the band with its arc flattened, so its disc sat under the top of the arc; the arc is now bounded at 1.2 of
  the band only, and the disc, with its degrees, may go up to a tenth over the band
  ([ADR-0044](../docs/decisions/0044-hauteur-reelle-du-soleil-et-de-la-lune.md)). Tested on the host at 14.4, 40, 58 and 69.3
  degrees: the centre of the disc is at the transit column and on the arc, also in a slice of the frieze. Seen on: host tests and
  PC renders; not tested on board.
