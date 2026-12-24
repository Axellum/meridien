### Added

- **The last crash can be read afterwards**: when the firmware crashes, the screen keeps where in the code it happened, through the
  restart. It is written in the start-up log, given by the `plantage` serial command and by `GET /api/system`. It keeps code
  addresses, a few registers, the task name and the error text, not a copy of the memory ([ADR-0051](../docs/decisions/0051-trace-d-un-plantage.md)). Tested on: not tested on board.
