### Changed

- **One temperature curve on the days frieze**: the days frieze of home screen B and the "14 jours" page draw a single curve through
  the temperature of every hour Vigie forecasts (`temp_hourly`), instead of one curve for the highs and one for the lows, so the screen
  shows when the day is coldest and warmest. Labels only at the real peaks and troughs, at their hour; a dark band behind each night.
  Days the hourly series does not reach keep their high and low; without the series the frieze is unchanged. Needs a Vigie with
  `temp_hourly` (vigie-api#265, live on the public instance since 10/12/2026). See [ADR-0036](../docs/decisions/0036-une-courbe-des-jours.md). Tested on:
  Waveshare 7B (flashed 10/12/2026: starts, reads the series, stack and drag cost measured; approved by the owner on the screen) and PC
  renders on real Paris and Lorient series.
