# UIR-04 — Present engine states and live candidate lines

**Status:** 🔲 OPEN (Backlog)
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
