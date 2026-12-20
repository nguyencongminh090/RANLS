# UIR-08 — Reach the exact engine metrics by keyboard

**Status:** ✅ FIXED

## Problem

Tab skipped the Nodes, NPS and Time readouts. UIR-04 designed them to show
the exact value on focus, so that value was only available from the pointer
tooltip. The [earlier keyboard walkthrough](../audit/2026-12-19-uir08-accessibility.md)
went straight from Analyze Mode to the graph without noting the gap.

## Cause and fix

GTK 4 refuses focus on a label that is not selectable, even when it is
marked focusable. A minimal GTK program confirmed it. The three labels are
now selectable, so Tab reaches them, focus shows the exact value and
Ctrl+C can copy it.

This made their focus callback reachable for the first time. It had the
untracked lifetime described in the [tree fix](2026-12-20-uir08-tree-teardown.md)
and aborted when the window outlived the strip, so the callback now tracks
its label.

## Verification

The [keyboard tests](../../tests/test_uir08_keyboard.cpp) check the exact
values in both Tab directions and destroy a window with a readout focused.
Both failed before the change.
