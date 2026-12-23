# 2026-12-23 — Parallel test runs share one settings file

**Size:** S
**Expires:** sprint close
**Related:** `tests/CMakeLists.txt`, `tests/test_pal02_command_palette.cpp`. Found during PROTO-11, not caused by it.

The app stores `rapfi-gui.settings` next to the executable. `ranls-gui-tests`
and `ranls-gui-ui-tests` sit in the same build directory, so two processes
delete and rewrite each other's file. Four UI test processes started together
crashed in the PAL-02 case that calls `front()` on the recent list right after
loading it. `./build.sh` runs ctest without `-j` and is not affected.

Copying the binary to its own directory per process avoided the crash in 16
repeats. A fix could add `RESOURCE_LOCK` to both ctest entries and a `REQUIRE`
before `front()`.
