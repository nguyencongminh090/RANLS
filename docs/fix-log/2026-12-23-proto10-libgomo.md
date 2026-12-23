# Gomocup engine replies (2026-12-23)

**Status:** Active

**Related:** [PROTO-10](../todo/PROTO-10-libgomo-parser.md)

## Prompt

Replace the engine output parser with the user's PyGomo parser.

## Root cause

The old coordinate reader accepted a numeric prefix, so `1,2,1` and `1,2 trailing`
could end a search. Ranked messages also changed the index used to finish a pending
INFO block, and a missing visit count caused the search total to appear on each row.

## Fix

`GomocupProtocol` uses libgomo's typed move and analysis events. Only INFO selects
the open block's slot. Row counts come from candidate visits or INFO NODES.
The adapter keeps the board orientation, live overlay and database callbacks.

## Verification

- Added ten cases in `tests/test_gomocup_protocol.cpp` and
  `tests/test_proto03_protocol_extension.cpp`. The first five failed against the old parser.
- All six CTest suites passed under Xvfb with the bundled files and the PyGomo checkout
  on Linux with GCC 15.2. Windows and macOS were not tested.
- AddressSanitizer and UndefinedBehaviorSanitizer passed 81 protocol tests and a replay
  of 1,477 lines from eight libgomo fixtures and four local Rapfi 0.43.02 searches.
  Both normal and UCI-like modes produced three rows with SHOW_DETAIL 0 and 3.
