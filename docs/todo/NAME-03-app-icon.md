# NAME-03: Application icon

**Status:** ✅ DONE (branch `name-03/app-icon`, into feat/ui-redesign)
**Area:** src/resources/, src/application.cpp, src/ui/about_dialog.cpp, packaging/, CMakeLists.txt
**Priority:** P3
**Source:** user, 2026-12-22
**Design:** below
**Depends on / relates to:** NAME-02

## Scope

Use the `ranls-minimal` mark as the app icon in three places: the window and About dialog, the
Linux launcher and taskbar, and the Windows executable.

## Approaches

- **One icon on a navy tile (chosen).** The minimal mark has a light and a dark version, and each
  nearly disappears on one kind of taskbar. `com.ranls.gui.svg` puts the dark version's light mark
  on a navy tile, so one file works everywhere. The tile is an addition to the mark.
- **Pick a version by theme.** Keeps the mark bare, but a taskbar, launcher or `.exe` icon cannot
  reliably follow the theme.
- **`ranls.svg` (the stone logo).** Reads on both themes as it is. The user chose the minimal mark.

## Launcher beside the binary

Added 2026-12-22 on user request: an ELF binary cannot carry an icon, so `cmake --install` also
writes `RANLS.desktop` next to `ranls-gui`.

## Scope boundary

- No macOS icon. README logo unchanged.
- `packaging/windows/ranls.ico` is rendered from the SVG (16 to 256 px). Regenerate it if the SVG
  changes.

## Acceptance criteria

- The icon resolves from the bundled resources and About shows it (`test_name03_app_icon.cpp`).
- `cmake --install` on Linux writes a valid `.desktop` file whose `Exec` path exists.
- Not yet checked: the Windows build, and the taskbar of a real Wayland desktop.
