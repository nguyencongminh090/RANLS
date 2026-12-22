# UIR-08 accessibility and frame review · 2026-12-20

## Workspace comparison

Linux Release builds from UIR-07 (`2f83470`) and UIR-08, GTK 4.22.4,
Xvfb and Cairo at 1×. A temporary launcher linked the application objects
and replayed the [baseline](../../../../features/ui-redesign/baseline.md)
through GameState. It played H8 I9 I7 G9 H9 J8, undid three moves and
played G7 H6. Live frames use pbrain-rapfi at depth limit 100 with two
threads, 64 MiB hash, four lines and no time limit. Scores and overlays
vary with capture time.

| Window | Light Off | Light live | Dark Off | Dark live |
|---|---|---|---|---|
| 1600×1000 | [before](before/light-wide-off.png) · [after](after/light-wide-off.png) | [before](before/light-wide-live.png) · [after](after/light-wide-live.png) | [before](before/dark-wide-off.png) · [after](after/dark-wide-off.png) | [before](before/dark-wide-live.png) · [after](after/dark-wide-live.png) |
| 1280×800 | [before](before/light-default-off.png) · [after](after/light-default-off.png) | [before](before/light-default-live.png) · [after](after/light-default-live.png) | [before](before/dark-default-off.png) · [after](after/dark-default-off.png) | [before](before/dark-default-live.png) · [after](after/dark-default-live.png) |
| 926×560 | [before](before/light-narrow-off.png) · [after](after/light-narrow-off.png) | [before](before/light-narrow-live.png) · [after](after/light-narrow-live.png) | [before](before/dark-narrow-off.png) · [after](after/dark-narrow-off.png) | [before](before/dark-narrow-live.png) · [after](after/dark-narrow-live.png) |

All 24 captures held the requested window bounds. The new square marks
keyboard focus at H8 while the last-move marker remains on H6. The graph
and metrics stay quiet while Off. The narrow layout keeps four live rows
visible behind the Analysis tab. The desktop layouts also show the fork.
Captures precede the callback lifetime fix, which only changes teardown.

## Verification

- [x] Both `./build.sh` and `RUN_TESTS=1 ./build.sh` under X11/Xvfb with
  Wayland unset. Six CTest targets passed, including architecture, 319
  unit cases and 166 real GTK cases with no skips. The UI test harness
  warned about its missing palette lexicon. The application loaded the palette.
- [x] [Walkthrough and key map](../../../audit/2026-12-19-uir08-accessibility.md).
  Keyboard play, undo, fork, F5, graph inspection, candidate preview,
  Ctrl+K and Escape with real X11 key events and a private AT-SPI bus.
  English light and Vietnamese light and dark with reduced motion in Vietnamese.
  At 2×, inspect [H7](focus/board-2x.png) and a
  [missing evaluation](focus/graph-2x.png) without changing the selected move.
- [x] Vietnamese reduced motion, [Standard 5×5](vi5-narrow-off.png),
  Freestyle 15×15 and [Renju 22×22](vi22-narrow-off.png). Widget and logic
  coverage includes Standard overlines, Renju forbidden marks, database
  and engine tooltip collisions, translation checks, deep
  forks, tab switching, engine failure and recovery, drawer restore,
  clipboard and console behavior.
- [x] The in-process GTK file picker saved and reopened a three-move Renju
  game with a commented side branch after a switch to 19×19. The probe
  confirmed the original size, rule, move count, fork and comment. The
  legacy filter loaded a two-move 15×15 game. The portal path could not
  be driven reliably under Xvfb, so the picker ran without a session bus.
- [x] A default-bus verbose rerun lost the AT-SPI socket. Repeated with
  `GTK_A11Y=test GSK_RENDERER=cairo G_DEBUG=fatal-criticals` for stable
  direct label checks. The full suite passed at 1×. The UIR-01 and UIR-08
  subset passed 216 assertions at each of 1× and 2×, including mounted
  [focus teardown](../../../fix-log/2026-12-19-uir08-keyboard.md).
- [x] Independent rerun before merge. It found the same teardown fault
  in the focused [Visual tree](../../../fix-log/2026-12-20-uir08-tree-teardown.md)
  and metrics that [Tab could not reach](../../../fix-log/2026-12-20-uir08-readouts.md).
  Both are fixed with regressions. All six CTest targets passed again.
  The captures and frame measurements on this page precede those fixes.
- [x] [MSYS2 UCRT64](https://github.com/nguyencongminh090/RANLS/actions/runs/50567646314) built the application and ran `--version`.
- [ ] Human screen-reader speech, hardware input latency, desktop
  portal and Windows UI testing. [PORT-05](../../../todo/PORT-05-windows-test-target-macro-clashes.md)
  tracks Windows test builds.

## Contrast

| GTK theme | Minimum tested role against panel | Focus against panel |
|---|---|---|
| Light | 5.84:1 | 8.34:1 |
| Dark | 5.58:1 | 5.61:1 |

The [theme test](../../../../tests/test_uir01_theme.cpp) uses resolved GTK
colors. Tested text, graph lines and focus clear 4.5:1 for ordinary text
and 3:1 for large text and graphics. The board cursor uses black and
white outlines with 21:1 contrast between strokes. These results cover
the tested foreground/background pairs. They do not establish AA for
every composite board overlay, translucent state or third-party theme.

Reviewed the Settings label-to-widget mnemonic bindings and New Game
spin-button binding in source. The new accessible labels introduce no
mnemonic markers. The board's keyboard tooltip uses the inspected cell
and the existing tooltip and candidate rank providers.
[UX-11](../../../todo/UX-11-live-board-tooltip.md) still covers live
pointer tooltip freshness. A stationary keyboard cursor keeps its last
announced reading until a new inspection or position change.

## Live frame timing

The physical test used native Wayland, GTK GL requested, a 1920×1080
60 Hz panel at scale 1 and a 1280×800 window on an i7-1165G7 with
Iris Xe. The launcher used the same fork and Rapfi settings as the
captures, updated board hover every tick and alternated the leading PV
preview every six ticks. The stress run added a 96-move branch, returned
to the fork and requested 20 lines. Reported samples follow a five-second
warm-up and cover three consecutive 30-second windows per case.

Presented FPS counts distinct nonzero compositor presentation timestamps
read five ticks later. Estimated misses sum gaps rounded to multiples of
16.67 ms, less one refresh per gap. Intervals are tick-to-tick, paint
runs from the tick to GTK after-paint, and a 16 ms GLib timer probes
main-loop stalls. A gap is a proxy for delayed input handling.

### Current workspace

The board widget measured 640×726. All sampled ticks reported an active
search and the requested line count. Each GTK tick corresponded to a
distinct presentation timestamp in the reported windows.

| Build | PV | Presented FPS | p95 interval (ms) | p95 paint (ms) | Missed refreshes | Longest loop gap (ms) |
|---|---|---|---|---|---|---|
| UIR-08 | 4 | 50.63 / 48.37 / 51.23 | 33.52 / 33.58 / 33.46 | 13.59 / 12.12 / 11.75 | 280 / 348 / 260 | 77.19 / 29.99 / 22.23 |
| UIR-08 | 20 | 46.53 / 44.70 / 47.47 | 33.80 / 33.65 / 33.54 | 17.87 / 17.67 / 16.45 | 404 / 457 / 378 | 41.45 / 57.48 / 39.53 |

**The 60 FPS target failed in both cases.** Four lines averaged 50.08 FPS.
Only 18 of 4,507 measured paints took over 16.67 ms, yet presentation
feedback indicates 888 missed refreshes. Five loop gaps exceeded 33 ms.
The largest, 77.19 ms at 16.9 s, followed consecutive paints of 58.43 and
68.22 ms. At twenty lines the mean fell to 46.23 FPS. Of 4,161 paints,
319 went over budget and the run had 1,239 estimated missed refreshes.
There were 47 loop gaps over 33 ms. A 57.38 ms paint preceded the worst
gap of 57.48 ms at 41.05 s.

Expensive paints coincide with the largest delays. Their count alone
cannot explain the missing frames. A GTK tick-to-paint measurement
excludes time waiting for scheduling and final composition. The
[earlier UIR-07 runs](../UIR-07/README.md#frame-timing) averaged 60.0
and 59.54 FPS. Those runs took place separately, so the difference
cannot be attributed to the keyboard changes from these figures alone.

### Isolating UI work

A separate instrumented UIR-08 process ran the twenty-line stress case
for 22.5 seconds using live Rapfi, X11/Xvfb, GTK Cairo and the GTK test
accessibility backend. Temporary scope timers recorded elapsed time per
call including startup, construction of the deep branch and undo back
to the fork. PV updates can invoke row refreshes, so totals overlap.

| Operation | Calls | Median (µs) | p95 (µs) | Maximum (µs) | Total (ms) |
|---|---|---|---|---|---|
| Board draw | 1,291 | 1,013 | 1,685 | 4,869 | 1,440.73 |
| Candidate list update | 380 | 1 | 1,198 | 4,587 | 109.67 |
| Candidate row refresh | 571 | 138 | 347 | 1,011 | 93.55 |
| Visual tree update | 204 | 459 | 690 | 961 | 77.86 |
| Pending log flush | 427 | 51 | 222 | 1,140 | 30.21 |

Board drawing accounted for the most time among these methods. Every
tree update finished within 0.7 s of the first board draw, during setup.
None of these individual calls exceeded 5 ms here. The profile excludes
Wayland presentation and cannot identify the cause of a physical-display
stall. These results give no basis to change RT-01 cadence, synchronous
final flush or engine behavior.

### Matched workspace checks

A native control run lost presentation feedback when its window was
minimized. Excluded the partial run and a run overlapping compilation.
The historical UIR-02 and UIR-03 comparison and the same-session UIR-07
control therefore remain open on a physical display.

To isolate rendering work, the same launcher ran separately with X11,
Xvfb, Cairo and the test accessibility backend. The historical builds
used a fixed 480 px split after startup. With the 38 px coordinate
margin on both sides, wood spanned 404 px in both. The current pair
used the default split and 559 px wood. Compare within each pair.
Every sample was analyzing with the intended line count. Each row
covers one complete 30 s window after 5 s of warm-up. The timing columns
measure elapsed work from tick to after-paint and the longest loop gap.
Xvfb reports no presentation timestamps.

| Build | PV | Board widget | Ticks | Median paint (ms) | p95 paint (ms) | Max paint (ms) | Max gap (ms) |
|---|---|---|---|---|---|---|---|
| UIR-02 | 4 | 480×539 | 1800 | 5.58 | 8.98 | 18.33 | 27.66 |
| UIR-02 | 20 | 480×539 | 1799 | 7.66 | 12.59 | 16.77 | 26.62 |
| UIR-03 | 4 | 480×717 | 1785 | 9.78 | 16.30 | 36.18 | 38.40 |
| UIR-03 | 20 | 480×717 | 1800 | 8.38 | 13.66 | 19.58 | 28.38 |
| UIR-07 | 4 | 635×717 | 1799 | 7.95 | 12.59 | 23.25 | 30.70 |
| UIR-07 | 20 | 635×717 | 1787 | 10.99 | 17.27 | 24.25 | 32.79 |
| UIR-08 | 4 | 635×717 | 1799 | 8.13 | 13.21 | 29.45 | 35.37 |
| UIR-08 | 20 | 635×717 | 1683 | 12.09 | 22.76 | 60.97 | 61.96 |
| UIR-08 repeat | 20 | 635×717 | 1741 | 11.98 | 19.61 | 28.88 | 36.36 |
| UIR-07 repeat | 20 | 635×717 | 1780 | 11.36 | 17.93 | 25.85 | 35.09 |

The UIR-02 stress run that ended at 34.05 seconds was discarded and
repeated. UIR-03 at the same board width cost 1.07 ms more at p95 under
stress. The larger historical physical difference of 57.3 versus 48.1 FPS
remains unexplained. None of these runs reproduced the 188 ms gap.

On the current workspace the four-line p95 rose 0.62 ms. The first
twenty-line comparison showed a 5.49 ms p95 increase. In the slowest
five-second segment (10–15 s) UIR-08 reached 31.94 ms p95 and fell to
17.19 ms in the final segment. Reversing the run order reduced the
increase to 1.68 ms. Both stress pairs favored UIR-07.

### Testing the two recurring changes

Two temporary UIR-08 launchers alternated the new board focus outline
and candidate rank update independently. The control skipped the outline
and used UIR-07's unconditional rank label assignment. Both launchers kept
keyboard focus on the board, used the same Xvfb stress setup and retained
the other accessibility changes. The second launcher inverted both
switches in every period. After five seconds of warm-up, each combination
ran in four 4 s periods per launcher, once per position within each
group of four periods. Timers around each changed block also measured
its direct cost, excluding any work GTK deferred until later in a frame.

| Outline | New rank update | Ticks | Combined median paint (ms) | p95 first / second (ms) |
|---|---|---|---|---|
| Off | Off | 1,920 | 10.09 | 13.15 / 13.18 |
| On | Off | 1,917 | 10.37 | 15.35 / 15.49 |
| Off | On | 1,911 | 10.48 | 16.78 / 14.95 |
| On | On | 1,916 | 10.38 | 16.59 / 14.45 |

With both changes enabled, the outline took 3 µs at p95. Across ticks
with measured rank work, the p95 cost for that work was 7 µs versus
8 µs with both changes disabled. Whole-frame p95 increased in both
runs, although the second run with both features enabled beat either
single feature. This is a regression risk. Direct timings do not
explain the difference, and this experiment cannot separate deferred
GTK work, live search variation and scheduling. No speculative rendering
optimization was applied.

**Release remains gated.** [RT-05](../../../todo/RT-05-live-frame-pacing.md)
tracks the observed slowdown, matched physical controls, long stalls
and sustained 60 FPS. The accessibility walkthrough and the frame
investigation are complete within the recorded limits.
