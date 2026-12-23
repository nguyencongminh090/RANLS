# ENG-10 — Close the window on the first try without an engine

**Status:** ✅ FIXED. One close request now ends the app when no engine is running, also after a failed start or a crash. The [fix-log](../fix-log/2026-12-23-eng10-first-window-close-ignored.md) has the results, and a database save that the old behaviour could skip.
**Area:** `src/main_window.cpp` (close request handler, `requestGracefulClose`), window tests
**Priority:** P2
**Source:** ENG-06 review after PR #100, 2026-12-23
**Design:** none — scoped directly
**Depends on / relates to:** ENG-03, ENG-06
**Suggested tier:** [Model: Sonnet 5]

## Problem

When no engine is running, the first click on the window's X button does
nothing. The second click closes the app. RANLS does not start an engine on its
own, so this happens every time you open the app and close it again.

Seen in the real app at `5cc87a9` under Xvfb, with the X button and with the
close message that a window manager sends.

`stopEngine()` has nothing to stop, so it calls back at once. The callback calls
`close()` while GTK is still handling the first close request, and GTK ignores
that call. The handler then returns `true`, which cancels the first request too.
From reading the code, this is older than ENG-06.

## Scope (in order)

1. Let the first request through when nothing had to be stopped. One idea, not
   tried yet, is to return `!closeReady_` after `requestGracefulClose()`.
2. Add a test that sends one close request to a shown window without an engine.

## Scope boundary

- Keep waiting for a running engine that may still be saving (ENG-06).
- Do not change how the menu's Quit works.

## Reasoning

The handler already knows whether the engine is gone when
`requestGracefulClose()` returns, so no timer or second event is needed.

## Knowledge

- [ENG-03 fix-log](../fix-log/2026-09-05-eng03-orphaned-engine-on-crash-or-wm-close.md)
- [ENG-06 fix-log](../fix-log/2026-12-23-eng06-database-safe-shutdown.md)

## Acceptance criteria

- Without an engine, one close request ends the app. This holds before an engine
  was started and after it was stopped.
- With an engine that is still saving, the window stays until the engine exits.
- The window size is still saved on close.
