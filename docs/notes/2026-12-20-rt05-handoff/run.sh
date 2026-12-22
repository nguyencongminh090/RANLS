#!/usr/bin/env bash
# run.sh <outdir> <mode>...  one 35 s run each, 20 lines, GL renderer unless GSK_RENDERER is set
here=$(cd "$(dirname "$0")" && pwd); d=$here/../np; out=$1; shift; mkdir -p "$out"
kwin() { qdbus6 org.kde.KWin /Scripting "org.kde.kwin.Scripting.$1" "${@:2}" >/dev/null 2>&1; }
kwin loadScript "$KWINJS" rt05move && { trap 'kwin unloadScript rt05move' EXIT; kwin start; }
n=0
for m in "$@"; do n=$((n+1)); rm -f "$d"/rapfi-gui.*; cp "$d/base.settings" "$d/rapfi-gui.settings"
 (cd "$d"; MODE=$m STRESS=1 GSK_RENDERER=${GSK_RENDERER:-gl} timeout 60 ./probe >"$out/$n-$m.log" 2>"$out/$n-$m.err") || echo "$n-$m exit $?"
 sleep 3; done
python3 -I - "$out"/*.log <<'P'
import sys
for p in sys.argv[1:]:
    F=[];N=[]
    for l in open(p):
        a=l.split()
        if a and a[0]=='F' and len(a)==11:F.append(list(map(int,a[2:])))
        if a and a[0]=='N':N.append((int(a[1]),' '.join(a[2:])))
    if not F: print(p,'no frames');continue
    t=F[0][0];F=[f for f in F if f[0]-t>5e6]
    un=sum(f[2]==0 for f in F); sec=(F[-1][0]-F[0][0])/1e6
    print(p.split('/')[-1],'cycles/s %.1f paints/s %.1f unpainted %.1f%%'%(len(F)/sec,(len(F)-un)/sec,100*un/len(F)),'natives',[('%.1fs'%((x-t)/1e6),y) for x,y in N][:8])
P
