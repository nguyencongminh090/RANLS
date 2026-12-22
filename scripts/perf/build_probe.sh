#!/usr/bin/env bash
# Link frame_probe.cpp against a built checkout's app objects.
# Usage: build_probe.sh <checkout with build_cmd/ already built> <output binary>
set -euo pipefail
probe=$(cd "$(dirname "$0")" && pwd)/${PROBE_SRC:-frame_probe.cpp}
out=$(realpath -m "$2")
cd "$1"
c++ -std=c++20 -O2 -DNDEBUG -Isrc -Ibuild_cmd/generated $(pkg-config --cflags gtkmm-4.0) ${PROBE_FLAGS:-} -c "$probe" -o "$out.o"
cd build_cmd
ninja -t commands ranls-gui | tail -1 |
    sed "s@CMakeFiles/ranls-gui.dir/src/main.cpp.o@$out.o@;s@-o ranls-gui @-o $out @;s@-Wl,--dependency-file=[^ ]* @@" | bash
