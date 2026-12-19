# UIR-06 — Integrate log drawers, console and notices

**Status:** Active (Sprint 28)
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
