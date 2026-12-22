# UI-26 — Dark plates behind the on-board PV labels

## Prompt

User, with a screenshot of `#1` / `44%` on K6: "Display PV on board: use the old style, I don't like
the dark background of text. Improve on-board visualization as well (all components), make it
professional."

## Root cause

UIR-04 (`6bfaab0`, PR #77) replaced the bold white tag text and its soft shadow with a `label` lambda
in `BoardRenderer::drawSearchOverlay`. It filled a rectangle (alpha 0.86, near-black) behind every
text line. A ranked cell had two, covering the glow and 20-31% of the cell.

## Fix

- `drawText` is the one painter for text on the wood: bold, centred on its ink, shrunk to fit. Light
  text gets a thin outline that follows the glyphs. A 1px shadow alone washes out at weak glows.
- The tag shows the evaluation only. The user chose to drop the `#n` rank line UIR-04 had added; the
  PV list and the cell tooltip still give it. `100.0%` is shown as `100%`.
- The wider restyle is recorded in [the audit entry](../audit/2026-12-20-ui26-board-visuals.md).

## Verification

- `tests/test_ui26_tag_label_no_plate.cpp` limits near-black pixels to 12% of a tagged cell. Before:
  20-31% (fails). After: 0.5-7%.
- All 6 ctest suites pass under `xvfb-run` with `GDK_BACKEND=x11`.
- Offscreen scene [before](assets/ui26-before.png) / [after](assets/ui26-after.png), and the
  [real app with Rapfi](assets/ui26-live.png), 5 PVs.
- Median software draw time, 1000x1000, 150 numbered stones, 10 fading tags: 16.8 ms before, 14.8 ms
  after. A first version with live gradients took about 90 ms, hence the stone sprites.
- Not checked: a physical HiDPI display, Windows.
