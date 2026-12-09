### Fixed

- **"72 hours" page and hours frieze: a source that only gives the total cloud cover is no longer drawn as a clear sky**: AROME Overseas
  (for example Fort-de-France) gives the cloud cover of each hour but no low / middle / high split, so the sky and the frieze showed
  nothing at all, which said the opposite of the forecast. The total cover is now drawn as **one** cloud layer, on the middle row (a total
  does not say how high the clouds are), labelled "clouds" and never "middle"; it also sets the sun's share, veils the stars and fades the
  dawn glow like a middle layer. As soon as one hour of the window has a cloud layer, only the layers are drawn (never both). Home screen B's
  hours frieze draws one stroke per hour in the same way; the 14-day frieze does not change. Places whose source gives the layers (Lorient,
  Strasbourg, Oslo, Adelaide) draw the same pixels as before. The rule is two tested, mutated functions of the pure core
  (`a_des_etages_de_nuages`, `couche_de_nuages_pct`); [ADR-0033](../docs/decisions/0033-page-72-heures-ciel-dessine.md) point 12. Seen on PC
  renders (LVGL 9.5.0) of the real Vigie answer for Fort-de-France captured on 2026-12-09; **the ESP-IDF build and the picture on a board are
  not checked; not flashed, not tested on board**. *Quand une source ne donne que la couverture nuageuse totale (AROME Outre-mer), la page
  72 heures et la frise des heures la dessinent comme une seule couche de nuages, au lieu d'un ciel clair.*
