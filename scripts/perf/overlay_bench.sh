#!/usr/bin/env bash
# Build overlay_bench.cpp from this checkout's sources. Usage: overlay_bench.sh <output>
# BENCH=preview_bench.cpp builds that benchmark instead.
set -euo pipefail
out=$(realpath -m "$1")
cd "$(dirname "$0")/../.."
# shellcheck disable=SC2046
c++ -std=c++20 -O3 -DNDEBUG -Isrc "scripts/perf/${BENCH:-overlay_bench.cpp}" src/ui/board_renderer.cpp \
    $(ls src/model/*.cpp | grep -vE '/(game_file_service|settings_storage)\.cpp$') $(pkg-config --cflags --libs gtkmm-4.0) -o "$out"
