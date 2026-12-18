# UIR-03 — Keep log controls usable after hiding analysis

**Status:** ✅ FIXED

## Problem

In the first workspace implementation, opening the full-width log bar after
hiding analysis left its buttons insensitive. A second narrow-window cycle
in Vietnamese could no longer move focus from Move Log to Engine Log.

## Cause and fix

The closing pane became insensitive while it still contained the bar.
The reparented controls retained that state. Disable pointer targeting on
the folding pane instead. Remove the pane from layout after the final
animation frame, or immediately when motion is disabled.

## Verification

The two-cycle test in [test_uir03_workspace.cpp](../../tests/test_uir03_workspace.cpp)
reproduced four focus failures before this change. It now passes with the
same widgets and actions through both cycles and reopening the window.
See [workspace evidence](../design/ui-redesign/UIR-03/README.md).
