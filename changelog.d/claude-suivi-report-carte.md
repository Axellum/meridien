### Fixed

- **Home screen B, after the review of the Vigie card's port**
  ([ADR-0046](../docs/decisions/0046-report-de-la-carte-du-20-decembre.md), amended on 21/12/2026):
  - the days' 0 °C line sits at 0 °C on the curve's own scale; in the test's measured example (3.1 then 2.9 °C) it was
    6 pixels off, at 162 instead of 156;
  - a temperature is rounded half up, like the card and the site: -0.5 °C is written "0°", no longer "-1°", and takes the
    colour of 0 °C;
  - when the radar sees rain at the place but gives no rate, the screen says "Il pleut" without a strength, instead of an
    invented "faible";
  - a radar image dated more than 5 minutes after the device's clock is no longer taken as a measurement.

  Not tested on board (host tests only).
