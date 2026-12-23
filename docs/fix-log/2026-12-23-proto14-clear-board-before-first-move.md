# Clear the engine's board before its first move (2026-12-23)

**Status:** Active
**Related:** [PROTO-14](../todo/PROTO-14-clear-board-before-first-move.md), [PROTO-15](../todo/PROTO-15-taken-back-stones-basic-engine.md), [ENG-07 fix-log](2026-12-23-eng07-engine-recovery-policy.md), corrected below

## Root cause

Going back to an empty board changes only the local game. The engine learns the
position from the next move request. For a first move that request was `BEGIN`,
which carries no position and needs an empty board. The engine still had its
stones. Rapfi answers `ERROR Board is not empty.` and does not move. Embryo does
not even answer.

With the database view on, the app first asks for the entries of the new
position. In Rapfi that request also replaces the board, which hid the fault in
the default setup.

## Fix

- **Default profile, profile files that keep analysis, legacy backend:** an empty
  `BOARD` block replaces `BEGIN`. The change is in `wire::search()` and in
  `GomocupProtocol::generateMoveRequest()`.
- **`gomocup` and profile files that turn analysis off:** `Session::encode()` puts
  `RESTART`, `START` and the settings before `BEGIN`. It does so only if this
  process was sent anything other than `START`, `INFO` or `ABOUT`. A new process
  still gets `BEGIN` alone.

The task names only `gomocup` for the second rule. Files that turn analysis off
describe the same kind of engine, so they follow it too.

### Why both `RESTART` and `START`

The task asked to choose one of them, but each fails with some engines.

| Engine | `START` during a game | `RESTART` |
|---|---|---|
| Rapfi 0.43.02 and 0.44.01, Embryo 1.2.0 | Empties the board | Empties the board |
| Official Gomocup example engine | Answers `OK` and keeps its stones | Empties the board |
| An engine without `RESTART`, which is optional | Has to empty the board | Answers `UNKNOWN` |

The last row comes from the [protocol page](https://plastovicka.github.io/protocl2en.htm).
No such engine was available, so a scripted one stands in for it. Its `UNKNOWN`
adds an error line to the log each time.

The example engine also kept the stones of the last game after New Game, which
used to send only `START`. That is fixed as well.

## Verification

Two new cases in `tests/test_proto11_session.cpp` use a scripted engine that
refuses `BEGIN` while it has stones (`session_peer stones`).

- The engine moves on an empty board after a jump back and after New Game. This
  runs with both profiles, a profile file and the legacy backend. The engines
  empty their board for all three commands, only for `RESTART` or only for
  `START`. After a jump back, the old code got no move from any of them.
- `BEGIN` goes out alone to a new process, also after a reload.

Eleven deliberate faults in the new code were all caught. Without `RESTART` the
example-like engine gets stuck, and without `START` the one that lacks `RESTART`
does.

Nineteen older cases expected `BEGIN` for a first move and now expect the empty
block. Checks that `BEGIN` was not sent would have passed for the wrong reason,
so they look for `BOARD` too. In the scripted engine `DONE` now ends its block.
Otherwise a label sent after a first move would look like another request.

All 428 unit cases, 183 window cases and the four small checks pass. The unit
cases also pass with the address, leak and undefined behaviour sanitizers.

The real app was clicked through under Xvfb, with every line logged.

| After "Jump to first move" | Before | After |
|---|---|---|
| Rapfi 0.43.02 and 0.44.01, `gomocup` | Stuck | Moves |
| Rapfi 0.43.02 and 0.44.01, `!db off` | Stuck | Moves |
| Rapfi 0.43.02, `!db off`, legacy backend | Stuck | Moves |
| Rapfi 0.43.02, database view on | Moves | Moves |
| Embryo, `gomocup` | Stuck | Moves |
| Example engine, `gomocup` | Moves, but its old stones stay | Moves on an empty board |

New Game works in the same setups.

Both Rapfi versions keep their settings after their board is cleared.

- With a limit of 1000 ms per move, the next move took 0.90 to 0.99 s with either
  profile.
- The default profile sends no settings again. With a limit of 20,000 nodes or a
  depth of 6, the next move still took at most 0.12 s.
- The `gomocup` profile has only the time limits and the rule. The first new case
  checks that they are sent again.

## Correction to ENG-07

The ENG-07 entry says that Undo All followed by an engine move sends a `BEGIN`
that Rapfi refuses. That was true only for the `gomocup` profile and for the
default profile with the database view off. It no longer happens in either.

## Limits

- With stones on the board, a basic engine can still keep the ones that were
  taken back. That is [PROTO-15](../todo/PROTO-15-taken-back-stones-basic-engine.md).
- A profile file with its own `request` lines is sent as its author wrote it.
- The repeated settings replace a limit or rule typed with `!send`, as New Game
  already does.
- Embryo did not answer a `BOARD` block with stones on this computer, with or
  without the app. Only its first moves were checked.
- Not tried: Yixin itself, Windows and macOS. The reference Yixin-Board opens a
  game with the same empty block, so Yixin should accept it.
