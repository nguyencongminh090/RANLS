"""Summarise frame_probe logs: three 30 s windows after 5 s warm-up.

Missed refreshes come from gaps between distinct presentation timestamps:
  no_paint   the frame clock ran a cycle inside the gap without painting
  overrun    update to after-paint took longer than one period
  late_tick  an update phase started over 1.5 periods after the previous one
  present    the frames were ready in time but presentation still slipped

A mapped popup (N lines) keeps the frame clock running while the window waits for its
frame callback, which moves misses to no_paint. Such runs are flagged as POPUP.
"""
import sys

def p95(values):
    return sorted(values)[int(len(values) * 0.95)] / 1000 if values else 0.0


def load(path):
    frames, shown, refresh, popups = {}, {}, [], []
    for line in open(path):
        parts = line.split()
        if len(parts) == 11 and parts[0] == "F":
            frames[int(parts[1])] = [int(x) for x in parts[2:]]
        elif len(parts) == 5 and parts[0] == "P":
            shown[int(parts[1])] = int(parts[2])
            refresh.append(int(parts[4]))
        elif len(parts) > 2 and parts[0] == "N":
            popups.append((int(parts[1]), [p[:-7] for p in parts[2:] if p.endswith(":mapped")]))
    period = sorted(refresh)[len(refresh) // 2] if refresh else 1e6 / 60
    return frames, shown, period, popups


def mapped(popups, lo, hi):
    """Seconds with a popup mapped inside [lo, hi), and the popup types."""
    seconds, kinds = 0.0, set()
    for (start, names), (end, _) in zip(popups, popups[1:] + [(hi, [])]):
        overlap = min(end, hi) - max(start, lo)
        if names and overlap > 0:
            seconds += overlap / 1e6
            kinds.update(names)
    return seconds, sorted(kinds)


for path in sys.argv[1:]:
    frames, shown, PERIOD, popups = load(path)
    print(f"{path} (refresh {1e6 / PERIOD:.0f} Hz)")
    if not frames:
        print("  no frames")
        continue
    t0 = min(f[0] for f in frames.values())
    if not popups:
        print("  popups not recorded (old probe)")
    else:
        seconds, kinds = mapped(popups, t0, max(f[3] for f in frames.values()))
        if kinds:
            print(f"  WARNING: popup mapped for {seconds:.1f} s of the run: {', '.join(kinds)}")
    for window in range(3):
        lo, hi = t0 + 5e6 + 30e6 * window, t0 + 35e6 + 30e6 * window
        ids = sorted(i for i, f in frames.items() if lo <= f[0] < hi)
        if not ids or max(f[0] for f in frames.values()) < hi:
            print(f"  window {window + 1}: INCOMPLETE")
            continue
        times = [shown.get(i, 0) for i in ids]
        lost = sum(t == 0 for t in times) / len(ids)
        # Gaps between consecutive distinct presentation timestamps, charged to the
        # frames inside each gap.
        missed = {"no_paint": 0, "late_tick": 0, "overrun": 0, "present": 0}
        stamped = [k for k, t in enumerate(times) if t]
        for i, j in zip(stamped, stamped[1:]):
            n = round((times[j] - times[i]) / PERIOD) - 1
            if n <= 0:
                continue
            span = ids[i : j + 1]
            work = [frames[f][3] - frames[f][0] for f in span]
            if any(frames[f][2] == 0 for f in span[1:-1]):
                missed["no_paint"] += n
            elif max(work) > PERIOD:
                missed["overrun"] += n
            elif any(frames[b][0] - frames[a][0] > 1.5 * PERIOD for a, b in zip(span, span[1:])):
                missed["late_tick"] += n
            else:
                missed["present"] += n
        # Feedback is only suspect when a painted frame lacks it, or in long runs
        # (minimised or hidden window).
        run = longest = lost = 0
        for i, shown_at in zip(ids, times):
            run = 0 if shown_at else run + 1
            longest = max(longest, run)
            lost += not shown_at and frames[i][2] != 0
        lost /= len(ids)
        rows = [frames[i] for i in ids]
        lines = sorted({r[5] for r in rows})
        idle = sum(not r[6] for r in rows)
        fps = len({t for t in times if t}) / 30
        note = ""
        if lost > 0.05 or longest > 5:
            note = f"  DISCARD: {lost:.0%} painted without feedback, longest run {longest}"
        seconds, kinds = mapped(popups, lo, hi)
        if kinds:
            note += f"  POPUP {seconds:.1f} s: {', '.join(kinds)}"
        unpainted = sum(r[2] == 0 for r in rows) / len(rows)
        print(
            f"  window {window + 1}: fps {fps:.2f} | interval p95 "
            f"{p95([b[0] - a[0] for a, b in zip(rows, rows[1:])]):.2f} | work p95 "
            f"{p95([r[3] - r[0] for r in rows]):.2f} | unpainted {unpainted:.0%} | missed {missed} | max loop gap "
            f"{max(r[4] for r in rows) / 1000:.1f} | pv {lines} idle {idle} | board {rows[-1][7]}x{rows[-1][8]}{note}"
        )
