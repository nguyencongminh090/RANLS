# UI-29 — Remove fade-in/fade-out of the analysis marks on the board

**Status:** ✅ DONE (into feat/ui-redesign)
**Area:** src/model/search_overlay_animator.{h,cpp}, src/ui/board_view.cpp
**Priority:** P3
**Source:** user — 2026-12-20
**Design:** none — scoped directly
**Depends on / relates to:** PROTO-09, RT-05

## Problem

Analysis marks on the board fade in when they appear and fade out when dropped.

## Acceptance criteria

- Marks appear and disappear at once. This supersedes the fade part of PROTO-09.
- Winrate numbers still count to their new value.
- The best-move and last-move pulse is unchanged.
- All ctest suites pass.

## Outcome

The overlay animator no longer fades marks or keeps dropped ones, so `dropFading` is gone. Verified 2026-12-21: 6/6 ctest suites pass under Xvfb with X11 forced, twice. A first run against the live Wayland desktop failed `REQUIRE(board.has_focus())` in the UIR-08 keyboard test.
