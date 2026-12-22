# UIR-06 — Integrate log drawers, console and notices

**Status:** ✅ DONE — folded counts, bounded batch updates and independent notices.
**Area:** src/ui, window composition, resources and tests
**Priority:** P2
**Source:** User approval, 2026-12-13
**Design:** [Analysis workspace](../../features/ui-redesign/planning.md)
**Depends on / relates to:** UIR-05

## Problem

Folding the console can hide engine errors and disrupt scroll state.

## Scope (in order)

1. Capture the current workspace and measure the relevant path.
2. Drawer contents, console and notices.
3. Exercise the changed surface with real widgets and compare before and after.

## Scope boundary

Preserve all existing actions and engine behavior. Ship only this slice.

## Reasoning

Folding the console can hide engine errors and disrupt scroll state. The approved design isolates this change so it can ship and roll back independently. Reinsert original BottomPanel in the existing drawer and retain inline failures.

## Knowledge

See docs/knowledge/principle-layering-dependency-rule.md, docs/knowledge/ux-research-usability.md and the [baseline](../../features/ui-redesign/baseline.md).

## Acceptance criteria

- Drawer contents, console and notices. Check folded counts, switching, 5000-line default cap, copy, sticky scroll, clear, completion, custom commands and error dismissal.
- Meet the [verification requirements](../instruction/UIR-06-logs.md).

## Verification

- [x] Linux Release build with ./build.sh. X11 under Xvfb with WAYLAND_DISPLAY unset and RUN_TESTS=1 ./build.sh passed six CTest targets, including the architecture guard, 319 unit cases and 159 GTK cases with zero skips.
- [x] UIR-06 exercised folded counts, switching, focus, eviction, raw clipboard reads, clear, Vietnamese, reduced motion, extension toasts and engine error dismissal. Existing UI-10, UI-12, UI-14, CONS and protocol tests cover scroll, completion, correction and custom commands.
- [x] A separate GTK probe observed full opacity at 500 ms, dismissal at 3,350 ms and immediate cleanup on unmap. The [batch measurement](../audit/2026-12-19-uir06-logs.md) compares synchronous text updates before and after.
- [x] [Workspace captures, AT-SPI and native Windows build](../design/ui-redesign/UIR-06/README.md). The GTK suite used Xvfb. AT-SPI ran separately in a private D-Bus session.
- [x] [Physical frame timing](../design/ui-redesign/UIR-06/README.md#frame-timing), repeated on an idle desktop on 2026-12-20, found no regression.
