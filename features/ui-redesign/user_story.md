# Following a live variation

Phase 0 · proposed for review · 2026-12-13

As a Gomoku or Renju analyst, I want to compare the engine's leading moves with the board, the evaluation history and my current branch in one glance, so I can investigate an alternative without losing the position or mistaking saved analysis for live output.

## Walkthrough and acceptance

1. Open a fresh 15×15 Freestyle game. I see Black to move, Off and one primary Analyze action. With a configured engine and automatic modes off, Start engine leaves me Idle. F5 requests analysis even from Off. With no path I reach Settings.
2. Play H8 I9 I7 G9 H9 J8, undo three moves, then play G7 H6. White is to move. I can identify the fork at I7, distinguish H6 from its ancestors and switch Visual → Table → Visual without moving.
3. Request four lines. I can match a rank to a board point, read the score and search speed, inspect the continuation by keyboard or pointer and dismiss the preview without playing. A missing evaluation leaves a graph gap. Selecting another path never carries the previous position's live marks along.
4. Stop the search with Esc and distinguish that from shutting down the process. If launch fails or the engine exits unexpectedly, I see the reason and a recovery action even with logs closed.
5. Reduce the window to 926×560. I can open either log in one action, copy plain engine text, run a console command and return to the board. I can hide and restore analysis and restart with my chosen layout.
6. Save and reopen the branched .rdb. I can revisit stored node analysis without starting a process. Repeat the workflow in Vietnamese, dark and light, keyboard only and with motion disabled.

These are task scenarios for review, not user research. See the [baseline](baseline.md), [proposal and decisions](planning.md) and [UX-10 reference](../../docs/design/UX-10-analysis-workspace-spec.md).
