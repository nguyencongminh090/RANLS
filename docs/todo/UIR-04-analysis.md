# UIR-04 — Present engine states and live candidate lines

**Status:** ✅ DONE — engine controls, metrics, reusable candidates, ranked tags and graph legend.
**Area:** src/ui, window composition, resources and tests
**Priority:** P2
**Source:** User approval, 2026-12-13
**Design:** [Analysis workspace](../../features/ui-redesign/planning.md)
**Depends on / relates to:** UIR-03

## Problem

Two play buttons obscure the distinction between launching and searching. PV labels omit reported node counts.

## Scope (in order)

1. Capture the current workspace and measure the relevant path.
2. State strip, metrics, MultiPV, board ranks and graph.
3. Exercise the changed surface with real widgets and compare before and after.

## Scope boundary

Preserve all existing actions and engine behavior. Ship only this slice.

## Reasoning

Two play buttons obscure the distinction between launching and searching. PV labels omit reported node counts. The approved design isolates this change so it can ship and roll back independently. Restore previous analysis widgets and matching board cues as a unit within the shell.

## Knowledge

See docs/knowledge/principle-layering-dependency-rule.md, docs/knowledge/ux-research-usability.md and the [baseline](../../features/ui-redesign/baseline.md).

## Acceptance criteria

- State strip, metrics, MultiPV, board ranks and graph. Test missing path, failed launch, crash, clean stop, retry, automatic modes, immediate final flush, PV 1/4/8/20, shared roots, hover reuse, gaps, mate and position reset.
- Meet the [verification requirements](../instruction/UIR-04-analysis.md).

## Implementation

The engine strip distinguishes launch, active search and manual pause.
Start engine opens Settings for a missing path. Failed launches and
crashes have separate recovery actions. The fixed metrics stay hidden
until data arrives, and exact counts appear on focus.

The candidate list reuses slot objects, marks the sides to move and
shows depth, reported nodes and scores. Hover or focus previews a line
on the board. Matching root ranks are grouped on board tags, with all
ranks in the tooltip and keyboard detail. The graph identifies Black
and optional White. Engine, model, shortcuts and file formats are unchanged.

## Verification

The [review](../design/ui-redesign/UIR-04/README.md) records the layout
matrix, platform checks, physical frame measurements and outstanding
limitations. See also the [presentation decisions](../audit/2026-12-19-uir04-analysis.md)
and [candidate regressions](../fix-log/2026-12-19-uir04-candidate-details.md).

Both Release build commands ran under Xvfb with GDK_BACKEND=x11. The
final test run used Cairo, fatal GTK criticals and GTK_A11Y=none because
the desktop accessibility bus was unavailable. All six CTest targets
passed, including the architecture check, 317 unit cases and 155 widget
cases with zero skips. The widget suite exercised missing and invalid
paths, retry with a mock process, search stop, position reset, shutdown,
crash, armed automatic play, preview refresh and 1/4/8/20 lines.
Existing tests cover the immediate final flush, graph gaps and overlays.
