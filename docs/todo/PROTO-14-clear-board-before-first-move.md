# PROTO-14 — Clear the engine's board before its first move

**Status:** ✅ FIXED. The engine moves after "Jump to first move" with both profiles. The `gomocup` profile sends `RESTART` and `START`, because each of them fails with some engines. The [fix-log](../fix-log/2026-12-23-proto14-clear-board-before-first-move.md) has the results.
**Area:** `src/engine/gomocup_wire.h` (`search`), `src/engine/engine_session.cpp`, session tests
**Priority:** P2
**Source:** found during ENG-07, 2026-12-23
**Design:** none — scoped directly
**Depends on / relates to:** PROTO-11, ENG-07
**Suggested tier:** [Model: Sonnet 5]

## Problem

Going back to an empty board changes only the local game, so the engine keeps
its old stones. If the engine plays Black, RANLS then sends `BEGIN`. Rapfi
answers `ERROR Board is not empty.` and gives no move. The app stays on
"Analyzing", with New Game, Load and the navigation buttons disabled, until you
press Stop analysis.

To reproduce it, set the engine to play Black, start it, let it move and press
"Jump to first move". This was seen in the real app at `5cc87a9` under Xvfb,
with Rapfi 0.43.02 and 0.44.01, in two setups.

- The engine uses the `gomocup` profile.
- The engine uses the default profile and the database view is off (`!db off`).

With the database view on, which is the default, the app first asks for the
database entries of the new position. That request replaces the engine's board,
so `BEGIN` works. The ENG-07 fix-log mentions this `BEGIN` without that limit.

## Scope (in order)

1. With any profile other than `gomocup`, send an empty `BOARD` block instead of
   `BEGIN`.
2. With the `gomocup` profile, clear the engine's board before `BEGIN`. Choose
   between `RESTART` and `START` from the Gomocup protocol.
3. Test both with a scripted engine that refuses `BEGIN` while it has stones.

## Scope boundary

- Do not rely on the database request to clear the board.
- Do not change what is sent when the board has stones.

## Reasoning

Both Rapfi versions moved at once when sent an empty `BOARD` block, or `START 15`
or `RESTART` before `BEGIN`. The empty block is the smallest change. Engines
other than Rapfi were not tested and may not accept it, so the `gomocup` profile
needs a command that the protocol defines.

## Knowledge

- [Slow engines and profiles](../libgomo.md#slow-engines)
- [Reference projects](../reference-projects.md)

## Acceptance criteria

- In both setups the engine moves after "Jump to first move".
- The first move of a new game still works with both profiles.
- The engine keeps its time and search settings after its board is cleared.
