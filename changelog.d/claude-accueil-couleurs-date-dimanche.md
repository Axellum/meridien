### Changed

- **Home Assistant temperature color ramp (`1c35d37`)**: colors temperature curves to one decimal place (with corrected minimum amplitude), circled markers,
  haloed labels, shaded curve veils, and the hourly `0°` frost-line label.
- **Larger date, green Sundays, and "Now" card layout (`1c35d37`)**: enlarges the date (`22 px`), colors Sunday labels in green
  (`officielle[1]`) across the "Now" card, hourly and daily headers, and 14-day view (`jour_semaine == 0`, language-independent), and
  reorganizes the "Now" card so the clock (`52 px`) is larger than the temperature (`34 px` landscape / `38 px` portrait) placed to its
  right on the same baseline.
- Seen on: full host test suite under ASan/UBSan (`2,425` tests, `0` failures), GCC 14 check, PC LVGL renders (`1024 × 600` and
  `600 × 1024`, `0` overflows, `0` `ICONE_ABSENTE`), and Waveshare 7B (`1c35d37`, 2026-12-21: `0` restarts, `0` panics, `0`
  `ICONE_ABSENTE`, Vigie HTTP 200 with `2` concurrent yellow alerts received, visually confirmed on the physical screen).
