#!/usr/bin/env bash
# Run every build at 4 and 20 lines, one at a time, reversing build order between the two.
# Usage: run_session.sh <engine> <output dir> <name=probe binary>...
set -u
here=$(cd "$(dirname "$0")" && pwd)
engine=$1; out=$(realpath -m "$2"); shift 2; mkdir -p "$out"
forward=("$@"); backward=()
for ((i = $# - 1; i >= 0; i--)); do backward+=("${forward[i]}"); done
run() {
    for spec in "${@:2}"; do
        name=${spec%%=*}
        bash "$here/run_probe.sh" "${spec#*=}" "$1" "$engine" "$out/$name-$1" || echo "$name-$1 exit $?"
        sleep 5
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
run 20 "${backward[@]}"
python3 "$here/report.py" "$out"/*.log > "$out/report.txt"
