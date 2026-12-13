### Changed

- **Home screen B, the friezes in cases like the Vigie card for Home Assistant (13/12/2026)**:
  - **Cases**: one per hour and per day, 2 px apart, with rounded corners; the sky runs under a small header down to the wind.
  - **Headers**: each one turns gold with the sunshine (an hour by its light and the share of it with the sun up, a day by its
    sunshine hours over its daylight); the days' headers no longer write "☀ x h".
  - **Hours**: a new day says its name in the accent colour in its first header, with a dashed line before it; the "now" case
    (two columns wide) shows the exact time, the temperature to a tenth, the light in W/m², the wind and its gust.
  - **Days**: they start tomorrow (today is in the hours), and a legend of the rain steps ("0.1 · 1 · 4 · 16 · 32+ mm/h") sits
    above them.
  - **Heights**: on the 7B the hours take 276 px and the days 274 px (6 hours and 5 days visible), instead of about 195 and 365.

  See [ADR-0042](../docs/decisions/0042-frises-en-cases.md). Seen on: PC renders (LVGL 9.5.0, 1024x600, 600x1024 and 1280x720, six
  real Vigie answers); not tested on board when written.
