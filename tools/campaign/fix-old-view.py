"""Correct the Old-view conclusion in docs/3DS_PRESETS.md: the view is not free, the static cut pays for it."""
import pathlib

p = pathlib.Path('docs/3DS_PRESETS.md')
text = p.read_text(encoding='utf-8')

start = text.index('So the Old lane can afford a *longer* view where it cannot afford a crowd:')
end = text.index('\n## The presets to copy into ps2rc.cfg')

new = '''So the Old frame time barely moves with the view - but the frame time is the wrong instrument here, because the
renderer pays for a longer view by tightening its **static distance cut**. Read from the same logs:

| Old draw_distance | static cut band | static meshes culled per frame | route-window mean |
|---|---|---|---|
| **18** | **50 m** | 43 | 50.02 |
| 22 | 30 m | 59 | 50.21 |
| 26 | 40 m | 68 | 51.15 |

Raising the draw distance moved the cut from 50 m to 30 m (and back to 40 m at 26), i.e. it drowned the extra view in
culled buildings. The frame time stayed flat because the cut absorbed the cost, so "+0.19 ms for four more units of
view" was measuring the compensation, not a gift. **Keep `draw_distance=18` on Old** - it is the setting that keeps the
most buildings on screen at the same 20.0 presents/s.

The general lesson, written down because it has now bitten twice: a flat frame time is not evidence that a setting is
free. On this port it can mean the renderer chose to draw less. The static-cut line in `session.log`
(`Citro3D static distance cut ... cut now N m`) is the thing to read alongside the timing.
'''
text = text[:start] + new + text[end:]
p.write_text(text, encoding='utf-8')
print('old-view conclusion corrected')
