# UI-30 — Visual tree without move text, with curved edges

**Status:** ✅ DONE (into feat/ui-redesign)
**Area:** src/ui/tree_node_view.{h,cpp}
**Priority:** P3
**Source:** user — 2026-12-22
**Design:** none — scoped directly
**Depends on / relates to:** UIR-05

## Problem

The Visual tree prints a move label beside every node, and its edges have sharp corners.

## Acceptance criteria

- Nodes are drawn without move text, in compact columns.
- Edges are smooth curves. Off-line edges stay dashed.
- All ctest suites pass.

## Outcome

Verified 2026-12-22: 6/6 ctest suites pass. Curve shape checked in a test-window screenshot without app CSS.
