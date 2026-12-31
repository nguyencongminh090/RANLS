# TODO

Index for tracked work. See `CLAUDE.md` ("Process model") and `.claude/rules/tracking-files.md`
for the full convention before editing this file.

- **Backlog** — prioritized, not yet committed to a sprint.
- **Active** — committed to the current sprint (see `docs/sprint/current.md`).
- **Completed** — shipped items, kept only as links to their detail files. Per-sprint context
  (goal, committed `CODE`s, burndown, roll-overs) lives in `docs/sprint/archive/sprint-*.md`;
  per-fix detail in `docs/fix-log.md`; non-bug decisions in `docs/audit.md`.

Each line links to its detail file at `docs/todo/<CODE>-<slug>.md`. `CODE` = a 2-5 letter
feature-area prefix + running number. `✅` marks a finished item, `⛔` a superseded one — see
`.claude/rules/tracking-files.md` for the index/detail sync rule.

Prefix legend: `UIR` analysis workspace redesign · `RT` realtime pipeline · `STATE` state lifetime · `PROTO` engine protocol ·
`ENG` engine lifecycle · `NAV` navigation · `UI` display logic · `UX` usability · `TEST` harness ·
`CLEAN` hygiene · `IO` game persistence · `DOC` documentation · `TOOL` repo tooling ·
`REL` release/versioning · `PORT` cross-platform portability · `ANLZ` analyze mode ·
`RDB` `.rdb` save format · `NAME` app naming · `CONS` engine-log command console · `ARCH` architecture/layering refactors · `PAL` command palette (Ctrl+K) · `I18N` UI language / localisation.

---

## Active

- ✅ **UIR-01.** Unify GTK and Cairo theme roles. [Model: Sonnet 5] [Owner: Codex] — [detail](docs/todo/UIR-01-theme.md) · [instruction](docs/instruction/UIR-01-theme.md)
- ✅ **UI-29.** Remove fade-in/fade-out of the analysis marks on the board. [Model: Sonnet 5.5] — [detail](docs/todo/UI-29-remove-board-fade.md)
- ✅ **NAME-03.** Use the ranls-minimal logo as the application icon — [detail](docs/todo/NAME-03-app-icon.md)
- ✅ **NAME-02.** README title and RANLS logo files — [detail](docs/todo/NAME-02-readme-branding.md)
- ✅ **UI-30.** Visual tree without move text, with curved edges. [Model: Sonnet 5.6] — [detail](docs/todo/UI-30-tree-nodes.md)
- ✅ **UI-32.** Modern current-line move table. [Model: Sonnet 5.6] — [detail](docs/todo/UI-32-move-table.md)
- ✅ **UI-33.** Compact engine controls and icon tabs for the tree and logs — [detail](docs/todo/UI-33-compact-controls-and-icon-tabs.md)

## Backlog

- 🔲 **PROTO-15.** Remove taken-back stones from a basic engine's board. Affects the `gomocup` profile. [Model: Sonnet 5] — [detail](docs/todo/PROTO-15-taken-back-stones-basic-engine.md)

- 🔲 **PROTO-12.** Track searches started by raw commands. [Model: Opus] — [detail](docs/todo/PROTO-12-raw-search-commands.md)

- 🔲 **PROTO-13.** Remove the legacy engine backend after native Windows and macOS checks. [Model: Sonnet 5] — [detail](docs/todo/PROTO-13-retire-legacy-backend.md)

- **UX-11.** Check stale board tooltips during live search. [Model: Sonnet 5] — [detail](docs/todo/UX-11-live-board-tooltip.md)

- ✅ **PORT-04.** Verify strict C++20 Windows math constants in Cairo widgets. [Model: Sonnet 5] — [detail](docs/todo/PORT-04-strict-mingw-math.md)

- **PORT-05.** Fix Windows test-target compile failures (`windows.h` macro clashes). [Model: Sonnet 5] — [detail](docs/todo/PORT-05-windows-test-target-macro-clashes.md)


- 🔲 **PROTO-08.** `.ptc` v2: basic functions for extension authors (pure functions, narrow arithmetic, board sinks; design gate — `features/protocol-extension-v2/` Q10–Q18 OPEN). [Model: Opus] — [detail](docs/todo/PROTO-08-ptc-v2-basic-functions.md)

Filed 2026-12-23 from the ENG-06 and ENG-07 reviews: ENG-09, ENG-10, PROTO-14. Filed the same day from PROTO-14: PROTO-15.

Filed 2026-11-04 from the PROTO-03 review (user question) — design not yet resolved; not pulled into a sprint.


Filed 2026-10-08 from the I18N-06 visual pass (`docs/audit/2026-10-log.md` (2026-10-08 "Vietnamese UI visual verification")): I18N-07, UX-09 — **pulled into Sprint 27 Active 2026-10-08** (see docs/sprint/current.md).

Filed 2026-10-08 from the Sprint 25 follow-ups: I18N-05, I18N-06 — **pulled into Sprint 26 Active 2026-10-08** (see docs/sprint/current.md).


PAL-04 (filed 2026-10-08 from the Sprint 23 follow-up discussion) — **pulled into Sprint 24 Active 2026-10-08** (see `docs/sprint/current.md`).


Filed 2026-10-08 from `features/ui-language/` (Q1–Q11 resolved the same day): I18N-01/02/03 — **pulled into Sprint 24 Active 2026-10-08**; I18N-04 **pulled into Sprint 25 Active 2026-10-08** (see `docs/sprint/current.md`).


Filed 2026-10-08 from `features/command-palette/` (user request; Q1–Q10 resolved the same day): PAL-01/02/03 — **pulled into Sprint 23 Active 2026-10-08** (see `docs/sprint/current.md`).

Filed 2026-10-06 from [board marks review audit](docs/audit/2026-10-06-board-marks-ux-review.md) — UI-16/17/18 shipped 2026-10-06 outside a sprint (PRs #46–#48, see Completed); UX-07 and UX-08 **pulled into Sprint 22 Active 2026-10-06** (see `docs/sprint/current.md`).

Filed 2026-10-05 from [architecture review audit](docs/audit/2026-10-05-architecture-review.md) — ARCH-01 and ARCH-03 **pulled into Sprint 20 Active 2026-10-05** (see `docs/sprint/current.md`). ARCH-02 design resolved 2026-10-06 (`features/extract-mainwindow-orchestration/`); split into ARCH-04 / ARCH-02 / ARCH-05 and **pulled into Sprint 21 Active 2026-10-06** (see `docs/sprint/current.md`).

Filed 2026-09-07 from `docs/notes/2026-09-07-pv-multipv-display-root-cause.md`: PROTO-05 — pulled into Sprint 17 Active 2026-09-07 (shipped, PR #32).
Filed 2026-09-08 from `docs/notes/2026-09-08-refyxb-multipv-rendering.md`: PROTO-06 — **pulled into Sprint 18 Active 2026-09-08** (see `docs/sprint/current.md`).
Filed 2026-09-09 from this session's YXANALZ feasibility discussion (Rapfi_V2 `docs/rules/YXANALZ-user-root-candidates.md`): PROTO-07 — design resolved 2026-09-09 (8 questions), **pulled into Sprint 19 Active 2026-09-09** (see `docs/sprint/current.md`).
Filed 2026-09-09 from this session (user request right after PROTO-07 merged): CONS-03 — `!help` doc for `!yxAnalz` / YXANALZ; **pulled into Sprint 19 Active 2026-09-09** (see `docs/sprint/current.md`).

Filed 2026-11-18 from the user's main-window screenshot and UI design discussion: UX-10 — **pulled into Sprint 28 Active 2026-11-18** (see `docs/sprint/current.md`).

## Completed

Shipped in Sprints 1–16 (all archived in `docs/sprint/archive/`):

- ✅ **RT-01.** throttle the engine→UI analysis signal — [detail](docs/todo/RT-01-throttle-analysis-signal.md)
- ✅ **RT-02.** engine log unbounded / per-line writes / gutter desync — [detail](docs/todo/RT-02-engine-log-unbounded.md)
- ✅ **RT-03.** PVView rebuild breaks board PV ghost-stone hover — [detail](docs/todo/RT-03-pvview-rebuild-breaks-hover.md)
- ✅ **RT-04.** tree views full-rebuild per line; O(n²) layoutTree — [detail](docs/todo/RT-04-tree-views-full-rebuild.md)
- ✅ **STATE-01.** stale analysis survives position change — [detail](docs/todo/STATE-01-stale-analysis-after-position-change.md)
- ✅ **STATE-02.** settings dialog drops multiPV / customParams — [detail](docs/todo/STATE-02-settings-dialog-drops-config-fields.md)
- ✅ **STATE-03.** `currentPVs_` never shrinks; garbage empty rows — [detail](docs/todo/STATE-03-currentpvs-never-shrinks.md)
- ✅ **STATE-04.** rule and board size not persisted across launches — [detail](docs/todo/STATE-04-rule-and-board-size-not-persisted.md)
- ✅ **PROTO-01.** Gomocup parser hardening (OOB / unbounded NUMPV / coords) — [detail](docs/todo/PROTO-01-parser-hardening.md)
- ✅ **PROTO-02.** hardcoded board size 15 in coord parsing / readout / stars — [detail](docs/todo/PROTO-02-hardcoded-board-size-15.md)
- ✅ **PROTO-03.** open protocol extension (`.ptc` runtime commands) — [detail](docs/todo/PROTO-03-open-protocol-extension.md)
- ✅ **ENG-01.** engine state honesty + non-blocking stop — [detail](docs/todo/ENG-01-engine-state-honesty-and-blocking-stop.md)
- ✅ **ENG-02.** interrupted engine auto-play reverts to manual analyze — [detail](docs/todo/ENG-02-engine-play-interrupted-reverts-to-manual.md)
- ✅ **ENG-03.** orphaned engine on crash / WM close (close-request + PDEATHSIG) — [detail](docs/todo/ENG-03-orphaned-engine-on-crash-or-wm-close.md)
- ✅ **NAV-01.** `undoAll`/`redoAll` flood engine and UI per ply — [detail](docs/todo/NAV-01-undoall-floods-engine-and-ui.md)
- ✅ **UI-01.** win-rate graph off-by-one attribution; unrecorded evals — [detail](docs/todo/UI-01-winrate-attribution-errors.md)
- ✅ **UI-02.** tree Table/Tree view parity (click-to-jump, current path) — [detail](docs/todo/UI-02-tree-view-parity.md)
- ✅ **UI-03.** selected rule not visible on the board — [detail](docs/todo/UI-03-rule-not-visible-on-board.md)
- ✅ **UI-04.** PV view appends lines across positions — [detail](docs/todo/UI-04-pv-view-appends-across-positions.md)
- ✅ **UI-05.** engine log direction tag → fixed-width non-copyable gutter — [detail](docs/todo/UI-05-engine-log-direction-gutter-column.md)
- ✅ **UI-06.** repurpose "Analysis" menu → "Engine plays" (`MatchConfig`) — [detail](docs/todo/UI-06-analysis-menu-duplicate-repurpose-to-player-assignment.md)
- ✅ **UI-07.** PV panel still accumulates a stale row per position — [detail](docs/todo/UI-07-pv-panel-still-accumulates-across-positions.md)
- ✅ **UI-08.** remove empty-state placeholder text (partial UX-01 reversal) — [detail](docs/todo/UI-08-remove-empty-state-placeholder-text.md)
- ✅ **UI-09.** WinGraph SingleSide=Black; thicker high-contrast line — [detail](docs/todo/UI-09-wingraph-single-side-black-and-thicker-line.md)
- ✅ **UI-10.** engine log not sticky-to-bottom during analysis — [detail](docs/todo/UI-10-engine-log-not-sticky-to-bottom-during-analysis.md)
- ✅ **UI-11.** About window rewrite — [detail](docs/todo/UI-11-about-window-rewrite.md)
- ✅ **UI-12.** move log not sticky-to-bottom (Overlay breaks Scrollable) — [detail](docs/todo/UI-12-move-log-not-sticky-to-bottom.md)
- ✅ **UI-13.** WinGraph record eval regardless of side — [detail](docs/todo/UI-13-wingraph-record-eval-regardless-of-side.md)
- ✅ **UI-15.** move log sticky-bottom races GTK4 kinetic-scroll animation — [detail](docs/todo/UI-15-move-log-scroll-races-kinetic-animation.md)
- ✅ **UX-01.** empty states for blank panels — [detail](docs/todo/UX-01-empty-states.md)
- ✅ **UX-02.** settings dialog engine-path validation — [detail](docs/todo/UX-02-settings-validation.md)
- ✅ **UX-03.** accessibility + confirm before destroying a game — [detail](docs/todo/UX-03-accessibility-and-destructive-actions.md)
- ✅ **UX-04.** board rendering at the extremes of the 5–22 range (investigation) — [detail](docs/todo/UX-04-board-size-ergonomics.md)
- ✅ **UX-05.** `Gtk::Paned` divider doesn't restore on window regrow — [detail](docs/todo/UX-05-paned-resize-does-not-restore.md)
- ✅ **UX-06.** settings "UI Setting" section broken/unclear + reorganise — [detail](docs/todo/UX-06-settings-dialog-ui-section-broken-and-unclear.md)
- ✅ **TEST-01.** test infrastructure — [detail](docs/todo/TEST-01-test-infrastructure.md)
- ✅ **CLEAN-01.** leaked dialogs, dead signals, debug output, dup constant — [detail](docs/todo/CLEAN-01-dialog-leaks-and-dead-code.md)
- ✅ **CLEAN-02.** build artifacts + `.gitignore` — [detail](docs/todo/CLEAN-02-build-artifacts-and-gitignore.md)
- ✅ **IO-01.** implement Load/Save Game (were empty stubs) — [detail](docs/todo/IO-01-load-save-game.md)
- ✅ **DOC-01.** README GTK3→GTK4 mismatch — [detail](docs/todo/DOC-01-readme-gtk-mismatch.md)
- ✅ **TOOL-01.** wire `check-tracking-sync.js` as a Stop hook — [detail](docs/todo/TOOL-01-wire-tracking-sync-hook.md)
- ✅ **TOOL-02.** `check-task-structure.js` recognise `🔲`/`🚧` markers — [detail](docs/todo/TOOL-02-check-task-structure-markers.md)
- ✅ **TOOL-03.** `check-task-structure.js` handle `⛔`/SUPERSEDED lines — [detail](docs/todo/TOOL-03-superseded-marker-lines.md)
- ✅ **REL-01.** root `CHANGELOG.md` + release checklist + `v0.1.0` — [detail](docs/todo/REL-01-changelog-and-release-checklist.md)
- ✅ **REL-02.** single-source the version string (`configure_file` → `version.h`) — [detail](docs/todo/REL-02-version-string-single-source.md)
- ✅ **NAME-01.** app-wide rename → `RANLS` — [detail](docs/todo/NAME-01-app-wide-rename-ranls.md)
- ✅ **ANLZ-01.** continuous Analyze Mode (full WinGraph coverage) — [detail](docs/todo/ANLZ-01-continuous-analyze-mode.md)
- ⛔ **ANLZ-03. SUPERSEDED** by RDB-01/02/03 (goal carried into RDB-03) — [detail](docs/todo/ANLZ-03-persist-winrate-in-save-file.md)
- ✅ **ANLZ-04.** WinGraph dashed "bridge" segment across NaN gaps — [detail](docs/todo/ANLZ-04-wingraph-bridge-nan-gaps.md)
- ✅ **ANLZ-05.** Analyze Mode: never auto-move; accept mid-search clicks — [detail](docs/todo/ANLZ-05-analyze-mode-no-automove-allow-mid-search-moves.md)
- ✅ **ANLZ-06.** Analyze Mode search plays a stray move (`SearchIntent` gate) — [detail](docs/todo/ANLZ-06-analyze-mode-search-plays-stray-move.md)
- ✅ **ANLZ-07.** Analyze Mode restart busy-loop (`analysisConverged()`) — [detail](docs/todo/ANLZ-07-analyze-mode-restart-busy-loop.md)
- ✅ **RDB-01.** `.rdb` container framing + codec + `GameGraph` DTO — [detail](docs/todo/RDB-01-rdb-container-and-codec.md)
- ✅ **RDB-02.** wire `.rdb` into Save/Open; `.yxgame` import-only — [detail](docs/todo/RDB-02-wire-rdb-into-save-open.md)
- ✅ **RDB-03.** persist + restore per-node analysis end-to-end (closes ANLZ-03) — [detail](docs/todo/RDB-03-persist-restore-node-analysis.md)
- ✅ **PORT-01.** Tier-1 Windows build/runtime fixes (guarded) — [detail](docs/todo/PORT-01-cross-platform-build-and-runtime.md)
- ✅ **PORT-02.** bundle `style.css` via GResource — [detail](docs/todo/PORT-02-bundle-style-css-via-gresource.md)
- ✅ **PORT-03.** native MSVC build + portable test harness (`mock_engine`) — [detail](docs/todo/PORT-03-msvc-build-and-portable-test-harness.md)
- ✅ **CONS-01.** Engine Log command entry: AutoComplete (popover + ghost-text) — [detail](docs/todo/CONS-01-console-command-autocomplete.md) · [instruction](docs/instruction/CONS-01-console-command-autocomplete.md)
- ✅ **CONS-02.** Engine Log command entry: AutoCorrect (missing `!`, case, "did you mean") — [detail](docs/todo/CONS-02-console-syntax-autocorrect.md) · [instruction](docs/instruction/CONS-02-console-syntax-autocorrect.md)

Sprint 17:

- ✅ **PROTO-05.** enable engine incremental analysis stream (YXSHOWINFO + configurable `INFO SHOW_DETAIL`) — [detail](docs/todo/PROTO-05-enable-incremental-analysis-stream.md) · [instruction](docs/instruction/PROTO-05-enable-incremental-analysis-stream.md)

Sprint 18:

- ✅ **PROTO-06.** replace the analysis board overlay with the Yixin-Board live per-cell model (winrate/mate tags from `INFO PV DONE` + `REALTIME` `LOST`/`BEST`/`REFRESH`, live-only, two View toggles; deletes `candidateMoves` / `drawCandidateMoves`) — [detail](docs/todo/PROTO-06-port-realtime-feed-to-board.md) · [instruction](docs/instruction/PROTO-06-port-realtime-feed-to-board.md)

Sprint 19:

- ✅ **PROTO-07.** native `!yxAnalz` console command — analyze an explicit allow-list of root moves (Rapfi `YXANALZ`). First-class feature (not `.ptc`). Alphabetic move text only (numeric `x,y` deferred — `parseMovesText` out of bounds to change). — [detail](docs/todo/PROTO-07-yxanalz-root-move-allowlist.md) · [instruction](docs/instruction/PROTO-07-yxanalz-root-move-allowlist.md)
- ✅ **CONS-03.** `!help` documents `!yxAnalz` / YXANALZ as an engine-protocol extension (needs a supporting engine; real interruptible search; places no stone; alphabetic move text only). Help-text only, no behaviour change. Follow-on to PROTO-07. — [detail](docs/todo/CONS-03-help-doc-yxanalz-protocol-extension.md) · [instruction](docs/instruction/CONS-03-help-doc-yxanalz-protocol-extension.md)
- ✅ **DOC-02.** standardize `CLAUDE.md` — hard-rules section, GTK4 fix, bug-fix/sprint workflows moved to path-scoped `.claude/rules/`, GitHub model to the `github` skill (filed + done 2026-10-05, no sprint) — [detail](docs/todo/DOC-02-standardize-claude-md.md)

Sprint 20:

- ✅ **ARCH-01.** Break the model ↔ engine include cycle (move analysis data types into `model/`) [2 pts] — [detail](docs/todo/ARCH-01-break-model-engine-include-cycle.md)
- ✅ **ARCH-03.** Narrow `CommandContext` + split `registerBuiltins()` [3 pts] — [detail](docs/todo/ARCH-03-narrow-command-context-split-dispatcher.md)

Sprint 21:

- ✅ **ARCH-04.** Characterization tests for analyze / auto-move behavior (tests only, before any extraction) [2 pts] — [detail](docs/todo/ARCH-04-characterize-analyze-autoplay-behavior.md) · [instruction](docs/instruction/ARCH-04-characterize-analyze-autoplay-behavior.md)
- ✅ **ARCH-02.** Extract `AnalysisCoordinator` (analyze-restart / auto-move / ENG-02 revert) out of `MainWindow` into `src/engine/` [4 pts] — [detail](docs/todo/ARCH-02-extract-analysis-coordination-from-mainwindow.md) · [instruction](docs/instruction/ARCH-02-extract-analysis-coordination-from-mainwindow.md)
- ✅ **ARCH-05.** Extract GTK-free `GameFileService` (save/load logic) out of `MainWindow` [2 pts] — [detail](docs/todo/ARCH-05-extract-game-file-service.md) · [instruction](docs/instruction/ARCH-05-extract-game-file-service.md)

Shipped 2026-10-06 outside a sprint (bug fixes from the board marks review, PRs #46–#48):

- ✅ **UI-16.** hover and PV ghost stones draw over occupied cells — [detail](docs/todo/UI-16-hover-and-pv-ghost-draw-over-occupied-cells.md)
- ✅ **UI-17.** BoardRenderer layers leak Cairo state (font face) — [detail](docs/todo/UI-17-renderer-cairo-state-leak.md)
- ✅ **UI-18.** best-move mark hidden whenever a winrate tag is shown — [detail](docs/todo/UI-18-best-move-mark-hidden-by-winrate-tag.md)

Sprint 22:

- ✅ **UX-07.** redesign board mark language (engine / database / variant / best) — size L, design gate `features/board-marks/` first — [detail](docs/todo/UX-07-board-mark-visual-language.md) (PR #49)
- ✅ **UX-08.** board hover crosshair, margin highlight, mark tooltips (after UX-07) — [detail](docs/todo/UX-08-board-hover-crosshair-and-tooltips.md) (PR #50)
- ✅ **UI-21.** modern chrome: icon header bar, hamburger menu, CSS tokens — size L, design gate `features/modern-ui/` — [detail](docs/todo/UI-21-modern-chrome-icons-css.md)

Sprint 23:

- ✅ **PAL-01.** Pure en/vi search engine (BM25F) + shared dataset + Whoosh benchmark — [detail](docs/todo/PAL-01-palette-search-engine-and-benchmark.md) · [instruction](docs/instruction/PAL-01-palette-search-engine-and-benchmark.md)
- ✅ **PAL-02.** Ctrl+K overlay + action/`!`-command registries — [detail](docs/todo/PAL-02-palette-overlay-ui-and-registries.md) · [instruction](docs/instruction/PAL-02-palette-overlay-ui-and-registries.md)
- ✅ **PAL-03.** Declarative settings registry so settings are searchable — [detail](docs/todo/PAL-03-settings-registry-for-palette.md) · [instruction](docs/instruction/PAL-03-settings-registry-for-palette.md)

Sprint 24:

- ✅ **PAL-04.** Palette: UI items vs console commands + scope prefixes `!` / `>` / `@` — [detail](docs/todo/PAL-04-palette-scoped-search-syntax.md) · [instruction](docs/instruction/PAL-04-palette-scoped-search-syntax.md)
- ✅ **I18N-01.** GTK-free TSV catalog loader `i18n::tr` + lint tests — [detail](docs/todo/I18N-01-catalog-loader-and-lint.md) · [instruction](docs/instruction/I18N-01-catalog-loader-and-lint.md)
- ✅ **I18N-02.** Wrap UI strings in `tr()` + Vietnamese catalog + live refresh — [detail](docs/todo/I18N-02-wire-ui-strings.md) · [instruction](docs/instruction/I18N-02-wire-ui-strings.md)
- ✅ **I18N-03.** Language setting (System/English/Tiếng Việt), persistence, system default — [detail](docs/todo/I18N-03-language-setting-and-persistence.md) · [instruction](docs/instruction/I18N-03-language-setting-and-persistence.md)

Sprint 25:

- ✅ **UI-22.** About dialog: "Links & protocol" heading renders blank — [detail](docs/todo/UI-22-about-links-protocol-heading-blank.md) · [instruction](docs/instruction/UI-22-about-links-protocol-heading-blank.md)
- ✅ **I18N-04.** UI language: palette titles from the catalog (display follows UI language; search stays bilingual) — [detail](docs/todo/I18N-04-palette-titles-from-catalog.md)

Sprint 26:

- ✅ **I18N-05.** Escape translated text before Pango markup in `makeValueLabel` (hardening; same class as UI-22). [Model: Sonnet] — [detail](docs/todo/I18N-05-escape-translated-text-in-value-label-markup.md)
- ✅ **I18N-06.** Visual verification pass of the Vietnamese UI (palette live switch, `!` view, engine-on states, Settings row). Verification only; defects become new CODEs. [Model: Sonnet] — [detail](docs/todo/I18N-06-vietnamese-ui-visual-verification.md)

Sprint 27:

- ✅ **I18N-07.** Confirm dialogs show English Yes/No under `vi` (`YES_NO` stock labels). [Model: Sonnet] — [detail](docs/todo/I18N-07-confirm-dialog-yes-no-buttons-not-translated.md) · [instruction](docs/instruction/I18N-07-confirm-dialog-yes-no-buttons-not-translated.md)
- ✅ **UX-09.** Settings Apply is disabled on every tab while the engine path is invalid (blocks Language/Theme; design resolved 2026-11-12: option (a)). [Model: Sonnet] — [detail](docs/todo/UX-09-apply-disabled-when-engine-path-invalid.md) · [instruction](docs/instruction/UX-09-apply-disabled-when-engine-path-invalid.md)
- ✅ **UI-23.** Typography and layout polish: CSS type roles, tabular numerals, wrapping engine stats, Pango graph labels, BoardView min size (fixes a GtkPaned measure warning). Added 2026-11-11 on user request. [Model: Opus] — [detail](docs/todo/UI-23-typography-and-layout-polish.md) · [instruction](docs/instruction/UI-23-typography-and-layout-polish.md)
- ✅ **UI-24.** Engine Log gutter clipped the "MESSAGE" tag: size request included CSS padding/border; now `set_content_width`. Pulled in 2026-11-12 on user request. [Model: Opus] — [detail](docs/todo/UI-24-engine-log-gutter-tag-clipped.md)
- ✅ **UI-26.** Plain outlined PV labels on the board (no dark plates) and a cleaner board style. [Model: Opus 5.5] — [detail](docs/todo/UI-26-board-visuals.md)
- ✅ **PROTO-09.** Stable realtime winrate on the board in every Rapfi message mode: one PV-round model for INFO+MESSAGE (no PV-list collapse), MCTS ucilike/normal fields, round-based tag cleanup, eased board overlay. Pulled in 2026-11-12 on user request. [Model: Opus] — [detail](docs/todo/PROTO-09-stable-realtime-winrate.md)

Sprint 28:

- ✅ **UX-10.** Design the analysis workspace for a new game and live analysis. [Model: Sonnet 5] — [detail](docs/todo/UX-10-analysis-workspace-design.md) · [instruction](docs/instruction/UX-10-analysis-workspace-design.md) (PR #72)
- ✅ **UIR-02.** Coordinate motion and reduced motion. [Model: Sonnet 5] [Owner: Codex] — [detail](docs/todo/UIR-02-motion.md) · [instruction](docs/instruction/UIR-02-motion.md) (PR #75)
- ✅ **UIR-03.** Adapt the workspace and remember layout. [Model: Opus 5] [Owner: Codex] — [detail](docs/todo/UIR-03-shell.md) · [instruction](docs/instruction/UIR-03-shell.md) (PR #76)
- ✅ **UIR-04.** Present engine states and live candidate lines. [Model: Opus 5] [Owner: Codex] — [detail](docs/todo/UIR-04-analysis.md) · [instruction](docs/instruction/UIR-04-analysis.md) (PR #77)
- ✅ **UIR-05.** Keep the selected branch visible across views. [Model: Sonnet 5] [Owner: Codex] — [detail](docs/todo/UIR-05-tree.md) · [instruction](docs/instruction/UIR-05-tree.md) (PR #78)
- ✅ **UIR-06.** Integrate log drawers, console and notices. [Model: Sonnet 5] [Owner: Codex] — [detail](docs/todo/UIR-06-logs.md) · [instruction](docs/instruction/UIR-06-logs.md) (PR #79)
- ✅ **UIR-07.** Refresh settings, palette and dialogs. [Model: Sonnet 5] [Owner: Codex] — [detail](docs/todo/UIR-07-dialogs.md) · [instruction](docs/instruction/UIR-07-dialogs.md) (PR #80)
- ✅ **UIR-08.** Verify accessibility and live frame pacing. [Model: Opus 5] [Owner: Codex] — [detail](docs/todo/UIR-08-verification.md) · [instruction](docs/instruction/UIR-08-verification.md) (PR #81)
- ✅ **UI-27.** The board keyboard cursor stays hidden until an arrow key is used. [Model: Opus 5.5] — [detail](docs/todo/UI-27-idle-cursor.md)
- ✅ **UI-28.** Remove "A · B · C" separator chains from UI text. [Model: Sonnet 5.5] — [detail](docs/todo/UI-28-separator-chains.md) (PR #84)
- ✅ **RT-05.** Restore sustained live frame pacing. [Model: Opus 5] — [detail](docs/todo/RT-05-live-frame-pacing.md) · [instruction](docs/instruction/RT-05-live-frame-pacing.md) (PRs #85, #93, #95)
- ✅ **PROTO-10.** Use PyGomo's libgomo parser for engine output. [Model: Opus 5] [Owner: Codex] — [detail](docs/todo/PROTO-10-libgomo-parser.md) · [instruction](docs/instruction/PROTO-10-libgomo-parser.md) (PR #96)
- ✅ **PROTO-11.** Integrate libgomo across the Gomocup engine session. [Model: Opus 5] [Owner: Codex] — [detail](docs/todo/PROTO-11-libgomo-integration.md) · [instruction](docs/instruction/PROTO-11-libgomo-integration.md) (PR #97)
- ✅ **ENG-04.** Drain both engine output pipes during shutdown. [Model: Sonnet 5] — [detail](docs/todo/ENG-04-drain-shutdown-pipes.md) · [instruction](docs/instruction/ENG-04-drain-shutdown-pipes.md) (PR #98)
- ✅ **ENG-05.** Report each engine exit once with its cause. [Model: Opus 5] — [detail](docs/todo/ENG-05-engine-exit-reporting.md) · [instruction](docs/instruction/ENG-05-engine-exit-reporting.md) (PR #99)
- ✅ **ENG-06.** Preserve pending database edits on stop and reload. [Model: Opus 5] [Owner: Codex] — [detail](docs/todo/ENG-06-database-safe-shutdown.md) · [instruction](docs/instruction/ENG-06-database-safe-shutdown.md) (PR #100)
- ✅ **ENG-07.** Choose reply recovery by engine profile. [Model: Opus 5] [Owner: Codex] — [detail](docs/todo/ENG-07-engine-recovery-policy.md) · [instruction](docs/instruction/ENG-07-engine-recovery-policy.md) (PR #101)
- ✅ **ENG-09.** Fix lost and misplaced database edits on stop. [Model: Opus 5] — [detail](docs/todo/ENG-09-lost-misplaced-database-edits.md) · [instruction](docs/instruction/ENG-09-lost-misplaced-database-edits.md) (PR #102)
- ✅ **ENG-10.** Close the window on the first try without an engine. [Model: Sonnet 5] — [detail](docs/todo/ENG-10-first-window-close-ignored.md) (PR #103)
- ✅ **PROTO-14.** Clear the engine's board before its first move. [Model: Sonnet 5] — [detail](docs/todo/PROTO-14-clear-board-before-first-move.md) (PR #104)
- ✅ **ENG-08.** Show delayed engine replies and offer recovery actions. [Model: Opus 5] — [detail](docs/todo/ENG-08-engine-health.md) · [instruction](docs/instruction/ENG-08-engine-health.md) (PR #105)
- ✅ **DOC-03.** Refresh agent configuration — [detail](docs/todo/DOC-03-refresh-agent-configuration.md) (PR #106)
