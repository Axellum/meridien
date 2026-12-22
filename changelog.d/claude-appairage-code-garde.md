### Fixed

- **Settings page: the pairing code is no longer erased while you type it**: when the session closed with the page open (device restarted,
  fifth phone paired, session closed by hand), each late answer rebuilt the pairing page and emptied the field, and could even close the
  session just opened again. Only an answer about the current session leads back to pairing now, and the weather is no longer asked for
  without a session. Tested on: PC only (Playwright run-through against the fake device, with each late answer held back and delivered
  during and after typing), not tested on board.
