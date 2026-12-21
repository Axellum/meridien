### Security

- **The position that leaves the screen is coarser**
  ([ADR-0047](../docs/decisions/0047-la-position-envoyee-est-le-noeud.md)): Vigie now receives the node of its 0.05° forecast
  grid nearest to the chosen city (about 5 km; `cell=0.05` on `/v1/point`) for the weather, the alerts and the climate normals,
  instead of three decimals (about 110 m); Open-Meteo, MET Norway and the NWS receive two decimals (about 1 km), rounded, instead
  of five (Open-Meteo) or four, truncated (MET Norway, NWS). The serial log no longer writes the coordinates of the alerts' and
  the normals' requests. The forecast shown does not change (it is the cell's); the radar's rain of the coming hour, the air
  quality and the nearby hazards are read at the node. Seen on host tests and on Vigie's public API on 2026-12-21 (Chamonix,
  Brest, Strasbourg, place and node compared). Not tested on board.
