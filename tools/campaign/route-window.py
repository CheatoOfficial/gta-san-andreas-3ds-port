"""Compare runs over the SAME part of the route.

The watchdog summarised the LAST `Citro3D timing (120 frames)` line of each run. That is not comparable across runs: a
faster run gets further through the fixed 720 s budget, so its last window covers different scenery. The route window is
frames 1441-4440; the timing lines are emitted every 120 frames from frame 0, so lines 12..36 cover frames 1440-4440.
This script averages exactly those lines for every run, which is the only like-for-like comparison available.
"""
import re, os

PAT = re.compile(r'timing \(120 frames, ms/frame\): between-presents ([\d.]+) FrameBegin-wait [\d.]+ submit ([\d.]+).*?FrameEnd ([\d.]+)')

RUNS = ['b193-preset', 'b198-weap', 'b196-trainer', 'auto-perf-control', 'auto-perf-mip', 'auto-perf-water',
        'auto-perf-mipwater', 'auto-new-busy5', 'auto-new-busy8', 'auto-new-qual8', 'auto-new-qual10',
        'auto-new-qual10b', 'sweep-wide-long', 'old-fresh-balanced', 'old-fresh-min']


def series(name):
    path = f'3ds-work/emu-logs/{name}/session.log'
    if not os.path.exists(path):
        return None
    vals = []
    with open(path, encoding='utf-8', errors='replace') as f:
        for line in f:
            m = PAT.search(line)
            if m:
                vals.append(sum(float(x) for x in m.groups()))
    return vals


print(f"{'run':22s} {'lines':>5s} {'route window (12..36)':>21s} {'min':>6s} {'max':>6s}")
for r in RUNS:
    v = series(r)
    if not v:
        print(f'{r:22s} missing')
        continue
    w = v[12:37]
    if not w:
        print(f'{r:22s} {len(v):5d} {"(did not reach the window)":>21s}')
        continue
    print(f'{r:22s} {len(v):5d} {sum(w)/len(w):21.2f} {min(w):6.2f} {max(w):6.2f}')
