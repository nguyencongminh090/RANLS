# RT-05 (part 1) — UI-26 board background cost · 2026-12-20

**Symptom.** HEAD missed refreshes in head-4 (41 to 73 overrun misses per 30 s
window) where UIR-08 had none. See [session 1](../design/rt-05/README.md).

**Root cause.** UI-26 (`6f08394`) made `BoardRenderer::drawGrid`, repainted on
every frame, much dearer: a diagonal gradient instead of a vertical one and six
shadow fills instead of three. Layer time went from 0.80 ms to 3.58 ms. Making
the gradient vertical alone gave 1.25 ms; also dropping the shadow gave 0.44 ms.

**Fix.** The shadow, wood, grid and star points are painted once per layout
(cell size, margins, board size, scale) into an image and copied each frame.
Coordinate labels follow the hover and stay live. One clean frame is
pixel-identical to the previous renderer at 4 and 20 lines.

**Regression.** `tests/test_rt05_board_background_cache.cpp` fails with the
cache bypassed (6 paints instead of 1) and with a cache that never refreshes.

**Measured** (off-screen `onDraw`, `scripts/perf/draw_bench.cpp`, median):
4 lines 4.3 to 1.0 ms, 20 lines 8.0 to 4.1 ms. Not yet measured on the
physical display. RT-05 stays open.
