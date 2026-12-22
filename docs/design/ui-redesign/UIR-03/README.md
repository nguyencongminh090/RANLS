# UIR-03 workspace review · 2026-12-18

Compared Linux Release builds of `199a292` and UIR-03. A temporary
entry point linked the application objects, loaded the bundled styles and
catalogues, opened MainWindow and replayed the [baseline](../../../../features/ui-redesign/baseline.md)
through GameState. Rapfi ran with two threads, 64 MiB hash, depth 100
and no time limit. All search results came from the live engine.

## X11 layout

Xvfb with Cairo at 1×, 1920×1200, GTK animations enabled. The position
after the fork is H8 I9 I7 G7 H6. Search values and tags vary across runs.

| Window | Light Off | Light live | Dark Off | Dark live |
|---|---|---|---|---|
| 1600×1000 | [before](before/light-wide-off.png) · [after](after/light-wide-off.png) | [before](before/light-wide-live.png) · [after](after/light-wide-live.png) | [before](before/dark-wide-off.png) · [after](after/dark-wide-off.png) | [before](before/dark-wide-live.png) · [after](after/dark-wide-live.png) |
| 1280×800 | [before](before/light-default-off.png) · [after](after/light-default-off.png) | [before](before/light-default-live.png) · [after](after/light-default-live.png) | [before](before/dark-default-off.png) · [after](after/dark-default-off.png) | [before](before/dark-default-live.png) · [after](after/dark-default-live.png) |
| 926×560 | [before](before/light-narrow-off.png) · [after](after/light-narrow-off.png) | [before](before/light-narrow-live.png) · [after](after/light-narrow-live.png) | [before](before/dark-narrow-off.png) · [after](after/dark-narrow-off.png) | [before](before/dark-narrow-live.png) · [after](after/dark-narrow-live.png) |


| Window | Approximate live board width before | After | Change |
|---|---|---|---|
| 1600×1000 | 607 px | 748 px | +141 px |
| 1280×800 | 461 px | 557 px | +96 px |
| 926×560 | 288 px | 361 px | +73 px |

Measured the horizontal span of interior wood pixels in light mode,
excluding the shadow and border. Allow a few pixels of uncertainty.
The narrow live capture shows four candidate lines and the current move.
The default and wide frames show the variation tree at the same time.
All requested window sizes held in both themes.

## Coverage

- [x] Grouped actions, named overflow, localized Stop analysis and configured
  accelerators. The caption follows turn, rule and move, and identifies
  automatic modes when enabled.
- [x] Two resize cycles with the real window in Vietnamese, keyboard focus
  from Move Log to Engine Log and back to the opener on fold, menu actions,
  palette handlers, combined toggle, split retention, invalid values and
  reopening at 926×560 with analysis hidden and Engine Log selected.
- [x] Real application with [short drawer](after/short.png), [full-width
  drawer and rail](after/rail.png), [temporary collapse at 540×560](after/size540.png)
  and [dismissible overlay](after/toggle.png). Forcing the English window to
  460×560 produced a GTK header measurement warning and settled at the
  minimum 491×560. The primary controls remained reachable.
- [x] Vietnamese with Reduce motion at startup. [Standard 5×5](after/vi5-board.png)
  and [Renju 22×22](after/vi22-board.png). Ctrl+K opened the palette on
  [5×5](after/vi5-palette.png) and [22×22](after/vi22-palette.png).
  Existing UX-08 tests exercised forbidden points and overlapping engine
  and database information.
- [x] Both Linux Release build commands under Xvfb and GDK_BACKEND=x11.
  All six CTest targets passed, including architecture, 314 unit cases
  and 152 real-widget cases with no skips. The focused workspace tests
  passed 96 assertions. The test binary reported its usual missing
  palette lexicon resource. The application palette worked normally.
- [x] The [MSYS2 UCRT64 application build](https://github.com/nguyencongminh090/RANLS/actions/runs/50492033662)
  passed in 2m37s.
- [ ] Windows GUI execution and tests. Test targets were excluded due to [PORT-05](../../../todo/PORT-05-windows-test-target-macro-clashes.md).
- [ ] Screen reader review, complete keyboard walkthrough and sustained
  frame budget remain with UIR-08. UIR-04 through UIR-06 cover analysis
  content, tree rendering and log counts. ENG-04 tracks a pre-existing
  second-close issue with the engine off. The first mapped close request
  saves the layout.

## Frame timing

Native Wayland, GTK GL renderer requested, 1920×1080 panel at 60 Hz,
scale 1, i7-1165G7 with Iris Xe. The probe changed the board hover cell
on every tick and toggled the leading PV preview every six ticks.
It restarted analysis on idle. Stress added a 96-move branch, returned
to the fork and requested 20 lines. Each run used five seconds of
warm-up and up to three complete 30-second windows.

| Run | GTK ticks/s | Confirmed FPS | p95 frame interval (ms) | p95 tick to after-paint (ms) | Estimated missed refreshes | Longest main loop probe gap (ms) |
|---|---|---|---|---|---|---|
| Before, 4 PV | 56.1 / 58.33 / 59.53 | 56.1 / 58.33 / 59.53 | 33.2 / 16.93 / 16.77 | 10.78 / 9.72 / 9.04 | 119 / 50 / 14 | 34.7 / ≤33 / ≤33 |
| After, 4 PV | 56.77 / 54.97 / 55.9 | 56.77 / 54.97 / 55.9 | 32.77 / 33.3 / 33.27 | 11.55 / 11.38 / 11.14 | 97 / 151 / 123 | 187.89 / ≤33 / ≤33 |
| Before, 20 PV + deep branch | 56.67 / 57.97 | 56.67 / 57.97 | 33.25 / 16.92 | 12.64 / 11.93 | 102 / 60 | ≤33 / ≤33 |
| After, 20 PV + deep branch | 49.17 / 47.0 / 50.7 | 49.17 / 47.0 / 50.7 | 33.38 / 33.38 / 33.34 | 17.06 / 16.71 / 14.84 | 325 / 389 / 278 | 38.95 / 34.86 / ≤33 |

Confirmed FPS counts distinct nonzero compositor presentation timestamps
read five frames behind the current tick. Refresh gaps are rounded to
multiples of 16.67 ms. Missing feedback can inflate that estimate. A
16 ms GLib timeout recorded gaps above 33 ms as an indication of main
loop stalls. This does not measure hardware input-to-display latency.

A preliminary baseline overlapped compilation near the end. The first
after run overlapped Xvfb tests. These runs were excluded and repeated.

The four-line mean fell from 58.0 to 55.9 confirmed FPS. The larger board
has about 46% more wood area at 1280×800 and is redrawn on every hover
sample. The after run began with folded logs and saved Move Log open.
It included a 188 ms main-loop gap in the first window. The other two
windows also fell below 60 FPS.

The deep branch and 20 lines increased after-paint time in both builds.
The first two stress windows averaged 57.3 FPS before and 48.1 after.
Every sampled tick in the reported windows was analyzing with the requested
line count. The baseline stress process exited after 75 seconds. A separate
attempt to isolate board area with a 42.5% board split closed after 5.1
seconds. Neither partial window enters the comparison. The native windows
can receive desktop input, so these figures cannot isolate the effect of
board size, list updates or incidental interaction. UIR-08 should repeat
with controlled input and matched board area, profile the Cairo board
and PV binding separately and investigate input stalls before release.

### Board drawing follow-up · 2026-12-19

A separate CPU probe varied the size passed to the unchanged Release
BoardRenderer. It used a Cairo ARGB32 image surface, the five stones at
the fork, a moving hover cell and fixed 50% test labels. Each size had
50 warm-up draws and 300 measured draws, repeated in reverse order.

| Test labels | Median CPU ms at 461 px | Median CPU ms at 557 px |
|---|---|---|
| 4 | 1.07 / 1.08 | 1.43 / 1.45 |
| 20 | 2.31 / 2.48 | 3.02 / 3.01 |

Larger wood adds about 0.4–0.7 ms per draw in isolation. This accounts
for only part of the stress difference in the live measurements above.
The probe excludes GTK composition, list binding, log delivery and engine
load. UIR-08 still needs to measure those paths and the long input stall.

### Final verification · 2026-12-19

Review exposed two GTK redraw errors during mapped window destruction.
The [teardown regression](../../../fix-log/2026-12-19-uir03-teardown.md)
failed before the correction. Both the default Xvfb renderer and Cairo
passed the complete suite with fatal GTK criticals enabled afterward.
The screenshot and live frame samples above predate the teardown change,
which only runs when destroying the window.
