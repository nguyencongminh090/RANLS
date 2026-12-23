# Send each database edit to the right database on stop (2026-12-23)

**Status:** Active
**Related:** [ENG-09](../todo/ENG-09-lost-misplaced-database-edits.md), [ENG-06 fix-log](2026-12-23-eng06-database-safe-shutdown.md)

## Root cause

A stop or reload decides for each waiting command whether to send it. Three of
those decisions were wrong.

1. Every custom command was queued as a plain command, and a stop drops those.
   The label behind a custom switch was kept, so it went to the database that
   was still open.
2. Only `MESSAGE DATABASE LOAD DONE` ended a failed load. Rapfi does not print
   that line for a new file, so the stop gave up before it sent anything.
3. After a settings block the stop waited for an answer to `ABOUT`. Only Rapfi
   gives that proof, so for any other engine the stop ended there. It left out
   the save because it had already begun to send, and it warned about a missing
   confirmation only if every edit had been sent.

## Fix

All changes are in `src/engine/engine_session.cpp`.

1. `classify()` sorts typed, `.ptc` and profile commands by what they send. A
   custom switch, edit or save now keeps its place among the other changes. A
   command that switches and edits at once is not sent, because nothing shows
   in between whether the switch worked. The log names it.
2. Rapfi announces each file with `MESSAGE Opening …`, and after a switch this
   now ends a failed load. If the file cannot be opened, an `ERROR` follows and
   marks the load as failed again. A stop looks at the result only after an
   answer to `ABOUT`, which comes after both lines. An edit behind a switch that
   really failed is still held back, and the log now gives the reason.
3. An engine that is not Rapfi gets every change up to the first database
   switch, then a save and `END`. If edits reached it, the log says that the
   save was not confirmed, even when other edits were not sent.

A merge or split prints the same `Opening` line but selects nothing. The first
version of the second fix missed that, and a live run showed a later edit going
to the database that had stayed open. The line now counts only if the last
command that named a file was a switch.

One side effect: a typed `INFO` or `START` no longer causes a save before it.

### Deviations from the instruction

- The instruction reuses `rawKind()`, which looks at one verb. A profile command
  with `setup=position` begins with `START` and `INFO` and would have counted as
  a database switch. `classify()` therefore reads every line of a custom
  command. For a typed block it reads only the first line, because the others
  can be comment text.
- The test engine now prints what Rapfi printed when measured, and says nothing
  more for `new.db`. That made a separate option unnecessary.

### Left alone

The smaller gaps in the
[instruction](../instruction/ENG-09-lost-misplaced-database-edits.md) are
unchanged. These were measured in addition, on both Rapfi versions. The
previous session behaves the same way.

- If the only load failed, no database is open and Rapfi does not answer the
  save. The stop warns that the save was not confirmed, although nothing is lost.
- In the same state, a switch that waits behind a search is not sent, and
  neither is the edit behind it. The log reports the edit.
- A failed `YXDBMERGE` counts as a failed load and holds back later edits.
- A merge of an existing file ends a failed load, because Rapfi reports a
  finished load for it. Later edits go to the database that stayed open, which is
  also the one that was merged into. No warning is logged, so in this case an edit
  after a failed switch is still not held back.
- `RELOADCONFIG` with a file closes the database. The next stop warns that the
  save was not confirmed, although Rapfi saved the edits when it closed the file.
- If `RELOADCONFIG` is still waiting when the engine stops, it is dropped and
  named in the log. The edit behind it goes to the database that is still open.

## Verification

Linux, GCC 15.2, Release. All six ctest checks pass, with 426 unit and 181 UI
cases. The unit cases also pass under the address, leak and undefined behaviour
sanitizers.

`tests/test_eng06_shutdown.cpp` has 20 new cases. With the session of `5cc87a9`
14 of them fail, at least three for each of the three root causes. The other six
guard behaviour that was already right. As a check on the tests, 33 deliberate
faults were put into the new code one at a time, and each made a case fail.

### Real engines

Copies of Rapfi 0.43.02 and 0.44.01 ran through the engine controller. The last
commands were given during a search, just before the stop. A fresh engine then
read each file. Both versions gave the same results.

| Case | Before | After |
|---|---|---|
| Custom switch to a new file, then a label | Label in the old file | Label in the new file |
| Custom switch that fails, then a label | Label in the old file | Label not sent, reported |
| Label A, custom switch and edit in one command, label B | A and B in the old file | A saved, the rest not sent and reported |
| Custom edit, custom save | Edit lost, commands reported as not sent | Edit saved |
| Failed load, load of a new file, then a label | Label not sent | Label in the new file |
| The same without a label | False warning about the save | No warning |
| Label A, failed load, label B | A saved, B not sent | The same, and the log gives the reason |
| Failed load, split to a new file, then a label | Label not sent | The same, and the log gives the reason |
| Labels on both sides of a settings change | Saved | Saved |

The first case was run with a `.ptc` and with a profile command. All cases except
the custom edit and save and the split were repeated with a reload, with the same
results. Each stop or reload took 4 to 24 ms.

Not verified: Windows and macOS, other Rapfi versions, and real engines other
than Rapfi. The third fix rests on the scripted test engine alone.
