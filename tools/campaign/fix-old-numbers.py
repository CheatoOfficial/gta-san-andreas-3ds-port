"""Correct the Old-lane numbers in the docs to the route-window means.

Published earlier from last-window readings: Old balanced 47.6 ms = 21.0 presents/s, Old minimum 41.3 = 24.2. Route-window
means are 50.02/50.01 and 43.98, i.e. 20.0 and 22.7 presents/s - the same method error as the New rows.
"""
import pathlib

# --- 3DS_VALIDATION.md ----------------------------------------------------------------------------------------
v = pathlib.Path('docs/3DS_VALIDATION.md')
t = v.read_text(encoding='utf-8')
old_fr = ('**21.0** at the Old balanced preset (47.6 ms) and **24.2** at the Old minimum preset (41.3 ms), '
          'b199 campaign build with the async reader')
new_fr = ('**20.0** at the Old balanced preset (route-window mean 50.02, repeated 50.01) and **22.7** at the minimum '
          'preset (43.98), b199 campaign build with the async reader')
assert old_fr in t, 'validation frame-rate cell not found'
t = t.replace(old_fr, new_fr)

old_soak = ('partial - a 900 s Old balanced run repeats 47.6 ms exactly (41.2 + 6.1), textures clean')
new_soak = ('partial - a 900 s Old balanced run repeats the 420 s one to 0.01 ms (route-window 50.01 vs 50.02), '
            'textures clean')
assert old_soak in t, 'validation soak cell not found'
t = t.replace(old_soak, new_soak)
v.write_text(t, encoding='utf-8')

# --- 3DS_PRESETS.md -------------------------------------------------------------------------------------------
p = pathlib.Path('docs/3DS_PRESETS.md')
t = p.read_text(encoding='utf-8')

old_bal = ('| the same preset on the b199 campaign build (async reader, `w3d_bb=0`, `Model=old3ds` + Old exheader) | '
           '**47.6** (41.2 + 6.1 + 0.3) | **21.0** |')
new_bal = ('| the same preset on the b199 campaign build (async reader, `w3d_bb=0`, `Model=old3ds` + Old exheader), '
           '**route-window mean** | **50.02** (twice: 50.02 / 50.01) | **20.0** |')
assert old_bal in t, 'old balanced row not found'
t = t.replace(old_bal, new_bal)

old_min = ('| the same minimum set on the b199 campaign build (async reader, Old exheader) | **41.3** (35.7 + 5.3 + 0.3) '
           '| **24.2** |')
new_min = ('| the same minimum set on the b199 campaign build (async reader, Old exheader), **route-window mean** | '
           '**43.98** | **22.7** |\n'
           '| 20/45/30, **shadows on**, peds/traffic 10 (Old lane, b201) | **51.76** | **19.3** |')
assert old_min in t, 'old minimum row not found'
t = t.replace(old_min, new_min)

p.write_text(t, encoding='utf-8')
print('old-lane numbers corrected in both documents')
