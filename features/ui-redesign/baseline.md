# YixinBoard before redesign

2026-12-13 · main `91538a2` · 0.12.0 Release · Linux GTK 4.22.4 / gtkmm 4.20.0. Expert walkthrough following [the usability note](../../docs/knowledge/ux-research-usability.md). No participants or task completion statistics.

## Reproduce the captures

Run `GDK_BACKEND=x11 RUN_TESTS=1 xvfb-run -a -s "-screen 0 1920x1200x24" ./build.sh` and use an equivalent display for the app. Here the sandbox display was inaccessible, so the completed build and run used a separate Xvfb on :99 with Xauthority. Copy the binary and Rapfi with its adjacent config and weights to a temporary location. Use a fresh rapfi-gui.settings beside the copied GUI, English, Freestyle 15, coordinates and numbers on, two threads, 64 MB hash, MultiPV 4, detail 3, depth limit 100, unlimited time, both automatic modes off. Repeat with Light and Dark.

Use X11 window sizes in order wide → narrow → default. With logs open, play H8 I9 I7 G9 H9 J8, Ctrl+Z three times, then G7 H6. Click Analyze. Capture default, narrow, wide while THINKING. This is real pbrain-rapfi output. Values change between frames. Only H6 was analyzed, hence a single graph point. Screenshots are X window bounds, including client decoration.

| Requested | Light | Dark | Approximate wood width¹ |
|---|---|---|---|
| 1600×1000 | [Off][lo1] · [Live][ll1] | [Off][do1] · [Live][dl1] | 607 px |
| 1280×800 | [Off][lo2] · [Live][ll2] | [Off][do2] · [Live][dl2] | 462 px |
| 926×560 | [Off][lo3] · [Live][ll3] | [Off][do3] · [Live][dl3] | 288 / 287 px |

¹ Span of interior wood-colored pixels, excluding border and shadow, accurate to a few pixels. Both narrow Off windows settled at **927×560**, both live windows at **926×560**.

## Current widget tree

Derived from application.cpp, main_window.{h,cpp} and the constructors in src/ui. Intermediate wrappers omitted.

```text
RapfiApplication → MainWindow (1280×800)
  HeaderBar → menu, linked file buttons, rule chip, Analyze / Stop, navigation
  rootBox → vertical Paned (initial divider 580)
    horizontal Paned (initial divider 640)
      BoardView (DrawingArea → BoardRenderer)
      AnalysisPanel (Box)
        EngineStatusView (controls + FlowBox stats), crash Revealer
        vertical Paned
          WinGraphView (DrawingArea), PVView (ScrolledWindow → ListBox)
          Notebook → TreeNodeView (scrolled DrawingArea) / TreeExplorer (ColumnView)
    BottomPanel (Notebook)
      Move Log → scrolled TextView
      Engine Log → painted gutter, scrolled TextView, Entry overlay and completion popover
  CommandPalette → Popover / SearchEntry / ListBox
  Transients → Settings notebook, About, board size, confirmations and file choosers
```

## What gets in the way

- **Space and orientation, observed.** At default the one-line Move Log occupies about 208 px of full-width space. At narrow width two candidates fit in the light live frame. The current node is below the visible area. The fork has no move labels and the selected ring resembles its ancestors. The whole game fits poorly even at five selected moves.
- **Control feedback, observed.** The primary Analyze button stays blue while THINKING. Two play/stop pairs have different effects. OFF and THINKING share a dot. Empty metrics show dashes. The live board has many crossed markers and small mate tags without row ranks. In the dark default frame two rows start at J8. A one-to-one root-to-rank mapping would lose information.
- **Source review.** The View menu has one switch for both logs, with no corresponding panel palette items. Session fractions skip hidden panes. PV labels ellipsize. Board, graph and visual tree use pointer controllers, with no equivalent local key navigation evident. Cairo colors include fixed RGB values. The graph already reads theme foreground for some elements. No claim of a measured contrast failure.
- **State review.** EngineController has six states, including Stopping. Failed spawn emits an Error and returns Starting → NotStarted. The strip sees Off and the error goes to the log. Unexpected death has a separate crash banner. See [UX-10](../../docs/design/UX-10-analysis-workspace-spec.md) for prior failure walkthroughs. These were not induced here.

## Verification and separate investigations

The completed Release run passed **5/5 CTest targets**, including 310 unit and 142 real-widget cases, zero skipped. The other checks cover version, bundled CSS and arch01-model-no-engine-includes. Existing examples include ENG-01 lifecycle, ANLZ coordinator and search intent, RT-01 coalescing, PROTO-09 overlay, UI-07 PV reset and row reuse, UI-08 quiet panes, UI-23 sizing and fonts, UI-24 gutter, UX-06 series, UX-07/08 marks and hover, RDB-02/03, PAL-02/03, CONS-01/02, UX-09 and live I18N. These do not establish end-to-end accessibility, visual fidelity or frame pacing.

- GTK logged “Trying to measure gtkmm__GtkHeaderBar … for width of 916, but it needs at least 917” repeatedly at the narrow request across both themes, Off and live. No equivalent warning at the larger sizes. The measured widget is the header assembled in main_window.cpp, distinct from the [prior paned case](../../docs/fix-log/2026-11-11-ui-23-paned-measure-warning.md). The exact cause and first affected commit are unknown. Isolate header minimum and decoration allocation at 925–928 with fixed height and fonts before any fix.
- An initial xdotool F5 after the move sequence left Off in both themes. Repeating with a header click produced live output. Ctrl+Z worked. The configured key handler and button both route to onStartAnalysis. Verify delivered keyval, modifiers, focus and action invocation separately before attributing this to GTK, automation or application code.
- Build warnings included three unused helpers in gomocup_protocol.cpp. Test logs included palette lexicon resource and IBus warnings. Xvfb reported unavailable DRI3 acceleration and session portal warnings. No fix attempted. Any confirmed defect needs its own reproduction, regression test, fix and fix-log under the repository workflow.
- No MSYS2 build, physical-display FPS measurement, native Wayland, screen-reader, full keyboard, reduced-motion, Vietnamese or extreme-size walkthrough in this baseline. These remain implementation checks.

[lo1]: ../../docs/design/ui-redesign/before/light-wide-off.png
[lo2]: ../../docs/design/ui-redesign/before/light-default-off.png
[lo3]: ../../docs/design/ui-redesign/before/light-narrow-off.png
[ll1]: ../../docs/design/ui-redesign/before/light-wide-live.png
[ll2]: ../../docs/design/ui-redesign/before/light-default-live.png
[ll3]: ../../docs/design/ui-redesign/before/light-narrow-live.png
[do1]: ../../docs/design/ui-redesign/before/dark-wide-off.png
[do2]: ../../docs/design/ui-redesign/before/dark-default-off.png
[do3]: ../../docs/design/ui-redesign/before/dark-narrow-off.png
[dl1]: ../../docs/design/ui-redesign/before/dark-wide-live.png
[dl2]: ../../docs/design/ui-redesign/before/dark-default-live.png
[dl3]: ../../docs/design/ui-redesign/before/dark-narrow-live.png
