### Changed

- **The colours of the temperatures** are the ones Axel chose for the whole Vigie family: blue, white at 14 °C, green from 18 to 20,
  yellow up to 24, then red at 35; the frost does not change. `test/host/controle_temperature.py` holds them to the shared scale. On
  the dark themes, a thin dark edge under the curve keeps it readable on a bright sky. Seen on PC renders only, not flashed yet.
- **One low a night and one high a day** on the curve of the days, at the hours Vigie tells (`night_low`, `day_high`): a night that was
  cold at 23:00 and colder at 3:00 was written twice. A Vigie from before these fields keeps the labels of each day.
