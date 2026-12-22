#!/usr/bin/env bash
d=$S/np; out=$S/dx/out4; mkdir -p "$out"; n=0
cat > $S/dx/v.js <<'J'
function place(w) { if (!w.normalWindow) return; var g = w.frameGeometry; w.frameGeometry = {x: 100, y: 100, width: g.width, height: g.height}; }
workspace.windowAdded.connect(place);
J
qdbus6 org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript $S/dx/v.js v; qdbus6 org.kde.KWin /Scripting org.kde.kwin.Scripting.start
while IFS='|' read -r name mode pts; do n=$((n+1))
 rm -f "$d"/rapfi-gui.*; cp "$d/base.settings" "$d/rapfi-gui.settings"
 $S/fi/mv $pts 2>"$out/$n-$name.mv" & mv=$!
 (cd "$d"; DUR=${DUR:-22} MODE=$mode STRESS=1 GSK_RENDERER=gl timeout 60 ./probe >"$out/$n-$name.log" 2>"$out/$n-$name.err" </dev/null) || echo "$name exit $?"
 kill $mv 2>/dev/null; wait $mv 2>/dev/null
done < $S/dx/specs
