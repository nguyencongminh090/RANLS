---
name: perf-optimization
description: Performance analysis for YixinBoard — main-thread blocking in engine lifecycle, redraw/rebuild cost in custom GTK widgets, engine subprocess I/O. Use when asked to optimize performance, investigate UI freezes/stutter/lag, or before adding code to a hot path (draw callbacks, per-move update handlers, engine line parsing). Always profile/measure before changing anything — this skill's job is finding where to look, not assuming a fix.
---

# Performance — YixinBoard

Two performance domains matter here: **main-thread responsiveness** (GTK apps have one UI thread;
anything blocking it freezes the whole window) and **per-update rendering cost** (board/tree/PV
views redraw on each analysis tick while the engine searches).

## Engine shutdown is asynchronous: keep it that way

`EngineController::stopEngine()` returns at once and reports completion through a callback.
`EngineProcess::stopAsync()` waits for the exit without blocking and force-kills the child after a
grace period; `EngineProcess::stop()` only force-kills. None of them sleeps or pumps the main context.
If a user reports a freeze on quit, reload or a settings change, look for synchronous work added
around these calls, and measure before naming a cause.

## What's already async and NOT a blocking concern

`EngineProcess` reads stdout and stderr with `read_bytes_async`, so reading engine output does not
block the main thread. Don't flag this path without new evidence.

## Redraw/rebuild cost in custom widgets

- **`TreeNodeView::update()`** (`src/ui/tree_node_view.cpp`) walks and lays out the full tree on every
  call (`layoutTree`). Fine at typical analysis-tree sizes; measure it if a user reports lag with a
  very deep or wide tree.
- **`TreeExplorer::update()`** (`src/ui/tree_explorer.cpp`) covers the current line only and writes
  just the changed rows to its `Gio::ListStore`. Keep that: refilling the store resets the scroll
  position on every analysis tick.
- **`BoardRenderer`** draws via Cairo on a `Gtk::DrawingArea` — GTK4 repaints on `queue_draw()`,
  which redraws the whole widget by default. If board redraws become a bottleneck, the fix is
  narrowing what triggers `queue_draw()` (e.g. don't redraw the whole board for a hover-only PV
  overlay change) rather than optimizing the Cairo calls themselves — check call sites of
  `queue_draw()` first.
- `GameState` coalesces analysis updates: `setAnalysisData()` stores the newest data, a timer in
  `MainWindow` calls `tickAnalysis()` to emit `signal_engine_analysis`, and `flush()` emits the last
  update when a search ends. If update rate is the complaint, measure the handlers' work per tick and
  look for code that bypasses this path.

## How to approach a perf task here

1. **Reproduce and measure first** — a stated "feels slow" needs a concrete case (board size, tree
   depth, multiPV setting, engine chosen) before changing code speculatively.
2. **Main-thread blocking beats micro-optimization** — a single blocking `g_usleep`/busy-wait call
   causes a worse user-visible symptom (frozen window) than an inefficient-but-async redraw. Triage
   in that order.
3. **File findings, don't fix silently** — per `/CLAUDE.md`, a perf issue found while working on
   something else goes in `TODO.md` Backlog (or `docs/fix-log.md` if it's an active bug fix), not a
   drive-by change bundled into an unrelated task.
