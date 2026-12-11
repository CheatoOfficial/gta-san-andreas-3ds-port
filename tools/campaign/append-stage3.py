"""Append the stage-3 results (New view curve, Old population and view curves) to docs/3DS_PRESETS.md."""
import pathlib

p = pathlib.Path('docs/3DS_PRESETS.md')
text = p.read_text(encoding='utf-8')

section = '''
### Stage 3 - the two lanes are shaped differently (b201, shipped builds)

Route-window mean, every row with its `settings:` line verified.

**New 3DS - the view.** Population 10/10, shadows on:

| draw/detail/drive | route-window mean | presents/s |
|---|---|---|
| 30/55/30 | 39.46 | 25.0 (cap) |
| 32/56/38 | 39.10 | 25.0 |
| 34/58/40 | 40.22 | 24.9 |
| **36/60/42** (`wide`) | **40.45** | **24.7** |
| 38/62/45 | 42.36 | 23.6 |
| 42/66/50 | 42.46 | 23.5 |

Flat within a millisecond from 30 to 36, then 1.9 ms for the next two units and another flat shelf after that.

**Old 3DS - the population.** View 18/45/30, shadows off, textures low:

| peds/traffic | route-window mean | presents/s |
|---|---|---|
| 10/10 | 50.02 | 20.0 |
| 15/15 | 60.47 | 16.5 |
| 25/25 | 69.82 | 14.3 |

New cost 0.3 ms for the same 10 -> 15 step; the Old profile pays **10.5 ms** and is roughly 3x more sensitive per
pedestrian. The compact profile's smaller geometry and texture budget means extra entities push it into a different
regime, not just more draws. Empty streets on Old are a requirement, not a preference.

**Old 3DS - the view.** Population 10/10, shadows off, textures low:

| draw_distance | route-window mean | presents/s |
|---|---|---|
| 18 | 50.02 | 20.0 |
| **22** | **50.21** | **19.9** |
| 26 | 51.15 | 19.6 |

So the Old lane can afford a *longer* view where it cannot afford a crowd: 22 is free within noise and 26 costs 1.1 ms.
The documented Old balanced preset (`draw_distance=18`) is leaving four units of view on the table for a fifth of a
millisecond; **22/45/30 with shadows off and 10/10 is the better Old setting** at the same 19.9-20.0 presents/s.
'''

anchor = '\n## The presets to copy into ps2rc.cfg'
assert anchor in text
text = text.replace(anchor, section + anchor, 1)
p.write_text(text, encoding='utf-8')
print('stage 3 appended')
