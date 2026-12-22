# UIR-08 keyboard and accessibility review

**Status:** Active

## Navigation

The board and graph formerly accepted clicks and motion. Neither exposed
a keyboard stop. The Visual tree already used arrows for branch exploration
and the PV rows already previewed the focused line. The new board and graph
controllers use that local pattern.

| Focus | Explore | Enter | Feedback |
|---|---|---|---|
| Board | Arrows from the last move or the center | Existing play handler | Two-tone square, coordinate, occupancy, tooltip and candidate ranks |
| Win rate | Left or Down for earlier and Right or Up for later | Existing jump handler | Dashed box, move number and Black percentage or an evaluation gap |
| Visual | Up to parent, Down along the path, Left or Right across a ply | Existing path handler | Outline and node label |
| Engine metrics | Tab through Nodes, NPS and Time | No action | Exact value, selectable for copying |
| Candidate | Focus for a temporary preview | No move | Rank, line and exact values |

The drawing areas each represent a single activation target and expose
the button role. Candidate rows expose named groups. Both the selected
move and the inspection cursor remain visible. Empty plots and trees
retain focus outlines. Arrows clamp at the ends without wrapping.

Modified keys, Escape, Ctrl+K, function keys, Space and printable characters
continue to bubble. The configurable key parser accepts Escape, Space,
function keys and single characters. It does not accept arrow names or
Enter. There are no changes to key specifications or popup routing.

## Live updates

Board and graph accessible labels sample the position when users focus,
move, change position or switch languages. A stationary cursor keeps the
last inspected reading while new search values arrive. Moving away and
back refreshes it. This avoids repeated speech as evaluation changes.
Graph rendering still uses current data. GTK 4.14 and later support
explicit announcements. The engine transition hook uses the existing
duplicate-state guard. Older GTK versions retain the translated state
label.

## Verification scope

The [workspace review](../design/ui-redesign/UIR-08/README.md) covers
the capture matrix and frame evidence. The contrast test uses resolved
GTK colors for the surface, workspace, graph lines, focus, action labels
and status roles. The board focus square uses white and black strokes
with a 21 to 1 contrast ratio against one another. Token checks exclude
anti-aliased edge pixels and third-party themes. They do not certify
every composite color on the board. Screen-reader speech and physical
input latency require separate human checks before release.

## Keyboard walkthrough at 2×

On a 3400×2200 Xvfb display with GTK Cairo, dark theme and scale 2,
xdotool sent X11 key events to a 1280×800 logical window. A private
AT-SPI bus reported the focused role and name at each step.

1. The board began at H8. Enter, Right, Up, Enter, Down, Down, Enter
   played H8 I9 I7. Left only inspected [H7](../design/ui-redesign/UIR-08/focus/board-2x.png).
   AT-SPI read “Game board · H7 · Empty”.
2. Tab advanced through Start engine and Analyze Mode to the graph.
   Left changed the focused sample from move 3 to
   [move 2](../design/ui-redesign/UIR-08/focus/graph-2x.png) while move 3 remained selected.
   AT-SPI reported “Win rate graph · Move 2  (no eval)”.
3. Enter jumped to move 2. Ctrl+K opened the palette and Escape restored
   focus on the graph. The [fix log](../fix-log/2026-12-19-uir08-keyboard.md)
   describes the earlier forward Tab failure.

## Live branch walkthrough · 2026-12-20

A separate run drove the unmodified application binary using X11 keyboard
events and queried the AT-SPI focus object after each move. English in
light mode and Vietnamese in both themes gave the same sequence. Vietnamese
runs loaded Reduce motion at startup. Keys began at H8.

1. Enter, Right Up Enter, Down Down Enter, Left Left Up Up Enter, Right
   Enter, Right Right Down Enter played H8 I9 I7 G9 H9 J8. The focus
   label reported the color at each move. After Ctrl+Z three times,
   inspection stayed at the now empty J8.
2. Left three times then Down Enter played G7. Right Down Enter played
   H6. White was next, H6 remained selected and the two continuations
   were visible under I7.
3. F5 started Rapfi. On this Xvfb keyboard mapping, xdotool's named F5
   generated Alt+F5. An xev trace confirmed keycode 71 emitted unmodified
   F5. Tab from the board reached Stop engine, Restart, Analyze Mode,
   the graph at move 5 with Black's evaluation and then
   [PV #1](../design/ui-redesign/UIR-08/focus/vi-pv.png). GTK exposed the
   focused candidate as a table row. The preview left the move count at five.
4. Ctrl+K opened the command palette. Escape dismissed the palette and
   kept analysis running. A second Escape [paused the search](../design/ui-redesign/UIR-08/focus/vi-paused.png)
   with the process still available. A separate AT-SPI event trace
   recorded the other PV ranks and both log counts.

These checks read accessible names and focus events through GTK's Linux
accessibility bridge. Speech quality, announcement timing under an actual
reader and Windows accessibility remain unverified.
