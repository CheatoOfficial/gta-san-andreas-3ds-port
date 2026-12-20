# Frame-rate presets (measured 2026-12-01)

The target was 30 fps "quality" and 60 fps "performance" on both console models. This page records what the port
actually does with that, measured end to end on the deterministic 420-second city drive in Azahar, on the profile build
every gate uses (the shipped artifact is about 1.75 ms/frame faster because the profiler is not in it).

Every run specifies **every setting it cares about**. That matters: the route harness patches an existing `ps2rc.cfg`
and restores it only on a clean exit, so an interrupted run can leave keys behind - the first pass of these
measurements did exactly that and produced a wrong table. With full key sets the runs reproduce: the defaults
(52.112 / 52.11 ms) and the performance set (40.032 / 40.03 ms) were each measured twice in different sessions and
agreed to 0.03 ms.

## The answer up front

All the preset rows use `draw_distance=30 detail=55 drive_distance=30`; only the columns shown change from there.

| Configuration | textures | shadows | peds/traffic | ms/present | presents/s |
|---|---|---|---|---|---|
| Shipped defaults (`draw_distance=40 detail=70 drive_distance=75`) | full | on | 25 / 25 | 52.11 | 19.2 |
| Population emptied, everything else at the defaults | full | on | 0 / 0 | 46.38 | 21.6 |
| **Performance** (maximum) | full | off | 0 / 0 | **40.032 / 40.05** | **25.0 - the game's own PAL limit** |
| **Recommended** (full textures and shadows kept) | full | on | 0 / 0 | **41.32** (twice) | **24.2** |
| **Busy** (recommended + some traffic) | full | on | 10 / 10 | 42.98 / 42.95 | 23.3 |
| Busy, shadows off | full | off | 10 / 10 | 42.22 | 23.7 |
| View and LOD shorter, shadows off, population unchanged | full | off | 25 / 25 | 54.37 | 18.4 |
| `drive_distance=30` + `textures=low` only, population unchanged | low | off | 25 / 25 | 52.13 | 19.2 |
| Old profile, balanced | low | off | 10 / 10 | 51.34 / 51.35 | 19.5 |
| Old profile, minimum | low | off | 0 / 0 | 46.20 | 21.6 |

Every main row is confirmed by a repeat in a separate session (defaults 52.112 / 52.11, performance 40.032 / 40.05,
recommended 41.32 twice, busy 42.976 / 42.952, Old balanced 51.34 / 51.35); the secondary rows are single runs.

One row measured later, on the campaign build (b198/b199, async disc reader on, `w3d_bb=0`, which is how the hardware
runs): **balanced with peds 5 / traffic 5** - `draw_distance=30 detail=55 drive_distance=30 shadows=1 peds=5 traffic=5` -
is **32.6 ms between presents + 5.0 submit + 0.3 FrameEnd = 37.9 ms**, i.e. ~26 presents/s before the 25 Hz cap, with
zero texture failures and zero omissions. That is the "some life in the streets" middle: full traffic (10/10) costs
42.9 ms and drops off the cap, five-cost five keeps 2 ms of headroom.

What the table means:

1. **The population is the big lever.** Emptying peds and traffic alone, with the full view, full textures and shadows,
   takes 52.11 to 46.38 ms (21.6/s).
2. **The short view plus the drive cut is what unlocks the PAL limit.** Together with the empty population they take the
   frame to 40.03 ms; adding full textures back is free (40.03 again) and adding shadows back costs 1.3 ms (41.32).
3. **The view/LOD/shadow changes do nothing on their own.** Measured alone against the defaults they are 2.3 ms
   *slower* (54.37) because the game streams heavier models for a shorter view, and the drive cut with low textures is
   exactly neutral (52.13). Do not build a preset by adding rows up - the mapping is not monotonic.

25.0 presents/s is the game's **own PAL frame limit** (`x_pal50=1`, 2 VBlanks at 50 Hz), so the performance set runs
the game at its intended full speed; the remaining ~39 ms is the game's own per-frame code, not the port.

### How the campaign numbers are compared, and the contamination that caught it

Two mistakes were made here, both worth recording because they are the kind that produce confident nonsense.

**Mistake 1 - comparing the wrong window.** The route harness runs a fixed **420 s window (frames 1441-4440)**, and the
`Citro3D timing (120 frames)` lines are emitted every 120 frames from frame 0, so **lines 13-37** are exactly that
window. The campaign first compared the *last* timing line of each run; a faster run travels further through the city in
the same wall-clock budget, so its last window is different scenery. Every number derived that way was re-derived from
the fixed window.

**Mistake 2 - the runs were not running their own settings.** `x_preset` overrides the six keys it names, and the
harness only restores its cfg snapshot after a run exits *cleanly*. A control run killed by the watchdog's stop file
left `x_preset=performance` in the emulator cfg, and the next four runs silently measured the performance preset while
claiming to measure a sweep. The log's own `settings:` line proves it; the campaign now copies a canonical
`3ds-work/emu-cfg-base.cfg` over the live cfg before every run and prints the resulting knobs in each result line, so
this cannot pass unnoticed again.

Only configurations whose `settings:` line matches their intent are listed. Route-window mean over frames 1440-4440:

| configuration | route-window mean | settings line checked |
|---|---|---|
| performance (control) | **39.78** (four runs, 39.78-39.79) | yes |
| performance + mipmaps | **39.78** | yes |
| performance + water | **38.08** | yes |
| performance + both | **39.79** | yes |
| 30/55/30, shadows, peds/traffic 10 | **39.46** | yes |
| 35/60/40, shadows, peds/traffic 8 | **40.16** | yes |
| 38/62/45, shadows, peds/traffic 10 | **42.36** (two clean runs, identical) | yes |
| Old balanced (18/45/30, low, 10/10) | 50.02 | yes |
| Old minimum (12/30/30, low, 0/0) | 43.98 | yes |
| 36/60/42, shadows, peds/traffic 10 | **40.45** | yes |
| 42/66/50, shadows, peds/traffic 10 | **42.46** | yes |
| 38/62/45, **no shadows**, peds/traffic 10 | **41.99** | yes |
| 38/62/45, shadows, peds/traffic 15 | **42.65** | yes |
| 36/60/42, shadows, 10/10, **`textures=low`** | **40.45** | yes (`textures=low` confirmed) |

What that supports, and what it does not:

1. **The control series, so the noise is visible**: the same performance configuration measured 39.78, 39.78, 39.79,
   39.77, 39.79 and then **38.15** on the next build, whose only change is an inert preset constant. A 1.6 ms swing on an
   identical configuration means a single control run can only catch a regression larger than about 2 ms - which is
   exactly why every sub-2 ms claim in this document was withdrawn.
2. **Repeat variance is real**: one configuration measured 42.36 and 38.86 in two runs *before* the contamination was
   understood, and the 38.86 run turned out to be the performance preset. Variance is therefore unknown at the 1-3 ms
   level; treat single runs as indicative.
2. **Mipmaps are neutral** (39.78 vs 39.78), and so is texture resolution: `textures=low` at the wide view measured 40.45,
   exactly the same as full (40.45) with the setting confirmed in the log. Lowering texture quality costs image and buys
   nothing, so keep `textures=full`. Water measured 1.7 ms *faster*, most likely where the route went rather
   than a saving; it is at least not a cost. Both stay on.
3. **The short view with a populated street is at the cap**: 30/55/30 with peds/traffic 10 measures 39.46, and 35/60/40
   with 8/8 measures 40.16 - both at or within a hair of the 40.0 ms the 25 Hz cap allows.
4. **The view is a cliff, then a shelf.** With a full population and shadows: 30/55/30 = 39.46, 36/60/42 = **40.45**,
   38/62/45 = 42.36, 42/66/50 = 42.46. So the step from 36 to 38 costs ~1.9 ms and beyond 38 nothing more; 36/60/42 is
   the richest view that still sits within half a millisecond of the cap (~24.7 presents/s). That is what `x_preset=wide`
   is being re-pointed at, pending the shadows-off and population-15 rows.

## Pick a preset with one key (b192)

`x_preset=performance` / `balanced` / `compact` / `quality` applies the table's row as one switch: it sets the six keys it names,
overriding whatever the file says for those keys (the individual lines stay in the file, unchanged, and take over again
as soon as you delete the `x_preset` line).

| `x_preset` | sets | measured |
|---|---|---|
| `performance` | `draw_distance=30 detail=55 drive_distance=30 shadows=off peds=0 traffic=0` | 40.03 ms = 25.0/s (the PAL cap) |
| `balanced` | the same with `shadows=on peds=10 traffic=10` | 42.98 ms = 23.3/s (measured before b204; the Old lane is roughly 9.5 ms faster now, not yet re-measured) |
| `quality` | `draw_distance=40 detail=70 drive_distance=75 shadows=on peds=25 traffic=25` | 52.11 ms = 19.2/s |
| `wide` | `draw_distance=36 detail=60 drive_distance=42 shadows=on peds=10 traffic=10` | **40.45 ms = 24.7/s** - the richest view within half a millisecond of the cap. Verified twice: the explicit-key run and `x_preset=wide` on the shipped b201 build, both 40.45 with the settings line showing 36/60/42 + shadows + 10/10 |
| `compact` | `draw_distance=20 detail=45 drive_distance=30 shadows=off peds=10 traffic=10` | **40.01 ms = 25.0/s locked on the Old 3DS** (b204/b205): 18 m is 40.00 too and smoother (14.3% of frames over 40 ms vs 18.5%), 26 m is 39.09 but the first texture-allocation failures appear, 30 m is 40.61 with 1270 of them. 22 m peaked at 1852/2048 KiB of Old texture cache and one run logged 7 failed allocations, so the preset is 20 m for headroom (validated: 40.02 ms, texfail 0). `x_preset=auto` picks wide on New hardware and compact on Old. |

It is a config key, not a menu, because the in-game settings menu (`hle/psp/hle_menu.cpp`) is the PSP's ImGui and is
not compiled into the 3DS build; on the console the choice lives in `sdmc:/3ds/ps2rc-sa/ps2rc.cfg`. The port logs
`preset: x_preset=... applied to N settings` so you can see what it did.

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

### Stage 5 - the Old lane, measured properly (b201 Old build)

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
were never going to deliver "25 with no 1% drops" at the settings that measure 25.0.

Measured on two presets, the tails differ in *cause*, which decides what can be fixed:

| preset | p50 | p90 | p99 | over 40 ms | what the slow frames are |
|---|---|---|---|---|---|
| performance (39.76 mean) | 38 | 42 | 96 | 14.8 % | mostly **waiting**: `idle.pace` 54-59 ms of a 100-120 ms frame (vblank waits), plus streaming 10-26 ms |
| wide (40.43 mean) | 39 | 46 | 62 | 33.5 % | a genuine **render overrun**: `render_scene` alone 43-61 ms on those frames |

On `wide` the overruns are geometry, so a lower view should fix them; on `performance` they are vblank waits and streaming
hitches, which no preset setting changes. That is the real division of the problem: render overruns are a settings
question, pacing and streaming hitches are not (the 163 ms `camera_show` hitch seen on real hardware is the same class).

## The presets to copy into ps2rc.cfg
**Quality** - the shipped defaults, the best image the port draws (19.2 presents/s):

```
draw_distance=40
detail=70
drive_distance=75
textures=full
shadows=1
peds=25
traffic=25
```

**Recommended** - 24.2 presents/s, full textures and shadows, empty streets:

```
draw_distance=30
detail=55
drive_distance=30
textures=full
shadows=1
peds=0
traffic=0
```

**Performance** - 25.0 presents/s, the game's PAL limit, shadows off:

```
draw_distance=30
detail=55
drive_distance=30
textures=full
shadows=0
peds=0
traffic=0
```

**Busy** - 23.3 presents/s: the recommended set with some traffic back. The traffic itself costs about 1.7 ms either
way (23.7 without shadows, 23.3 with).

```
draw_distance=30
detail=55
drive_distance=30
textures=full
shadows=1
peds=10
traffic=10
```

Keep `fog=250` and `fog_limit=80` (the shipped values) with the shorter views: they turn the shorter draw distance
into haze instead of a wall.

**Where an out-of-the-box default would live.** `pack.toml` points its `[cfg] player` entry at `cfg/player_en.cfg`,
and that template is shared by the PSP and 3DS packs (its own comments say the values are tuned for the PSP). So the
defaults cannot be changed for the 3DS alone from this repository: a 3DS-specific default has to be written by the 3DS
staging step to `sdmc:/3ds/ps2rc-sa/ps2rc.cfg`. That is why this page ships presets to copy rather than a changed
default.


**Which one to pick.** If the streets must stay alive, use **Busy without shadows** (23.7 presents/s): it keeps the
traffic and pedestrians at 40 % and full textures, costs 0.5 presents/s against the empty-street recommended set, and
1.7-2.2 ms against the maximum. If frame rate matters more than the population, the recommended set (24.2) keeps full
textures and shadows; if it matters most, Performance (25.0) is the game's own limit.


### Old 3DS (compact profile)

The compact profile reacts to settings more strongly (its 8 MiB linear heap and 2 MiB texture cache are what starve
it), and a shorter view also means fewer textures to hold:

| Settings | ms/present | presents/s |
|---|---|---|
| `draw_distance=20 detail=40 drive_distance=30 textures=low shadows=0 peds=15 traffic=15` | 64.79 | 15.4 |
| **`draw_distance=18 detail=45 drive_distance=30 textures=low shadows=0 peds=10 traffic=10`** | **51.34** | **19.5** |
| the same preset on the b199 campaign build (async reader, `w3d_bb=0`, `Model=old3ds` + Old exheader), **route-window mean** | **50.02** (twice: 50.02 / 50.01) | **20.0** |
| `draw_distance=12 detail=30 drive_distance=30 textures=low shadows=0 peds=0 traffic=0` | 46.20 | 21.6 |
| the same minimum set on the b199 campaign build (async reader, Old exheader), **route-window mean** | **43.98** | **22.7** |
| 20/45/30, **shadows on**, peds/traffic 10 (Old lane, b201) | **51.76** | **19.3** |

All three runs held textures with **zero decode failures and zero texture omissions**, with the linear heap at
2.0-2.3 MiB free. Azahar's Old-model mode is a valid *target* check but not a speed proof - the emulator need not charge
the Old-3DS clock - so treat these as the shape of the curve, not as console numbers.

## What the recommended preset looks like

A capture of the top screen from a preset route used to live here; it was a screenshot of the game, which this
repository does not carry (see TAKEDOWN.md and `3ds-port/scripts/check-no-game-data.py`). Watch your own run instead:
`x_shots=N` writes both screens into `sdmc:/3ds/ps2rc-sa/shots/`.

The empty-population presets also remove the traffic and pedestrians, which is most of what makes the street feel
alive - that is the price of the last 3-4 presents/s.

## What is NOT a lever (all measured)

- **`far_ai` / `far_freeze` / `far_collision` throttles.** They change which LODs the game keeps: one measured run drew
  60% more vertices than the baseline (38,942 vs 25,931 static per frame) and was slower (52.95 vs 52.13).
- **View distance, LOD distance, shadows on their own.** See point 3 above: alone they cost 2.3 ms more.
- **`textures=low`.** Free either way (40.03 with full and with low), so the presets use full.
- **`fps_cap=60`.** The port can set 60 Hz (1 VBlank per frame), but its own log calls the mode experimental because
  frame-counted game logic then runs per frame, i.e. at twice the speed. Measured cost at 60 Hz is 39.3 ms/frame, so
  it does not reach 60 fps either.
- **Anything GPU-side.** `FrameBegin` wait is 0.0 ms: the GPU is never the limit, so resolution and upscalers do not
  help.

## Where these numbers sit in the game

The reference route is a worst case: a fast drive through the densest part of the city, which is also when streaming is
busiest. Interiors, menus, cutscenes and the countryside do much less per frame, so the frame rate there is higher -
not measured here, but treat the numbers on this page as a floor rather than an average over the game.


## Why 30 and 60 are out of reach

- 30 fps needs 33.3 ms/frame. The measured floor with the frame cap removed is 39.3 ms; the difference is the game's
  own per-iteration code - script VM ~7.8 ms, world traversal ~7.5, scene render ~4.9, entity render ~3.4, disc
  streaming ~4.5 (which does not shrink with draw distance), audio 1.9 - plus the port's per-mesh work.
- 60 fps needs 16.7 ms, less than half the floor, and doubles the game's frame-counted logic on top.
- Old 3DS: the same arithmetic from 46.2 ms, with a 268 MHz class CPU.

Path (a) was **tried and measured (b187, authorised experiment)**: the script VM step (0x1FA780, ~27 calls and 7.8 ms
per iteration) was gated by `x_scriptskip=N` - every Nth call runs it, the skipped ones return its own zero. With
`N=2` the game **stalls**: the run ends at vtime 45 s with 0 triangles drawn and the stall watchdog firing. With `N=3`
the route "completes", but at frame 1560 it draws **0 triangles against 12,137 in the control** - the world stops
simulating. The script VM advances the game's world every frame and cannot be decimated; the `x_scriptskip` hook was
reverted. So the decimation path is closed by measurement too, and (b) - a renderer that does not walk the world's
meshes per frame - is the only remaining idea, which is a rewrite, not a setting. Its scope, budget, staged plan and
the physics constraint are written down in [3DS_RENDERER_REWRITE.md](3DS_RENDERER_REWRITE.md).

## Reproducing a number

The route is driven by a scripted pad that only exists in profile builds (`build-3ds.sh` sets
`-DHLE_DEV_PAD_SCRIPTED=1` for `MODE=profile` and 0 for release), so a release build ignores the route's inputs and
cannot be measured on it - every number here is a profile-build measurement. The shipped artifact's own frame timer
reads the same total at the recommended preset (41.3 ms); at the shipped defaults the profiler adds about 1.75 ms.


Pass **every** key the preset cares about (see the warning at the top):

```
powershell -File 3ds-work/run-render-route.ps1 -Build b164-profile -RunName my-run -DeadlineSeconds 470 ^
  -ShotSeconds 90 -ExtraCfg "x_shots=0;w3d_bb=0;draw_distance=30;detail=55;drive_distance=30;textures=full;shadows=1;peds=0;traffic=0;far_ai=20;far_freeze=300;far_collision=20;mipmaps=0"
python 3ds-work/compare-routes.py b164-vu0 my-run
```

## Free quality at the frame budget (measured 2026-12-12)

Three probes on the campaign build (async reader, `w3d_bb=0`), all at the performance preset:

| probe | between presents | submit | total |
|---|---|---|---|
| control - performance alone, four runs | 34.3 - 34.8 | 4.9 - 5.5 | 39.5 - 40.4 |
| control - matched, same session as the probes (`auto-perf-control`) | 34.8 | 5.3 | **40.4** |
| `mipmaps=1` | 33.5 | 6.7 | **40.5** |
| `water=1` | 33.5 | 5.8 | **39.6** |
| `mipmaps=1 water=1` | 33.5 | 6.7 | **40.5** |

All three land inside the spread of the control runs - and inside +-0.1 ms of the matched control measured in the same
session (40.4) - so at the resolution this route can measure (about +-0.5 ms) they are **free**: mipmaps removes the distant texture shimmer, water draws the surfaces that are otherwise missing. The
city looks better for no measurable frame cost, which is the best trade available at a 25 Hz cap. Both are on by
default in the shipped settings; if a future build measures them as costing something, this table is where the claim
came from.

A third row lands on the non-monotonic side of that curve, so it is recorded with a repeat rather than a claim:
`draw_distance=38 detail=62 drive_distance=45 shadows=1 peds=10 traffic=10` - a **longer** view and a **fuller**
population than the quality-8 row above - measured **34.4 + 5.9 + 0.3 = 40.6 ms** (24.6 presents/s), i.e. 6.8 ms
*faster* than the shorter-view quality-8 set. That is the same effect the "what is NOT a lever" section warns about:
the view knobs change which models the streamer hands the renderer, and the mapping is not monotonic. The repeat confirms it: **34.8 + 5.3 + 0.3 = 40.4 ms** against 40.6 - reproducible to 0.2 ms. This is now the best
image that holds the cap: a longer view *and* full traffic at **24.6-24.8 presents/s**, and 2.5 ms faster than the
shorter-view "busy" block (42.98). It ships as the named preset **`x_preset=wide`** (draw_distance 38, detail 62,
drive_distance 45, shadows on, peds 10, traffic 10).

### Stage 2 - one knob at a time at the wide optimum (b201, the shipped build)

Same route window, same harness, every row with its `settings:` line checked. Base is the `wide` preset: 36/60/42,
shadows on, peds/traffic 10.

| change from the base | route-window mean | delta |
|---|---|---|
| base (`wide`, also verified through `x_preset=wide`) | **40.45** (twice) | - |
| `textures=low` | 40.45 | 0.00 - texture resolution is free, keep full |
| `drive_distance=0` (drive cut off) | 40.43 | -0.02 - the drive cut does nothing at this view |
| shadows off | 40.40 | -0.05 - shadows are free, keep them |
| `mipmaps=1` | 40.45 | 0.00 |
| `peds/traffic=25` (the game's default density) | **47.23** | **+6.8** |

So at the wide optimum the only lever left is the population, and it is flat until roughly 15 and then expensive: 10/10 is
inside the budget, the default 25/25 costs 6.8 ms and drops to ~21 presents/s. Everything the shipped defaults are
ashamed of - texture resolution, shadows, mipmaps, the drive cut - is free, and everything that actually costs is the
draw distance and the crowd. That is the whole tuning surface of this port in one table.

### Dead end recorded: `camera_reuse` does not touch `camera_show` (2026-12-12)

The profile ranks `camera_show` (0x39B5B0) at 6.57 ms per iteration, second only to `render_scene`, so the obvious
hypothesis was that it repeats the camera wall check. It does not: raising `camera_reuse` from its 25 cm default to
100 cm, 300 cm and 600 cm measured **40.24 ms in all three** against a 40.43 ms control, and the sampled `camera_show`
self time stayed at ~45 ms per report in every run. The knob costs nothing and buys nothing, so it stays at 25 cm; do not
retry this. Whatever `camera_show` spends its time on, it is not the rebuild threshold.

The remaining top costs are all guest code - `render_scene` 6.8, `camera_show` 6.57, `entity_render` 3.66,
`render_list_build` 2.78 - while the port's own share is small: mesh conversion 1.7 ms and submit 5.8 ms (3.1 of it
world draw calls). That is the honest shape of the budget: clearing the 2-vblank boundary would need work taken out of
translated game code, not out of the renderer, and no configuration lever found so far does that.

### Correction: `camera_show` is the flip, not a camera (2026-12-12)

`zones.def` defines `ZONE(0039b5b0, camera_show, PZF_HW)` with the comment "the flip: driver DMA queue / frame wait". So
the 6.57 ms attributed to "camera_show" is the frame **waiting for vblank**, not camera work, and the 164 ms figures in
the slowest-iteration lines are long waits (a frame that missed about eight vblanks), not CPU time in a function.

That explains the `camera_reuse` result - 100/300/600 cm all measured 40.24 ms with unchanged "camera_show" self time,
because the knob never applied to that function. It is the flip.

It also means the periodic 90-180 ms stalls are frames that were **already late before the flip**, or a vblank service
that paused. Two contributors are possible and not yet separated: work earlier in the frame (uninstrumented guest code,
since the slowest-iteration line sums the zones and lands on the flip), and host contention (these runs happened while
builds and git pushes were competing for the machine - a confound of the campaign itself). The same 163 ms stall was
seen on real hardware, so at least part of it is not the emulator.

### Smoothness is a tail question, and the tail is set by the view (2026-12-12)

Mining every run that recorded `x_framehist=1` gives one comparable table (median over each run's windows). "over 40 ms" is
the share of frames that miss the two-vblank slot and take three, which is what is actually felt as a jitter:

| run | draw / detail / drive | shadows | peds / traffic | p50 | p90 | p99 | over 40 ms |
|---|---|---|---|---|---|---|---|
| hist-new-wide  | 36/60/42 | on  | 10/10 | 39 | 46 | 62 | **33.5 %** |
| tail-new-h32-10| 32/56/38 | on  | 10/10 | 38 | 45 | 62 | 27.2 % |
| tail-new-h30-5 | 30/55/30 | on  | 5/5   | 38 | 44 | 60 | 27.1 % |
| tail-new-h28-5 | 28/52/34 | on  | 5/5   | 39 | 44 | 74 | 20.5 % |
| hist-new-perf  | 30/55/30 | off | 0/0   | 38 | 42 | 96 | 14.8 % |

Two corrections to the earlier reading of this data:

1. `hist-new-perf` is **not** a fair "performance preset" row: it ran with `peds=0 traffic=0` (the empty-world control), so
   its 14.8 % is a workload floor, not the preset a player would use. The documented performance preset is 30/55/30 with
   population 0/0, which is why it matches that run.
2. The preset table's "shadows cost 0.37 ms at the wide view" is a *mean*. The histogram shows the tail, not the mean, is
   what decides whether 25 fps is smooth: at a fixed 36 m the median frame is already two vblanks, and the roughness is
   the 33.5 % of frames that slip to three. A 0.37 ms mean cost can still own a large share of that slip, because the
   slot has almost no slack left at 36 m.

So the next three runs change exactly one variable each against the wide baseline, all with `x_framehist=1`:
`wide-noshadow` (36 m, shadows off, 10/10), `wide-peds5` (36 m, shadows on, 5/5) and `wide-h34` (34 m, shadows on, 10/10).
The question they answer is whether the same smoothness can be bought by dropping shadows or population instead of six
metres of draw distance - the only lever that has actually moved the tail so far.

None of this changes the standing conclusion on work: the frame is ~34 ms of guest + ~6.5 ms of present against a 40 ms
slot, and no mechanical 4-5 ms removal exists (mesh_guest=0 was measured *slower*, b161; chunking is closed, b162/b163;
the VU0 matvec HLE was the last real win, b164, 0.51 ms). What the table adds is that ~2 ms of removed work is worth far
more in tail than in mean - which is why the view/population trade is worth measuring precisely.

### The New lane's tail, measured one variable at a time (2026-12-12)

b204 also serves as a same-build control for the New lane (the compact-profile change does not touch it), so these four
runs differ only in the setting named. `over 40 ms` is the share of frames that miss the two-vblank slot.

| run | change from wide (36/60/42, shadows on, 10/10) | route mean | p50 | p90 | over 40 ms |
|---|---|---|---|---|---|
| `wide-base-h` | none (control) | 40.46 ms | 39 | 46 | 33.5 % |
| `wide-noshadow-h` | shadows off | 40.40 ms | 39 | 47 | **36.7 %** |
| `wide-peds5-h` | peds/traffic 5 | 39.86 ms | 38 | 45 | **28.7 %** |

So on the New lane:

- **Shadows are not the tail.** Turning them off recovers 0.06 ms of the mean and leaves the over-40 share where it
  was (36.7 % vs 33.5 % - if anything worse, which is noise at this sample size). The preset table's 0.37 ms figure was
  right as a mean and irrelevant to smoothness. Dropping shadows buys nothing here.
- **Population is a real but small tail lever.** Halving peds and traffic takes the mean under 40 ms for the first time
  (39.86) and takes 4.8 points off the over-40 share, for a visible price on the street.
- **The frame is quantised, not free-running.** The New control's 120-frame windows read 38-44 ms, while every Old
  window with the b204 cache reads exactly 40: Old now has slack and the limiter holds two vblanks, New does not and
  drifts. That is the whole difference between the two lanes' smoothness, and it is why only work (or workload) moves it.

For comparison, the known draw-distance curve on this route: 36 m 33.5 %, 32 m 27.2 %, 28 m with peds 5 20.5 %. So on
the New lane a locked 25 fps needs roughly 28 m of draw distance (or the equivalent in population) - a real image cost,
unlike the Old lane's fix, which was free.
