### Changed

- **Home screen: about 4.5 times fewer divisions to compute the sun during an update** (counted on the PC). On the Waveshare 7B the screen did not answer to touch
  for about 4 s after a weather update, 3 s of it spent computing, most likely the height of the sun. The square root always ran 80
  steps where a handful is enough; the loops now stop as soon as the result no longer changes, bit for bit the same
  value, so the picture is unchanged. The gain in seconds remains to be measured (not tested on board).
