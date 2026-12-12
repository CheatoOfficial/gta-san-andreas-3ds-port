"""Rank the profiler's per-function self times across the whole route."""
import re, sys, collections, pathlib

name = sys.argv[1]
log = pathlib.Path(f'3ds-work/emu-logs/{name}/session.log').read_text(encoding='utf-8', errors='replace')

tot = collections.Counter()
cnt = collections.Counter()
for line in log.splitlines():
    if 'PROF window self ms/it' not in line:
        continue
    body = line.split(':', 1)[1] if ':' in line else line
    for m in re.finditer(r'([A-Za-z0-9_.@]+)\s+([\d.]+)', body):
        fn, val = m.group(1), float(m.group(2))
        if val <= 0 or fn in ('PROF', 'window', 'self', 'ms', 'it'):
            continue
        tot[fn] += val
        cnt[fn] += 1

print(f'{"function":36s} {"mean ms/it":>10s}  samples')
for fn, v in tot.most_common(18):
    print(f'{fn:36s} {v/cnt[fn]:10.2f}  {cnt[fn]}')
