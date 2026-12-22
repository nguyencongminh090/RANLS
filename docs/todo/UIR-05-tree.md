# UIR-05 — Keep the selected branch visible across views

**Status:** ✅ DONE — keyboard exploration, labelled branches and selection reveal in Visual and Table.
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

## Verification

Both Linux Release build commands under X11/Xvfb passed on the isolated
tree branch before integration with UIR-04. All six CTest targets passed,
including architecture, 315 unit cases and 155 real-widget cases. The
UIR-05 cases covered nested forks, both paths and graph index, blocked
navigation, keyboard exploration, Vietnamese narrow mode, reduced motion
and manual scrolling on live updates. After correcting a first-map timing
issue, the three widget cases passed 246 assertions per run in six focused
runs with the default renderer and one with Cairo and fatal GTK criticals.
The [96-move probe](../fix-log/2026-12-19-uir05-tree.md) measured both
views before and after. The [integration review](../design/ui-redesign/UIR-05/README.md) records the combined Linux and MSYS2 builds, physical display measurements and screenshot comparisons against UIR-04.
