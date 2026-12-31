# Changelog

All notable user-facing changes to YixinBoard are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html)
(currently in the `0.x` pre-1.0 series: MINOR = new user-visible feature, PATCH = fix/polish bundle).

Entries describe user-visible impact. A task `CODE` in parentheses (e.g. `UI-07`) points back to the
internal tracking files for traceability.

## [Unreleased]

### Added

- A bar above the board tells you when the engine is slow or has stopped
  responding, what it is waiting for and for how long. You can keep waiting,
  reload the engine or force it to stop. If a database may have unsaved changes,
  the bar says so and a forced stop asks first. The bar goes away by itself when
  the engine answers (ENG-08).
- Add console commands for your own engine with a profile file. It describes
  their arguments and replies, and no rebuild is needed. The `gomocup` profile
  plays against engines without Yixin analysis (PROTO-11).
- Set the engine's arguments, working directory and stop command with
  `!info set` (PROTO-11).
- RANLS has its own icon in the window, the About dialog, the Linux launcher
  and the Windows executable (NAME-03).
- See move and engine error counts with the logs folded. Successful game loads and saves now show brief confirmations. Extension messages appear briefly and stay in the Engine Log (UIR-06).
- Explore board cells and win-rate samples with the arrow keys. Press Enter
  to play or jump to the inspected move. Keyboard focus has its own outline
  and screen readers can identify the current cell or sample (UIR-08).
- Tab to Nodes, NPS and Time in the engine strip to read or copy their exact
  values (UIR-08).

- Distinguish starting the engine from analyzing a position. Retry failed
  launches from the engine strip. Match candidate ranks to board tags and
  inspect full lines and reported node counts with the pointer or keyboard.
  The graph identifies each side's perspective (UIR-04).

- Hide and restore analysis or either log from View or Ctrl+K. The workspace
  remembers window size, split positions and panel choices. Short windows
  switch between Analysis and Tree and keep the logs within reach (UIR-03).

- View → Reduce motion turns off board, graph and notice animations immediately.
  The app remembers the choice and also follows the desktop animation setting (UIR-02).

### Changed

- The engine controls are compact buttons with icons, and the engine state has a
  coloured dot. Captions hide when the panel is narrow, and the buttons stay in
  place when analysis starts or stops (UI-33).
- The tree and the logs have icon tabs. You can fold the tree, and the app
  remembers it. The Engine tab shows a badge with the number of errors (UI-33).
- A move or analysis you request right after Stop starts once the engine has
  finished the stopped search. RANLS does not restart a silent engine on its
  own. The log suggests `!engine reload` instead (ENG-07).
- Building from source needs CMake 3.25 or newer (PROTO-11).
- Moving across the board during live analysis takes less drawing time,
  especially with twenty candidate lines visible (RT-05).

- Analysis marks on the board appear and disappear at once, without fading (UI-29).
- Status, log tabs and branch labels no longer chain details with dots. The board caption shows each detail on its own, on up to two lines (UI-28).
- The square keyboard cursor on the board appears only after you press an arrow key, and goes away when you use the mouse (UI-27).
- Board labels are plain outlined text again, without dark boxes. Stones, grid, marks and PV previews have a cleaner look, and the analysis glow no longer tints stones (UI-26).

- Settings explains when Apply restarts the engine or keeps a previous
  path. Ctrl+K keeps the selected result in view on short displays. Board
  Size now includes Cancel, and About wraps long translated text (UIR-07).

- The variation tree labels each move and marks forks. Both views bring
  the selected move into view when you switch pages or navigate. Use the
  arrow keys in Visual to explore a branch and Enter to select it (UIR-05).

- The board coordinates, win-rate graph, variation tree and engine log now share
  the workspace's light and dark colors. Analyze has a chart icon to distinguish
  it from starting the engine (UIR-01).

### Fixed

- `!database load`, `label`, `comment` and `delete` work with Rapfi. Loading
  used to look for a file name in quotes, and the engine rejected labels (PROTO-11).
- A late move from a stopped search can no longer be played as the reply to the
  next one (PROTO-11).
- The window no longer freezes when an engine stops reading its input (PROTO-11).
- An engine that is still printing when you stop or reload it now has up to
  two seconds to finish. It used to block and then be force-closed (ENG-04).
- The engine log now says how an engine ended: its exit code, the signal that
  killed it, or that RANLS had to terminate it (ENG-05).
- An engine that closes its connection gets two seconds to finish cleaning up
  instead of being force-closed at once, and its last move is kept (ENG-05).
- Database edits made during a search are no longer lost when you stop or reload
  the engine or close the window. Each one is saved in the database you chose for
  it, or the log says that it was not sent. The log also says when the engine did
  not confirm the save (ENG-06, ENG-09).
- The window closes on the first click when no engine is running. That click used
  to do nothing. If you kept working after it, the next one could close the app
  before the engine had saved its database (ENG-10).
- An engine that plays Black moves again after you go back to an empty board with
  the database view off (`!db off`). The app used to stay on "Analyzing" until you
  stopped the analysis (PROTO-14).
- Stopping the engine or closing the window during a reload no longer starts the
  engine once more (ENG-08).

## [0.12.0] - 2026-11-12

Sprint 27 — collapsible panels, a steadier live analysis display, typography polish and the last Vietnamese UI gaps.

### Added

- **Hide the analysis panel or the log panel.** View ▸ "Analysis Panel" and "Move/Engine Log Panel" show or hide each panel, giving the board more room; the divider position is kept for when the panel comes back. Visibility is not remembered across launches.

### Changed

- **Steadier live winrate on the board.** While the engine searches, the winrate tags on the board and the PV list no longer flicker or collapse between lines, in every Rapfi output mode (including MCTS and message-only output); tags fade in and out smoothly and stale ones are cleared each round (PROTO-09).
- **Typography and layout polish.** A consistent type scale, tabular numbers for engine stats, monospace only in the logs, engine stats that wrap instead of clipping, and crisper win-graph labels (UI-23). The board also has a roomier coordinate margin and is drawn as a rounded wood panel.
- **Settings: Apply works even when the engine path is invalid.** You can now change Language, Theme and every other setting without a working engine; the invalid engine path is simply not saved (a tooltip on Apply says so) and the previous path is kept (UX-09).

### Fixed

- Vietnamese interface: the "discard the current game?" confirmation now shows **Không / Có** instead of English No / Yes (I18N-07).
- Engine Log: the "MESSAGE" direction tag is no longer cut off in the left gutter (UI-24).

## [0.11.2] - 2026-10-08

Sprint 26 — About dialog robustness; Vietnamese UI verified.

### Fixed

- About dialog: the "Repository" and "Engine protocol" lines can no longer render blank if a translation contains `&` or `<` (hardening; no visible change today) (I18N-05).

## [0.11.1] - 2026-10-08

Sprint 25 — the command palette follows the interface language; About heading fix.

### Changed

- **Command palette follows the interface language.** With the language set to Tiếng Việt, result titles and the Action / Setting / Command badges are shown in Vietnamese (the other language stays as a dim second line); searching still matches both languages, with the same results in either (I18N-04).

### Fixed

- About dialog: the "Links & protocol" section heading no longer renders blank (UI-22).

## [0.11.0] - 2026-10-08

Sprint 24 — palette scopes and a switchable interface language (English / Tiếng Việt).

### Added

- **Switchable interface language: English and Tiếng Việt.** The whole interface (menus, toolbar, panels, dialogs, tooltips, Settings, About) can now be shown in Vietnamese. Settings ▸ UI ▸ Language offers System / English / Tiếng Việt; the change applies as soon as you press Apply and is remembered. "System" (the default) follows your desktop language: Vietnamese on a Vietnamese system, English everywhere else, so existing English setups look exactly as before. The setting is also searchable from the command palette ("language" / "ngôn ngữ"). Palette entry titles and console/engine text stay English for now (I18N-01, I18N-02, I18N-03).

### Changed

- **Command palette: console commands are now separate from actions and settings.** A plain search shows only actions and settings (no more `!info`/`!db` among the results for "cài đặt"). Narrow a search with a prefix: `!` console commands, `>` actions, `@` settings. A chip beside the search box shows the active scope, and the placeholder and "no matches" text list the prefixes; when nothing in actions or settings matches, the palette suggests `!` for console commands. The recent list on an empty search now shows actions and settings only (PAL-04).

## [0.10.0] - 2026-10-08

Sprint 23 — a Ctrl+K command palette: find any action, setting or console command by typing, in English or Vietnamese.

### Added

- **Command palette (Ctrl+K, or View ▸ Command Palette…).** Type a few words and pick from the best matches: menu actions, Settings entries and `!` console commands. Search understands Vietnamese with or without accents ("cài đặt" / "cai dat"), synonyms ("preferences", "hoàn tác"), small typos and partial words; start with `!` to list only console commands (PAL-01, PAL-02).
- Choosing a Settings entry opens the Settings dialog on the right tab (PAL-03). Console commands that need arguments are placed in the Engine Log entry for you to complete.
- The palette remembers what you used most recently and shows it when the search box is empty.

## [0.9.0] - 2026-10-08

Sprint 22 — a clearer board: stacked analysis marks, hover help, a winrate heatmap, and a modern window chrome.

### Added

- Board marks have a consistent visual language: engine, database and variant marks can stack on the same point, the best move gets a ring, database marks are outlined diamonds, and variants show a ring with a branch count (UX-07).
- Hovering the board shows a row/column crosshair, highlights the margin labels, and gives marks a tooltip with value, depth, bound and best/comment flags (UX-08).
- Winrate heatmap on the board in the style of Sabaki, with a steeper colour scale (1 step per 4 winrate points below the best move).
- Modern window chrome: icon header bar with tooltips, a hamburger menu (F10), and refreshed styling (UI-21).

### Fixed

- The best-move ring no longer covers the winrate tag text, and move numbers on stones are centred and bold (UI-19, UI-20).
- Hover and PV ghost stones no longer draw over occupied points; the best-move mark is no longer hidden by a winrate tag (UI-16, UI-18).
- Winrate in the status bar and PV panel now matches the board tag, and database marker colours follow the engine's own label instead of a fixed scale.

## [0.8.2] - 2026-10-06

Sprint 21 — internal clean-up only; no user-visible change.

### Changed

- Internal: the analyze / auto-move logic and the save/load logic no longer live inside the main
  window class, and are now covered by display-free tests. Analyze Mode, "Engine plays", Save and
  Open behave exactly as before (ARCH-02, ARCH-04, ARCH-05).

## [0.8.1] - 2026-10-06

Sprint 20 — quieter Engine Log, plus internal architecture clean-up (no other user-visible change).

### Fixed

- The Engine Log no longer fills with the engine's live `INFO DEPTH/NODES/SPEED/PV/BESTLINE…`
  search lines during analysis. They still feed the analysis panels and status, and real
  messages, errors and warnings still appear in the log.

### Changed

- Internal: the model layer no longer depends on the engine layer, and console command handlers
  no longer reach the raw engine process (ARCH-01, ARCH-03). `!help` output and all commands
  behave exactly as before.

## [0.8.0] - 2026-09-10

Sprint 19 — analyse a hand-picked set of root moves instead of the engine's own candidates.

### Added

- New console command `!yxAnalz <moves>` (e.g. `!yxAnalz h3 h2 h9`): analyse only the moves you
  list, instead of letting the engine pick its own candidates. Each listed move gets its own PV
  line in the analysis panel and on the board overlay, exactly like a normal analysis, and Stop
  cancels it the same way. The result is analysis only — no stone is ever placed on your board.
  Refused with a message (and nothing sent to the engine) while continuous Analyze Mode is on, or
  when none of the listed points is a legal empty point (PROTO-07).

## [0.7.0] - 2026-09-08

Sprint 18 — the board's engine overlay is now a live, per-cell view of the search, matching the
original Yixin-Board.

### Added

- While the engine is thinking, each empty point can now show a live marker fed directly by the
  search: a win-rate / mate tag on the leading candidate of each depth (colour-coded red→cyan by
  win chance), a distinct mark on root moves the engine has found losing, and a highlight on the
  current best move. Stale candidate tags clear automatically as the search moves on, and the
  whole overlay disappears when the engine stops (PROTO-06).
- Two new View-menu items: "Search overlay" (master on/off) and "Search win-rate tags" (hide just
  the numbers, keep the marks). Both default on and persist across restarts (PROTO-06).

### Changed

- The board's engine overlay is no longer the post-search Multi-PV heat-map circles — it is the
  live per-cell view above, drawn only while analysing (PROTO-06).

## [0.6.0] - 2026-09-08

Sprint 17 — the analysis display now updates live as the engine searches, instead of only when it
finishes.

### Added

- During analysis the principal variation, the Multi-PV candidate list and board markers, and the
  depth / nodes / speed / evaluation readout now refresh on every completed search depth instead
  of only once at the end, and Multi-PV candidates beyond the first line now appear (PROTO-05).
- New "Analysis Detail" setting (Settings → Search, 0–3, default 3) controls how much
  search-progress information the engine is asked to stream back (PROTO-05).

### Changed

- The engine is now started in GUI mode (`YXSHOWINFO`): it produces the fuller progress feed the
  display needs, and as a side effect no longer prints "unknown command" errors to the Engine Log
  for commands it does not recognise (PROTO-05).

### Fixed

- The nodes-per-second readout is now filled from the engine's end-of-search summary line; it was
  previously left blank (PROTO-05).

## [0.5.0] - 2026-09-07

Sprint 16 — the Engine Log command entry gains an interactive command console: as-you-type
completion and automatic syntax fix-ups on submit.

### Added

- The Engine Log command entry now suggests matching `!` commands as you type, in a popover with
  usage hints and dim inline ghost-text. Tab completes to the common prefix and then cycles;
  Up/Down move the selection; Enter drops the highlighted command into the entry (without
  sending); Esc dismisses. Typing a raw protocol line shows no popover and the command-history
  Up/Down keys behave exactly as before (CONS-01).
- The command entry now auto-corrects common mistakes when you press Enter: a known command typed
  without its leading `!` is sent with one added, wrong-case names (`!ANALYZE`) are normalised to
  the registered spelling, and the rewrite is shown in the entry and logged as `corrected: …` so
  a single Ctrl+Z restores what you typed (CONS-02).
- An unknown `!` command now suggests the nearest real command — `Unknown internal command
  'anlyze'. Did you mean: !analyze?` — instead of a bare error, and internal commands are matched
  case-insensitively (CONS-02).

### Fixed

- The Engine Log panel's batch-flush timer is now stopped when the panel is destroyed; it was a
  latent use-after-free that never surfaced in the app (the panel lives for the whole session)
  but is a real defect (CONS-02).

## [0.4.2] - 2026-09-07

Sprint 15 — Windows portability groundwork (bundled assets + native-MSVC build harness). No new
user-visible feature on Linux.

### Fixed

- Styling is now bundled inside the application binary, so the app looks correct no matter which
  directory it is launched from; previously a launch from anywhere other than the build directory
  could come up completely unstyled (PORT-02).
- The Move Log now reliably ends on the newest move after a fast burst of moves (a game replay or a
  pasted line) instead of occasionally stopping a few pixels short (UI-15).

## [0.4.1] - 2026-09-06

Sprint 14 — Windows/macOS portability groundwork. No change to behaviour on Linux.

### Fixed

- Windows: the Settings engine-path field now accepts `.exe`/`.bat`/`.cmd`/`.com` executables
  (previously it applied a POSIX execute-permission check that does not exist on Windows), and
  `.rdb` game saves are now flushed to disk durably so a crash right after saving cannot lose the
  file (PORT-01).
- Windows and macOS: the settings file is now kept next to the application binary instead of
  wherever the app happened to be launched from (PORT-01).

## [0.4.0] - 2026-09-06

Sprint 13 — Open Protocol Extension: engines can add their own console commands without a rebuild.

### Added

- **Open Protocol Extension.** Point Settings at a `.ptc` file (a small TOML config) and the
  engine's own custom console commands become available in the in-app command console under the
  `!` prefix — no new build of RANLS required. Each command can send a templated request to the
  engine (including multi-line `BOARD…DONE`-style blocks using the live game position) and route
  the engine's reply to a status field, a toast/banner, or the engine log via a small bounded
  `if/elif/else` rule. Commands whose names collide with a built-in are rejected on load
  (PROTO-03).

## [0.3.1] - 2026-09-05

Sprint 12 — Analyze Mode refinements plus a safety net so the engine subprocess never outlives the
window.

### Changed

- **Analyze Mode** is now a pure study mode: while it is on the engine only ever analyses the
  current position and never auto-plays a move — not even on its own turn under "Engine plays
  &lt;side&gt;". Pressing Stop or turning Analyze Mode off just stops the search. With Analyze Mode
  off, "Engine plays" auto-move is unchanged (ANLZ-05).
- Clicking the board **during** an Analyze-Mode search now places the stone: the search stops, the
  move is applied, and analysis restarts on the new position (previously the click was silently
  ignored) (ANLZ-05).

### Fixed

- Analyze Mode no longer auto-plays a search's best move onto the board: pressing Stop mid-search
  no longer drops a stone, and a board click mid-search no longer produces a double move (ANLZ-06).
- Analyze Mode no longer busy-loops (stop/redump/search/discard forever at native CPU speed) once a
  search converges quickly, such as a forced mate (ANLZ-07).
- Closing the window with the titlebar "X" now stops the engine the same way Quit does, instead of
  leaving it running; if the app crashes or is force-killed, the engine process is now guaranteed to
  be killed as well instead of possibly lingering (ENG-03).
- Sending a database/analysis request immediately after Stop no longer occasionally causes an
  "Unknown command" engine error — outgoing commands now wait for the aborted search's trailing
  response before the next one is sent (PROTO-04).
- The Engine Log could stop following new lines partway through a large burst of engine output,
  requiring a manual scroll to see new lines again; it now reliably stays pinned to the bottom
  during active analysis (UI-14).

## [0.3.0] - 2026-09-04

Sprint 11 — a new binary save format (`.rdb`) that keeps the whole analysis, not just the moves.

### Added

- Saved games now keep their **win-rate graph**: analyse a game, save it, re-open it later and the
  graph is back exactly as you left it — no need to re-run the engine (RDB-03).
- Saved games now keep the **whole variation tree** — every branch you explored and every comment,
  not only the line you played (RDB-01, RDB-02).

### Changed

- Games save as **`.rdb`** (Ranls Database — a compact binary format). Older `.yxgame` files still
  open and can be re-saved as `.rdb`; there is no `.yxgame` save any more (RDB-02).

## [0.2.0] - 2026-09-04

Sprint 10 — Analyze Mode: the engine can now keep the win-rate graph filled in as you review a game.

### Added

- **Analyze Mode**: a new toggle (in the "Engine plays" menu and as an "∞" button in the engine
  status bar) that keeps the engine re-analysing each position as you navigate or play into it, so
  the win-rate graph gets a real, measured point for every position you visit — without pressing
  Analyze on each one. Off by default, remembered between sessions, and independent of "Engine
  plays" (the two can both be on). Positions you never analyse still show as gaps — no guessed
  values are ever plotted (ANLZ-01).

### Changed

- Win-rate graph: a stretch of un-analysed moves no longer breaks the line into disconnected
  pieces. The gap is now spanned by a faint dashed bridge so the trace reads as one continuous
  line, while those moves still get no dot and still read "(no eval)" on hover (ANLZ-04).

## [0.1.2] - 2026-09-04

Sprint 9 — a win-rate-graph coverage fix plus completion of the app rename.

### Fixed

- The win-rate graph now plots a point for every position the engine evaluates, including the reply
  move it recommends. Previously, with "Engine plays <side>" active, one side's plies were left as
  gaps on the line (UI-13).

### Changed

- The application is now consistently named **RANLS** everywhere — window title, application
  identity, and internal resources — completing the rename that started with the About dialog
  (NAME-01).

## [0.1.1] - 2026-09-03

Sprint 8 — a UI polish bundle: the Engine Log and Move Log now follow along as new content arrives,
and the About window was rebuilt.

### Changed

- Help → About rebuilt: a deliberate custom layout showing the correct app name (RANLS), the
  version, developer credit, build information (toolkit versions, build date, commit), and links to
  the project and the engine protocol — replacing the bare stock dialog (UI-11).

### Fixed

- Engine Log now stays scrolled to the newest line while the engine is analysing, instead of
  leaving fresh output off-screen; scrolling up to read back still holds your position (UI-10).
- Move Log now auto-scrolls to the latest move as moves are played or a game is loaded (UI-12).
- Engine Log direction tags (SEND / MESSAGE / …) now render in the same font as the log text.

## [0.1.0] - 2026-08-31

First tagged release. Covers everything shipped through Sprint 6 — the initial hardening pass over
the engine pipeline, state lifetime, board rendering, and the analysis/settings UI.

### Added

- Load Game / Save Game: open and save a match to a versioned plain-text file, with a discard
  confirmation before loading over an in-progress game and a clear error message on a corrupt file
  (IO-01).
- "Engine plays" selector (Black / White / Off): let the engine take a side and move automatically
  instead of only analysing on demand (UI-06).
- Renju/Standard rule is now visible during play: a persistent header-bar rule indicator and
  forbidden-point marks for Black, with win detection that matches the selected rule (UI-03).

### Changed

- Settings dialog rebuilt as a resizable, tabbed dialog. The engine path is validated live with
  inline feedback (and Apply is disabled while it is invalid), a MultiPV control was added, and the
  Light/Dark theme and Show Coordinates options now actually take effect (STATE-02, UX-02, UX-06).
- Board size and rule now persist between launches; starting a new game keeps the current board size
  instead of snapping back to the default (STATE-04).
- Win-rate graph: thicker, higher-contrast line meeting contrast guidelines on both light and dark
  panels; SingleSide mode now always shows Black's perspective; evaluations are attributed to the
  correct side and unevaluated positions are distinguishable from a true 50% (UI-01, UI-09).
- Engine status now reports honest states (starting / thinking / idle / crashed), a crash is
  announced inline, and stopping the engine no longer freezes the UI for ~2.5s (ENG-01).
- Engine Log: direction tags moved into a non-copyable gutter column so copied rows contain only raw
  engine text; the log is now bounded and written in batches for smoother performance (RT-02, UI-05).
- Icon-only navigation buttons gained tooltips and accessible labels; New Game and board-size
  changes confirm before discarding a non-empty game (UX-03).
- Board rendering corrected across the full 5×5–22×22 size range: coordinate-label clipping at small
  sizes, move-number overflow at large sizes, star-point placement, and coordinate parsing on
  non-15×15 boards (PROTO-02, UX-04).
- Analysis updates are coalesced and throttled for a smoother UI during deep multi-PV searches;
  move-tree and PV views update incrementally rather than fully rebuilding (RT-01, RT-03, RT-04).
- Bulk navigation (undo-all / redo-all / jump to move) no longer floods the engine and UI with
  per-move updates (NAV-01).
- Split-pane divider positions are restored correctly after the window is shrunk and expanded again
  (UX-05).
- Tree "Table" tab now supports click-to-jump and highlights the current position; the two tree
  views are labelled to show they render different data (UI-02).
- Empty analysis, PV, move-tree, and log panels now render as a clean empty state (UX-01, UI-08).

### Fixed

- PV list no longer accumulates stale rows across positions or shows duplicate entries at MultiPV=1
  (UI-04, UI-07).
- Stale PV, engine-status, and board markers are cleared correctly on New Game, on making a move,
  and on undo/redo (STATE-01).
- Interrupting engine auto-play (Stop, or analysing manually on the engine's turn) now reverts
  "Engine plays" to Off for the session instead of leaving it on the assigned side; the persisted
  side is restored next launch (ENG-02).
- Engine-output parsing hardened against malformed data: out-of-range PV indices, oversized MultiPV
  values, stale PV slots, and invalid board coordinates (PROTO-01, STATE-03).
- Contrast fixes for coordinate labels against the board background and for database markers (UX-03).
- Leaked dialog windows and several dead menu/signal wirings fixed (CLEAN-01).

### Removed

- Redundant "Analysis" menu (it duplicated the toolbar) — replaced by the "Engine plays" selector
  (UI-06).
- "UI Profile" setting removed from Settings — it was undefined and had no effect (UX-06).
- Instructional placeholder text in empty panels removed in favour of a plain empty state (UI-08).

[Unreleased]: https://github.com/nguyencongminh090/RANLS/compare/v0.12.0...HEAD
[0.12.0]: https://github.com/nguyencongminh090/RANLS/compare/v0.11.2...v0.12.0
[0.11.2]: https://github.com/nguyencongminh090/RANLS/compare/v0.11.1...v0.11.2
[0.11.1]: https://github.com/nguyencongminh090/RANLS/compare/v0.11.0...v0.11.1
[0.11.0]: https://github.com/nguyencongminh090/RANLS/compare/v0.10.0...v0.11.0
[0.10.0]: https://github.com/nguyencongminh090/RANLS/compare/v0.9.0...v0.10.0
[0.9.0]: https://github.com/nguyencongminh090/RANLS/compare/v0.8.2...v0.9.0
[0.8.2]: https://github.com/nguyencongminh090/RANLS/compare/v0.8.1...v0.8.2
[0.8.1]: https://github.com/nguyencongminh090/RANLS/compare/v0.8.0...v0.8.1
[0.8.0]: https://github.com/nguyencongminh090/RANLS/compare/v0.7.0...v0.8.0
[0.7.0]: https://github.com/nguyencongminh090/RANLS/compare/v0.6.0...v0.7.0
[0.6.0]: https://github.com/nguyencongminh090/RANLS/compare/v0.5.0...v0.6.0
[0.5.0]: https://github.com/nguyencongminh090/RANLS/compare/v0.4.2...v0.5.0
[0.4.2]: https://github.com/nguyencongminh090/RANLS/compare/v0.4.1...v0.4.2
[0.4.1]: https://github.com/nguyencongminh090/RANLS/compare/v0.4.0...v0.4.1
[0.4.0]: https://github.com/nguyencongminh090/RANLS/compare/v0.3.1...v0.4.0
[0.3.1]: https://github.com/nguyencongminh090/RANLS/compare/v0.3.0...v0.3.1
[0.3.0]: https://github.com/nguyencongminh090/RANLS/releases/tag/v0.3.0
[0.2.0]: https://github.com/nguyencongminh090/RANLS/compare/v0.1.2...v0.2.0
[0.1.2]: https://github.com/nguyencongminh090/RANLS/compare/v0.1.1...v0.1.2
[0.1.1]: https://github.com/nguyencongminh090/RANLS/compare/v0.1.0...v0.1.1
[0.1.0]: https://github.com/nguyencongminh090/RANLS/releases/tag/v0.1.0
