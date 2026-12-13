# UIR-03 — Adapt the workspace and remember layout

**Status:** 🔲 OPEN (Backlog)
**Area:** src/ui, window composition, resources and tests
**Priority:** P2
**Source:** User approval, 2026-12-13
**Design:** [Analysis workspace](../../features/ui-redesign/planning.md)
**Depends on / relates to:** UIR-02

## Problem

Logs consume board height and hidden panes lack a visible restore control.

## Scope (in order)

1. Capture the current workspace and measure the relevant path.
2. Header, status, adaptive panels, persistence and log bar using existing BottomPanel content.
3. Exercise the changed surface with real widgets and compare before and after.

## Scope boundary

Preserve all existing actions and engine behavior. Ship only this slice.

## Reasoning

Logs consume board height and hidden panes lack a visible restore control. The approved design isolates this change so it can ship and roll back independently. Restore two Paned layout and combined toggle. Leave UI preferences inert.

## Knowledge

See docs/knowledge/principle-layering-dependency-rule.md, docs/knowledge/ux-research-usability.md and the [baseline](../../features/ui-redesign/baseline.md).

## Acceptance criteria

- Header, status, adaptive panels, persistence and log bar using existing BottomPanel content. Resize across thresholds repeatedly, reopen, try invalid sizes, restore hidden panels by menu and palette and verify vi focus order.
- Meet the [verification requirements](../instruction/UIR-03-shell.md).
