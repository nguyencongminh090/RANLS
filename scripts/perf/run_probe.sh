#!/usr/bin/env bash
# One 96 s run. Usage: run_probe.sh <probe binary> <pv lines> <engine binary> <log prefix>
# The binary's directory receives fresh settings, so runs never touch user settings.
set -euo pipefail
bin=$(realpath "$1"); dir=$(dirname "$bin"); log=$(realpath -m "$4")
rm -f "$dir"/rapfi-gui.ui "$dir"/rapfi-gui.*settings* "$dir"/rapfi-gui.*layout*
cat > "$dir/rapfi-gui.settings" <<CFG
engine_path=$(realpath "$3")
timeout_turn=0
timeout_match=0
max_depth=100
max_nodes=0
threads=2
hash_size_mb=64
show_detail=3
show_move_numbers=true
show_coordinates=true
analyze_mode=false
show_search_overlay=true
show_search_winrate=true
engine_plays=0
rule=0
board_size=15
language=en
theme=1
multipv=$2
CFG
cd "$dir"
# GSK_RENDERER=default lets GTK choose, as it does for users.
export GSK_RENDERER=${GSK_RENDERER:-gl}
if [[ $GSK_RENDERER == default ]]; then unset GSK_RENDERER; fi
if [[ $2 -ge 20 ]]; then export STRESS=1; fi
timeout 150 "$bin" > "$log.log" 2> "$log.err"
