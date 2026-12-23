# Slow engines were killed while they worked (2026-12-23)

**Status:** Active

**Related:** [PROTO-11](../todo/PROTO-11-libgomo-integration.md) ·
[Decision](../audit/2026-12-log.md#2026-12-23--slow-engine-replies)

## Prompt

Finish PROTO-11. A review of the new session against real engines found the bug
before release. `main` has no reply deadlines and is not affected.

## Root cause

Every expired reply deadline ended in the same place, which replaced the engine
process. An expired deadline only shows that the engine is slow, not that a
reply is lost.

- Rapfi 0.44.01 does not answer a query after a database fails to open. The
  session took the selection itself as proof of an open database, so it killed
  the engine three seconds after each query.
- Rapfi 0.43.02 is silent while it opens a file. The first query was still
  waiting after three seconds. The session killed the engine, selected the same
  file in the new one and killed that one too.
- Raw searches and profile commands used the same path. A long profile command
  lost its engine after three seconds.

## Fix

`src/engine/engine_session.cpp` now treats a late reply by what is waiting.

| Waiting for | When the deadline expires |
|---|---|
| Database query | Send the next command. Keep the engine |
| Move or profile command | Ask Rapfi with `ABOUT`, then wait twice as long. Suggest `!engine reload` at the second expiry |
| Stopped search, other engines | Replace the process only if it has replied before and no database may be open. An engine that accepts STOP gets a second, longer wait |

Rapfi ignores `ABOUT` during a search and handles everything else in order.
A reply therefore ends the wait, and a new libgomo adapter on the same process
takes over. The session counts the questions that can still be answered, so an
old reply cannot end a newer search.

The same review found three smaller faults in the unreleased session.

- With 64 commands waiting, further settings changes were dropped and the engine
  kept old settings. A waiting configuration is now replaced by the next one.
- STOP did not reach a running profile command.
- Blank engine lines filled the log. `EngineProcess::read` skips them again.

Raw commands such as `YXBALANCEONE` also start a search that the session does not
recognise. `main` has the same gap. [PROTO-12](../todo/PROTO-12-raw-search-commands.md)
tracks it.

## Verification

Seven new cases in `tests/test_proto11_session.cpp` cover slow, silent and
unopened databases, stopped searches on Rapfi and other engines, late `ABOUT`
replies, long commands and queued settings. The database case replaces one that
required a new process after a late query. Three more cases now expect the new
rules, and the reference transcript contains blank lines. Built against the
session before the fix, ten of the 28 PROTO-04 and PROTO-11 cases fail.

Both real engines ran the same script before and after the fix. It selects a
database and queries it, then either stops a search and plays or browses the
board. `slow` is a SQLite file, which neither engine can read. 0.43.02 needs
about 20 seconds to find that out and 0.44.01 rejects it at once.

| Engine and script | Engine processes before | After |
|---|---:|---:|
| 0.43.02, stop and play | 2 | 1 |
| 0.43.02, browse | 3 | 1 |
| 0.44.01, stop and play | 2 | 1 |
| 0.44.01, browse | 3 | 1 |

The runs above end after 8 or 16 seconds. In a 31-second run 0.43.02 finished
opening the file at 20.6 seconds, answered the waiting query and played the
waiting move. While browsing it answered all 45 queries.

A valid database is much faster. 0.44.01 read two million records in 0.4
seconds from memory, so a valid file has to be very large or on a slow disk to
reach the old limit.

Not verified: engines other than Rapfi, apart from the mock ones.
