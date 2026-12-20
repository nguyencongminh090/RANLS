# UIR-08 keyboard access to the board and win graph

## Cause

The custom drawing areas accepted pointer events and rendered hover
details. GTK could not reach an intersection or a sample via the keyboard
because neither area was focusable or handled navigation.

## Change

Use a local cursor per area. Enter emits its existing click signal so
the window and analysis panel retain control of position changes.
Arrows inspect without playing or jumping. Cursor changes update translated
accessible labels, with distinct focus markers over the selection.

## Regression coverage

[The mounted-widget test](../../tests/test_uir08_keyboard.cpp) dispatches
key signals through each installed controller. It checks modified keys,
Escape, noncommitting exploration, activation, clamping after a board
resize, a gap during a live graph refresh and an empty graph. With
`GTK_A11Y=test`, it also reads the English and Vietnamese labels directly
from GTK's test context. The [audit](../audit/2026-12-19-uir08-accessibility.md)
records the keyboard map and limits of the checks.

## Forward Tab verification

A first real keyboard run placed H8, I9 and I7, moved to H7 and pressed
Tab. GTK reported success for forward focus traversal while AT-SPI still
reported H7. A separate probe called `child_focus(TAB_FORWARD)` from
successively higher containers. The engine state FlowBox returned true
when its first non-focusable wrapper took no focus. Making all wrappers
focusable produced extra stops including wrappers around hidden controls.

The strip and its statistics now use a local FlowBox subclass. Only Tab
and Shift+Tab traverse the mapped row contents directly. A mounted-widget
regression requires every traversal step to move focus, both with hidden
metrics and while analyzing. It exercises both directions.

## Focus teardown · 2026-12-20

The first full run aborted on exit from the UIR-01 theme test. With
`G_DEBUG=fatal-criticals`, GDB stopped at `gtk_widget_has_focus` in the
board focus callback during window destruction. GTK retained the focused
object after the child's C++ wrapper had gone away. Both new drawing
areas now track their wrapper lifetime with `sigc::track_object`.
The additional mounted regression destroys a mapped window with each
control focused in turn. The focused UIR-01 and UIR-08 tests passed
216 assertions under GTK's test accessibility backend with criticals fatal.
