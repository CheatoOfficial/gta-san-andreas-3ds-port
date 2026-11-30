# Frame-rate presets (measured 2026-12-01)

The target was 30 fps "quality" and 60 fps "performance" on both console models. This page records what the port
actually does with that, measured end to end on the deterministic 420-second city drive in Azahar, on the profile build
every gate uses (the shipped artifact is about 1.75 ms/frame faster because the profiler is not in it).

Every run below specifies **every setting it cares about**. That matters: the route harness patches an existing
`ps2rc.cfg` and restores it only on a clean exit, so an interrupted run can leave keys behind - the first pass of these
measurements did exactly that and produced a wrong table. With full key sets the runs are reproducible: the defaults
and the performance set were each measured twice in different sessions and agreed to 0.03 ms.

## The answer up front

| Configuration | ms/present | presents/s |
|---|---|---|
| Shipped defaults (`draw_distance=40 detail=70 drive_distance=75 textures=full shadows=1 peds=25 traffic=25`) | 52.11 | 19.2 |
| View and LOD shorter, shadows off, population unchanged | 54.37 | 18.4 |
| Population emptied, everything else at the defaults | 46.38 | 21.6 |
| `drive_distance=30` + `textures=low`, population unchanged | 52.13 | 19.2 |
| **Performance set** (short view, no shadows, empty population, drive cut, low textures) | **40.03** | **25.0 - the game's own PAL limit** |
| Old profile, balanced | 51.34 | 19.5 |
| Old profile, minimum | 46.20 | 21.6 |

Three things this table says:

1. **The population is the largest single lever.** Emptying peds and traffic alone takes 52.11 to 46.38 ms (21.6/s)
   with the full view, full textures and shadows untouched.
2. **Shortening the view or the LOD, or turning shadows off, does not help.** Measured alone they are 2.3 ms *slower*
   (54.37), and the drive-distance cut plus low textures are exactly neutral (52.13). The game's streaming reacts to a
   shorter view by keeping heavier models, so the frame cost is set by what it decides to draw, not by the setting.
3. **Do not add the rows up.** Because of that feedback the mapping is not monotonic: the full performance set
   (40.03) is faster than either half of it measured alone.

25.0 presents/s is the game's **own PAL frame limit** (`x_pal50=1`, 2 VBlanks at 50 Hz), so the performance set runs
the game at its intended full speed; the remaining ~39 ms is the game's own per-frame code, not the port.

## The three presets to copy into ps2rc.cfg

**Quality** - the shipped defaults, the best image the port draws:

```
draw_distance=40
detail=70
drive_distance=75
textures=full
shadows=1
peds=25
traffic=25
```

**Balanced** - 21.6 presents/s, keeps the full view, the full textures and the shadows, but the streets are empty:

```
peds=0
traffic=0
```

**Performance** - 25.0 presents/s, the game's PAL limit:

```
draw_distance=30
detail=55
drive_distance=30
textures=low
shadows=0
peds=0
traffic=0
```

Keep `fog=250` and `fog_limit=80` (the shipped values) with the shorter views: they turn the shorter draw distance
into haze instead of a wall.

### Old 3DS (compact profile)

The compact profile reacts to settings more strongly (its 8 MiB linear heap and 2 MiB texture cache are what starve
it), and a shorter view also means fewer textures to hold:

| Settings | ms/present | presents/s |
|---|---|---|
| `draw_distance=20 detail=40 drive_distance=30 textures=low shadows=0 peds=15 traffic=15` | 64.79 | 15.4 |
| **`draw_distance=18 detail=45 drive_distance=30 textures=low shadows=0 peds=10 traffic=10`** | **51.34** | **19.5** |
| `draw_distance=12 detail=30 drive_distance=30 textures=low shadows=0 peds=0 traffic=0` | 46.20 | 21.6 |

All three runs held textures with **zero decode failures and zero texture omissions**, with the linear heap at
2.0-2.3 MiB free. Azahar's Old-model mode is a valid *target* check but not a speed proof - the emulator need not charge
the Old-3DS clock - so treat these as the shape of the curve, not as console numbers.

## What the performance preset looks like

Captured from the 3DS top screen during the preset route (the runs stream different content when the settings change,
so this is a picture of the preset, not a pixel-for-pixel comparison with another run):

![quality preset](img/preset-quality.png)

The empty-population presets also remove the traffic and pedestrians, which is most of what makes the street feel
alive - that is the price of the last 3-4 presents/s.

## What is NOT a lever (all measured)

- **`far_ai` / `far_freeze` / `far_collision` throttles.** They change which LODs the game keeps: one measured run drew
  60% more vertices than the baseline (38,942 vs 25,931 static per frame) and was slower (52.95 vs 52.13).
- **View distance, LOD distance, shadows.** See point 2 above: alone they cost 2.3 ms more.
- **`textures=low` and `drive_distance`.** Exactly neutral on their own (52.13 vs 52.11); they are in the performance
  set because that set was measured together, not because they pay individually.
- **`fps_cap=60`.** The port can set 60 Hz (1 VBlank per frame), but its own log calls the mode experimental because
  frame-counted game logic then runs per frame, i.e. at twice the speed. Measured cost at 60 Hz is 39.3 ms/frame, so
  it does not reach 60 fps either.
- **Anything GPU-side.** `FrameBegin` wait is 0.0 ms: the GPU is never the limit, so resolution and upscalers do not
  help.

## Why 30 and 60 are out of reach

- 30 fps needs 33.3 ms/frame. The measured floor with the frame cap removed is 39.3 ms; the difference is the game's
  own per-iteration code - script VM ~7.8 ms, world traversal ~7.5, scene render ~4.9, entity render ~3.4, disc
  streaming ~4.5 (which does not shrink with draw distance), audio 1.9 - plus the port's per-mesh work.
- 60 fps needs 16.7 ms, less than half the floor, and doubles the game's frame-counted logic on top.
- Old 3DS: the same arithmetic from 46.2 ms, with a 268 MHz class CPU.

If those targets are ever required, the only honest paths are (a) run the game's simulation at a lower rate than the
rendering, or (b) a different renderer that does not walk the world's meshes per frame. Both are research projects, not
settings.
