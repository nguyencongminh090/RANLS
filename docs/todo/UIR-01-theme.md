# UIR-01 — Unify GTK and Cairo theme roles

**Status:** ✅ MERGED into feat/ui-redesign (Sprint 28) — with open verification gaps: standard Windows build (blocked by PORT-04, `M_PI` under strict C++20) and sustained physical 60 FPS measurement
**Area:** src/ui, window composition, resources and tests
**Priority:** P2
**Source:** User approval, 2026-12-13
**Design:** [Analysis workspace](../../features/ui-redesign/planning.md)
**Depends on / relates to:** UX-10

## Problem

Fixed paint colors and separate GTK styles can disagree after theme changes.

## Scope (in order)

1. Capture the current workspace and measure the relevant path.
2. Tokens and theme bridge.
3. Exercise the changed surface with real widgets and compare before and after.

## Scope boundary

Preserve all existing actions and engine behavior. Ship only this slice.

## Reasoning

Fixed paint colors and separate GTK styles can disagree after theme changes. The approved design isolates this change so it can ship and roll back independently. Revert provider, CSS and paint bindings together.

## Knowledge

See docs/knowledge/principle-layering-dependency-rule.md, docs/knowledge/ux-research-usability.md and the [baseline](../../features/ui-redesign/baseline.md).

## Acceptance criteria

- Tokens and theme bridge. Switch System/Light/Dark live, check CSS loading, icon recoloring, UI-23 fonts, graph and board contrast at 1×/2×.
- Meet the [verification requirements](../instruction/UIR-01-theme.md).

## Branch verification · 2026-12-13

Implemented the CSS roles, symbolic Analyze icon and GTK/Cairo color bridge in
`117d84b`. Linux Release build and X11/Xvfb CTest passed all five targets,
including 310 unit and 144 widget cases with no skips. Repeated UIR-01 and
UI-23 tests at GDK_SCALE=2, six cases passed. See the [audit](../audit/2026-12-13-uir01-theme.md).
Keep ACTIVE pending frame and platform verification. GitHub Actions billing
blocked the MSYS2 validation job.

The narrow-window review led to a 4 px vertical PV inset in b0ed879. Repeated the Linux build, full suite and 2× subset with the same passing counts. The [visual and performance report](../design/ui-redesign/UIR-01/README.md) includes all 24 comparison frames and separate Vietnamese checks. The Windows cross-build linked with a temporary math feature macro. See [PORT-04](PORT-04-strict-mingw-math.md). Native MSYS2 and sustained physical 60 FPS remain unverified.

Follow-up on b7b7484 confirmed all five Linux targets and the 2× subset again.
The [verification checklist](../design/ui-redesign/UIR-01/README.md#follow-up-verification-on-b7b7484)
records Vietnamese keyboard checks with animations off and the incomplete
60 Hz trial. The baseline missed the frame budget. There is no complete
UIR-01 window for comparison. Native MSYS2 remains blocked.

The [live interaction checks](../design/ui-redesign/UIR-01/README.md#live-interaction-checks)
on 958c327 verified Vietnamese shortcuts, reduced-motion PV preview and dismissal,
and database collisions in both themes. Filed [UX-11](UX-11-live-board-tooltip.md)
for a tooltip discrepancy. Linux passed 5/5 and the 2× subset passed 6/6.
Keep ACTIVE pending native MSYS2 and physical display verification.

[Native Windows retry](../design/ui-redesign/UIR-01/README.md#native-windows-retry)
after billing recovery confirmed PORT-04 under strict C++20. A diagnostic
UCRT64 build with a temporary math macro passed the version check. The
standard Windows build and physical frame measurements remain open.
