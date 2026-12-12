"""Record what the frame-time histogram says: a 25 fps average is not a smooth 25 fps."""
import pathlib

p = pathlib.Path('docs/3DS_PRESETS.md')
text = p.read_text(encoding='utf-8')

section = '''
## The tail: a 25 fps average is not a smooth 25 fps (b202, measured)

`x_framehist=1` buckets every frame by its time and reports p50/p90/p99/p99.9 and the share of frames over the 25 Hz
budget. On the `wide` preset (36/60/42, shadows, 10/10) the 120-frame mean is 40.43 ms, i.e. "25.0 presents/s" - and the
distribution behind that number is:

| statistic | value | equivalent rate |
|---|---|---|
| p50 | 38-41 ms | 25/s |
| p90 | 45-49 ms | ~21/s |
| p99 | 55-68 ms | ~16/s |
| p99.9 | 65-99 ms | 10-15/s |
| worst | 255 ms+ | a visible stall |
| **frames over 40 ms** | **27-52 %, median 33.5 %** | one frame in three misses |

The shape is vblank quantisation: the game gets two 20 ms vblanks per frame and needs its work to finish inside them. At
~40 ms of work it is sitting exactly on the boundary, so a third of frames slip to three vblanks (60 ms) and the tail
blows out.

**The target is not a 40 ms average, it is a p99 under 40 ms.** That means the per-frame work has to leave roughly 4-5 ms
of headroom, not 0 - which is why `performance` (mean 39.8) should be expected to have a similar tail, and why presets
were never going to deliver "25 with no 1% drops" at the settings that measure 25.0. Measured tails per preset follow in
the campaign log; the settings that clear the bar will be the recommendation.
'''
anchor = '\n## The presets to copy into ps2rc.cfg'
assert anchor in text
text = text.replace(anchor, section + anchor, 1)
p.write_text(text, encoding='utf-8')
print('tail section added')
