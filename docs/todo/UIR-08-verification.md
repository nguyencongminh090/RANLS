# UIR-08 — Verify accessibility and live frame pacing

**Status:** ✅ VERIFIED (Sprint 28) — accessibility and frame checks recorded. Release gated by [RT-05](RT-05-live-frame-pacing.md).
**Area:** src/ui, window composition, resources and tests
**Priority:** P2
**Source:** User approval, 2026-12-13
**Design:** [Analysis workspace](../../features/ui-redesign/planning.md)
**Depends on / relates to:** UIR-07

## Problem

Passing widget tests alone gives no assurance of accessible navigation or sustained live rendering.

## Scope (in order)

1. Capture the current workspace and measure the relevant path.
2. Cross-surface polish and measured performance work only.
3. Exercise the changed surface with real widgets and compare before and after.

## Scope boundary

Preserve all existing actions and engine behavior. Ship only this slice.

## Reasoning

Passing widget tests alone gives no assurance of accessible navigation or sustained live rendering. The approved design isolates this change so it can ship and roll back independently. Revert individual polish changes via the slice revert, preserve earlier working features and gate release on failed checks.

## Knowledge

See docs/knowledge/principle-layering-dependency-rule.md, docs/knowledge/ux-research-usability.md and the [baseline](../../features/ui-redesign/baseline.md).

## Acceptance criteria

- Cross-surface polish and measured performance work only. Run full manual matrix, keyboard and assistive technology walkthrough, contrast, HiDPI and frame measurements. Document unresolved risks.
- Meet the [verification requirements](../instruction/UIR-08-verification.md).

### Follow-up from UIR-03

Repeat the [workspace frame comparison](../design/ui-redesign/UIR-03/README.md)
at matched board sizes. Investigate the 188 ms main loop gap and the
20-line stress drop from 57.3 to 48.1 FPS. Profile board paint, list
updates and log delivery separately before release.


## Results · 2026-12-20

[Workspace comparison, accessibility and frame report](../design/ui-redesign/UIR-08/README.md)
and [keyboard audit](../audit/2026-12-19-uir08-accessibility.md). Linux
Release and all six CTest targets passed, including 319 unit and 166
GTK cases. MSYS2 UCRT64 built and returned the version. Private AT-SPI
walkthroughs and 1×/2× checks passed. Human speech, Windows UI testing
and native matched controls remain open. Physical motion averaged 50.08
FPS at four lines and 46.23 FPS at twenty. Keep release gated while
RT-05 investigates the slowdown and verifies the 60 FPS target.
