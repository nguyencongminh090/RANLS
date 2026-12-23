# Close the window on the first try without an engine (2026-12-23)

**Status:** Active
**Related:** [ENG-10](../todo/ENG-10-first-window-close-ignored.md), [ENG-03 fix-log](2026-09-05-eng03-orphaned-engine-on-crash-or-wm-close.md), [ENG-06 fix-log](2026-12-23-eng06-database-safe-shutdown.md)

## Root cause

A close request first stops the engine, and the stop calls `close()` when it is
done. With no engine running it is done at once, while GTK is still handling
that request. GTK ignores a `close()` made at that moment. The handler then
answered with a veto, which cancelled the request itself, so nothing closed the
window.

ENG-03 (`b8418c7`) added the veto. The same happened after a failed start, after
a stop and after a crash, because none of these leave anything to wait for.

The tests from ENG-03 and ENG-06 could not see this. They use a window that is
never shown, and such a window ignores `close()` altogether. They also send the
signal by hand, which goes around GTK's guard.

### It could also skip a database save

The ignored request left the window marked as ready to close. If you kept
working, started an engine and changed its database, the next click closed the
app at once. It skipped the wait from ENG-06 and did not store the window size.

Seen in the old app with the test engine: after `YXSETDATABASE trial.db` it
received nothing more, not even `END`. A normal close sends `YXSAVEDATABASE`,
`ABOUT` and `END`. This cannot happen now, because the first request closes the
window.

## Fix

The close request handler in `src/main_window.cpp` now returns `!closeReady_`
instead of `true`. If the stop has already completed, the request goes through.
Otherwise the window waits for the engine as before. `closeReady_` is the right
thing to ask, because a crashed engine only counts as gone after the stop has
run.

`requestGracefulClose()` and Quit are unchanged. Three comments that described
the old behaviour were corrected.

## Verification

Two new cases in `tests/test_eng03_close_request.cpp` show the window and call
the real `close()`.

- One request closes the window when the engine was never started, was stopped
  or crashed. All three fail with the old handler.
- With an engine that takes 500 ms to save, the window stays open, also after a
  second request. It closes by itself once the engine has saved and exited.

Five deliberate faults in the handler and in `requestGracefulClose()` were all
caught, three of them only by the new cases: the old answer, asking for the
engine state before the stop, and not closing after the save.

The real app was closed in 13 ways under Xvfb, before and after the fix. In the
old app, six of them needed a second request: no engine by a window manager
message, by the X button and after a resize, then a failed start, a stop and a
crash. Now one request is enough every time and the exit code is 0. An engine
that was saving for 1.5 s still held the window open until it had exited. The
size of a resized window was stored.

All 426 unit tests, 183 window tests and the four small checks pass. The closing
tests and UIR-03, which closes a window too, also pass with the address and
undefined behaviour sanitizers. UIR-03 failed once on an overloaded machine, for
a reason that is [older than this fix](../notes/2026-12-23-uir03-fixed-wait.md).

A small GTK 4.22.4 program confirmed the cause: `close()` inside a close request
does nothing, and the answer of the handler alone decides.

Not tried: Wayland, a real window manager and Windows.
