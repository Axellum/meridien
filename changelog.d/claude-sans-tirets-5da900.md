### Changed

- **No dash on the home screen**: an unknown value is now hidden instead of written "—" (a temperature, an hour, the
  wind, pressure, humidity and cloud tiles, the length of the day, the four tiles of the window of one day, the clock while
  the network time is awaited); its unit and the line that explains it go with it, and "Données de 07:52 · périmées" without
  a known hour says "Données périmées". The 12-hour card without a forecast is hidden instead of showing a dash. The same
  rule as the Vigie card for Home Assistant and the app ([ADR-0045](../docs/decisions/0045-pas-de-tiret-a-l-accueil.md)).
  Seen on: PC renders; not tested on board.
- **The gust in its chip**: in the sky friezes the gust follows the speed in a small dark chip ("51 [66]") instead of
  "51 –66"; the "now" case keeps "raf. 79". Seen on: PC renders; not tested on board.

### Removed

- **The min-max bar of the days** in the "clock" layout: in portrait the low and the high now sit side by side. Seen on: PC
  renders; not tested on board.
