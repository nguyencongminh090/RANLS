"""Which refreshes came late, and did those frames paint a new analysis delivery?

Late: shown over 1.5 periods after the previous frame, after a 5 s warm-up.
Usage: late_frames.py <frame_probe log>...
"""
import bisect
import statistics
import sys

PERIOD = 1e6 / 60

for path in sys.argv[1:]:
    frames, shown, deliveries = {}, {}, []
    for line in open(path):
        p = line.split()
        if len(p) == 11 and p[0] == "F":
            frames[int(p[1])] = [int(x) for x in p[2:]]
        elif len(p) == 5 and p[0] == "P" and int(p[2]):
            shown[int(p[1])] = int(p[2])
        elif len(p) == 3 and p[:2] == ["E", "pv"]:
            deliveries.append(int(p[2]))
    start = min(f[0] for f in frames.values()) + 5e6
    ids = [i for i in sorted(frames)
           if frames[i][0] > start and i - 1 in frames and i in shown and i - 1 in shown]

    def delivered(i):
        return bisect.bisect(deliveries, frames[i][3]) > bisect.bisect(deliveries, frames[i - 1][3])

    late = [i for i in ids if round((shown[i] - shown[i - 1]) / PERIOD) > 1]
    work = [(frames[i][3] - frames[i][0]) / 1000 for i in late]
    print(f"{path}: {len(late)} of {len(ids)} late, median work {statistics.median(work) if work else 0:.1f} ms")
    print(f"  painting a delivery: {sum(map(delivered, late)) / max(1, len(late)):.0%} of late frames, "
          f"{sum(map(delivered, ids)) / len(ids):.0%} of all")
