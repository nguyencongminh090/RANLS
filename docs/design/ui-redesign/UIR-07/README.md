# UIR-07 workspace review

[Vietnamese dialog comparisons and regression coverage](dialogs/README.md) include the path warning, board size, discard confirmation, About and keyboard navigation in the palette.

## Workspace comparison

Linux Release build under Xvfb, GTK Cairo at 1×. A temporary entry point linked against the application objects opened MainWindow with the bundled resources. It replayed H8 I9 I7 G9 H9 J8, undid three moves and played G7 H6. The live frames use pbrain-rapfi with two threads, 64 MiB hash, four lines, depth limit 100 and unlimited time. Search results vary between captures.

| Window | Light Off | Light live | Dark Off | Dark live |
|---|---|---|---|---|
| 1600×1000 | [before](before/light-wide-off.png) · [after](after/light-wide-off.png) | [before](before/light-wide-live.png) · [after](after/light-wide-live.png) | [before](before/dark-wide-off.png) · [after](after/dark-wide-off.png) | [before](before/dark-wide-live.png) · [after](after/dark-wide-live.png) |
| 1280×800 | [before](before/light-default-off.png) · [after](after/light-default-off.png) | [before](before/light-default-live.png) · [after](after/light-default-live.png) | [before](before/dark-default-off.png) · [after](after/dark-default-off.png) | [before](before/dark-default-live.png) · [after](after/dark-default-live.png) |
| 926×560 | [before](before/light-narrow-off.png) · [after](after/light-narrow-off.png) | [before](before/light-narrow-live.png) · [after](after/light-narrow-live.png) | [before](before/dark-narrow-off.png) · [after](after/dark-narrow-off.png) | [before](before/dark-narrow-live.png) · [after](after/dark-narrow-live.png) |


All six Off images match byte for byte. The workspace captures compare UIR-06 with UIR-07 before the final palette query reset. The palette is closed throughout this matrix. The [query comparison](dialogs/after-query.png) exercises that reset separately.

## Verification

- [x] Both Linux builds passed under X11/Xvfb. All six CTest targets passed with fatal GTK criticals enabled, including the architecture check, 319 unit cases and 163 GTK cases. Neither suite skipped any cases. The widget test binary warned about the optional palette lexicon. The application binary contains the lexicon, Vietnamese catalog and CSS, verified with `gresource list`.
- [x] Narrow Vietnamese windows with reduced motion show [Standard 5×5](vi5-narrow-off.png) and [Renju 22×22](vi22-narrow-off.png). UX-08 checks the descriptions of overlapping marks.
- [x] The [MSYS2 UCRT64 application build](https://github.com/nguyencongminh090/RANLS/actions/runs/50551570813) passed with the same application sources as the PR.
- [ ] Windows tests remain blocked by [PORT-05](../../../todo/PORT-05-windows-test-target-macro-clashes.md).

## Frame timing

Native Wayland with the GTK GL renderer requested, 1280×800 window on the 1920×1080 60 Hz panel at scale 1, i7-1165G7 with Iris Xe. The probe moved board hover each tick and alternated the leading line preview every six ticks. The stress case added 96 moves and returned to H6 before starting a 20-line search. Each case used at least five seconds of warm-up and three 30-second windows.

Presented FPS counts distinct nonzero compositor timestamps read five ticks later. Missed refreshes are estimated from presentation gaps rounded to multiples of 16.67 ms. Paint time runs from the GTK tick to after-paint. A 16 ms GLib timeout sampled main-loop stalls. This measures responsiveness indirectly and excludes hardware input latency.

| Build | Lines | Presented FPS | p95 interval (ms) | p95 paint (ms) | Missed refreshes | Longest loop gap (ms) |
|---|---|---|---|---|---|---|
| UIR-06 | 4 | 60.0 / 60.0 / 60.0 | 17.63 / 17.61 / 17.69 | 10.92 / 10.82 / 10.58 | 0 / 0 / 0 | 21.97 / 23.361 / 21.893 |
| UIR-07 | 4 | 60.0 / 60.0 / 60.0 | 17.66 / 17.68 / 17.65 | 11.15 / 10.69 / 10.59 | 0 / 0 / 0 | 25.542 / 22.133 / 22.379 |
| UIR-06 | 20 | 59.4 / 59.4 / 59.73 | 18.28 / 18.16 / 18.06 | 14.83 / 15.21 / 14.77 | 23 / 22 / 14 | 29.323 / 29.242 / 27.63 |
| UIR-07 | 20 | 59.53 / 59.57 / 59.53 | 18.38 / 18.05 / 18.22 | 15.7 / 15.01 / 15.38 | 21 / 20 / 25 | 27.491 / 32.202 / 27.811 |

Both builds delivered 60 FPS at four lines. At twenty lines, UIR-06 averaged 59.51 FPS and UIR-07 averaged 59.54. Estimated misses increased from 59 to 66 over 90 seconds and peak p95 paint time increased from 15.21 to 15.70 ms. Neither build sustained 60 FPS under stress. The dialogs were closed and the changed code does not run on the analysis tick. These samples do not establish a cause for the small difference. UIR-08 covers the remaining frame budget work. A partial run interrupted by display blanking was discarded.

## GTK file picker

A temporary MainWindow probe ran under X11/Xvfb with GTK's in-process picker and an isolated home directory. It saved a three-move 15×15 Renju position with a commented side branch to a new .rdb file. After switching to a fresh 19×19 board, opening the file restored the rule, board size, main line, fork and branch comment. The Legacy game filter then loaded a two-move .yxgame file on a 15×15 board. The desktop portal and Windows pickers were not exercised.
