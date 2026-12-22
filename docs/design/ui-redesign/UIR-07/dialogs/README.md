# UIR-07 dialog comparison

The comparison uses UIR-06 (17178d0) and UIR-07 (73f3e44).

A temporary entry point opened MainWindow with Vietnamese selected and
reduced motion enabled under X11/Xvfb and GTK Cairo at 1×. The window
had one move and an invalid executable path. Captures use the same
application settings and window size request before and after. The
window manager was absent, so the captures omit title bars. Xvfb shows
a black border around the popover shadow without compositing.

| Surface | Before | After |
|---|---|---|
| Settings with invalid engine path | [484×520](before-settings.png) | [540×480](after-settings.png) |
| Board Size | [Apply](before-size.png) | [Cancel and Apply](after-size.png) |
| New game | [Discard guard](before-confirm.png) | [Destructive Yes](after-confirm.png) |
| About | [689×500](before-about.png) | [560×520](after-about.png) |
| Ctrl+K then @ | [Settings](before-palette.png) | [Settings](after-palette.png) |
| Seven Down presses | [Selection out of view](before-down.png) | [Max Depth visible](after-down.png) |

The new Settings footer explains that other fields will still apply. In
About, long protocol text wraps and Close stays outside the scrollable
content. The palette run sent real X11 key events to the main window.
The workspace width was 972 at height 560 for these Vietnamese captures.

After scrolling to Max Depth, typing Space after `@` returns all eight
results. [Engine Path is selected and visible](after-query.png). The final
source also removes a redundant scroll reset before the palette has a search
index. All the captures here use an initialized search index.

## Capability checks

- [x] PAL-02 and PAL-04 exercise Ctrl+K, Escape, disabled actions, query scopes, ranking and persisted recents. PAL-03 exercises setting IDs and deep links.
- [x] I18N-04 and UIR-07 verify live Vietnamese titles, stable result IDs, the selected row bounds, a fresh query and focus return.
- [x] UX-09 and UIR-07 check path validation, Apply with an invalid path and the restart hint on a different tab.
- [x] I18N-07 checks translated Yes and No. UIR-07 covers entering 5 and cancelling, retaining a 15×15 game after declining a change, then confirming a new 22×22 board.
- [x] RDB-02 and RDB-03 exercise legacy input, a branched Renju archive and stored node analysis. The test uses the archive API and checks MainWindow action registration. A [separate GTK picker check](../README.md#gtk-file-picker) saved and reopened a branched game and loaded legacy input.
- [x] UI-03, UI-17 and UX-07 cover Standard overlines, Renju forbidden points and concurrent engine, database and variation marks. UIR-02 covers reduced motion.
