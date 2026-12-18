# UIR-02 motion review · 2026-12-18

Compared Linux Release builds of `cb0440d` and `c2a727c`. A temporary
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

An initial build grew to 926×576 during analysis in both themes. The
closed notice had retained a size request. The final version hides the
revealer after the fade and immediately when motion is disabled.
Both themes now match all requested dimensions during analysis. All
six Off pairs are pixel-identical. Live differences are confined to
board marks and analysis content.

- [x] Vietnamese with Reduce motion enabled at startup. [5×5 Standard](after/vi5-board.png)
  and [22×22 Renju](after/vi22-board.png). Ctrl+K opened the palette on
  [5×5](after/vi5-palette.png) and [22×22](after/vi22-palette.png). The
  black popover surround is visible under Xvfb without a compositor.
- [x] Widget tests cover mid-flight system and app changes, closing and
  reversing notices, repeated unmapping and destruction, occupied marks,
  graph samples, preference persistence and live menu translation.
- [x] Existing UX-08 tests cover overlapping engine and database information.
- [ ] The complete keyboard walkthrough and assistive technology review
  remain with UIR-08. UIR-03 through UIR-05 own the new panel, icon and
  page controls. Their timings are tested here. Current controls stay immediate.

## Builds

Both Linux Release build commands passed on X11 under Xvfb. The six
CTest targets include the architecture check, 313 unit cases and 149
real-widget cases with zero skips. Five focused motion cases passed
again at 2× with 83 assertions. The test executable warned about the
missing palette lexicon resource. The application palette opened normally.

The [Windows Release application build](https://github.com/nguyencongminh090/RANLS/actions/runs/50274430712)
ran build_msys2.sh under UCRT64 with the same source and CMake files.
The executable linked and printed 0.12.0. The temporary workflow and
branch are excluded from the feature. Windows GUI execution remains
unchecked. Windows test targets were disabled due to
[PORT-05](../../../todo/PORT-05-windows-test-target-macro-clashes.md).

## Frame timing

The physical panel reported 1920×1080 at 60.002 Hz. Native Wayland,
GTK GL renderer requested, scale 1, i7-1165G7 with Iris Xe. The probe
changed the board hover cell each tick and toggled the leading PV preview
every six ticks. It resumed analysis on idle. Stress added a 96-move branch
before returning to the fork and requesting 20 lines. Each run excludes
five seconds of warm-up and uses three consecutive 30-second windows.
No project build ran during the comparison.

| Run | GTK ticks/s | Confirmed FPS | p95 frame interval (ms) | p95 tick to after-paint (ms) | Estimated missed refreshes | Longest main loop probe gap (ms) |
|---|---|---|---|---|---|---|
| Before, 4 PV | 59.8 / 59.97 / 59.97 | 59.8 / 59.97 / 59.97 | 16.74 / 16.7 / 16.71 | 9.24 / 9.14 / 8.64 | 6 / 1 / 1 | ≤33 / ≤33 / ≤33 |
| After, 4 PV | 59.83 / 59.97 / 59.97 | 59.83 / 59.97 / 59.97 | 16.76 / 16.72 / 16.77 | 9.47 / 8.77 / 8.82 | 5 / 0 / 2 | ≤33 / ≤33 / ≤33 |
| After, 20 PV + deep branch | 58.7 / 59.53 / 57.83 | 58.7 / 59.53 / 56.4 | 16.77 / 16.75 / 16.78 | 13.17 / 11.82 / 14.29 | 38 / 14 / 108 | ≤33 / ≤33 / 36.91 |

Confirmed FPS counts distinct nonzero compositor presentation timestamps
read five frames behind the current tick. Refresh gaps are rounded to
multiples of 16.67 ms. Missing feedback can inflate that estimate. A
16 ms GLib timeout recorded gaps above 33 ms as an indication of main
loop stalls. This does not measure hardware input-to-display latency.

A preliminary baseline during compilation returned 34.97, 29.97 and
34.23 confirmed FPS. A separate stress attempt ended after 16.7 seconds.
Both are excluded from the comparison.

The four-line comparison showed similar presentation rates with no
compilation running. Every sampled tick had four lines and active analysis.
The first two stress windows kept all 20 lines and fell short of sustained
60 FPS. The third stress window included idle and restart periods. Only
980 of 1,735 ticks had 20 lines with analysis active. Treat its figures
as a mixed workload. With no completed baseline stress run, the difference
between four and 20 lines cannot be attributed to the new motion code.
Repeat sustained stress and measure input latency directly during UIR-08.
