# UIR-03 — Adapt the workspace and remember layout

**Status:** ✅ DONE — adaptive workspace, independent log and analysis actions, and optional layout persistence.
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

## Verification

Both Linux Release builds ran under X11/Xvfb. All six CTest targets
passed, including the architecture check, 314 unit cases and 151 real
widget cases with zero skips. The focused tests covered two Vietnamese
resize cycles, keyboard focus, switching and folding both logs, menu and
palette actions, split retention, invalid preferences and reopening at
926×560. The MSYS2 UCRT64 application build passed. Windows test targets
remain blocked by PORT-05.

See the [decision record](../audit/2026-12-18-uir03-shell.md) and
[comparison](../design/ui-redesign/UIR-03/README.md) for live captures,
limitations and physical frame measurements. Sustained 60 FPS remains
open for UIR-08.
