# UI-27 — Hide the board's keyboard cursor until it is used

**Status:** ✅ FIXED (2026-12-20, branch `ui-27/hide-idle-cursor`) — see [fix-log](../fix-log/2026-12-20-ui27-idle-cursor.md).
**Area:** `src/ui/board_view.{h,cpp}`
**Priority:** P3
**Source:** user screenshot, 2026-12-20
**Design:** none — scoped directly
**Depends on / relates to:** UIR-08

## Problem

A square sits on H8 as soon as the app opens. The user does not want it.

## Scope (in order)

1. Draw the cursor only after an arrow key; hide it for the mouse. Enter needs a visible cursor.

## Scope boundary

- Keep arrow-key play and the accessible labels from UIR-08.

## Acceptance criteria

- No square at startup or during mouse use; arrow keys and Enter still play.
