# Let a stop or window close cancel a reload (2026-12-24)

**Status:** Active
**Related:** [ENG-08](../todo/ENG-08-engine-health.md), [audit entry](../audit/2026-12-log.md#2026-12-24--reporting-a-late-engine)

## Prompt

Found while planning ENG-08. Its "Reload engine" button is meant for engines that
are stuck, and there a reload can take 15 seconds. That leaves plenty of time to
press Stop or close the window.

## Root cause

A reload was a stop whose completion started the engine again. A second stop
joins the one under way and only adds its own completion, or nothing at all.
So the first completion still started a new engine. After a window close, the app
then exited with that engine just started. Two reloads in a row also sent the
settings twice.

## Fix

`EngineController` now remembers whether to start again (`restart_`). A reload
sets it, a stop, a window close or a forced stop clears it, and the completion
uses it once. The latest request decides.

Closing the window is final. A reload asked for after that, such as
`!engine reload` in the console, is dropped when the stop is complete and before
the window closes (`MainWindow::requestGracefulClose`).

## Verification

The first case in `tests/test_eng08_health.cpp` failed on the old code: the engine
ran again after the stop, and the settings went out more than once. It passes now.
It also covers the other order, where a reload after a stop does start the engine.

A new case in `tests/test_eng03_close_request.cpp` covers a reload after a close
request. Without the change in the window the engine started again.

Not tried in the real app, on Windows or on macOS.
