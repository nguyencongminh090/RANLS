# Instruction — reviewer/planner execution guidance per TODO.md item

`TODO.md` lists *what* to do. This file holds the *how* — approach, specific pitfalls, and
boundaries ("do not touch") for the same items, one entry per `CODE`, matching `TODO.md`.

Before implementing any `TODO.md` item, read its matching entry here (missing entry is fine — not
every task needs one). If a fix deviates from what's written here, note why in the fix's summary.

---

## ENG-04 — drain-shutdown-pipes

Keep the readers and queued writer alive until the child exits.
[detail](docs/instruction/ENG-04-drain-shutdown-pipes.md)

## ENG-05 — engine-exit-reporting

Observe each child from spawn and reconcile its exit with final pipe data.
[detail](docs/instruction/ENG-05-engine-exit-reporting.md)

## ENG-06 — database-safe-shutdown

Order pending edits, save and END under a bounded shutdown deadline.
[detail](docs/instruction/ENG-06-database-safe-shutdown.md)

## ENG-07 — engine-recovery-policy

Restrict ABOUT as evidence of completion to peers with verified reply ordering.
[detail](docs/instruction/ENG-07-engine-recovery-policy.md)

## ENG-08 — engine-health

Expose reply health separately from lifecycle and offer safe recovery from a stalled request.
[detail](docs/instruction/ENG-08-engine-health.md)

## ENG-09 — lost-misplaced-database-edits

Fix lost and misplaced database edits on stop. [detail](docs/instruction/ENG-09-lost-misplaced-database-edits.md)

## PROTO-11 — libgomo-integration

Migrate transport, command scheduling and Yixin profiles with replay and live parity checks.
[detail](docs/instruction/PROTO-11-libgomo-integration.md)

## PROTO-10 — libgomo-parser

Map libgomo events to the existing engine signals and keep Yixin support.
[detail](docs/instruction/PROTO-10-libgomo-parser.md)

## RT-01 — throttle-analysis-signal

Coalesce engine→UI updates without dropping the last one; do STATE-01 first.
[detail](docs/instruction/RT-01-throttle-analysis-signal.md)

## STATE-01 — stale-analysis-after-position-change

One shared reset path, not six copies; needs TEST-01.
[detail](docs/instruction/STATE-01-stale-analysis-after-position-change.md)

## PROTO-01 — parser-hardening

Trust-boundary hardening only — must not change how valid lines are interpreted.
[detail](docs/instruction/PROTO-01-parser-hardening.md)

## ENG-01 — engine-state-honesty-and-blocking-stop

Replace the state bools with an enum first; remove the re-entrant `g_main_context_iteration`.
[detail](docs/instruction/ENG-01-engine-state-honesty-and-blocking-stop.md)

## ENG-02 — engine-play-interrupted-reverts-to-manual

Additive on UI-06: a quiet `enginePlays -> Off` revert on Stop / Analyze-on-engine's-turn; no
persistence. Extract the "engine's turn" predicate as a pure function and unit-test it.
[detail](docs/instruction/ENG-02-engine-play-interrupted-reverts-to-manual.md)

## TEST-01 — test-infrastructure

Header-only framework, model/protocol only, no display server; prove the harness and stop.
[detail](docs/instruction/TEST-01-test-infrastructure.md)

## UI-06 — analysis-menu-duplicate-repurpose-to-player-assignment

Rename "Analysis" menu → "Engine plays" (Black/White/Off radio); auto-move semantics; new
`MatchConfig`. Design questions resolved with user 2026-08-30 — do not re-open.
[detail](docs/instruction/UI-06-analysis-menu-duplicate-repurpose-to-player-assignment.md)

## UX-06 — settings-dialog-ui-section-broken-and-unclear

Fix Show Coordinates + theme wiring, relabel/reimplement WinGraph modes, remove `uiProfile`,
section the dialog. Depends on UI-06's `MatchConfig` for the WinGraph "Auto" perspective.
[detail](docs/instruction/UX-06-settings-dialog-ui-section-broken-and-unclear.md)

## STATE-04 — rule-and-board-size-not-persisted

New `GameSetupConfig` persistence struct; save/restore rule (global preference) + board size
(new-game default). No new UI. Watch the STATE-02 "save() rewrites the whole file" hazard.
[detail](docs/instruction/STATE-04-rule-and-board-size-not-persisted.md)

## REL-01 — changelog-and-release-checklist

Doc/process only. Resolve planning.md Q1 (starting version) with the user first; backfill as
user-impact lines, not `CODE` lists; release checklist goes in the `github` skill, not `CLAUDE.md`.
[detail](docs/instruction/REL-01-changelog-and-release-checklist.md)

## REL-02 — version-string-single-source

One literal in CMake `project(VERSION)` → `configure_file` `version.h`; `--version` handled before
`gtk_init`; test asserts CLI version == CMake version in the gtkmm-free target. Not `kFormatVersion`.
[detail](docs/instruction/REL-02-version-string-single-source.md)

## UI-10 — engine-log-not-sticky-to-bottom-during-analysis

Bug fix — run the `systematic-debugging` pipeline first; the todo file lists three suspect sites
(`isScrolledToBottom` / `scrollToEnd` / `flushPending`) and a stale-layout timing hypothesis, all
to be confirmed with instrumentation before fixing. Keep the "only stick if already at bottom" gate
(RT-02); don't touch the bounded buffer, the gutter (UI-05), or the flush cadence (RT-01/02).
[detail](docs/instruction/UI-10-engine-log-not-sticky-to-bottom-during-analysis.md)

## UI-11 — about-window-rewrite

New `src/ui/about_dialog.{h,cpp}` class (custom layout, not stock `Gtk::AboutDialog`); `onAbout()`
shrinks to construct + existing delete-on-hide lifetime. Version stays `APP_VERSION` (don't regress
REL-02). Build date / git short-hash via `configure_file`, guarded for no-`.git` builds. About-text
only — no app-wide `Rapfi Analysis → RANLS` rename here.
[detail](docs/instruction/UI-11-about-window-rewrite.md)

## UI-13 — wingraph-record-eval-regardless-of-side

Bug + design call — run `systematic-debugging` first (todo file carries a 2026-09-03 trace; start
from its open-questions list). Reproduce the NaN gaps, then pick candidate fix A/B/C with the user.
Don't touch UI-01 attribution, UI-09 SingleSide, or the eval→win% maths.
[detail](docs/instruction/UI-13-wingraph-record-eval-regardless-of-side.md)

## ANLZ-01 — continuous-analyze-mode

Feature (the "Lizzie way"). `features/analyze-mode/planning.md` Q1–Q8 resolved 2026-09-04 (all
defaults accepted). Pure
`MainWindow` orchestration: copy `maybeStartAutoMove()`'s idle-coalescing; reuse
`EngineController::analyze()`/`stopAnalysis()` unchanged; stay orthogonal to "Engine plays" /
ENG-02; leave UI-13 candidate A alone. `stopAnalysis()` before `analyze()` or the restart no-ops.
[detail](docs/instruction/ANLZ-01-continuous-analyze-mode.md)

## ANLZ-04 — wingraph-bridge-nan-gaps

Pure `WinGraphView::onDraw` rendering change — faint dashed connector across NaN runs, no model
or config change. Two-pass draw so `set_dash` never toggles mid-path; bridge style must sit clearly
below both the solid Black line and the UI-09 dashed White line. Keep the no-dot / "(no eval)"
behaviour for gap plies. Consider factoring a pure `computeGapBridges()` helper for testability.
Needs a `docs/audit/` entry for the UI-01 "disjoint segments" refinement.
[detail](docs/instruction/ANLZ-04-wingraph-bridge-nan-gaps.md)

## ANLZ-05 — analyze-mode-no-automove-allow-mid-search-moves

Refinement of ANLZ-01, `MainWindow`-layer only. Three edits: `maybeStartAutoMove()` bails when
`viewConfig().analyzeMode`; `scheduleAnalyzeModeRestart()` drops its `isEnginesTurn` bail (analyse
regardless of side); the `signal_move_clicked` handler calls `controller_.stopAnalysis()` before
`makeMove()` when `isAnalyzing()`. Don't weaken `GameState::makeMove()`'s guard; don't touch
ENG-02 / one-shot Analyze / auto-move-with-analyze-mode-off. Reverses planning Q6 — update the
ANLZ-01 test assertions that pinned the old behaviour.
[detail](docs/instruction/ANLZ-05-analyze-mode-no-automove-allow-mid-search-moves.md)

## ANLZ-06 — analyze-mode-search-plays-stray-move

Regression against shipped ANLZ-05. `src/engine/engine_controller.{h,cpp}` only. `analyze()`'s
`YXNBEST` search ends by emitting a bestmove coordinate line, which `EngineController` relays to
`signal_engine_move` unconditionally. Add a `SearchIntent { None, Analysis, Move }` member set by
`analyze()` / `requestEngineMove()`; in the `protocol_->signal_move` handler emit
`signal_engine_move` only for `Move` intent, else treat the coord as search-completion only; reset
the intent to `None` in `stopAnalysis()` / `stopEngine()` / `signal_process_died`. Don't change the
`YXNBEST` request, the ANLZ-05 `MainWindow` guards, or the ENG-02 / UI-06 / one-shot paths. Keep
the UI-13 flush ordering for the `Move` case. Regression test must feed **inbound** coordinate
lines (the gap in `test_anlz05_no_automove_action.cpp`). `/systematic-debugging` Phase 1–2 already
done — see the todo file.
[detail](docs/instruction/ANLZ-06-analyze-mode-search-plays-stray-move.md)

## ANLZ-07 — analyze-mode-restart-busy-loop

Regression against shipped ANLZ-06, same user transcript. Not yet pulled into a sprint — resolve
the open design question with the user first (skip-restart-if-unchanged vs. minimum restart
interval vs. both; recommended default in the detail file) before implementing. Once resolved:
`MainWindow`/`EngineController` only, no protocol change; regression test asserts only one
`YXBOARD` round-trip for two identical back-to-back completed results on the same position.
`/systematic-debugging` Phase 1–2 already done from the transcript alone — see the todo file.
[detail](docs/instruction/ANLZ-07-analyze-mode-restart-busy-loop.md)

## ANLZ-03 — persist-winrate-in-save-file — ⛔ SUPERSEDED by RDB-01/02/03

Original plan (extend `.yxgame` text schema) rejected by the user 2026-09-04. Replaced by the
binary `.rdb` format — see `features/rdb-save-format/` and the RDB-0x entries below.
[detail](docs/instruction/ANLZ-03-persist-winrate-in-save-file.md)

## RDB-01 — rdb-container-and-codec

Model-layer only, no UI, no `game_io.cpp` change. Build `src/model/rdb/`: `"RDB1"` container
framing + atomic write, `ICompressor` (Raw + DEFLATE over the already-present `zlib`), `GameGraph`
DTO, a **hand-rolled RFC 8949 subset** CBOR codec (string keys, skip unknown keys, total on
truncation), `VariationTree`↔`GameGraph` convert. NaN eval ⇒ no `winrate` written. `toGameGraph`
serialises only today's `TreeNode` fields (RDB-03 extends the struct). Add `ZLIB::ZLIB` to
`ranls-gui` + both test targets.
[detail](docs/instruction/RDB-01-rdb-container-and-codec.md)

## RDB-02 — wire-rdb-into-save-open

Depends on RDB-01. `IGameArchiveReader/Writer` + `RdbArchive` (both) + `YxgameReader` (read-only,
wraps `GameIO::loadGame` → linear all-NaN `GameGraph`) + extension factory. Rewire `onSaveGame` /
`onLoadGame` (`src/main_window.cpp` ~L754 / ~L721). Delete `GameIO::saveGame` + its dead test
cases. Branch replay must operate on `tree()` directly, not `makeMove` down branches. `docs/audit/`
entry for the format change. No `TreeNode` / `evalHistory` gate change — RDB-03.
[detail](docs/instruction/RDB-02-wire-rdb-into-save-open.md)

## RDB-03 — persist-restore-node-analysis

Depends on RDB-01+02. Closes the ANLZ-03 goal. **D1:** resolve the `evalHistory()`
`depth>0||nodes>0` gate — prefer `!std::isnan(node->eval)` **but** `TreeNode::eval` defaults to
`0.0` not NaN (riskiest point — either re-default to NaN and fix assumers, or take the "always
persist depth/nodes" fallback; test fresh game *and* loaded game). **D2:** extend `TreeNode` (prefer
`std::optional<NodeAnalysis>` — evalText/pv/glyph/engineRef/analyzedUtc). Full round-trip +
carried ANLZ-03 regression set + fresh-game-still-all-NaN test. Record D1/D2 in the fix-log.
[detail](docs/instruction/RDB-03-persist-restore-node-analysis.md)

## ENG-03 — orphaned-engine-on-crash-or-wm-close

Builds on ENG-01; must not regress ENG-02. Two small independent changes: **(1)** wire
`signal_close_request` in `MainWindow::connectSignals()` to the same graceful stop as `onQuit()`
(factor a shared `requestGracefulClose()`), veto the first close and re-`close()` from
`stopEngine()`'s callback, `closeInFlight_` flag for re-entrancy. **(2)** `PR_SET_PDEATHSIG(SIGKILL)`
on the engine child via `Gio::SubprocessLauncher` + `g_subprocess_launcher_set_child_setup` (only
async-signal-safe calls in the callback), `#ifdef __linux__` with the current
`Gio::Subprocess::create` as the fallback. Do **not** touch the ENG-01 enum / `stop()` vs
`stopAsync()` split / `~EngineController`; no crash-reporter; no `setsid`.
[detail](docs/instruction/ENG-03-orphaned-engine-on-crash-or-wm-close.md)

## PROTO-03 — open-protocol-extension

Feature. `features/protocol-extension/planning.md` Q1–Q9 resolved 2026-09-06. Build order: schema
loader → DSL interpreter → `GomocupProtocol` integration → `ICustomCommandSource` (new, minimal —
not a method on `IEngineProtocol`) → `CommandDispatcher` wiring (same `!` namespace as built-ins,
not a separate `!ext` prefix) → UI wiring (3 sinks only: `set_status_field`/`toast`/`log`, no
board-drawing) → `EngineConfig`/`SettingsDialog` → tests. **v1 has no `group = "analysis"`
support** — every extension command is instant, regardless of declared `group`; do not wire it to
`EngineState`/Stop. Do not add a method to `IEngineProtocol`, do not weaken PROTO-01's parsing
order, do not extend the DSL with arithmetic/loops.
[detail](docs/instruction/PROTO-03-open-protocol-extension.md)

## CONS-01 — console-command-autocomplete

Feature A of `features/console-autocomplete/` (Q1–Q11 resolved 2026-09-07). Carries the shared
seams: read-only `CommandDispatcher::registeredNames()` + pure `src/command/command_completer.*`.
GTK4 has no `Gtk::EntryCompletion` — custom `Gtk::Popover` + inline ghost-text. Extend the *one*
existing `EventControllerKey`, branch on "popover visible?", keep history nav untouched when
closed. Re-query the registry per popover-open (`.ptc` re-sync). No arg-level completion (Q6).
[detail](docs/instruction/CONS-01-console-command-autocomplete.md)

## CONS-02 — console-syntax-autocorrect

Feature B, depends on CONS-01. Pure `normalizeCase`/`didYouMean`/`missingBangFix` + two read-only
dispatcher helpers + a case-insensitive `handlers_` lookup. Pre-dispatch hook in the entry's
`signal_activate`, visible rewrite (`begin/end_user_action` so Ctrl+Z restores) + one `corrected:`
log line. B1 fires **only** on an exact case-insensitive first-token match — never fuzzy, or a
raw command gets "corrected" into a desync. `！` fullwidth bang already handled in `executeLine()`
— don't double-handle.
[detail](docs/instruction/CONS-02-console-syntax-autocorrect.md)

## CONS-03 — help-doc-yxanalz-protocol-extension

Help text only — enrich the `!yxAnalz` `CommandSpec` `summary` (prefer) and/or add one
`printHelp()` preamble line: YXANALZ is an engine-specific protocol extension, real interruptible
search, no stone placed, alphabetic move text. Prefer touching `summary` not `usage` —
`test_proto07_yxanalz_console.cpp` pins `commandUsage("yxanalz")` exactly. No behaviour change.
[detail](docs/instruction/CONS-03-help-doc-yxanalz-protocol-extension.md)

## PROTO-05 — enable-incremental-analysis-stream

Root cause is the output-config commands, not the parser: GUI hardcodes `INFO SHOW_DETAIL 0` and
never sends `YXSHOWINFO`, so Rapfi stays `BRIEF` and only reports at search end. Reproduce with a
real engine first, then pick the enable mechanism with the user (`YXSHOWINFO` / `SHOW_DETAIL 3` /
both — recommend both, `SHOW_DETAIL` configurable default 3). Output-config commands + the one
`parseMessage` `"Speed "` NPS fix only; don't redesign RT-01, don't touch PVView/BoardRenderer
rendering, don't change the `YXNBEST` request. Watch STATE-03 mid-round truncation flicker and
re-verify ANLZ-07 convergence under the richer feed.
[detail](docs/instruction/PROTO-05-enable-incremental-analysis-stream.md)

## PROTO-07 — yxanalz-root-move-allowlist

Feature, **not** a `.ptc` command (PROTO-03 can't do the display, the analysis state, or
alphabetic coords). Resolve the open design questions in the detail file with the user first.
Route A: `EngineController::analyzeMoves()` mirrors `analyze()` (`EngineState` + `SearchIntent`);
new `GomocupProtocol::generateAnalyzeMovesRequest` sends `YXBOARD <path> DONE` + `YXANALZ <moves>
DONE` via `coordToEngine` for every coord; `!yxAnalz` parses args with the shared `parseMovesText`
(alphabetic + numeric); completion coordinate handled by the ANLZ-06 `SearchIntent` gate (no stray
move). Rendering reuses PROTO-05/06 unchanged. Don't touch `parseLine` ordering, `parseMovesText`,
`protocol_extension.*`, or the `YXNBEST` path.
[detail](docs/instruction/PROTO-07-yxanalz-root-move-allowlist.md)

## PROTO-06 — replace-analysis-overlay-with-yixin-board-model

Design fully resolved with the user 2026-09-08 — implementation task now. Two source notes are the
spec: `docs/notes/2026-09-08-refyxb-multipv-rendering.md` + `-rapfi-engine-realtime-output.md`
(decision (a): implement only what Rapfi emits — `LOST`/`BEST`/`REFRESH` + `INFO PV DONE` winrate
tags; parse `POS`/`DONE` for the Yixin engine but depend on nothing). **Replaces** `candidateMoves`
/ `drawCandidateMoves`. New `AnalysisOverlay` struct on `GameState`, `overlayDirty_` emitted from
the existing `tickAnalysis()` (**never** `setAnalysisData`). Winrate tags come from `onPVDone`
(not `MESSAGE (n)`) with per-depth stale cleanup on the last PV of a round. One single-winner
per-cell `BoardRenderer` layer (priority tag > lost > best > pos==1 > pos==2). Live-only (drawn
only while `isAnalyzing()`). Two persisted `ViewConfig` toggles + View-menu items
(`showSearchOverlay` / `showSearchWinrate`). Reuse `parseEngineCoord` (no axis special-casing).
Use `software-architecture` + `gtk-ui-design`.
[detail](docs/instruction/PROTO-06-port-realtime-feed-to-board.md)

## ARCH-01 — break-model-engine-include-cycle

Pure header move; do this first. Grep `src/model` for `engine/` to confirm done.
[detail](docs/instruction/ARCH-01-break-model-engine-include-cycle.md)

## ARCH-02 — extract-analysis-coordination-from-mainwindow

Design resolved (`features/extract-mainwindow-orchestration/`). After ARCH-04. Inject `postIdle`; keep ANLZ-05/07 guard order.
[detail](docs/instruction/ARCH-02-extract-analysis-coordination-from-mainwindow.md)

## ARCH-03 — narrow-command-context-split-dispatcher

After ARCH-01. No handler behavior change; `!help` output must stay identical.
[detail](docs/instruction/ARCH-03-narrow-command-context-split-dispatcher.md)

## ARCH-04 — characterize-analyze-autoplay-behavior

Tests only; pin current analyze/auto-move behaviour before ARCH-02. No `src/` changes.
[detail](docs/instruction/ARCH-04-characterize-analyze-autoplay-behavior.md)

## ARCH-05 — extract-game-file-service

GTK-free save/load logic only; dialogs and messages unchanged. After ARCH-02.
[detail](docs/instruction/ARCH-05-extract-game-file-service.md)

## UX-07 — board-mark-visual-language

Marks stack only on empty cells; Best is a flag, HSV stays, DB shows eval text only. Model first,
renderer second, visual check last; reuse the UI-16/17 render-test pattern. UX-08 is separate.
[detail](docs/instruction/UX-07-board-mark-visual-language.md)

## UX-08 — board-hover-crosshair-and-tooltips

Tooltip text comes from a GTK-free `BoardViewModel::tooltipFor`; `hasComment` is a flag only (no text).
Crosshair below stones, margin labels highlighted. After UX-07; no keyboard nav, no new settings.
[detail](docs/instruction/UX-08-board-hover-crosshair-and-tooltips.md)

---

## PAL-01 — palette-search-engine-and-benchmark

Dataset first, then pure engine (NFC/fold/phrase max-match/BM25F), doctest gate, Whoosh dev-only benchmark; never tune on the test split.
[detail](docs/instruction/PAL-01-palette-search-engine-and-benchmark.md)

## PAL-02 — palette-overlay-ui-and-registries

Ctrl+K overlay over PAL-01; explicit action metadata at registration; re-query `!` specs on open; one key controller.
[detail](docs/instruction/PAL-02-palette-overlay-ui-and-registries.md)

## PAL-03 — settings-registry-for-palette

Behavior-preserving settings table + open-at-page/focus; test that every setting has an entry.
[detail](docs/instruction/PAL-03-settings-registry-for-palette.md)

## PAL-04 — palette-scoped-search-syntax

Pure scope parser replaces the `bang` special case; default = UI only; bench rerun.
[detail](docs/instruction/PAL-04-palette-scoped-search-syntax.md)

## I18N-01 — catalog-loader-and-lint

GTK-free TSV catalog + `tr()`; lint ctest (keys, placeholders, do-not-translate).
[detail](docs/instruction/I18N-01-catalog-loader-and-lint.md)

## I18N-02 — wire-ui-strings

Wrap in-scope strings, draft vi.tsv, live refresh, Xvfb visual pass; English key = unchanged output.
[detail](docs/instruction/I18N-02-wire-ui-strings.md)

## I18N-03 — language-setting-and-persistence

`language=` key + `set.language` registry row + system-locale default.
[detail](docs/instruction/I18N-03-language-setting-and-persistence.md)

## UI-22 — about-links-protocol-heading-blank

Bug: verify the `&`-in-markup hypothesis via `systematic-debugging` first; regression test + fix-log; don't change the key.
[detail](docs/instruction/UI-22-about-links-protocol-heading-blank.md)

## UI-21 — modern-chrome-icons-css

Icon header bar, hamburger menu and CSS tokens per `features/modern-ui/planning.md` sequencing; filled 16x16 icon paths only.
[detail](docs/instruction/UI-21-modern-chrome-icons-css.md)

_Items without an entry here (RT-02/03/04, STATE-02/03, PROTO-02, NAV-01, UI-01/02/03, UX-01…04,
CLEAN-01) are self-contained enough that their `docs/todo/` detail file's "Scope boundary" section
is sufficient guidance. Add an entry here if one turns out to need it._

## UI-23 — typography-and-layout-polish

ui-layer only: CSS type roles (em sizes, tabular figures, mono only for logs), wrapping engine stats,
Pango text in the win graph, UI font for board coordinates, BoardView min size. No bundled fonts, no
textview line-height, stone numbers untouched.
[detail](docs/instruction/UI-23-typography-and-layout-polish.md)

## I18N-07 — confirm-dialog-yes-no-buttons-not-translated

ui-layer only: replace `ButtonsType::YES_NO` in `confirmDiscardGame` with `add_button(tr("No"/"Yes"))`
via a testable helper; same response semantics, no default response; add `Yes`/`No` to `vi.tsv`.
`showErrorDialog`'s `OK` is a listed follow-up, not fixed here.
[detail](docs/instruction/I18N-07-confirm-dialog-yes-no-buttons-not-translated.md)

## UX-09 — apply-disabled-when-engine-path-invalid

Option (a): `settings_dialog` only — Apply always sensitive; with an invalid path, apply everything else
and keep the base `enginePath`; tooltip explains. No `main_window`, `model/` or engine-guard changes.
[detail](docs/instruction/UX-09-apply-disabled-when-engine-path-invalid.md)

## UX-10 — analysis-workspace-design

Review the main window with the engine off and during live analysis. Deliver two annotated mockups and an interaction spec for engine actions, tree navigation, panel visibility, and narrow windows.
[detail](docs/instruction/UX-10-analysis-workspace-design.md)

## UIR-01 — theme

Unify GTK and Cairo theme roles. [detail](docs/instruction/UIR-01-theme.md)

## UIR-02 — motion

Coordinate motion and reduced motion. [detail](docs/instruction/UIR-02-motion.md)

## UIR-03 — shell

Adapt the workspace and remember layout. [detail](docs/instruction/UIR-03-shell.md)

## UIR-04 — analysis

Present engine states and live candidate lines. [detail](docs/instruction/UIR-04-analysis.md)

## UIR-05 — tree

Keep the selected branch visible across views. [detail](docs/instruction/UIR-05-tree.md)

## UIR-06 — logs

Integrate log drawers, console and notices. [detail](docs/instruction/UIR-06-logs.md)

## UIR-07 — dialogs

Refresh settings, palette and dialogs. [detail](docs/instruction/UIR-07-dialogs.md)

## UIR-08 — verification

Verify accessibility and live frame pacing. [detail](docs/instruction/UIR-08-verification.md)

## RT-05 — live-frame-pacing

Measure live delivery, drawing and presentation under motion. [detail](docs/instruction/RT-05-live-frame-pacing.md)
