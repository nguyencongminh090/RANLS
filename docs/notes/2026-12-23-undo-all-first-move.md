# 2026-12-23 — Rapfi gives no first move after Undo All

**Size:** S
**Expires:** sprint close
**Related:** found during ENG-07, `src/engine/gomocup_wire.h:40`

Undo All changes only the local game, so the engine keeps the stones from its
last search. If the engine is then asked to move first, RANLS sends `BEGIN`.
Rapfi answers `ERROR Board is not empty.` and never moves, and RANLS stays in
the thinking state. Stopping and asking again gives the same error.

Seen on 0.43.02 and 0.44.01 through the controller, both on `54b29b4` and with
ENG-07. Not yet clicked through in the app.

Both versions moved at once when sent `BOARD` and `DONE` instead, or `START 15`
or `RESTART` before `BEGIN`. The empty `BOARD` block looks like the smallest fix.
The `gomocup` profile also sends a plain `BEGIN` and was not tested.
