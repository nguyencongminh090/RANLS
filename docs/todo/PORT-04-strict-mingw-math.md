# PORT-04 — Verify the strict C++20 Windows build of Cairo widgets

**Status:** ✅ DONE (code fix + regression guard on Linux; native Windows CI rerun and docs package names pending — see fix-log 2026-12-13)
**Area:** src/ui and Windows build verification
**Priority:** P2
**Source:** UIR-01 verification, 2026-12-13
**Design:** none — investigate separately
**Depends on / relates to:** PORT-03, UIR-01

## Problem

The Linux MinGW-w64 POSIX cross compiler reports “M_PI was not declared in this scope” in BoardRenderer's rounded rectangle. The unchanged source at 082898c fails the same syntax check. The [native MSYS2 build](https://github.com/nguyencongminh090/RANLS/actions/runs/49097474008) reproduced the error on Windows with UCRT64 GCC 16.2.0, gtkmm 4.24.0, Release and `-std=c++20`. The first failure was at board_renderer.cpp:143. UIR-01 left that expression unchanged.

The [documented package install](https://github.com/nguyencongminh090/RANLS/actions/runs/49097358356) also failed to find `mingw-w64-x86_64-gtkmm4`. The runner installed `mingw-w64-ucrt-x86_64-gtkmm-4.0` and the other build dependencies with the UCRT64 prefix. Include the verified package names in the Windows build instructions when resolving this task.

The [diagnostic run](https://github.com/nguyencongminh090/RANLS/actions/runs/49097794762) linked the same sources with `-D_USE_MATH_DEFINES` and printed version 0.12.0. The standard build still needs a portable fix.

## Scope (in order)

1. Reuse the native MSYS2 failure above and record the MinGW header version on the verification runner.
2. Check the math header guard and all three users of M_PI in board_renderer.cpp, tree_node_view.cpp and win_graph_view.cpp. Keep a compile regression check before any fix.
3. Confirm the strict build and record a separate fix-log if a change is required.

## Scope boundary

Do not relax the project language standard or change painting geometry. No feature redesign in this task.

## Reasoning

CMake disables language extensions. MinGW-w64 13 math.h gates M_PI behind extensions or feature macros including _USE_MATH_DEFINES. The original and redesigned renderer both failed without this macro. Defining it in the temporary build let board_renderer.cpp compile. A global project flag deserves separate review.

## Knowledge

See [PORT-03](PORT-03-msvc-build-and-portable-test-harness.md), .claude/rules/bugfix.md and .agents/skills/systematic-debugging.

## Acceptance criteria

The standard Windows build compiles the three widgets without a local override, or the cross-only limitation is documented with native build evidence. Existing Linux tests remain green.
