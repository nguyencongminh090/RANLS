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

## Session 2 · 2026-12-20

Same script, machine, window and engine settings, after both fixes. Builds:
`new` (`f6e1c50`), `head` (`c9f7aa8`, before the fixes), UIR-08 and UIR-07. The
last three are the session 1 probe binaries. Logs and report in
[session2](session2/). All 24 windows were complete and none was discarded.

FPS is the mean of three 30 s windows. Work is update to after-paint over the
90 s, median / p95 in ms:

| Build | 4 lines: FPS | Work | 20 lines: FPS | Work |
|---|---|---|---|---|
| new | 52.8 | 7.9 / 12.9 | 52.6 | 9.8 / 15.9 |
| head | 42.4 | 14.6 / 23.2 | 32.6 | 19.1 / 30.2 |
| UIR-08 | 52.5 | 8.4 / 12.8 | 47.5 | 11.7 / 18.2 |
| UIR-07 | 54.0 | 8.8 / 13.7 | 45.0 | 11.5 / 18.6 |

Findings:

- The two fixes cut median work by almost half. Sustained 60 FPS is still not
  met, so RT-05 stays open.
- `new` missed about 650 refreshes in 90 s at either line count. At four lines
  the report charges 50 to `overrun`, 352 to `present` and 250 to `late_tick`.
  UIR-07 and UIR-08 show the same pattern, so cheaper drawing alone is unlikely
  to close the gap. Cause unknown: compositor, GPU and scheduling are not
  separated.
- The unpainted cycles of session 1 were almost absent in every build, old ones
  included (at most 2% in one window). The fixes did not remove them, and their
  cause is still unknown.

Limits: compare builds within a session only. `head` fell from 58 FPS at four
lines in session 1 to 42 here, so the environment differed. Two browsers were
open and the 120 Hz HDR monitor stayed connected. Each configuration ran once,
and every four-line run again came before every twenty-line run.

## Session 3 · 2026-12-20

Same probe binaries, engine settings and GL renderer as session 2, with the HDMI
monitor disconnected and both browsers closed. `run_session.sh` now alternates
line count run by run and reverses build order in the second pass; run times and
load are in `environment.txt`. Logs and report in [session3](session3/). All 24
windows were complete and none was discarded. Units as in session 2:

| Build | 4 lines: FPS | Work | 20 lines: FPS | Work |
|---|---|---|---|---|
| new | 56.1 | 6.0 / 10.1 | 52.7 | 8.4 / 13.2 |
| head | 44.8 | 11.1 / 18.2 | 35.8 | 14.3 / 22.0 |
| UIR-08 | 56.4 | 6.3 / 10.6 | 36.1 | 9.3 / 15.2 |
| UIR-07 | 58.3 | 6.4 / 10.8 | 35.2 | 9.8 / 15.7 |

Refreshes `new` missed in 90 s, session 2 to session 3:

| Kind | 4 lines | 20 lines |
|---|---|---|
| `present` | 352 to 17 | 328 to 128 |
| `late_tick` | 250 to 0 | 148 to 0 |
| `overrun` | 50 to 1 | 167 to 5 |
| `no_paint` | 0 to 337 | 25 to 624 |

Findings:

- The fixes again cut median work by over 40%. At twenty lines `new` is about
  17 FPS ahead of UIR-07 and UIR-08; at four lines the three are close.
- Sustained 60 FPS is still not met. Frames over budget are now rare in `new`;
  most misses are cycles that end without painting.
- Those cycles are back in every build, old ones included, with no second
  monitor and no browser. Neither is needed to cause them. They tend to be more
  frequent where frames cost more. The mechanism is unknown.

Limits: each configuration ran once and windows vary widely (`head` at four
lines went from 33 to 56 FPS). The monitor and browsers were removed together,
so their effects are not separated.

## Still to do

1. Find why cycles end without painting. First hypothesis to test, not yet
   checked: GTK skips the paint while it waits for the compositor to report the
   previous frame.
2. Repeat on GTK's default renderer.
3. Meet the RT-05 acceptance criteria.
