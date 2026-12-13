# UIR-02 — Coordinate motion and reduced motion

**Status:** 🔲 OPEN (Backlog)
**Area:** src/ui, window composition, resources and tests
**Priority:** P2
**Source:** User approval, 2026-12-13
**Design:** [Analysis workspace](../../features/ui-redesign/planning.md)
**Depends on / relates to:** UIR-01

## Problem

Independent ticks can outlive a view or ignore a preference change.

## Scope (in order)

1. Capture the current workspace and measure the relevant path.
2. Motion helper and preference.
3. Exercise the changed surface with real widgets and compare before and after.

## Scope boundary

Preserve all existing actions and engine behavior. Ship only this slice.

## Reasoning

Independent ticks can outlive a view or ignore a preference change. The approved design isolates this change so it can ship and roll back independently. Restore current BoardView tick path and GTK defaults. Ignore unused preference.

## Knowledge

See docs/knowledge/principle-layering-dependency-rule.md, docs/knowledge/ux-research-usability.md and the [baseline](../../features/ui-redesign/baseline.md).

## Acceptance criteria

- Motion helper and preference. Test interruption, disabled startup, mid-flight disable, repeated unmap/destruction and PROTO-09 occupied marks.
- Meet the [verification requirements](../instruction/UIR-02-motion.md).
