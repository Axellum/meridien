### Fixed

- **Restart loop one second after start-up since the home screen B**: the stack of the `main` task (8 KB) overflowed when
  the screen made its first refresh (`Stack protection fault` in `position_du_soleil`, 109 restarts in 2 minutes on the
  Waveshare 7B with `main` `8c88868`). The LVGL task, which makes the same refresh twice a second, had the same chain. The
  screen's inputs now live in one block in PSRAM, the sun's series are no longer inlined and the screen state is reset in
  place: the worst chain of the `main` task goes from 9,568 to 5,584 bytes, the LVGL timers' from 9,504 to 5,776.
  A CI step (`tools/pile_statique.py`) reads the firmware ELF of both boards and fails when a chain of the `main` or LVGL
  task no longer fits its stack; the serial log gives the margin of both tasks. See
  [troubleshooting](../docs/depannage.md#every-start-up-ends-in-a-restart-one-second-in-stack-protection-fault-in-task-main).
  Not tested on board.
