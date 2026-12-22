# RT-05 (part 3) — PV preview stone cost · 2026-12-22

**Status:** Active
**Related:** RT-05

**Symptom.** At twenty lines, nearly all frames over 12 ms were drawing the PV preview. See
[session 5](../design/rt-05/README.md#session-5--2026-12-22).

**Root cause.** `drawPVHighlight` shaded every ghost stone live, with a gradient fill and an
outline, on every frame: about 0.07 ms per stone. Real stones already used cached images. The numbers
cost almost nothing.

**Fix.** `updateStoneSprites` also paints one translucent black and one white stone, and
`drawPVHighlight` copies them. They are repainted when the cell size or scale changes. The single
hover stone is still painted live.

**Visual effect.** Ghosts start on a whole pixel, like real stones, so their edges move by
less than one pixel. With 20 ghosts, 499 of 453,120 pixels changed by more than 30 levels out of 255.

**Regression.** `tests/test_rt05_board_background_cache.cpp` checks that stones are shaded once per
layout. It failed before the fix (74 shadings instead of 14).

**Verification.** All 175 GTK cases passed under Xvfb with X11 forced, run as three shards, and
so did the other five CTest targets. Off-screen, 20 ghosts went from about 1.55 to 0.08 ms.

**Not met.** Sustained 60 FPS at twenty lines
([session 6](../design/rt-05/README.md#session-6--2026-12-22)). RT-05 stays open and still gates release.
