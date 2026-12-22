# RT-05 (part 2) — search overlay fade and glow cost · 2026-12-20

**Symptom.** Drawing the board cost 2 to 2.5 times more while tags faded than
when they were steady, and the heat glow was the largest remaining layer. See
[overlay cost](../design/rt-05/README.md#overlay-cost--2026-12-20).

**Root cause.**

1. `drawSearchOverlay` called `push_group()` per fading mark without a clip.
   Cairo sizes a group to the clip, so each mark composited the whole board.
2. `drawSearchGlow` built and filled a radial gradient per tag per frame.

**Fix.** Each group is clipped to its mark (0.6 of a cell plus 4 px each way).
Glows are cached images, one per strength 1 to 9, dropped when the cell size or
scale changes.

**Visual effect.** Clipping is pixel-identical. Cached glows start on a whole
pixel, like the stones, so they can move by less than one pixel: 2 of 40,500
pixels in the tag area changed by more than 8 levels out of 255.

**Regression.** `tests/test_rt05_board_background_cache.cpp` checks that glows
are painted once per strength and layout, and that the clip never crops a mark
(it fails with a clip of 0.3 of a cell). No test covers removing the clip: the
pixels would be the same, only slower.

**Measured** (off-screen, median): 4 fading tags about 2.5 to 0.8 ms, 20 fading
tags about 7.3 to 2.4 ms. Not measured on the physical display, and the skipped
paints of session 1 are still unexplained. RT-05 stays open.
