"""Replace the Old-lane section in docs/3DS_PRESETS.md with the complete stage-5 picture."""
import pathlib

p = pathlib.Path('docs/3DS_PRESETS.md')
text = p.read_text(encoding='utf-8')

start = text.index('So the Old frame time barely moves with the view')
end = text.index('\n## The presets to copy into ps2rc.cfg')

new = '''### Stage 5 - the Old lane, measured properly (b201 Old build)

Route-window mean, every settings line verified. The Old lane repeats **exactly** - 18/45/30 measured 50.02 twice, to the
hundredth, where the New lane's controls spread 1.6 ms - so these differences are trustworthy.

| lever | values | route-window mean | presents/s |
|---|---|---|---|
| draw distance | 14 / 16 / 18 / 22 / 26 | 47.52 / 48.08 / **50.02** / 50.21 / 51.15 | 21.0 / 20.8 / 20.0 / 19.9 / 19.6 |
| peds+traffic | 5 / 10 / 15 / 25 | 49.36 / **50.02** / 60.47 / 69.82 | 20.3 / 20.0 / 16.5 / 14.3 |
| shadows | off / on | **50.02** / 51.76 | 20.0 / 19.3 |
| textures | low / full | **50.02** / 50.02 | same |
| mipmaps | off / on | **50.02** / 50.02 | same |

Three things follow:

1. **Free quality exists on Old too**: full textures and mipmaps cost nothing (the 2 MiB cache peaks at 1.6 MiB with zero
   failures or omissions). The old guidance's `textures=low` was paying image quality for a saving that does not exist.
2. **The crowd is the budget.** 5 -> 10 costs 0.66 ms; **10 -> 15 costs 10.5 ms**. 10/10 is the knee and the right setting.
3. **Shadows are the one lever that costs on Old** (1.7 ms) where they are free on New - so keep them off there.

The view is a taste choice above the knee: `draw_distance=14` gives 21.0 presents/s, `16` 20.8, `18` 20.0. The static cut
band does not simply track the setting (14 -> 50 m, 18 -> 50 m, 22 -> 30 m, 26 -> 40 m, with 21/25/29/38 static meshes
culled per frame), so there is no single "best" here - a shorter view is both faster and less culled.

**Recommended Old setting**: `draw_distance=18 detail=45 drive_distance=30 textures=full mipmaps=1 shadows=0 peds=10
traffic=10` - 50.02 ms, 20.0 presents/s. Drop `draw_distance` to 14 for a frame per second more, or raise it to 22 if you
prefer distance over the 0.1 presents/s it costs.
'''
text = text[:start] + new + text[end:]
p.write_text(text, encoding='utf-8')
print('old-lane section replaced with stage 5')
