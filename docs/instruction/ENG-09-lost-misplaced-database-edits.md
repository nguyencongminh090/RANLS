# ENG-09 — Fix lost and misplaced database edits on stop

[Scope and acceptance criteria](../todo/ENG-09-lost-misplaced-database-edits.md)

The functions below are in `src/engine/engine_session.cpp` at `5cc87a9`.

## Wrong database

`custom()` queues every command as `Kind::Command`. `retain()` drops that kind
but keeps the label behind it. `raw()` already sorts commands by verb with
`rawKind()`, so use the same rule for `.ptc` and profile commands. One command
can send several lines, and any of them may touch the database.

## Failed load

`loadFailed_` is cleared only by `MESSAGE DATABASE LOAD DONE`. Rapfi does not
print that line for a new file, so `deliver()` gives up at once.

Do not clear the flag when the next switch is merely sent. A failed switch
leaves the old database open, and the edit would go there. Clear it when a
later switch has finished without an `ERROR`.

The `db` mode of the test engine prints `LOAD DONE` for every good path. Give it
an option that stays silent for a new file.

## Missing save

`deliver()` stops after a config block. For an engine that is not Rapfi it then
calls `finishShutdown()`, which skips `YXSAVEDATABASE` in the Confirm phase.
`unfinished()` reports an unconfirmed save only if every edit was sent. Only a
database switch needs to stop the delivery there.

## Engine behaviour

Measured on copies during ENG-06.

- Both Rapfi versions drop everything except `STOP`, `YXSTOP` and `END` during a
  search.
- 0.43.02 dropped 2 of 200 saves sent as soon as the move arrived, and 0.44.01
  dropped none. The session therefore waits for an `ABOUT` reply first.
- 0.43.02 prints `Saved database file` even after `ERROR Failed to open YXDB
  file`, so that line alone does not confirm a save.
- `YXSAVEDATABASE` prints nothing when no database is open.

## Smaller gaps, not part of this task

These lose edits but log a warning. They were seen with a scripted engine at
`54b29b4` and not run again after ENG-07.

- Any `ERROR` line during a stop abandons all queued edits.
- A search that ends 5 s after `STOP` loses the edits despite the 10 s limit.
  Each unanswered `ABOUT` adds a longer wait before the save.
- After an edit with no database open, a queued load and a second edit, the
  second edit is not sent.

These were found by reading the code only.

- With `UseDatabase` in the custom parameters, config blocks count as database
  switches. They are not merged and can fill the 64-entry queue.
- `send()` does not count `YXDBMERGE`, `YXDBSPLIT` or `YXLIBTODB` as database use.
- `!db save` and `!db load` print success after being refused during a stop.
- Outside a stop, 0.43.02 can drop a database command sent right after its move.
