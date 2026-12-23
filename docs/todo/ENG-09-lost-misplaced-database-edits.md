# ENG-09 — Fix lost and misplaced database edits on stop

**Status:** ✅ FIXED. All three cases send each edit to the right database or report it. See the [fix-log](../fix-log/2026-12-23-eng09-lost-misplaced-database-edits.md) for results on both Rapfi versions and the gaps that remain.
**Area:** `src/engine/engine_session.cpp`, `tests/test_eng06_shutdown.cpp`, `tests/mock_engine/session_peer.cpp`
**Priority:** P1
**Source:** ENG-06 review after PR #100, 2026-12-23
**Design:** none — scoped directly
**Depends on / relates to:** ENG-06, ENG-07
**Suggested tier:** [Model: Opus 5]

## Problem

ENG-06 sends queued database edits before the engine stops or reloads. Three
less common cases still go wrong. All three were reproduced at `5cc87a9`
through the engine controller.

1. **An edit is saved in the wrong database.** Open `old.db` and start a
   search. Run a `.ptc` command that sends `YXSETDATABASE` for `new.db`, add a
   label and stop. The switch is dropped and the label is saved in `old.db`.
   The log only says "Commands were not sent". Seen on Rapfi 0.43.02 and
   0.44.01.
2. **A failed load blocks later edits.** Load a folder as a database, which
   fails, then load a new file, which works. Add a label during a search and
   stop. The label is not sent. A stop with no edits at all warns that the save
   was not confirmed. Seen on Rapfi 0.43.02 and 0.44.01.
3. **Another engine is never told to save.** During a search, add a label,
   change a setting, add a second label and stop. The engine reads the first
   label and then `END`, with no save command. The warning names only the second
   label. Seen with the scripted test engine.

## Scope (in order)

1. Treat a custom command that switches, edits or saves a database like the
   same raw command.
2. Clear a failed load once a later switch has worked.
3. After a settings change, keep sending edits and the save to an engine that
   is not Rapfi.
4. Add a changelog line that also covers ENG-06, which has none.

## Scope boundary

- An engine that is not Rapfi still gets no edits after a database switch,
  because nothing shows whether the switch worked.
- Never send an edit twice.
- Leave the smaller gaps listed in the instruction for a separate decision.

## Reasoning

All three come from how the shutdown sorts queued work, so one change in the
same few functions covers them. Dropping every edit after a custom command was
rejected, because most custom commands do not touch the database.

## Knowledge

- [Implementation guidance](../instruction/ENG-09-lost-misplaced-database-edits.md)
- [ENG-06 fix-log](../fix-log/2026-12-23-eng06-database-safe-shutdown.md)
- [Recovery rules](../audit/2026-12-log.md#2026-12-23--reply-recovery-by-verified-engine)

## Acceptance criteria

- Case 1 leaves `old.db` unchanged. The label is saved in `new.db` or reported
  as not sent.
- Case 2 saves the label in the new file. A stop with no edits gives no warning.
- In case 3 the engine reads both labels and a save before `END`. The log says
  that the save was not confirmed.
- An edit after a switch that really failed is still held back and reported.
- Each case has a test that fails at `5cc87a9`.
