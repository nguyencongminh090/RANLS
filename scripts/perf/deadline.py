"""Share of frames whose next tick came over 25 ms later, by update to after-paint time.

KWin sends the frame callback when it composites. A late tick after a long frame means
the frame missed its deadline; one after a short frame points past the app's CPU work
(GPU completion, compositor). Usage: deadline.py <frame_probe log>...
"""
import statistics
import sys

for path in sys.argv[1:]:
    frames, shown = {}, {}
    for line in open(path):
        parts = line.split()
        if len(parts) == 11 and parts[0] == "F":
            frames[int(parts[1])] = [int(x) for x in parts[2:]]
        elif len(parts) == 5 and parts[0] == "P" and int(parts[2]):
            shown[int(parts[1])] = int(parts[2])
    start = min(f[0] for f in frames.values()) + 5e6
    bins, gaps = {}, []
    for i, f in frames.items():
        if f[0] < start or i + 1 not in frames or not {i - 1, i, i + 1} <= shown.keys():
            continue
        gap = (frames[i + 1][0] - f[0]) / 1000
        bins.setdefault(min(24, (f[3] - f[0]) // 2000 * 2), []).append(gap > 25)
        if gap > 25:
            gaps.append(gap)
    print(f"{path}: late gap median {statistics.median(gaps) if gaps else 0:.1f} ms")
    print("  " + "  ".join(f"{k}-{k + 2} ms {sum(v) / len(v):.0%} ({len(v)})"
                           for k, v in sorted(bins.items()) if len(v) > 15))
