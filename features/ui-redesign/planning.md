# YixinBoard analysis workspace

**Size L · approved 2026-12-13.** All five defaults accepted. Deliver one PR per CODE into feat/ui-redesign.

[User story](user_story.md) · [Measured baseline and 12 screenshots](baseline.md) · [Window states](diagram/window.md) · [Widget hierarchy](diagram/hierarchy.md) · [Engine states](diagram/engine.md) · [Animation catalogue](diagram/motion.md)

## Layout

Use [UX-10](../../docs/design/UX-10-analysis-workspace-spec.md) and its five linked mockups as the visual reference. The first task is comparing the leading lines while keeping the position and current branch in sight. Dimensions below are design targets in logical pixels, subject to GTK measurement.

| Mode | Allocation and initial split | Analysis, top to bottom |
|---|---|---|
| Wide, ≥1440×850 on both axes | 1600×1000 reference, board column 52% | Labelled process strip, wrapping stats, 160 px graph, expanded continuations with at least six rows of space, tree, folded log bar |
| Default, remaining sizes ≥1000×700 | 1280×800 reference, board column 50% | Same order, 120 px graph, four visible rows, remaining space for tree including selected node, folded log bar |
| Narrow, width <1000 or height <700 | 926×560 reference, board column 48% | Persistent state, compact metrics and current move, Analysis (graph + scrollable lines) or Tree (Visual / Table) via Stack, log bar always reachable |

- Keep a square board centered in the available column, with coordinates, a slim caption for turn, rule and move, and room for the existing minimum of 240 including margins. Target at least 360 px of wood at 926×560 on 15×15. If both minimum widths cannot fit, show analysis as a dismissible overlay from the rail. Preserve the underlying position. Measure translated controls before allocating. Move secondary header groups to a named overflow popover before clipping. Keep Analyze, Stop analysis and menu reachable.
- Use Gtk::Paned for user splits. Clamp restored fractions to leave usable children. Keep the graph, candidates and current variation together on desktop. The 32 px log bar opens one drawer under analysis. In short space it covers the lower section temporarily with a visible collapse button. Hidden analysis leaves a 28 px restore rail and moves the log bar across the bottom. Use translated labels and grow beyond nominal heights for text scale. Explicit choices win over responsive defaults. Never persist a temporary collapse or a hidden pane's zero width.
- Keep the View menu route and add Analysis Panel, Move Log and Engine Log to View and Ctrl+K with shared action state. Selecting the other log switches pages. Selecting the active toggle folds it. Keep the combined toggle as a compatibility action for the last log. Restore focus to the opener when folding.

## Components and boundaries

Follow [the dependency rule](../../docs/knowledge/principle-layering-dependency-rule.md) and [modern-ui decisions](../modern-ui/planning.md). Plain GTK4/gtkmm, C++20, current Linux and MSYS2 build paths. No new dependency. MainWindow wires sigc++ signals to existing actions, coordinator, controller and file service. Keep presentation choices, focus, previews, tick lifetimes and display-only state in ui/. GameState owns the position. No changes to protocol parsing, engine I/O, analysis scheduling, search intent, game formats or model dependencies.

| Surface | Proposed change and retained behavior |
|---|---|
| Application, GResource, style.css | Keep System reset and forced Light/Dark behavior. Extend bundled filled symbolic icons and preserve the CSS resource marker. One CSS role set for surfaces, dividers, accent, focus, pending, ready, warning, error and good/neutral/bad eval. Light and dark variants supply Cairo colors too. Refresh cached colors on theme changes. Use spacing 4/8/12/16/24, radii 4/8/12, flat panes and a single shadow for floating surfaces. Preserve desktop type, 0.85/1/1.15 em hierarchy, tabular figures and UI-23 monospace fallback. |
| Header, menu, status | Keep New, Open, Save, rules, size, Engine plays, Analyze mode, View, Help, Quit and first/undo/redo/last. Group icons and show configured accelerators in tooltips. F5 Analyze starts if necessary. Esc Stop analysis retains the coordinator's intervention behavior. Process controls remain distinct. Keep automatic mode indicators visible. |
| EngineStatusView, AnalysisPanel | Apply the [state and action matrix](diagram/engine.md). Label process controls per UX-10, a deliberate partial reversal of UI-21 because play and stop have two meanings. Wrap Restart and mode into overflow if needed. Preserve dismissible crash details, inline launch failure and access to Settings. Suppress dash-only metrics until data exists. Preserve FlowBox wrapping and dynamic .ptc fields. Keep UI-08 quiet panes and graph axes. |
| PVView, metrics | Reuse a Gio::ListStore with ColumnView factories keyed by PV slot. Update bound values, disconnect on unbind, preserve hover and scroll, splice only changed membership. Show rank, signed mate or eval with percentage bar, depth/selective depth, reported nodes and side-marked continuation chips. Align search NPS above the rows with Depth, Nodes, Time, Eval and Best. Compact k/M/G with exact values on focus. Narrow mode moves secondary values to row details. Full PV accessible on focus or hover, with board preview and no move commit. |
| BoardView, BoardRenderer | Keep Cairo, shared drawing/hit geometry, wood, coordinates, numbers, last move, hover crosshair, tooltip, Renju and overline cues, database labels, overlay toggles and PROTO-09 updates. Add ranks beside reported tags. If roots coincide use leading rank plus count and expose all ranks on focus. Prioritize stones and legality, then best ring and tags. At small cells move long text to accessible detail. Use scale-aware strokes and Pango measurement. Place auxiliary controls outside playable cells in Overlay. |
| WinGraphView, series and bridge | Keep existing perspective modes, solid/dashed distinction, gaps, mate conversion, axes, click navigation and hover readout. Label perspective explicitly so Black's graph point and White's score can be compared. Mark current move with rule and dot. Never interpolate across missing moves. |
| TreeNodeView, TreeExplorer | Keep cached Cairo geometry for Visual (All Branches). Add move labels, dashed alternatives, fork count and double ring with selected text. Keep ColumnView and SingleSelection for Table (Current Line), add Line annotations, bold marker and reveal last row on entry. Use one current path. Block programmatic selection feedback. Scroll to selection on navigation, preserve manual scroll on unrelated analysis ticks. |
| BottomPanel and notices | Preserve move notation, sticky scroll, raw clipboard text, separate gutter, bounded log, clear, command history, suggestions, autocorrect, extension commands and dispatcher. Batch visible buffer changes in order. Show move count and retained errors even folded. Use nonmodal Overlay notices for confirmations of success. Keep actionable errors visible until dismissed or resolved. |
| Settings, palette and dialogs | Preserve Engine, Time, Search, UI and Hotkeys pages, path chooser, .ptc, graph options, inline validation and UX-09 Apply of other fields with invalid path. Explain engine restart when applicable. Keep SearchEntry, recent items, fuzzy results and setting deep links. Restyle About, board size, translated confirmations and file flows including legacy load and .rdb save/open. Keep native chooser behavior. |
| Keyboard, language and accessibility | Preserve configured shortcuts and Ctrl+K. Local arrows explore board cells, graph samples and visual nodes, Enter activates via existing guards. Focus previews PV. Keep Escape search-stop routing and existing popup dismissal precedence. Give custom controls roles, translated names, current value and visible focus separate from selection. Announce state changes once, never every metric tick. Use existing i18n catalog and vi.tsv, live retranslation and mnemonic/tooltip checks. Test AA contrast in both themes, 4.5:1 for normal text and 3:1 for large text and meaningful graphics. |

## Motion

UI-owned frame-clock helpers supplement Gtk::Revealer and Gtk::Stack. Use cubic ease-out for entry and cubic ease-in for exit. Commit content, sensitivity, focus and hit targets immediately. Keep at most two effects per view and drop decorative motion first.

| Trigger | Effect and duration | Reduced motion |
|---|---|---|
| Panel or log toggle | Reveal edge 180 ms out-curve, fold 150 ms in-curve | Allocate final size |
| Visual/Table or narrow page change | Crossfade 150 ms ease-out | Show target page |
| Engine transition | New icon emphasis fades down over 120 ms ease-out, label immediate | Static shape and word |
| Best coordinate changes | New ring settles over 160 ms ease-out, clear obsolete occupied marks immediately | Draw final ring |
| Graph sample arrives | Fade point halo 150 ms ease-out, value and line immediate | Paint sample |
| Current move or selection changes | New selection halo fades 120 ms ease-out | Final marker |
| Notice opens or closes | Opacity 150 ms ease-out / 120 ms ease-in | Instant visibility change |

Retarget from current visual progress on interruption. Do not queue transitions for every update. Honor gtk-enable-animations and the proposed Reduce motion override, including changes mid-flight. Snap, disconnect ticks and cancel owned timers on disable, unmap or disposal. Preserve BoardView's existing animator and occupied-cell cleanup. No extra model animation state.

## Migration and acceptance

After approval, formalize each CODE in docs/todo, TODO.md, instruction.md and docs/instruction. Assign via sprint workflow and dispatch isolated branches named as below. One PR per row, review actual diffs and evidence, squash via the repository GitHub workflow. Each row retains working earlier surfaces. Revert a failed slice before building on it.

| Proposed branch | Deliverable and acceptance tests | Rollback |
|---|---|---|
| UIR-01/theme | Tokens and theme bridge. Switch System/Light/Dark live, check CSS loading, icon recoloring, UI-23 fonts, graph and board contrast at 1×/2×. | Revert provider, CSS and paint bindings together. |
| UIR-02/motion | Motion helper and preference. Test interruption, disabled startup, mid-flight disable, repeated unmap/destruction and PROTO-09 occupied marks. | Restore current BoardView tick path and GTK defaults. Ignore unused preference. |
| UIR-03/shell | Header, status, adaptive panels, persistence and log bar using existing BottomPanel content. Resize across thresholds repeatedly, reopen, try invalid sizes, restore hidden panels by menu and palette and verify vi focus order. | Restore two Paned layout and combined toggle. Leave UI preferences inert. |
| UIR-04/analysis | State strip, metrics, MultiPV, board ranks and graph. Test missing path, failed launch, crash, clean stop, retry, automatic modes, immediate final flush, PV 1/4/8/20, shared roots, hover reuse, gaps, mate and position reset. | Restore previous analysis widgets and matching board cues as a unit within the shell. |
| UIR-05/tree | Tree switcher and selection. Replay the story, compare both paths and graph marker, verify deep forks, keyboard navigation and no signal loop. | Restore Notebook and existing tree renderers. |
| UIR-06/logs | Drawer contents, console and notices. Check folded counts, switching, 5000-line default cap, copy, sticky scroll, clear, completion, custom commands and error dismissal. | Reinsert original BottomPanel in the existing drawer and retain inline failures. |
| UIR-07/dialogs | Settings, palette and dialogs. Check Ctrl+K, recents, focus return, invalid paths, language refresh, confirmations, board size and branched archive round-trip. | Revert dialog presentation, keeping shell action registrations. |
| UIR-08/verification | Cross-surface polish and measured performance work only. Run full manual matrix, keyboard and assistive technology walkthrough, contrast, HiDPI and frame measurements. Document unresolved risks. | Revert individual polish changes via the slice revert, preserve earlier working features and gate release on failed checks. |

**Every PR** runs ./build.sh and RUN_TESTS=1 ./build.sh under X11/Xvfb with real-widget execution confirmed, including architecture checks. Add relevant ranls-gui-ui-tests and pure logic tests. Verify MSYS2. Record before and after under docs/design/ui-redesign by CODE, three sizes × two themes × Off/live per side. Check Vietnamese, 5/15/22 boards, Standard and Renju marks, database collisions, keyboard and reduced motion. Record tracking, audit and CHANGELOG updates. Finish with a checked capability list, deviations and separately filed follow-ups. Confirmed bugs follow the separate regression and fix-log workflow.

**Frame budget.** Before changing hot paths, repeat the baseline position on a 60 Hz physical display with the same engine and settings. Warm up 5 s, sample three 30 s runs per build while moving across candidates and the board, then stress 20 PV and a deep tree. Record renderer, hardware, scale, engine load, frame-clock intervals, presented FPS during continuous motion, missed refreshes, p95 paint time and input stalls. Target 60 fps with 16.7 ms per frame. Compare like for like and investigate regressions before merge. Xvfb verifies layout only. Preserve RT-01's 75 ms data tick and immediate final flush. Never manufacture search samples to match refresh rate. Profile widget binding, tree layout and log delivery separately. Reuse rows, coalesce paint and avoid blocking GTK or rebuilding models per line.

## Risks and UX-10 departures

- Persisting explicit choices reverses the [November session-only decision](../../docs/audit/2026-11-log.md) to meet the restart requirement. Keep UI data separate and clamp after display changes. The old settings writer truncates its file.
- Narrow tabs trade simultaneous panes for readable rows and a visible current move, based on the two-row capture. Log placement and rail follow UX-10. A 22×22 grid may need analysis folded.
- UX-10 groups failures. Separate labels preserve recovery context. Paused is derived and can be brief under automatic restart. Never delay or suppress an engine transition to show it.
- Per-slot counts can contain search totals in some protocols. Avoid invented precision. Recycled rows can leak hover state and stale marks, so test rebinding and position changes under load.
- Header minimum and simulated F5 need separate investigation as recorded in the baseline. No behavioral fixes are authorized by this design.

## Resolved questions · approved defaults

1. **What should Paused mean?** Recommend a UI label only after an explicit analysis stop leaves the controller Idle on the same position. Explain that Analyze starts a fresh search. Keep automatic restarts intact. Use Crashed for unexpected death and Disconnected for failed launch.
2. **Where should layout and motion preferences live?** Recommend a separate optional UI preferences file beside rapfi-gui.settings for normal window size, maximized state, split fractions, visibility, last log and Reduce motion. No absolute screen position, game format or existing settings schema change. Missing, corrupt or unwritable files fall back to session defaults.
3. **How should NPS appear?** Recommend one labelled search-wide NPS in the table header area. PVLine has no speed field. Show reported nodes per row with a scope caveat and exact values on focus.
4. **What stays visible at narrow sizes?** Recommend the Analysis/Tree switch below 1000 px wide or 700 px high, always showing current move, engine state and log access. Default to Analysis and folded logs on first use.
5. **What happens to results after failure?** Recommend retaining same-position lines labelled “Last analysis” with readable muted styling, clearing live highlights and excluding stale previews. Clear the display on position change or replacement search. Keep stored node analysis identifiable separately.


## Parser compatibility

The user suggested PyGomo (libgomo, reviewed at 8594a3e). Its include/gomo/core/search_event.hpp distinguishes InfoEvent total nodes from Candidate visits, optional draw rate and missing rank. Its score.hpp uses perspective and side at search start for conversion. Keep the UI able to omit unknown values. Preserve the existing graph conversion exactly once and label search totals separately. Never infer visits from repeated totals or derive draw probability from win rate. A future adapter needs a separate design for C++23 compatibility, transport ownership, protocol coverage, tests and MSYS2. The current UI remains C++20 and consumes the existing snapshots.
