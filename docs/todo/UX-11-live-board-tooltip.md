# UX-11 — Check stale board tooltips during live search

**Status:** 🔲 OPEN (Backlog)
**Area:** BoardView
**Priority:** P2
**Source:** UIR-01 collision check, 2026-12-13
**Design:** [Analysis workspace](../../features/ui-redesign/planning.md)
**Depends on / relates to:** UX-08, UIR-04

## Problem

In the [Dark capture](../design/ui-redesign/UIR-01/after/dark-tooltip.png), the
stationary J8 tooltip calls −M32 the best move. The board already shows −M28
at J8 and the engine header names J6. The image establishes a mismatch at one
instant. Its duration and cause need verification.

## Scope (in order)

1. Replay the [baseline](../../features/ui-redesign/baseline.md) with four PVs.
   Keep the pointer over a changing engine tag and repeat with a database entry
   on that cell. Compare the visible tooltip with the current model over time.
2. Check the same behavior before UIR-01. Distinguish transient paint ordering
   from a tooltip that stays stale until pointer movement.
3. If confirmed, add a failing real-widget regression with controlled consecutive
   snapshots before fixing it. Record the fix separately in the fix log.

## Scope boundary

Keep engine traffic, search semantics, RT-01 cadence and database data unchanged.

## Reasoning

A stale best-move claim can contradict the board during analysis.

## Knowledge

See [UX-08](UX-08-board-hover-crosshair-and-tooltips.md) and BoardViewModel::tooltipFor.

## Acceptance criteria

Record duration and reproduction evidence. A persistent tooltip must refresh
or dismiss when its mark changes or disappears. Verify both themes, multiple
marks and the final flush without requiring pointer movement.
