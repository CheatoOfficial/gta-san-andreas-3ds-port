"""List every run that recorded a frame histogram, against the settings it ran with.

The campaign's results are worth mining before spending another build cycle: each session.log holds
`frame hist:` lines (p50/p90/p99/over-40) and the summariser echoes the cfg the run used.
"""
import glob
import os
import re
import statistics

rows = []
for p in glob.glob('3ds-work/emu-logs/*/session.log'):
    try:
        log = open(p, encoding='utf-8', errors='replace').read()
    except OSError:
        continue
    h = re.findall(
        r'frame hist: (\d+) frames, p50 (\d+) ms p90 (\d+) p99 (\d+) p99\.9 (\d+) worst (\d+) '
        r'\| over 40 ms: (\d+) \(([\d.]+)%\)', log)
    if not h:
        continue
    cfg = re.findall(
        r'cfg draw=(\d+) detail=(\d+) drive=(\d+) shadows=(\w+) peds=(\d+) traffic=(\d+)', log)
    cfg = cfg[-1] if cfg else ('?',) * 6
    rows.append((os.path.basename(os.path.dirname(p)), cfg, h))

rows.sort()
print('run                          draw/det/drive shad ped traf   n    p50   p90   p99  over40%')
for name, cfg, h in rows:
    p50 = statistics.median(int(x[1]) for x in h)
    p90 = statistics.median(int(x[2]) for x in h)
    p99 = statistics.median(int(x[3]) for x in h)
    o40 = statistics.median(float(x[7]) for x in h)
    c = '%s/%s/%s s=%s p%s t%s' % (cfg[0], cfg[1], cfg[2], cfg[3][:1], cfg[4], cfg[5])
    print('%-28s %-20s %3d  %4.0f  %4.0f  %5.0f  %6.1f' % (name, c, len(h), p50, p90, p99, o40))
