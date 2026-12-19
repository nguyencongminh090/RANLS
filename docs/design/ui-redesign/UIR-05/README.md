# UIR-05 workspace review

Linux Release build under Xvfb, GTK Cairo at 1×. A temporary entry point linked against the application objects opened MainWindow with the bundled resources. It replayed H8 I9 I7 G9 H9 J8, undid three moves and played G7 H6. The live frames use pbrain-rapfi with two threads, 64 MiB hash, four lines, depth limit 100 and unlimited time. Search results vary between captures.

| Window | Light Off | Light live | Dark Off | Dark live |
|---|---|---|---|---|
| 1600×1000 | [before](before/light-wide-off.png) · [after](after/light-wide-off.png) | [before](before/light-wide-live.png) · [after](after/light-wide-live.png) | [before](before/dark-wide-off.png) · [after](after/dark-wide-off.png) | [before](before/dark-wide-live.png) · [after](after/dark-wide-live.png) |
| 1280×800 | [before](before/light-default-off.png) · [after](after/light-default-off.png) | [before](before/light-default-live.png) · [after](after/light-default-live.png) | [before](before/dark-default-off.png) · [after](after/dark-default-off.png) | [before](before/dark-default-live.png) · [after](after/dark-default-live.png) |
| 926×560 | [before](before/light-narrow-off.png) · [after](after/light-narrow-off.png) | [before](before/light-narrow-live.png) · [after](after/light-narrow-live.png) | [before](before/dark-narrow-off.png) · [after](after/dark-narrow-off.png) | [before](before/dark-narrow-live.png) · [after](after/dark-narrow-live.png) |


## Frame timing

Native Wayland with the GTK GL renderer requested, 1280×800 window on the 1920×1080 60 Hz panel at scale 1, i7-1165G7 with Iris Xe. The probe moved board hover each tick and alternated the leading line preview every six ticks. The stress case added 96 moves and returned to H6 before starting a 20-line search. Each case used at least five seconds of warm-up and three 30-second windows.

Presented FPS counts distinct nonzero compositor timestamps read five ticks later. Missed refreshes are estimated from presentation gaps rounded to multiples of 16.67 ms. Paint time runs from the GTK tick to after-paint. A 16 ms GLib timeout sampled main-loop stalls. This measures responsiveness indirectly and excludes hardware input latency.

| Stage | GTK ticks/s | Presented FPS | p95 interval ms | p95 paint ms | Estimated misses | Longest loop gap ms |
|---|---|---|---|---|---|---|
| Before, 4 PV | 57.53 / 58.1 / 58.13 | 57.53 / 58.1 / 58.13 | 20.2 / 17.91 / 17.89 | 11.95 / 11.68 / 11.01 | 74 / 56 / 56 | 29.39 / 26.49 / 27.47 |
| After, 4 PV | 59.63 / 59.9 / 59.93 | 59.63 / 59.9 / 59.93 | 17.57 / 17.54 / 17.5 | 11.25 / 10.61 / 10.6 | 11 / 3 / 3 | 31.88 / 22.41 / 22.58 |
| Before, 20 PV | 52.93 / 54.17 / 54.27 | 52.93 / 54.17 / 54.27 | 33.37 / 33.18 / 33.23 | 17.1 / 15.83 / 15.5 | 214 / 172 / 174 | 37.39 / 38.02 / 32.58 |
| After, 20 PV | 53.43 / 55.97 / 53.33 | 53.43 / 55.97 / 53.33 | 33.3 / 32.86 / 33.43 | 16.63 / 15.09 / 15.48 | 197 / 121 / 200 | 38.18 / 31.93 / 32.81 |

Mean presented FPS increased from 57.9 to 59.8 with four live lines and from 53.8 to 54.2 under stress. Every measured tick had an active search with the requested line count. At 20 PV the p95 frame interval was still about two refresh cycles. The Visual tree now keeps geometry across analysis ticks. These measurements include board drawing, GTK composition and the live engine, so they cannot isolate the effect of the tree changes. UIR-08 retains the sustained 60 FPS target.

## Checks

- [x] The [H6 fork at narrow width](after/narrow-tree.png) shows the chosen branch in Visual. The [current line](after/table.png) identifies the fork at I7 and the alternative to G9. The graph marker, board and path stay on H6 when switching pages.
- [x] The [96-move probe](../../../fix-log/2026-12-19-uir05-tree.md) reached the selected move in both views without emitting navigation. The focused cases cover keyboard exploration and activation, switching views, guards during analysis, manual scrolling, live updates, narrow layout and translation. A first-map timing failure in Table led to a reveal after allocation.
- [x] Vietnamese with reduced motion on [Standard 5×5](after/vi5-narrow-off.png) and [Renju 22×22](after/vi22-narrow-off.png). The suites also cover forbidden moves and database collisions.
- [x] Both Linux Release commands and a second verbose run passed under Xvfb with X11 and fatal GTK criticals. All six CTest targets passed, including architecture and 318 unit and 158 real GTK cases with zero skips. The existing missing palette lexicon warning appeared in the test binary.
- [x] The [MSYS2 UCRT64 application build](https://github.com/nguyencongminh090/RANLS/actions/runs/50496434633) passed on the final Table revision.
- [ ] GTK_A11Y=none was used because the desktop accessibility bus was unavailable. Screen reader behavior and hardware input latency remain unverified. Windows test targets remain blocked by [PORT-05](../../../todo/PORT-05-windows-test-target-macro-clashes.md).

The Visual captures and timing runs precede the final Table-only adjustment. Screenshot review found the last character of the alternative move close to the column boundary. The final version expands Line, aligns the column with its heading and uses the full row width. The dedicated Table screenshot shows the adjusted layout.
