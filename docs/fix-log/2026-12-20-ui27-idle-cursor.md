# UI-27 — Keyboard cursor square shown on an idle board

## Prompt

User, with a screenshot of an empty board and a square around H8: "What is the square mark? I think
no need. You can remove."

## Root cause

UIR-08 made the board focusable and drew its keyboard cursor whenever the board had focus. GTK focuses
the board when the window opens, so mouse users saw the square before pressing any key. Enter also
played on that point.

## Fix

`BoardView::cursorShown_`: an arrow key shows the cursor. Moving the pointer to another cell, a click
or losing focus hides it. Enter does nothing while it is hidden, so it cannot play on an unseen point.

Deleting the square entirely was rejected: arrow-key play would then be blind.

Trade-off against UIR-08: reaching the board with Tab shows no outline until the first arrow key.
Accessible labels are unchanged.

## Verification

The UI-27 case in `tests/test_uir08_keyboard.cpp` draws the board and checks focus alone, arrows,
Enter, pointer movement and focus loss. It failed before the fix. All six ctest suites pass under
Xvfb, and the real app opens with a clean board.
