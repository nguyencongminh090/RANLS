# UIR-02 — Coordinate motion and reduced motion

**Status:** ✅ DONE — shared frame clock, motion cues and persisted View → Reduce motion override.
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

## Implementation and verification

The [motion decision](../audit/2026-12-18-uir02-motion.md) covers ownership,
priority and future shell, engine icon and tree integrations. Existing panels
and Notebook still switch immediately.

On Linux Release under X11/Xvfb both build.sh runs passed. All six CTest
targets passed including the architecture check, 313 unit cases and 149
real-widget cases with zero skips. The three motion curve tests covered
the timing catalogue, coalescing and reversal. Five UIR-02 widget and
preference tests passed again at 2× with 76 assertions. Live menu translation
also passed in I18N-02. The test process reported a missing palette lexicon
resource and Xvfb reported no DRI3 acceleration.

See [workspace evidence](../design/ui-redesign/UIR-02/README.md) for the
capture comparison, Windows verification and physical frame budget status.
The Xvfb runs establish no physical presentation rate.
