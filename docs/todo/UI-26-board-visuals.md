# UI-26 — Plain PV labels and a cleaner board

**Status:** ✅ FIXED (2026-12-20, branch `ui-26/board-visuals`) — see [fix-log](../fix-log/2026-12-20-ui26-board-labels.md).
**Area:** `src/ui/board_renderer.{h,cpp}`, `src/ui/board_view.cpp`
**Priority:** P2
**Source:** user screenshot and request, 2026-12-20
**Design:** none — scoped directly; decisions in [audit](../audit/2026-12-20-ui26-board-visuals.md)
**Depends on / relates to:** UIR-04, UX-07

## Problem

UIR-04 put dark plates behind the PV labels on the board. The user wants the old plain text back and
a more professional look for every board component.

## Scope (in order)

1. Remove the plates, with a regression test.
2. Restyle grid, stones, marks, labels, ghosts and hover.

## Scope boundary

- Do not change board geometry, the view model, or which marks appear.

## Acceptance criteria

- No filled background behind board text; existing board render tests pass; draw time does not regress.
