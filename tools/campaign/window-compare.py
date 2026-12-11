import re, os

PAT = re.compile(r'timing \(120 frames, ms/frame\): between-presents ([\d.]+) FrameBegin-wait [\d.]+ submit ([\d.]+).*?FrameEnd ([\d.]+)')

RUNS = ['b193-preset', 'b198-weap', 'b196-trainer', 'auto-new-busy5', 'auto-new-qual8',
        'auto-perf-mip', 'auto-perf-water', 'auto-perf-mipwater', 'auto-new-busy8',
        'auto-new-qual10', 'auto-new-qual10b', 'auto-perf-control', 'sweep-wide-long',
        'old-fresh-balanced', 'old-fresh-min']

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

def avg(v, a, b):
    s = v[a:b]
    return sum(s) / len(s) if s else float('nan')

print(f"{'run':22s} {'n':>4s} {'win10-20':>9s} {'win20-30':>9s} {'win30-40':>9s} {'last':>7s}")
for r in RUNS:
    v = series(r)
    if not v:
        print(f'{r:22s} missing')
        continue
    print(f'{r:22s} {len(v):4d} {avg(v,10,20):9.2f} {avg(v,20,30):9.2f} {avg(v,30,40):9.2f} {v[-1]:7.2f}')
