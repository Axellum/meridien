### Changed

- **Weather from Vigie by default**: with the « Automatique » weather source (the default), the screen now asks Vigie
  (`GET /v1/point`, every 10 minutes, at the Vigie address of the alert settings) for the current weather and the rich forecasts
  of the new home screen (72 hours, 14 days, clouds by layer, light, air quality, rain of the coming hour). When Vigie does not
  answer, Open-Meteo answers as before. The credit on the « Sources » page, the settings page and the web page names the service
  Vigie relays (« Météo-France (AROME, ARPEGE) », Open-Meteo, or MET Norway with its own licences when Vigie uses its
  fallback), « via Vigie », without Vigie's technical words (« (fallback) », « (stale cache) »). Explicit sources (national models, MET Norway, NWS)
  are unchanged. See [ADR-0031](../docs/decisions/0031-vigie-source-meteo-de-l-ecran.md) and
  [the measurements](../docs/mesures/vigie-meteo.md). Tested on: not tested on board (PC tests on five real answers of 2026-12-09;
  compiled for the Tab5 and the Waveshare 7B).

*Météo de Vigie par défaut (source « Automatique »), Open-Meteo en repli ; crédit au service relayé, « via Vigie ». Non testé sur
carte.*
