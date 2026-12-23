# PROTO-11 handoff (temporary, delete before the PR)

## State
- Branch proto-11/libgomo-integration holds all work. Nothing is pushed, there is no PR.
- The worktree was on tmpfs (/tmp/ranls-proto11). After a reboot run
  `git worktree prune`, then `git worktree add <path> proto-11/libgomo-integration`.
- Commit 92e48e7 is Codex's unfinished work. Clean Release build: 0 warnings, 6/6 ctest
  targets, 344 unit and 180 UI cases. No fix below has been written yet.
- The main checkout has uncommitted PROTO-11 planning docs that also exist on the branch.
  Compare them before pulling a merge.

## Blocking bug: reply deadlines kill healthy engines (src/engine/engine_session.cpp, deadline())
- Reproduced with real Rapfi 0.43.02: selecting a slow database and querying it got the
  engine killed at 3.00 s mid-load, and the load restarted.
- Rapfi 0.44.01 never sends DATABASE DONE after a failed select. databaseKnown_ is still set
  on Select, so by code reading each query is killed after 3 s. Session repro not confirmed.
- Raw searches (30 s) and awaited profile commands (3 s) use the same kill path.
- First config took up to 753 ms with a 3 GB hash. The stop deadline is 750 ms.

## Checked on 0.43.02 and 0.44.01
ABOUT is never answered mid-search. In 60 STOP+ABOUT races per build the reply always
followed the move. A rejected search leaves the engine idle and answering, with no move owed.
So a name="Rapfi" reply proves that no move is owed.

## Planned fix
1. Set databaseKnown_ only on REFRESH. Clear it on Select, Enable, Disable, raw and custom commands.
2. On expiry of a query, profile command, raw or timed search: send ABOUT, log once, wait longer. Never kill.
3. Stopped search: first expiry sends ABOUT, and a Rapfi reply releases the wait. Replace the child
   on the second expiry only if that search had printed progress, or for a generic peer.
4. Release by rebuilding only the libgomo adapter. Count ABOUTs typed by the user, so that an
   earlier reply cannot release a later search.
5. Send STOP during an awaited profile command. Skip blank lines again, as main does.
   Replace a Config already at the back of the queue (64 queued changes drop the newest).
6. Write failing tests first. The hold tests at lines 219, 463 and 488 of
   tests/test_proto11_session.cpp encode the old kill behaviour.
stopAsync keeps main's 2 s bound. The frame byte counter does not count idle lines (code reading).

## Still to do
- 20-PV panel pacing is unexplained: new 55.53/57.30/58.20 FPS, reference 59.93/60.00/59.17.
  Rerun on final code with managed, RANLS_ENGINE_BACKEND=legacy and reference runs interleaved.
- Rerun Release, ASan/UBSan, offline and RANLS_LIBGOMO_SOURCE_DIR builds, and live engines.
- docs/fix-log.md row, fix-log Verification section, Windows/macOS gaps, todo and TODO.md status,
  "Recover a session" and stop_timeout_ms in docs/libgomo.md. Then PR, squash-merge and sync.

## Evidence
Scripts and logs: /home/ngmint/.claude/projects/-run-media-ngmint-Data-Programming-Programming-C---ModifyCode-Rapfi-modif-June4-YixinBoard/proto11-evidence
Use a fresh database copy per run: 0.43.02 saved an empty database over my scratch copy on exit.
