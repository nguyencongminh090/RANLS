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
