import json, re, sys
from pathlib import Path

root = Path(__file__).resolve().parent
name, expected_seconds, output = sys.argv[1:]
duration = int(expected_seconds)
run = root / 'emu-logs' / name
log = (run / 'session.log').read_text(errors='replace')
frames = [line for line in log.splitlines() if line.startswith('Citro3D frame ')]
# `meshes skipped` is the static distance cut (w3d_citro3d_backend.c): the compact/Old profile uses it by design to hold
# its budget, and the New profile disables it, so treating it as a defect made the Old soak fail a check it cannot pass.
# Hard defects stay hard; the cut is reported separately so a change in culling is still visible.
counters = [int(x) for line in frames for x in re.findall(
    r'(?:capacity-dropped|texture omissions|adapter error)=(-?\d+)', line)]
skipped = [int(x) for line in frames for x in re.findall(r'meshes skipped=(-?\d+)', line)]
cuts = re.findall(r'static distance cut .*?cut now ([^,]+),', log)
pressure = [int(x) for x in re.findall(r'^Citro3D texture pressure .*? failures=(\d+)', log, re.M)]
checks = {
    'completed': (run / 'result.txt').read_text().strip() == 'completed',
    'settings_restored': (run / 'settings-restored.txt').read_text().strip() == 'True',
    'full_duration_limit': f'host time limit reached ({duration} s)' in log,
    'no_failure_marker': not re.search(r'^(?:HANG:|FATAL\b)|GPU_TIMEOUT_after', log, re.M | re.I),
    'watchdog_started': bool(re.search(r'^hang watchdog: on\b', log, re.M)),
    'render_samples_present': len(frames) >= 100,
    'zero_sampled_render_errors': len(counters) == 3 * len(frames) and bool(counters) and not any(counters),
    'zero_texture_failures': bool(pressure) and not any(pressure),
}
last = re.findall(r'^Citro3D frame (\d+):', log, re.M)
report = {'accepted': all(checks.values()), 'run': name, 'checks': checks,
          'static_cut': {'samples_with_cut': sum(1 for x in skipped if x),
                         'worst_skipped_per_sample': max(skipped or [0]),
                         'last_band': cuts[-1] if cuts else None},
          'expected_seconds': duration, 'sampled_frames': len(frames),
          'last_sampled_frame': int(last[-1]) if last else None}
(root / output).write_text(json.dumps(report, indent=2))
print(json.dumps(report, indent=2))
sys.exit(0 if report['accepted'] else 1)
