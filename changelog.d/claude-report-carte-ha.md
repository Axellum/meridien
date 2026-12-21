### Changed

- **Home screen B: the Vigie card for Home Assistant's improvements of 20/12/2026**
  ([ADR-0046](../docs/decisions/0046-report-de-la-carte-du-20-decembre.md)), chosen by the owner:
  - **the cold has colours of its own**: from pink at -30 °C to lavender at 0 °C, apart from 1 °C; a dashed line at 0 °C,
    labelled "0°", when the temperatures of a frieze cross it (from the "now" case in the hours); the felt temperature in its
    colour;
  - **the storm** follows AROME's level where it covers the hour (possible, likely, strong), else a code 95 to 99; the bolt in
    the colour of its level; one bolt per day, at its strongest hour, and a small bolt after the day's name;
  - **figures by step**: in the wind pills, the gust yellow from 60 km/h and now orange from 80 (the wind band is unchanged);
    "UV" in the colour of its level; the rain written in figures in the radar class of its rate (a day's total: that of its
    wettest hour);
  - **the headers** go to a darker gold, every label in white;
  - **the rain of now**: light under 2 mm/h, moderate under 8, heavy above; what the radar measured at the place (`wet_now`)
    replaces the forecast of the current step; "Il neige" / "Neige dans 20 min" under snow (new texts in the six other
    languages); a day's total of 0.5 mm is written "0,5 mm".

  Not tested on board (host tests and PC renders only). Known gap: the day alert pill "Pluie forte" does not look at what
  falls, so under snow (Chamonix, code 73, 24.2 mm forecast) the screen can now show "Il neige" and "Pluie forte" together;
  the snow rule will be decided on the board of the day alerts.
