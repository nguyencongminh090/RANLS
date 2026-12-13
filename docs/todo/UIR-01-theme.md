# UIR-01 — Unify GTK and Cairo theme roles

**Status:** ACTIVE (Sprint 28)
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
