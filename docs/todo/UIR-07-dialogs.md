# UIR-07 — Refresh settings, palette and dialogs

**Status:** ✅ DONE — translated dialogs, visible Apply guidance and keyboard selection in the palette.
**Area:** src/ui, window composition, resources and tests
**Priority:** P2
**Source:** User approval, 2026-12-13
**Design:** [Analysis workspace](../../features/ui-redesign/planning.md)
**Depends on / relates to:** UIR-06

## Problem

Translation and narrow layouts must retain settings and command access.

## Scope (in order)

1. Capture the current workspace and measure the relevant path.
2. Settings, palette and dialogs.
3. Exercise the changed surface with real widgets and compare before and after.

## Scope boundary

Preserve all existing actions and engine behavior. Ship only this slice.

## Reasoning

Translation and narrow layouts must retain settings and command access. The approved design isolates this change so it can ship and roll back independently. Revert dialog presentation, keeping shell action registrations.

## Knowledge

See docs/knowledge/principle-layering-dependency-rule.md, docs/knowledge/ux-research-usability.md and the [baseline](../../features/ui-redesign/baseline.md).

## Acceptance criteria

- Settings, palette and dialogs. Check Ctrl+K, recents, focus return, invalid paths, language refresh, confirmations, board size and branched archive round-trip.
- Meet the [verification requirements](../instruction/UIR-07-dialogs.md).

## Verification

Linux Release builds with `./build.sh` and `RUN_TESTS=1 ./build.sh` passed
under X11/Xvfb. All six CTest targets passed, including the architecture
check, 319 unit cases and 163 GTK cases with zero skips. See the
[dialog comparisons and capability checks](../design/ui-redesign/UIR-07/dialogs/README.md)
and [workspace, Windows and frame evidence](../design/ui-redesign/UIR-07/README.md).
Native file pickers remain unchanged. Legacy and branched files were
exercised through the archive code and the GTK file picker.
