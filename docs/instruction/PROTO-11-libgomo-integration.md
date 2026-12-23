# PROTO-11 — Full libgomo integration

Read the [task](../todo/PROTO-11-libgomo-integration.md) and
[design](../../features/libgomo-integration/planning.md). Keep each stage
testable. Record the pinned revisions, transcripts and test commands in the
implementation report. An upstream unit test alone cannot establish RANLS parity.

## 1. Establish the baseline and build

- Capture sent lines, stdout, stderr, public signals and final GameState for
  the same positions in the current app. Use tests/mock_engine and small
  fixtures with asymmetric coordinates, board edges and several board sizes.
- Package gomo::gomocup and its dependency closure, profile files and generated
  headers. Exercise both bundled and RANLS_LIBGOMO_SOURCE_DIR builds from
  empty build directories. Run the installed binary outside the source tree.
  Check compiler support for C++23 and retain C++20 on the application.
- Keep the existing protocol test seam. Introduce a private session interface
  for asynchronous operations since IEngineProtocol currently returns strings.
  Route construction through one factory in the engine layer.

## 2. Prove transport and shutdown independently

- Adapt src/engine/engine_process.cpp to the Transport contract. Connect
  GomocupEngine once per child. Keep MainWindow's sent-line log and running
  state via the controller. Verify working directory, arguments, UTF-8 paths,
  partial lines, CRLF, EOF without newline and independent stderr floods.
- Preserve writeLines ordering across BOARD and YXBOARD through DONE.
  Test full pipes, a failed write mid-block, close during startup, graceful
  END, forced termination, reload and destruction with callbacks pending.
  Bound shutdown with a test timeout. Report exit once and invalidate the
  previous session before starting another.
- Marshal owned events to the main context. Never call GTK or GameState from
  a worker. Preserve the last update under throttling. Run test_eng01_engine_state,
  test_rt01_throttle and test_ux09_apply_invalid_engine_path.

## 3. Transfer request scheduling

- Compare generated scripts for YXSHOWINFO before START, rules, time and node
  limits, hash units, threads, SHOW_DETAIL and last-write custom overrides.
  Test empty and populated boards, BOARD, YXBOARD, YXNBEST and YXANALZ.
  Use EnginePort for searches and CommandPort for commands with explicit
  completion. Keep raw writes inside the session and reject invalid lines.
- Run STOP and YXSTOP separately against compatible peers. Record terminal
  replies by search intent. Exercise analysis → stop → database → play,
  repeated stop, position changes, missing terminal replies and force while
  busy. A delayed reply must never place a stone or release the wrong request.
  Use test_proto04_stop_flush_race and both test_proto07_yxanalz suites.
- Check recoverable ERROR, fatal errors, Busy and timeout explicitly. Avoid
  simultaneous scheduling by EngineController and GomocupEngine. Remove
  pendingStopFlush_ only after equivalent behavior is demonstrated.

## 4. Migrate parsing and extensions

- Use profile::load, validate errors and unknown lines, then compose frames,
  custom rules and the built-in parser. Prove profile-only extension with a
  mock command accepting an integer and returning a typed custom event.
  Verify help, logging, collisions, reload and .ptc v1 commands and replies.
- Replay ranked MESSAGE mixed with INFO PV through PV DONE, partial frames,
  changing NUMPV, BESTLINE, SELDEPTH, NPS/SPEED, TIME/TOTALTIME and mate/draw.
  Preserve numeric row/column versus point labels. Compare per-row visits
  with total nodes and verify stable rounds, shrinking lists and stale resets.
- Map REALTIME BEST, POS, DONE, LOST, REFRESH, PV and VAL to existing overlay
  signals. Preserve the final analysis flush. Check test_gomocup_protocol,
  test_proto03_protocol_extension, test_proto05_incremental_stream,
  test_proto06_analysis_overlay and test_proto09_stable_rounds.
- Move database selection, query, label/text edit, deletion and save out of
  raw command assembly in src/command/command_dispatcher.cpp and the controller.
  Test REFRESH, rows, DONE, malformed rows, packed labels and comments with
  spaces. Use a disposable database. Never retry a mutation after a timeout.

## 5. Switch and retire

Compare independent sessions against the reference fixtures. Run the full
CTest suite under Xvfb on Linux, native platform checks, ASan/UBSan and
live Rapfi searches with SHOW_DETAIL 0–3. Record engine version and profile,
4/20 PV pacing, stop latency and final delivery. Verify a profile-free
Gomocup peer. Keep a rollback switch until parity is demonstrated. Then
remove redundant scripts, parsers, queues and direct pipe access, retain
the fixtures and document profile syntax, install locations and recovery.
