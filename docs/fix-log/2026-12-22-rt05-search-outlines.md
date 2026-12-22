# RT-05 (part 4) — Search label outlines (2026-12-22)

**Status:** Active
**Related:** RT-05

## Prompt

Continue the investigation of late frames during live analysis at twenty lines.

## Root cause

Every board redraw rebuilt and stroked all twenty text paths. In an instrumented
Xvfb run, the displayed labels changed on only 29 of 781 frames after warm-up.
Removing just the strokes in a temporary off-screen benchmark cut median board
drawing time from 1.96 to 0.39 ms. Removing all the tag text saved only another
0.05 ms. The expensive work included Cairo replay after the drawing callback.

## Fix

`BoardRenderer::drawText` keeps an alpha mask for the outline of the most recent
search label at each board cell. It replaces that mask when the text, scaled
font or antialiasing changes. A new board layout or device scale clears the
cache. The number of masks is bounded by the number of board cells.

The mask uses the original glyph path and covers the ink plus the rounded
stroke and antialiasing margin. Cairo still renders the text fill directly on
the target. Glows, rings, previews, engine delivery and the final flush are
unchanged.

## Verification

- `tests/test_rt05_board_background_cache.cpp` failed first with 80 label
  paints over four frames where only 21 outlines were needed. It now covers
  hover motion, a changed evaluation, a half-pixel shift, font, scale and
  switching between image and recording surfaces.
- In a separate before/after pixel comparison, all 48 images matched byte
  for byte. The boards were 5, 15 and 22 lines, widths 240, 320, 640 and 1000,
  one pixel taller than wide, at 1× and 2×, both direct and recorded. The
  twenty labels included percentages, a draw and a nine-digit mate.
- `./build.sh` and `RUN_TESTS=1 ./build.sh` under Xvfb with X11, Cairo and
  `GTK_A11Y=test` passed all six CTest targets. All 317 unit and 179 GTK
  cases ran, including RT-01 final delivery, PV focus and keyboard navigation.
- A temporary variant of [overlay_bench.cpp](../../scripts/perf/overlay_bench.cpp)
  recorded and replayed the 640×708 board with seven stones and twenty labels
  in Noto Sans. Each mode ran 20 batches of 40 frames with the first five
  discarded and order reversed on alternating batches. Two runs gave these
  whole-board times in milliseconds.

| Workload | Before median / p95 | After median / p95 |
|---|---|---|
| Steady labels | 1.96 / 2.22, 2.06 / 2.47 | 0.41 / 0.46, 0.41 / 0.54 |
| One label changes every frame | 1.97 / 2.19, 2.05 / 2.47 | 0.51 / 0.55, 0.51 / 0.55 |

Off-screen drawing times alone cannot establish sustained presentation.
The [live frame record](../design/rt-05/README.md) tracks the release gate.
