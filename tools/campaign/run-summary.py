"""Summarise one run: histogram tail, conversion cost, lit-split cache behaviour, route-window mean."""
import glob
import re
import statistics
import sys

name = sys.argv[1]
log = open('3ds-work/emu-logs/%s/session.log' % name, encoding='utf-8', errors='replace').read()

hist = re.findall(
    r'frame hist: (\d+) frames, p50 (\d+) ms p90 (\d+) p99 (\d+) p99\.9 (\d+) worst (\d+) '
    r'\| over 40 ms: (\d+) \(([\d.]+)%\)', log)
print('hist windows:', len(hist))
if hist:
    print('  p50 %2.0f  p90 %2.0f  p99 %3.0f  p99.9 %3.0f  worst %3.0f  over40 %5.1f%%' % (
        statistics.median(int(x[1]) for x in hist), statistics.median(int(x[2]) for x in hist),
        statistics.median(int(x[3]) for x in hist), statistics.median(int(x[4]) for x in hist),
        max(int(x[5]) for x in hist), statistics.median(float(x[7]) for x in hist)))

conv = re.findall(
    r'Citro3D convert \(120 frames, per frame\): static ([\d.]+) ms (\d+) verts (\d+) calls '
    r'\| lit ([\d.]+) ms (\d+) verts (\d+) calls', log)
if conv:
    print('  convert: static %.2f ms | lit %.2f ms  (b203 baseline 5.20 / 9.40)' % (
        statistics.median(float(x[0]) for x in conv), statistics.median(float(x[3]) for x in conv)))

split = re.findall(
    r'Citro3D lit split \(120 frames, per frame\): hash ([\d.]+) ms \((\d+)\) \| hit screen ([\d.]+) ms '
    r'\((\d+)\) \| convert ([\d.]+) ms \((\d+)\)', log)
if split:
    print('  lit split: hit screen %.2f ms (%d/it) | convert %.2f ms (%d/it)  (baseline convert 10.60 ms, 33/it)' % (
        statistics.median(float(x[2]) for x in split), statistics.median(int(x[3]) for x in split),
        statistics.median(float(x[4]) for x in split), statistics.median(int(x[5]) for x in split)))

static_split = re.findall(
    r'Citro3D static split \(120 frames, per frame\): hash ([\d.]+) ms \((\d+)\) \| hit screen ([\d.]+) ms '
    r'\((\d+)\) \| convert ([\d.]+) ms \((\d+)\)', log)
if static_split:
    print('  static split: hit screen %.2f ms (%d/it) | convert %.2f ms (%d/it)  (baseline convert 5.96 ms, 38/it)' % (
        statistics.median(float(x[2]) for x in static_split), statistics.median(int(x[3]) for x in static_split),
        statistics.median(float(x[4]) for x in static_split), statistics.median(int(x[5]) for x in static_split)))

timing = re.findall(
    r'Citro3D timing \(120 frames, ms/frame\): between-presents ([\d.]+) FrameBegin-wait [\d.]+ submit ([\d.]+)'
    r'.*?FrameEnd ([\d.]+)', log)
tot = [float(a) + float(b) + float(c) for a, b, c in timing]
win = tot[12:37] if len(tot) >= 37 else tot
if win:
    print('  windows %d, route-window mean %.2f ms (%.2f per second)' % (
        len(win), sum(win) / len(win), 1000.0 / (sum(win) / len(win))))
    print('  window values:', ' '.join('%.0f' % v for v in win))
