# Frame-rate presets (measured 2026-12-01)

The target was 30 fps "quality" and 60 fps "performance" on both console models. This page records what the port
actually does with that, measured end to end on the deterministic 420-second city drive (Azahar, the profile build
every gate uses; the shipped artifact is about 1.75 ms/frame faster because the profiler is not in it).

## The answer up front

| Model | Shipped defaults | Best measured preset | 30 fps target (33.3 ms) | 60 fps target (16.7 ms) |
|---|---|---|---|---|
| New 3DS (full profile) | 52.13 ms = 19.2 presents/s | **40.05 ms = 25.0 presents/s** | not reachable (floor ~39.3 ms) | not reachable |
| Old 3DS (compact profile) | not measured | **51.34 ms = 19.5 presents/s recommended** (floor 46.20 = 21.6) | not reachable | not reachable |

25.0 presents/s is the game's **own PAL frame limit** (`x_pal50=1`, 2 VBlanks at 50 Hz). The New-3DS preset therefore
runs the game at its intended full speed; the remaining ~39 ms is the game's own per-frame work, not the port.

## The measurements

New 3DS mode, full profile, same route window (frames 1441-4440):

| Run | Settings | ms/present | presents/s |
|---|---|---|---|
| baseline | `draw_distance=40 detail=70 shadows=on` (shipped defaults) | 52.13 | 19.2 |
| **Q (recommended)** | `draw_distance=30 detail=55 shadows=0` | **40.05 / 40.03** (two runs) | **25.0** |
| P | `draw_distance=20 detail=40 peds=15 traffic=15 shadows=0` | 45.64 | 21.9 |
| D (minimum) | `draw_distance=15 detail=30 peds=0 traffic=0 drive_distance=30 textures=low shadows=0` | 40.01 | 25.0 |
| Q with `fps_cap=60` | `draw_distance=20 detail=40 peds=15 traffic=15 shadows=0 fps_cap=60` | 39.31 | 25.4 |

Old 3DS mode, compact profile (built with `MODEL=old3ds` and `emu-old64-uncompressed.rsf` so the Old-model lane is a
valid target; 44 MiB heap, 8 MiB linear, 2 MiB texture cache):

| Run | Settings | ms/present | presents/s |
|---|---|---|---|
| moderate | `draw_distance=20 detail=40 peds=15 traffic=15 shadows=0` | 64.79 | 15.4 |
| **balanced (recommended on Old)** | `draw_distance=18 detail=45 peds=10 traffic=10 shadows=0` | **51.34** | **19.5** |
| minimum (the floor) | `draw_distance=12 detail=30 peds=0 traffic=0 shadows=0` | 46.20 | 21.6 |

The Old profile reacts to settings more strongly than New 3DS (64.79 -> 51.34 -> 46.20 ms): its 8 MiB linear heap and
2 MiB texture cache are what starve it, and a shorter view also means fewer textures to hold. All three runs held
textures with zero failures and zero omissions.

## The two presets to copy into ps2rc.cfg

New 3DS - full PAL speed (25 fps) at a mild visual cut:

```
draw_distance=30
detail=55
shadows=0
```

Old 3DS - the same idea, pushed to the compact profile's smaller memory (the shorter view also cuts texture pressure,
which is what starves the Old profile):

```
draw_distance=18
detail=45
peds=10
traffic=10
shadows=0
```

That is the balanced 19.5/s setting. The floor is `draw_distance=12 detail=30 peds=0 traffic=0` at 21.6/s, but it
empties the city (see the note below).

Keep `fog=250` and `fog_limit=80` (the shipped values): they turn the short draw distance into haze instead of a wall.

## How this maps to "quality" and "performance" modes

- **Quality** = the shipped defaults (`draw_distance=40 detail=70 shadows=1`): the best image the port can draw, 19.2
  presents/s. There is no setting set that keeps that image at 30 fps - the page's floor says why.
- **Performance** = the preset above: 25.0 presents/s, which is the game's own PAL limit, so the port runs the game at
  full speed; the cost is a shorter view (30 % of the original draw distance instead of 40 %), simpler LOD switching
  (55 % instead of 70 %) and no car/ped shadows.
- Old 3DS: quality is the same defaults; performance is the balanced Old preset (19.5 presents/s) and the floor is the
  minimum one (21.6).


## What the recommended preset looks like

Captured from the 3DS top screen from the preset route. The runs stream different content when the settings change,
so this is a picture of the preset, not a pixel-for-pixel comparison with another run:

![quality preset](img/preset-quality.png)

The quality preset keeps the street, the nearby vehicles and the palm trees and lets the distant city fade into the
haze. The Old presets look noticeably sparser for their shorter view: at `draw_distance=12` the city is gone and only
the road, poles and sky remain, which is why the Old minimum is described as the floor rather than a recommendation.

## What is NOT a lever (all measured)

- **`far_ai` / `far_freeze` / `far_collision` throttles.** They change which LODs the game keeps: the measured run
  drew 60% more vertices than the baseline (38,942 vs 25,931 static per frame) and was slower (52.95 vs 52.13). This
  is why an early "logic-only" preset measured 47.16 ms and looked like a gain when it was mostly the different view.
- **Cutting geometry further on New 3DS.** D (`draw_distance=15 detail=30`) is 40.01 ms, Q is 40.05 ms: identical
  because both sit at the PAL cap, and the CPU floor with the cap removed is 39.3 ms. P at 45.64 ms is *slower* than Q
  with less geometry, because the game streams a different set of models for the shorter view.
- **`fps_cap=60`.** The port can set 60 Hz (1 VBlank per frame), but the port's own log calls the mode experimental
  because frame-counted game logic then runs per frame, i.e. at twice the speed. Measured cost at 60 Hz is 39.3
  ms/frame, so it does not reach 60 fps either.
- **Anything GPU-side.** `FrameBegin` wait is 0.0 ms: the GPU is never the limit, so resolution and upscalers do not
  help.

## Why 30 and 60 are out of reach

- 30 fps needs 33.3 ms/frame. The measured floor with the frame cap removed is 39.3 ms; the difference is the game's
  own per-iteration code - script VM ~7.8 ms, world traversal ~7.5, scene render ~4.9, entity render ~3.4, disc
  streaming ~4.5 (which does not shrink with draw distance), audio 1.9 - plus the port's per-mesh work. Settings
  cannot cut it; it would need the simulation itself (script/AI rates) decimated, which changes the game.
- 60 fps needs 16.7 ms - less than half the floor - and doubles the game's frame-counted logic on top.
- Old 3DS: the same arithmetic from 46.2 ms, with a 268 MHz class CPU.

If those targets are ever required, the only honest paths are (a) run the game's logic at a lower rate than the
rendering, or (b) a different renderer that does not walk the world's meshes per frame. Both are research projects,
not settings.
