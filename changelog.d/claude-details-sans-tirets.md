### Changed

- **No dash on the Détails page, the settings screen and the Bonjour screen either**: an unknown value there is now hidden
  instead of written "—" (a Détails tile, a setting with no value) or "-- h --" (the Bonjour clock before the network
  time), like the home screen ([ADR-0048](../docs/decisions/0048-details-reglages-bonjour-sans-tiret-heures-du-soleil.md)). `controle_tirets.py` now reads these pages
  too. Not tested on board.
- **The sun's times like the home screen's hours**: the sunrise and sunset of the Détails page, of the 72-hour page and of
  the day window, and "Données de … · périmées", are written "7 h 12", "8 h" in French ("07:12" in the other
  languages), like the Vigie card. Not tested on board.
