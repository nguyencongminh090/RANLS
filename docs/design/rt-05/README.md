# RT-05 frame pacing

## Session 1 · 2026-12-20

`scripts/perf/run_session.sh`, i7-1165G7, performance profile, eDP-1 1920×1080
60 Hz scale 1, GTK GL, 1280×800 window, two engine threads. Builds: HEAD
(`c9f7aa8`), UIR-08 (`8437826`), UIR-07 (`2f83470`). Logs and report in
[session1](session1/).

Deviations: a second 120 Hz HDR monitor stayed connected. A temporary KWin
script (`scripts/perf/kwin_move.js`) kept the probe on eDP-1. Every four-line
run came before every twenty-line run, so line count and session drift are
confounded.

Findings:

- HEAD's median update-to-after-paint time at four lines was 11.3 ms against
  6.5 ms for UIR-08. Cause and fix: [fix log](../../fix-log/2026-12-20-rt05-board-background.md).
- **Open:** in all three builds, twenty-line runs had 27 to 46% of frame-clock
  cycles end without painting. Presentation times around them are 33.3 ms
  apart, so these are dropped refreshes. They do not line up with analysis or
  log deliveries. Cause unknown. UIR-07 showed 14% at four lines.
- `paint phase p95` in the first report measured nothing: the probe's handler
  runs after GTK's. The column is removed.

Follow-up checks, no display:

- The skipped paints did not occur off-screen (Xvfb, twenty lines, 0 of 1534
  cycles), so they involve the Wayland presentation path. Latency from
  after-paint to presentation had a median of 14 to 20 ms, about one refresh
  period, which does not separate compositor delay from an app cause.
- Today's UIR-07 build gave 51.5 FPS at four lines and 32 to 43 at twenty. Its
  [published runs](../ui-redesign/UIR-07/README.md#frame-timing) gave about 60.
  The environment may explain part of the gap that gated the release.
- After the background fix, the remaining extra `onDraw` cost at twenty lines
  is mainly UI-26's heat glow layer, about 1.2 ms.

## Overlay cost · 2026-12-20

`scripts/perf/overlay_bench.sh`, no display, 640×708, 7 stones. Frames are
recorded and replayed onto an image, as `Gtk::DrawingArea` does. Median ms,
two alternated runs per build:

| Tags | State | Before | Clipped groups | Clipped groups and cached glows |
|---|---|---|---|---|
| 4 | steady | 0.98, 1.15 | 1.67, 1.30 | 0.72, 0.73 |
| 4 | fading | 2.32, 2.67 | 1.51, 1.22 | 0.74, 0.79 |
| 20 | steady | 3.49, 3.59 | 4.17, 3.67 | 2.10, 2.34 |
| 20 | fading | 7.32, 7.22 | 3.52, 3.51 | 2.36, 2.49 |

The first clipped run was noisy: clipping does not touch steady frames.
Details: [fix log](../../fix-log/2026-12-20-rt05-overlay-cost.md).

Rejected: moving the overlay to its own widget. Background and stones together
cost 0.3 ms (7 stones) to 0.6 ms (80 stones), which is all it could save.

## Still to do

1. Rerun on the display with line count and build order alternated, HEAD with
   the background fix, also on GTK's default renderer.
2. Find why cycles end without painting.
3. Meet the RT-05 acceptance criteria.
