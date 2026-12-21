### Changed

- **Full-width home screen B (Variante A, ADR-0049)**: removes the left column (wind/pressure/humidity/cloud tiles and separate sun/moon
  card) so the friezes use the full width (`1000 × 576` usable on the 7B: **7 hours** and **6 days**, **8 hours** on the Tab5). The
  enlarged "Now" card (`254 px`) shows the current hour's clouds and under-cloud signs (`signes_du_ciel_heures`), an optional top-right
  official warning badge above the clouds, and below them the large clock (`50 px`), short date, large temperature (`58 px`), condition
  and feels-like, a discrete next-rain note (current, within the hour, or first rainy hour within 24 h via
  `frises::prochaine_pluie_24h`; empty when dry), taller 5-minute radar bars (`52 px`, `34 px` in portrait), and the wind band at the
  foot. UV and W/m² are dropped from the home screen; local alerts stay graphical. A thin central bar holds the city name, optional
  state pills, and the rain legend.
- **Higher sun and rain**: raises `soleil_h` to `112` (hours) and `84` (days), rain curtain `barre` to `80` (hours) and `70` (days),
  drop/snow zones under the clouds, and hourly temperature labels to `22 px` with halo for far-distance legibility.
- **Official Vigie warnings drawn in the friezes**: `vigie::composer_frises` keeps active and upcoming non-finished warnings; ribbons
  (6 units), compact phenomenon badges, and Orange/Red case frames are drawn on their exact `[debut_s, fin_s)` windows in both friezes
  and on the "Now" card. Tapping a warning ribbon opens the alerts page.
- Seen on: host tests (ASan/UBSan + targeted mutations), PC LVGL renders (`1024 × 600` and `600 × 1024`), and Waveshare 7B (`7c0996f`, 2026-12-21, validated on screen).
