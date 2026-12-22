# PORT-05 — Windows test targets fail to compile (windows.h macro clashes)

**Status:** 🔲 OPEN (Backlog)
**Area:** tests/ and Windows build
**Priority:** P2
**Source:** PORT-04 native verification, 2026-12-13 ([run 49114739658](https://github.com/nguyencongminh090/RANLS/actions/runs/49114739658))
**Design:** none — investigate separately
**Depends on / relates to:** PORT-03, PORT-04

## Problem

On MSYS2 UCRT64 (GCC 16.2, gtkmm 4.24, Release, `-std=c++20`) the app target `ranls-gui` builds and links, but three test objects fail: `tests/test_main.cpp`, `tests/test_cons01_command_autocomplete.cpp` and `tests/test_ui07_pv_view_rows.cpp`. Errors look like `glibmm/iochannel.h:85: expected identifier before numeric constant` (enumerator `ERROR`) and cairomm/gdkmm names such as `Surface`, `Pattern` "not declared in this scope". They match `windows.h`/`wingdi.h` macros leaking in before the gtkmm headers. Root cause not yet traced (include order in those tests vs. the app sources, which compile).

## Scope (in order)

1. Reproduce from the run log; find which header pulls in `windows.h` first in the three test files.
2. State the root cause before any fix (`.claude/rules/bugfix.md`); compare with the app sources that build.
3. Fix with a regression check and a fix-log entry; confirm via a native MSYS2 run with `-k 0`.

## Scope boundary

No change to application sources or the language standard.

## Acceptance criteria

All test targets compile on native MSYS2 UCRT64 without local flag overrides; Linux ctest stays green.
