#!/usr/bin/env bash
# Run every build at 4 and 20 lines, one at a time. Line count alternates run by run, and
# the second pass reverses build order with the counts swapped, so neither follows drift.
# Usage: run_session.sh <engine> <output dir> <name=probe binary>...
set -u
here=$(cd "$(dirname "$0")" && pwd)
engine=$1; out=$(realpath -m "$2"); shift 2; mkdir -p "$out"
forward=("$@"); backward=()
for ((i = $# - 1; i >= 0; i--)); do backward+=("${forward[i]}"); done
run() {
    local lines=$1 spec name
    for spec in "${@:2}"; do
        name=${spec%%=*}
        echo "run $name-$lines $(date +%T) load $(cut -d' ' -f1-3 /proc/loadavg)" >> "$out/environment.txt"
        bash "$here/run_probe.sh" "${spec#*=}" "$lines" "$engine" "$out/$name-$lines" || echo "$name-$lines exit $?"
        sleep 5
        lines=$((24 - lines))
    done
}
{ date; uptime; powerprofilesctl get; kscreen-doctor -o; } > "$out/environment.txt" 2>&1
# Keep probe windows on the laptop panel; the script is removed even if a run dies.
kwin() { qdbus6 org.kde.KWin /Scripting "org.kde.kwin.Scripting.$1" "${@:2}" >/dev/null 2>&1; }
if kwin loadScript "$here/kwin_move.js" rt05move; then
    trap 'kwin unloadScript rt05move' EXIT
    kwin start
fi
run 4 "${forward[@]}"
# The last build of the first pass ran at 20 lines when the number of builds is even.
run $(($# % 2 ? 20 : 4)) "${backward[@]}"
python3 "$here/report.py" "$out"/*.log > "$out/report.txt"
