# UIR-05 — Keep the selected branch visible across views

**Status:** 🔲 OPEN (Backlog)
**Area:** src/ui, window composition, resources and tests
**Priority:** P2
**Source:** User approval, 2026-12-13
**Design:** [Analysis workspace](../../features/ui-redesign/planning.md)
**Depends on / relates to:** UIR-04

## Problem

The chosen branch can scroll out of sight and its ring resembles its ancestors.

## Scope (in order)

1. Capture the current workspace and measure the relevant path.
2. Tree switcher and selection.
3. Exercise the changed surface with real widgets and compare before and after.

## Scope boundary

Preserve all existing actions and engine behavior. Ship only this slice.

## Reasoning

The chosen branch can scroll out of sight and its ring resembles its ancestors. The approved design isolates this change so it can ship and roll back independently. Restore Notebook and existing tree renderers.

## Knowledge

See docs/knowledge/principle-layering-dependency-rule.md, docs/knowledge/ux-research-usability.md and the [baseline](../../features/ui-redesign/baseline.md).

## Acceptance criteria

- Tree switcher and selection. Replay the story, compare both paths and graph marker, verify deep forks, keyboard navigation and no signal loop.
- Meet the [verification requirements](../instruction/UIR-05-tree.md).
