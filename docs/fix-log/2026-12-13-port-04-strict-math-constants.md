# 2026-12-13 — PORT-04: `M_PI` undeclared under strict C++20 on MinGW

## Prompt
"start PORT-04" (follow-up to UIR-01 verification gap).

## Root cause
`CMAKE_CXX_EXTENSIONS OFF` + `-std=c++20`: MinGW-w64 `<math.h>` only declares `M_PI` behind
`_USE_MATH_DEFINES`/extensions. The native MSYS2 UCRT64 build (GCC 16.2.0) failed at
`board_renderer.cpp:143`; the same sources linked with `-D_USE_MATH_DEFINES` built. glibc declares it
unconditionally with g++, so Linux never saw it. Users: `board_renderer.cpp`, `tree_node_view.cpp`,
`win_graph_view.cpp` (pre-dates UIR-01).

## Fix
`M_PI` → `std::numbers::pi` (C++20 `<numbers>`) in the three files. No global flag, no standard change,
geometry unchanged.

## Regression test
`port04-no-posix-math-constants` (ctest; `tests/port04_check_no_posix_math_constants.cmake`) fails on any
`M_PI`/`M_E`/… token under `src/`. Failed before the fix (all three files listed), passes after.

## Verification
`RUN_TESTS=1 ./build.sh` on Linux: ctest 6/6. **Not verified:** native Windows rebuild — no MinGW
cross-compiler on this host; re-run the MSYS2 workflow on the PR to confirm UIR-01's Windows gap closes.
The Windows package-name correction (`mingw-w64-ucrt-x86_64-gtkmm-4.0`) in the build docs is not done here.
