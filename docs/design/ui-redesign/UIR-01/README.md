# UIR-01 review · 2026-12-13

Linux Release, GTK 4.22.4, gtkmm 4.20.0, X11 under Xvfb, Cairo renderer. Compared 082898c with b0ed879 using [the Phase 0 position and engine settings](../../../../features/ui-redesign/baseline.md). Search values vary between captures.

| Window | Light Off | Light live | Dark Off | Dark live |
|---|---|---|---|---|
| 1600×1000 | [before](before/light-wide-off.png) · [after](after/light-wide-off.png) | [before](before/light-wide-live.png) · [after](after/light-wide-live.png) | [before](before/dark-wide-off.png) · [after](after/dark-wide-off.png) | [before](before/dark-wide-live.png) · [after](after/dark-wide-live.png) |
| 1280×800 | [before](before/light-default-off.png) · [after](after/light-default-off.png) | [before](before/light-default-live.png) · [after](after/light-default-live.png) | [before](before/dark-default-off.png) · [after](after/dark-default-off.png) | [before](before/dark-default-live.png) · [after](after/dark-default-live.png) |
| 926×560 | [before](before/light-narrow-off.png) · [after](after/light-narrow-off.png) | [before](before/light-narrow-live.png) · [after](after/light-narrow-live.png) | [before](before/dark-narrow-off.png) · [after](after/dark-narrow-off.png) | [before](before/dark-narrow-live.png) · [after](after/dark-narrow-live.png) |

The original narrow Off windows settled at 927 px. Both final narrow windows were 926 px wide in each theme. Four PV rows are visible at default size and two complete rows at narrow size after reducing vertical padding. The old narrow header warning did not recur in the final captures. Its root cause remains open. Additional Vietnamese checks on [5×5 Standard](after/vi-5.png) and [22×22 Renju](after/vi-22.png) used the preceding header revision with identical non-PV styling.

## Verification

Rebuilt the worktree and reran all five CTest targets on X11. All 310 unit and 144 real-widget cases passed without skips. Six focused UIR-01 and UI-23 tests passed again at scale 2. The remaining 138 cases were filtered in that second invocation. No gameplay or parser changes.

## Frame timing

A temporary harness linked the Release application objects with a test entry point. It opened MainWindow, replayed the branched game, started Rapfi, advanced the hover cell on each GTK frame and alternated PV preview and dismissal every six ticks. It requested another search on idle. After a five-second warm-up it recorded three consecutive 30-second windows per build. Stress used MultiPV 20 with a 96-move branch created before returning to the test position.

The table measures GTK callbacks per second and the 95th percentile from tick to after-paint in milliseconds on Xvfb with Cairo. CPU load varied during parallel builds. The measurements are diagnostic and cannot establish a regression or certify physical presentation. GDK returned no presentation timestamps. An exploratory XWayland run on the 60 Hz panel ended early and also returned no presentation timestamps.

| Build and load | GTK ticks/s, three windows | p95 tick to after-paint (ms) | Intervals above 25 ms |
|---|---|---|---|
| Baseline, 4 PV serial, no project builds | 59.57 / 59.30 / 59.03 | 17.44 / 17.70 / 17.75 | 4 / 8 / 18 |
| UIR-01, 4 PV serial, no project builds | 59.30 / 56.67 / 37.40 | 17.78 / 19.68 / 47.20 | 5 / 23 / 454 |
| Baseline, concurrent comparison | 48.90 / 47.43 / 23.30 | 23.08 / 27.71 / 72.63 | 99 / 133 / 542 |
| UIR-01, concurrent comparison | 48.40 / 46.40 / 23.07 | 23.51 / 29.68 / 73.75 | 126 / 152 / 488 |
| Baseline, 4 PV under mixed load | 55.57 / 57.80 / 53.03 | 22.37 / 19.53 / 25.43 | 58 / 24 / 96 |
| UIR-01, 4 PV under mixed load | 50.37 / 57.47 / 48.43 | 22.56 / 20.44 / 28.52 | 63 / 12 / 159 |
| UIR-01, 20 PV and deep branch under mixed load | 40.57 / 46.10 / 58.60 | 28.72 / 25.60 / 19.70 | 501 / 184 / 7 |

The last serial window fell to 37.40 ticks/s on the new build. A follow-up ran both builds at once on separate virtual displays to expose them to the same host load. Both dropped to about 23 ticks/s in the last window. That heavier experiment cannot isolate the cause of the serial drop. The serial results and the paired results both warrant further investigation under controlled load.

The 60 FPS requirement is still open. Confirm with compositor presentation timing on a physical 60 Hz display before accepting performance. Callback counts include scheduling and rendering. A 25 ms threshold flags long tick intervals and cannot count missed physical refreshes.

## Windows compatibility

The [native build attempt](https://github.com/nguyencongminh090/RANLS/actions/runs/49088642065) did not start. The temporary verification branch was removed from GitHub. No CI configuration was added to the feature.

A local cross-build used a temporary MinGW-w64 POSIX GCC toolchain, MSYS2 UCRT64 gtkmm 4.24.0 headers and import libraries, CMake with CMAKE_SYSTEM_NAME=Windows and the app target only. Strict C++20 lacked M_PI in board_renderer.cpp. The same compiler flags reproduced this on 082898c. MinGW math.h line 39 checks feature macros. With -D_USE_MATH_DEFINES in the temporary build the app linked as a PE32+ x86-64 Windows GUI executable. This mixed toolchain check covers compilation and linking only. No Windows executable was distributed. See [PORT-04](../../../todo/PORT-04-strict-mingw-math.md) for the separate investigation.

## Follow-up verification on b7b7484

The Release build and all five X11/Xvfb targets passed again with 310 unit and 144 widget cases executed. The 2× subset passed 6/6 with 140 assertions. An earlier sandbox run reported no display and crashed in ANLZ-01. The successful rerun checked X11 connectivity with `xdpyinfo` before starting GTK.

- [x] At 1280×800 with Vietnamese selected, Ctrl+K opened the palette in [Light](after/vi-light-palette.png) and [Dark](after/vi-dark-palette.png). Escape dismissed it and Tab moved focus. GTK reported `gtk-enable-animations: FALSE` in the isolated Xvfb session. The black rectangle around the popover was visible under Xvfb without a compositor. Its appearance on a composited desktop remains unchecked.
- [x] UX-08 tests covered a database mark above the crosshair and multiple marks in one cell's tooltip.
- [ ] Full keyboard walkthrough, overlay motion during live search and visual verification of overlapping database and analysis marks remain open.

### Physical display trial

Native Wayland supplied compositor timestamps on the 1920×1080, 60.002 Hz display at 1×. The fullscreen probe requested the GTK GL renderer on an i7-1165G7 with Iris Xe. Rapfi used two threads and a 64 MiB hash. The workload was the same hover and preview sequence described above. The three processes exited after 40.93 s (baseline), 7.86 s (UIR-01) and 9.52 s (UIR-01 stress). Only the first baseline window completed after warm-up.

| Baseline, seconds 5–35 | Measurement |
|---|---|
| GTK callbacks | 1,274 (42.47/s) |
| Distinct presentation timestamps | 1,250 (41.67/s confirmed) |
| Estimated missed refreshes | At least 526 |
| p95 frame-clock interval | 33.38 ms |
| p95 callback to after-paint | 22.88 ms |
| Longest gap between known presentations | 166.67 ms |
| Analysis active | 98% of callbacks, four PV lines |

The probe read timing data five frames behind the current tick. Of 1,274 samples, 22 lacked timestamps and two repeated one. The first and last timestamps spanned approximately 1,798 refresh intervals. Even crediting all callbacks with separate presentations leaves about 526 missed refreshes. The gap includes missing feedback and does not measure input latency.

The baseline missed the budget in this trial. Neither UIR-01 run completed a 30-second window, so the data cannot establish a theme regression. Repeat all three workloads with uninterrupted display access and measure input latency separately. Reject truncated windows before computing rates.
