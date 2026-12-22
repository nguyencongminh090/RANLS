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

## Cause of the unpainted cycles · 2026-12-20

Cycles end without painting when a tooltip or popover is mapped while the main
window still waits for the compositor's frame callback.

Mechanism, from the GTK 4.22.4 source: after each frame the Wayland surface
freezes until the callback arrives (`on_frame_clock_after_paint` in
`gdksurface-wayland.c`). The window and its popups share one frame clock, which
stops only when every surface on it is frozen
(`_gdk_frame_clock_uninhibit_freeze`). A mapped, idle popup keeps it running, so
cycles start while the main surface can neither lay out nor paint.

Checks with the `new` build at 20 lines:

| Display | Popup | Unpainted cycles | Paints/s |
|---|---|---|---|
| eDP-1, two runs per row | popover shown | 40%, 44% | 36, 31 |
| | none | 0%, 0% | 45, 44 |
| | popover shown, then hidden | 0%, 0% | 46, 47 |
| Virtual KWin, one run | board tooltip, during its 1.9 s | 26.9% | 45 |
| | same run without it | 0.1% | 58 |

Consequences for the sessions above:

- With a popup mapped the clock ticks through the wait, so `report.py` charges
  the same late callback to `no_paint` instead of `late_tick` or `present`. The
  session 2 to 3 drop in `present` and `late_tick` therefore does not show an
  effect of the HDMI monitor or of the browsers. Comparing totals does not show
  one either: for `new` they fell from 652 to 355 at four lines but rose from 668
  to 757 at twenty, and popup state was not recorded.
- The logs fit a popup being mapped in sessions 1 and 3, except session 1
  `head-4`, and not in session 2. A pointer parked over the probe window would
  explain it. This is inferred from tick intervals, not observed.
- The popup is not the whole problem. Without one the real display still gave
  only 44 to 47 paints/s at twenty lines, with the HDMI monitor connected.

`frame_probe.cpp` now ignores the pointer unless `PROBE_POINTER` is set, and logs
popups as `N` lines. `report.py` warns when one was mapped and says when a log
predates the `N` lines. Figures for sessions 1 to 3 are unchanged.

Short check of both, virtual KWin, 37 s per run at 20 lines, same pointer path over
the board and toolbar. Ignoring the pointer: no popup, 0 `no_paint`. Pointer
active: tooltip mapped for 3.3 s, flagged by the report, 46 `no_paint`.

Raw logs and the diagnostic probe are in the
[handoff folder](../../notes/2026-12-20-rt05-handoff/).

## Session 4 · 2026-12-20

Pointer ignored and popups logged; HDMI monitor disconnected, browsers closed, GL
renderer. All four probes were rebuilt from clean checkouts. Logs and report in
[session4](session4/). All 24 windows were complete, no popup was mapped and no
cycle ended unpainted. Units as in session 2:

| Build | 4 lines: FPS | Work | 20 lines: FPS | Work |
|---|---|---|---|---|
| new | 59.8 | 6.0 / 10.0 | 59.7 | 8.2 / 13.1 |
| head | 58.1 | 10.9 / 15.9 | 52.4 | 15.4 / 20.7 |
| UIR-08 | 60.0 | 6.4 / 10.8 | 59.9 | 8.9 / 13.4 |
| UIR-07 | 60.0 | 6.2 / 10.2 | 59.9 | 8.8 / 13.5 |

`new` reaches 59.4 to 60.0 FPS in every window, as do UIR-07 and UIR-08. `head`,
without the two fixes, still drops frames at twenty lines. The session 3 lead of `new`
over UIR-07 and UIR-08 at twenty lines is gone; it probably came from the popup effect,
not from drawing cost. Each configuration ran once.

## Why the frame callback comes late · 2026-12-20

It is late because a frame misses KWin's next composite. KWin sends the callback
when it composites, so a frame that arrives too late waits one more refresh: the late
gaps have a median near 33 ms. `scripts/perf/deadline.py` separates two causes.
Share of frames followed by a late tick, at twenty lines:

| Run | Work 8 to 10 ms | 12 to 14 ms | 14 to 16 ms | 16 to 18 ms |
|---|---|---|---|---|
| Session 4 `new` | 0% | 4% | 6% | too few |
| Session 4 `head` | too few | 0% | 7% | 19% |
| Session 2 `new` | 4% | 14% | 35% | 54% |
| Session 2 UIR-07 | 6% | 31% | 61% | 76% |

1. **Work near the 16.7 ms period (app).** On the quiet machine lateness is almost
   absent below 12 ms and rises with work. This explains `head`; the two fixes
   moved `new` under the limit.
2. **Delay after the app's CPU work.** In session 2, 3 to 11% of frames under 10 ms of
   work were still followed by a late tick in `new`, UIR-07 and UIR-08; in session 4,
   2 of 9866 in `new`. The main loop was not blocked (median gap 16.1 ms, as after
   on-time frames), and those frames were shown about one refresh later than the others.
   That leaves GPU completion or KWin, not yet separated.

Not settled: which part of the session 2 environment causes the second delay. The
HDMI monitor (2560x1440, 120 Hz, HDR) and the browsers were always present or absent
together. Two 38 s runs with the monitor connected gave 57.9 and 55.2 FPS (one 30 s window each) and 0.6 and
0.8% late ticks under 10 ms, but Chrome was running and the machine was in use.

Supporting facts:

- KWin 6.6.7 starts compositing earlier after a slow render: its estimate jumps at
  once and decays over about 6 s (`renderjournal.cpp`). The callback lead in session 4
  `head-4` shows that sawtooth. It also waits for a buffer's GPU fence (`transaction.cpp`).
- On the virtual KWin `new` used about 2 ms of GPU time per frame, so its own GPU work
  is small there. GPU time with the HDMI monitor connected was not measured.

## Session 5 · 2026-12-22

The merged code against its base on the real display. Builds: `after` (`1b76d21`, this
branch with UI-29 to UI-32 merged in) and `before` (`692d9a6`, `feat/ui-redesign` without
the fixes). eDP-1 only, 1920×1080 at 60 Hz, scale 1, performance profile, 1280×800 window,
two engine threads, Firefox open. Rapfi `ec8b5e8e` with `Model20260727-V0-FreshValue.bin`.
Pointer ignored, as in session 4. Logs and report in [session5](session5/).

`default` leaves `GSK_RENDERER` unset, so GTK picks its own renderer, as it does for users.
Here that is Vulkan, which no earlier session measured. FPS is per 30 s window, work is
update to after-paint, median / p95 in ms, and misses are over 90 s:

| Build | Renderer | Lines | Presented FPS | Work | Worst interval p95 (ms) | Missed | Longest loop gap (ms) |
|---|---|---|---|---|---|---|---|
| after | GL | 4 | 59.97 / 60.00 / 59.97 | 6.9 / 11.7 | 17.43 | 7 | 24.6 |
| before | GL | 4 | 55.77 / 56.60 / 55.73 | 11.6 / 20.1 | 26.10 | 480 | 38.6 |
| after | GL | 20 | 58.40 / 59.73 / 59.77 | 8.6 / 14.3 | 18.57 | 88 | 34.9 |
| before | GL | 20 | 47.17 / 48.17 / 49.53 | 16.0 / 24.6 | 32.95 | 1084 | 41.1 |
| after | Vulkan | 4 | 60.00 / 58.30 / 59.10 | 7.2 / 11.5 | 17.80 | 78 | 30.0 |
| after | Vulkan | 20 | 57.77 / 59.37 / 59.80 | 8.8 / 14.8 | 22.37 | 144 | 34.5 |

Findings:

- On GL the fixes cut median work by 40 to 46% and misses by over 90%.
- **Sustained 60 FPS is still not met**, by the standard of the
  [UIR-07 review](../ui-redesign/UIR-07/README.md#frame-timing), which judged 59.54 FPS as
  not sustained. Only four lines on GL held it. RT-05 stays open.
- At twenty lines a late tick follows almost no frame under 12 ms of work, 8 to 11% of those
  at 14 to 16 ms and over a quarter above 16 ms. So the late ticks there still follow the
  dearest frames.
- Late ticks are not all of it. The report charges 38 of the 88 misses on GL at twenty lines
  to `present`, 78 of 144 on Vulkan at twenty and 43 of 78 on Vulkan at four: frames
  ready in time but shown late. Their cause is unexplained.
- The dear frames are the ones that draw the PV preview, the numbered ghost stones of
  `drawPVHighlight`. The probe shows the preview for six frames in every twelve:

  | `after` run | Work without preview | With preview | Frames over 12 ms without / with |
  |---|---|---|---|
  | GL, 4 lines | 4.7 / 7.5 | 7.5 / 11.9 | 0 / 116 |
  | GL, 20 lines | 6.3 / 10.2 | 9.3 / 15.0 | 31 / 732 |
  | Vulkan, 4 lines | 5.6 / 8.2 | 7.9 / 11.8 | 2 / 100 |
  | Vulkan, 20 lines | 6.9 / 10.6 | 9.9 / 15.9 | 25 / 738 |

  The time is in painting, not layout, and 84% of the frames over 12 ms at twenty lines
  carried no engine update. Which part of the preview costs most, stones or numbers, is not
  measured. Outside the probe, the preview only shows while a candidate line is hovered.
- On Vulkan at four lines, late ticks start at less work: 21% at 12 to 14 ms, none on GL.
- Since UI-29 nothing sets a mark's alpha below 1, so the clipped fade groups are not
  exercised here. The gain comes from the cached background and glows.

Limits: each configuration ran once, and `before` was not run on Vulkan. An earlier attempt
the same evening was discarded because another project's test runs overlapped most of it. For
this one, other test and build processes were polled every second and none was seen. Real use
with a tooltip or popover open paints less often, as explained above.

## PV preview cost · 2026-12-22

`scripts/perf/preview_bench.cpp`, no display, recorded and replayed as `Gtk::DrawingArea`
does. Whole-board median in ms, two alternated runs per build:

| Ghost stones | Before | Stone bodies removed | Numbers removed | Cached ghosts |
|---|---|---|---|---|
| 0 | 0.26, 0.25 | 0.24, 0.26 | 0.25, 0.24 | 0.27, 0.26 |
| 20 | 1.88, 1.80 | 0.29, 0.30 | 1.66, 1.70 | 0.35, 0.34 |
| 40 | 3.24, 3.24 | 0.33, 0.34 | 3.04, 3.47 | 0.42, 0.39 |

The cost was shading each stone body live, not its number.
Cause and fix: [fix log](../../fix-log/2026-12-22-rt05-pv-preview.md).

## Session 6 · 2026-12-22

`fix` is `feat/ui-redesign` (`e2e80a3`) with cached ghost stones. Machine, engine, window and
settings as in session 5. Kept to three runs to save time, so there is no control run and
four lines on GL was not repeated. Logs and report in [session6](session6/).

| Renderer | Lines | Presented FPS | Work, median / p95 (ms) | Worst interval p95 (ms) | Missed | Longest loop gap (ms) |
|---|---|---|---|---|---|---|
| Vulkan | 4 | 59.93 / 60.00 / 59.97 | 5.6 / 8.1 | 17.45 | 5 | 21.9 |
| Vulkan | 20 | 57.00 / 59.37 / 59.67 | 7.4 / 11.4 | 31.24 | 121 | 29.5 |
| GL | 20 | 59.50 / 59.83 / 59.87 | 7.3 / 10.7 | 17.47 | 29 | 26.0 |

Findings:

- The preview now adds 0.2 to 0.3 ms to the median frame, down from 2.3 to 3.0 ms in session 5. No frame took
  over 16.7 ms.
- Four lines now holds 60 FPS on Vulkan. **Twenty lines still does not**, mostly in the
  first window. On Vulkan it averaged 58.7 FPS against 59.0 in session 5, so the
  cheaper frames did not raise FPS there.
- At twenty lines, frames that paint a new analysis delivery are 5% of all frames but 54 to
  56% of the late ones (`scripts/perf/late_frames.py`). Deliveries are most frequent at the start of a search,
  which fits the weak first window.
- Being under 16.7 ms is not enough. On Vulkan 56% of frames with 12 to 14 ms of work were
  followed by a late tick, and 2% at 10 to 12 ms. This accounts for most `present` misses
  that session 5 left open: the late frames had a median of 12.7 ms of work.

## Open after session 6

1. Find what a new analysis delivery makes the window lay out and repaint at twenty lines,
   and bring those frames under about 11 ms.
2. Separate the HDMI monitor from the browsers: each alone, on an idle machine.
3. Meet the RT-05 acceptance criteria.

## Session 7 · 2026-12-22

The starting build was main at `bd4389d`, including the three previous fixes.
This session used the 60 Hz laptop panel with the 120 Hz HDR HDMI display connected
throughout. Firefox was open initially and exited during the first comparison.
The matched repeat ran with Firefox closed. Session 6 used only the panel.

- Core i7-1165G7, performance profile, KWin Wayland, GTK 4.22.4 with its default
  Vulkan renderer. Scale 1, 1280×800 window, 640×708 board.
- Rapfi `ec8b5e8e`, `Model20260727-V0-FreshValue.bin`, two threads, 64 MiB hash.
  The [probe](../../../scripts/perf/frame_probe.cpp) moves the hover point every tick
  and alternates six ticks with preview and six without. The twenty-line run adds
  the seeded 96-move branch.
- Each run lasted 96 s. [Results and compressed traces](session7/) cover three 30 s
  windows after a 5 s warm-up. Work measures update through after-paint. The loop
  gap is the worst interval of a 16 ms timer. All times below are in ms.

### Where the time went

In the initial twenty-line run, 243 of 5,060 frames followed a new analysis
delivery. Every such frame went through GTK layout. Only six other frames did.
The table counts a delivery or log change between consecutive after-paints.
Late means that presentation followed the previous one by more than 25 ms.
This counts late frames, while the window reports count missed refreshes.

| Frame | Count | Late | Work median / p95 |
|---|---:|---:|---:|
| New analysis, with or without logs | 243 | 28 | 8.69 / 12.81 |
| Log change only | 208 | 20 | 7.28 / 10.80 |
| Neither | 4,609 | 292 | 7.32 / 10.62 |

The slowest frame took 15.58 ms. A delivery increased the risk of missing a
refresh, but most late frames happened during ordinary board motion. That
differs from session 6, where more than half carried a delivery.

Under Xvfb with Cairo, a separate instrumented run at twenty lines recorded
108 deliveries after warm-up. A typical delivery refreshed two rows. Median and
p95 times were 0.35 / 0.70 for PV updates, 0.41 / 0.77 for engine status,
0.17 / 0.25 for graph drawing, 0.62 / 0.83 for the seven table updates and
0.09 / 0.11 for the 36 log flushes on delivery frames. The visual tree did
no layout. These callbacks can run outside the frame and their times are
not additive.

Only 29 of the 781 frames changed any tag text. In a separate run omitting
only the text outlines, the median delivery frame went from 10.29 to 9.04
and an ordinary frame from 8.31 to 7.43. Disabling PV binding instead gave
9.53 and 8.09 respectively. Repeating the unmodified control gave 10.27 and
8.12. These diagnostics include Cairo replay, which timing the board draw
callback alone misses.

To isolate the effect, the [overlay benchmark](../../../scripts/perf/overlay_bench.cpp)
fixture used 7 stones, 20 tags and Noto Sans. A temporary harness alternated
four variants in forward and reverse order for 20 rounds, with 35 timed
frames per variant per round after five warm-ups. Recording and replaying
the whole board took 1.96 ms at the median. Omitting only the outlines
took 0.39, omitting all tag text took 0.34, and changing one label every
frame took 1.97. This identified repeated outline drawing as the largest
of these costs.

### Physical comparison

The [outline cache](../../fix-log/2026-12-22-rt05-search-outlines.md) at
`54f6c8a` reuses the alpha mask for each unchanged label. The text fill stays
on the original target. All 48 off-screen image comparisons were byte-identical.
The release build passed all six CTest targets including 317 unit and 179
real-widget cases under X11/Xvfb, with final flush and keyboard focus covered.

**First pass, excluded from the comparison.** The order was base 4, fix 20,
fix 4, base 20. The Firefox process group exited at 23:41:31 during fix 4.
Two gaps between GTK ticks lasted 267 and 356 ms. Across the two gaps,
the 16 ms timer still ran, with maximum intervals of 16.2 and 17.0 ms.
Linux `/proc/<pid>/schedstat` sampled about every 4 ms around each gap
showed 266 and 350 ms of CPU time on KWin's main thread. The app's main
thread used 6.8 and 9.5 ms and waited runnable for less than 0.12 ms each.
The stalls coincided with compositor work. The trace cannot tell what caused it.
The [per-window report](session7/report.txt) retains these runs under `first-`
and the original baselines under `initial-`.

**Repeat, same desktop for both builds.** Reversed each pair, keeping both
displays on. No mapped popup, display blanking, missing window, idle engine
sample or concurrent build was observed. The interval column is the worst
window p95 between ticks. Work and delivery work are p95 over 90 s, the
latter including only frames after new analysis. Misses are estimates from
[report.py](../../../scripts/perf/report.py), summed over all three windows.

| Run in order | Presented FPS by window | Misses | Interval | Work | Delivery work | Worst loop gap |
|---|---|---:|---:|---:|---:|---:|
| Fix 4 | 60.00 / 60.00 / 60.00 | 2 | 17.48 | 6.82 | 9.59 | 20.7 |
| Base 4 | 60.00 / 60.00 / 60.00 | 0 | 17.48 | 7.63 | 10.47 | 22.2 |
| Base 20 | 59.97 / 60.00 / 60.00 | 3 | 17.50 | 9.89 | 12.16 | 21.7 |
| Fix 20 | 60.00 / 60.00 / 60.00 | 2 | 17.54 | 7.37 | 9.68 | 23.3 |

At twenty lines, 31 of 256 delivery frames took more than 11 ms in the
control, down to 4 of 257 with the fix. The slowest frame in the fixed
build took 12.11 ms. The control also came within one frame of 5,400 at
twenty lines. The clear improvement is in rendering time. Desktop activity
had a larger effect on presented FPS across these runs.

Each fixed run reported 5,400 distinct presentation times. Both estimated
misses in each run surround one backward timestamp (frame 1829 at four,
312 at twenty). The four-line timestamp even precedes the frame's own
after-paint. Sorting the times removes both gaps, but cannot verify the
presentation order.

### Wayland verification

Three additional runs of the fixed build collected compositor feedback directly.
The settings and workload stayed the same. Run the probe with
`GSK_RENDERER=default WAYLAND_DEBUG=client` and retain the
`wp_presentation_feedback` presented and discarded events on stderr.
The [session files](session7/) pair each `wayland-*` log with its filtered
`.feedback.gz` trace. Each presentation time in microseconds is
`(seconds_hi * 2^32 + seconds_lo) * 10^6 + nanoseconds / 1000`. Count events
in three consecutive half-open 30 s windows starting 5 s after the first
`F` update. Check successive gaps in arrival order against 1.5 refresh
periods and check for discarded events.

This uses the display's presentation clock for the window boundaries.
The usual report assigns frames by GTK update time. The same frame near a
boundary can therefore fall in adjacent windows in the two reports.

| Lines | Wayland FPS by window | Missed refreshes | Presented interval p95 | Worst tick p95 | Worst work p95 | Worst loop gap |
|---|---|---:|---:|---:|---:|---:|
| 20 | 60.00 / 60.00 / 60.00 | 0 | 16.674 | 17.54 | 6.84 | 22.0 |
| 4 | 59.97 / 60.00 / 60.00 | 1 | 16.668 | 17.51 | 7.01 | 22.7 |
| 4 repeat | 60.00 / 60.00 / 60.00 | 0 | 16.675 | 17.52 | 6.82 | 21.4 |

In the first four-line check, Wayland discarded one frame between two
presentations 33.327 ms apart. GTK reported a timestamp for frame 347 in
that gap. We repeated the same check once. The repeat and the twenty-line
run each had 5,400 compositor presentations, zero discards and a longest
gap of 16.681 ms. No GTK timestamp ran backward in these three checks.

**RT-05 verified on the quiet desktop.** Both workloads sustained 60 FPS
for three 30 s windows on the 60 Hz panel with the second display connected.
The matched control was already close to this rate, so the cache's measured
benefit is the extra time available per frame. This clears the live pacing
release gate for the tested workload. The initial runs demonstrate that a
busy desktop can still miss refreshes. These measurements do not isolate
the effect of Firefox, reproduce every historical workspace configuration
or guarantee performance with an open tooltip.
