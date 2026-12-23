# PROTO-15 — Remove taken-back stones from a basic engine's board

**Status:** 🔲 OPEN (Backlog)
**Area:** `src/engine/engine_session.cpp` (`Session::encode`), session tests
**Priority:** P2
**Source:** found during PROTO-14, 2026-12-23
**Design:** none — scoped directly
**Depends on / relates to:** PROTO-14
**Suggested tier:** [Model: Sonnet 5]

## Problem

For a position with stones, the `gomocup` profile sends a `BOARD` block and
nothing before it. Rapfi empties its board for every `BOARD`, but the official
Gomocup example engine only adds the stones it is given. After an undo or a
jump back, it still has the stones that were taken back and plays on a position
that is not on the screen. The same happens after a switch to another variation.

Checked by hand with the example engine: White played 4,6, went back and played
9,9 instead, then went back again to 4,6. The engine answered
`ERROR opponents's move [4,6]`, because that stone had never left its board. With
`RESTART` before each `BOARD` there was no error.

Without any undo it is harmless. The engine only logs an error for each stone
that it already has. PROTO-14 fixed the same fault for an empty board.

## Scope (in order)

1. With profiles that turn analysis off, clear the engine's board before `BOARD`
   if it may have stones that are no longer in the position.
2. Decide what to send. PROTO-14 sends `RESTART`, `START` and the settings.
3. Decide whether to send it before every `BOARD` or only after stones were taken
   back.
4. Test it with `session_peer stones RESTART`, which behaves like the example
   engine.

## Scope boundary

- Do not change the default profile. Rapfi replaces its board for each block.
- Leave profile files with their own `request` lines alone.

## Reasoning

The [protocol](https://plastovicka.github.io/protocl2en.htm) says that the manager
sends `RESTART` before `BOARD` if a game is open. Doing that before every move is
the simplest change, but an engine may throw away what it remembers from the
search each time. Sending it only after stones were taken back avoids that. The
session then has to remember the last position it sent.

## Knowledge

- [PROTO-14 fix-log](../fix-log/2026-12-23-proto14-clear-board-before-first-move.md)
  compares how four engines react to `START`, `RESTART` and `BOARD`.

## Acceptance criteria

- After an undo, a jump back or a switch of variation, a basic engine has exactly
  the stones on the screen.
- A game without an undo sends the same lines as before.
