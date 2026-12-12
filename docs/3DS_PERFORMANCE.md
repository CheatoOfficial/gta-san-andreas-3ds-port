# 3DS performance: measured costs, closed levers, open ones

This page is the short version of what a frame costs on the New 3DS port, what has already been measured and
rejected (do not repeat it), and what is genuinely left. Numbers come from the deterministic Azahar street route
(fixed window, frames 1441-4440) unless stated otherwise; they are **not** console frame times. `docs/HANDOFF.md`
has the dated evidence log and every decision JSON lives in `3ds-work/` (git-ignored).

## The frame, as of build 164

| Where | ms per present | Share | Notes |
|---|---|---|---|
| Between presents: game code, the 3D hook, disc reads | 45.3 | 87% | `game code` 44.6 + HLE 4.2 inside it; the hook is 10.5 ms per 3D frame and there are ~0.88 3D frames per present |
| Submit: Citro3D command building | 7.5 | 14% | world draw calls 4.7, the rest is the sky/2D passes and target switches |
| FrameBegin wait | 0.0 | - | the GPU is never the limit; an upscaler cannot help |
| FrameEnd | 0.3 | 1% | |
| **Total** | **52.1** | | b124 was 65.5; the November campaign took 13.4 ms out |

Profiler self-time per main-loop iteration (top items): `render_scene` 9.25, `camera_show` 8.15, disc reads 5.11
(synchronous on the route only; releases read asynchronously), `entity_render` 4.47, `render_list_build` 3.05,
`render_prerender` 2.04, then a long tail of 1-2 ms zones (streaming, audio, script, fading, 2D, game_process,
`hot_123770`, `world_process`, `entity_102930`). Sampled leaf costs inside those: `mesh_node` 5.80, `hot_4ceff0`
3.27 (per-mesh render-pipeline setup), `hle.vu0` 1.32 (the translated VU0 micro program), `hot_2713b0` 1.23,
`hle.memtrap` 1.11 (trapped register/VU accesses).

The renderer's own split, per 3D frame: `lit/skinned` 3.36, `state + draw commands` 2.08, `CPU path` 1.49,
`classification` 1.00, `texture` 1.03, `mesh lookup` 0.62, `atomic setup` 0.37, `conversion` 0.29, `re-bake` 0.09.
About 315 world draw calls per present for ~18.5k triangles: roughly one draw per mesh (193 meshes per 3D frame),
which is scene content, not a bug.

## Frame-rate presets (measured 2026-12-01)

The frame is CPU-bound, so the only settings that buy frame time are the ones that make the game draw and simulate
less - and they converge on the game's own cost. Measured on the route: shipped defaults 52.13 ms (19.2/s);
the measured performance preset (short view, drive cut, empty population) **40.03 ms (25.0/s, the game's PAL limit)**
and the same with full textures and shadows **41.32 ms (24.2/s)**; emptying the population alone 46.38 ms (21.6/s);
Old-model lane 64.79 -> 46.20 ms (15.4 -> 21.6/s) from the moderate to the minimum preset. With the frame cap removed
(`fps_cap=60`) the floor is 39.3 ms/frame, so 30 fps (33.3 ms) and 60 fps (16.7 ms) are not reachable by settings. The
full table, the copy-paste presets and the arithmetic are in [3DS_PRESETS.md](3DS_PRESETS.md).

## Closed levers (measured, with the number)

| Lever | Result | Why it is closed |
|---|---|---|
| Merge adjacent world batches (b157) | 0.000 ms | only 2-5 neighbours share state, texture *and* transform |
| Pack the vertex cache to enable merging (b158) | 0-1 extra merges per frame | neighbouring meshes are different objects with different world matrices |
| Chunk size `w3d_chunk=48` (b162) | -0.13 ms | runs of visible chunks already merge into one range draw; bigger chunks only coarsen culling and grow the CPU path |
| Chunk groups `w3d_chunk_group=16` (b163) | +0.22 ms but +5-9% triangles | the bigger group box answers inside/outside for the whole group, so culled chunks get drawn; fails the workload rule |
| Full GPU clipping `w3d_gband=0` (b151) | -4.26 ms | near-crossing chunks fell back to full-range CPU reconversion |
| Near-only triangle clip `w3d_gtri` (b155) | +0.10 ms, pixels differ | not worth loosening the visual gate |
| Skip the translated mesh node `mesh_guest=0` (b161) | -3.1 ms | it decides which pipelines and atomics draw; the scene changes (GE groups +22%) |
| Inline checked reads in the lit renderer (b149) | -0.008 ms | code growth cancels the call saving |
| `w3d_vframe=1` (b156) | +0.008 ms | noise |
| `-O3`, smaller-code build, inlining the float helpers | neutral or slower | measured per build; `ca3` is the codegen lever that did work |
| Native vector-normalize HLE (b165) | +0.016 ms | 447 static call sites, but not on a hot path |
| Async texture decode worker, core 2 (b169) | -0.82 ms | the whole decode is only 0.60 ms/frame; the drain waits longer than decoding inline, and the shifted frame timing moves the game's streaming (450k no-slot failures, 15x invalidations) |
| Sequential disc read-ahead (b170) | -0.136 ms | 8446 reads of ~24 KiB are random-offset (3.5% sequential); the 42 s of io is per-call FS IPC (~5 ms/read, ~17 ms/open), not bandwidth |
| HLE the top six leaf helpers by call count (b166 probe) | max 0.12 ms per iteration | static call sites do not measure frequency |

Retained from the same campaign, for reference: versioned mesh caches that never re-hash on a hit (b129/b131/b136/
b137, -5.8 ms over the night), texture hint + table-driven/CLUT decode (b127/b132/b133), `ca3` ARM clamp plus
shift-based timer reads (b128), cheaper profiler clock (b144, profiling only), skipped redundant shader flags (b148),
near-safe GPU X/Y clipping (b152, 0.404 ms), the VU0 matrix x vector HLE (b164, 0.512 / 0.508 ms).

## Open levers, in order of expected value

1. **Console profile data.** `ps2rc-sa-b164-gpulight-prof-legacy96.cia` writes per-function timings to
   `3ds/ps2rc-sa/session.log`. Nothing since b120 has been measured on hardware, so every remaining priority is
   inferred from Azahar. This is the cheapest real win available.
2. ~~**`hot_4ceff0`**~~ **Measured and dropped (b168).** It is a call tree of real work, not dispatch overhead: its own
   493-line body plus `fn_00369740` (6.15 us x 252/iteration = 1.55 ms) and `fn_0034eaf8` (2.30 us x 466 = 1.07 ms),
   each with callees of their own (the DMA kick inside `fn_00369740` arrives through an indirect dispatch). An HLE of
   the body would remove register shuffling from one node, not the work. The same verdict applies to `hot_2713b0`.
3. **The VU0 micro program (1.32 ms/iteration).** Already translated from the game's microcode by
   `ps2rc.vu.micro_gen` (regenerated per user, not editable). -O3 on that one translation unit was measured neutral
   (b167, -0.008 ms), so a win would need the generator's output or the runtime helpers it emits
   (`fdivq`/`fsqrtq`/`frsqrt`, clamps) changed and the whole program re-verified.
4. **Trapped register path (1.11 ms/iteration, 307 accesses at 3.6 us).** Every access is a safe point by design
   (virtual-time charge + scheduler check), which is what makes hardware polling loops progress. Cutting it is a
   runtime-timing change, not a mechanical one; it must be gated on identical captures *and* the game clock.

Not levers: the GPU (waits 0 ms, so upscalers such as PICA-SR are pointless here), the draw count (content-driven,
see above), and the audio mixer (already limited to 24 voices and measured neutral further).

## How to run the loop

- Build a profiling binary: `3ds-work/build-bNNN-profile.sh` (copy the last one, change `HLE_BUILD`/`BDIR`/`DIST`).
- Run the fixed route: `3ds-work/run-render-route.ps1 -Build bNNN-profile -RunName bNNN-x -DeadlineSeconds 470
  -ExtraCfg 'x_shots=0;detail=70;w3d_bb=0'`.
- Gate it: `python 3ds-work/route-gate.py <control-run> <candidate-run> <out.json>` — requires identical captures
  and identical sampled workload, zero sampled render errors, and no regression. Visual-only changes use
  `route-gate-visual.py`.
- Keep or restore with a controller script (`3ds-work/continue-bNNN.ps1`) that hash-guards the source and writes a
  decision JSON; never edit the source a controller owns.
- For a guest-function HLE: extract the generated function into `3ds-work/bNNN-tests/`, wrap it and the native
  version in a differential test over millions of random cases (NaN/Inf/denormals, unaligned and overlapping
  pointers, random register/VU state), comparing every register, VU0, FCR31, the COP1 accumulator and all of RAM.
  Only then add `HOOK(addr, name)` to `games/SLES-52541_v2.01/hooks.def` and `HLE_FN(name)` in
  `games/SLES-52541_v2.01/src/hle_game.c`. Builds regenerate the bindings; the translated original stays available
  as `hle_guest_<name>` for the profiler.

## External projects worth reading

- [sammwyy/gtasands](https://github.com/sammwyy/gtasands) and
  [glebububulabubube/gta-sa-nds-3ds-lol](https://github.com/glebububulabubube/gta-sa-nds-3ds-lol) are
  from-scratch GTA demakes for DS/DSi, not recompilations: they own their scene graph, vertex formats and display
  lists, so their wins (baked per-instance transforms, polygon budgets with hysteresis, per-pose cadence, 16 KiB
  streaming chunks) apply to a renderer that decides what to draw. This port runs the original game's code, so the
  equivalent mechanisms already exist inside it (the game's draw-distance/peds/traffic/detail settings, its own
  streaming, our vertex-cache reuse). Their `div64`/fixed-point tricks are also moot: the ARM11 has VFP, and the translated hot functions contain only a handful of 32-bit divides (the divide helper is a 32-bit one; 507 static call sites, but only 8 in `render_scene` and 4 in `game_process`, well under a microsecond per frame). Two ideas from them that *did* already land here:
  texture-bind de-duplication, and real-time pacing (`x_pace=2` is the 3DS release default because the port runs
  below the game's 25 fps and the clock/audio would otherwise fall behind).

### The Old 3DS re-converted every mesh every frame (b204, 2026-12-12)

The Old lane's own profile said where its time went, and it was not the game:

| per frame | New (wide) | Old (draw 18) | Old (draw 10, peds 0) |
|---|---|---|---|
| `render_scene_2ef270` self | 6.80 ms | 20.11 ms | 16.15 ms |
| static conversion | 1.30 ms | 5.10 ms | 4.30 ms |
| lit conversion | 0.60 ms | 9.40 ms | 8.75 ms |
| lit split, meshes converted | 0 | 21-33 every frame | 19 every frame |

New's split report read `convert 0.00 ms (0)` - every lit range was a cache hit - while Old read `convert 10.60 ms
(33)`. So Old re-converted every mesh, every frame. The cause is one omitted field: both conversion caches (lit ranges
and static ranges, `w3d_citro3d_adapter.c`) draw their budget from `lit_cache_kb`, and the compact profile never set it,
so the budget was 0 and `bytes <= budget / 8` could never pass. Nothing was ever cached, and the cache-stats lines said
so: `0 hits 0 misses 0 KiB held`.

b203 first tried the wrong lever: it raised `world_cache_kb`, the 512 KB *draw arena*, to the renderer's default
1792 KB. Measured `old-cache18` = 49.54 ms, conversion unchanged (5.20 / 9.40) - the arena is not the conversion cache.
Recorded as a negative so it is not retried.

b204 sets `lit_cache_kb = 1536` on the compact profile, which is the budget the conversions actually use. The entries
live in linear memory, of which the Old launch leaves 3499 KiB free, and a failed allocation is counted as `lc_nomem`
and simply converts, so the budget cannot break the lane.

`old-lit18` (b204) against `hist-old-18` (b202), same settings - draw 18, detail 45, mipmaps on, shadows off,
peds/traffic 10 - changes nothing but the budget:

| | b202 | b204 |
|---|---|---|
| route-window mean | 50.03 ms (20.0/s) | **40.00 ms (25.00/s)** |
| per-window values | 45-74 ms, all over the place | 40 ms, one 41 |
| p50 / p90 | 49 / 58 | **39 / 42** |
| frames over 40 ms | 99.5 % | **14.3 %** |
| static conversion | 5.10 ms | 0.60 ms |
| lit conversion | 9.40 ms | 0.50 ms |
| lit split conversions | 21-33 per frame | 0 |

So the Old 3DS reaches a locked 25 fps at its full settings - no draw-distance cut, no population cut, mipmaps kept -
and still has about 9.5 ms of headroom to spend. That headroom is what the next Old runs measure: the lane was
population-bound (10 -> 15 cost 10.5 ms) and view-culled (18 m -> 22 m tightened the static cut band), so both can now
be raised towards the point where 25 fps starts to slip again.
### What the Old lane does with the 9.5 ms (b204/b205)

With the conversion caches on, the Old lane is no longer work-limited at its old view: it holds the limiter at exactly
40.00 ms and the old 18 m is no longer where the budget ends. Raising one thing at a time from the Old baseline
(draw 18 / detail 45 / mipmaps on / shadows off / peds 10 traffic 10):

| Old setting | route-window mean | p50 | p90 | over 40 ms | texture-allocation failures |
|---|---|---|---|---|---|
| draw 18, peds 10 (baseline) | 40.00 ms (25.00/s) | 39 | 42 | 14.3 % | 0 |
| **draw 22, peds 10** | **40.01 ms (25.00/s)** | 39 | 43 | 18.5 % | **0** |
| draw 26, peds 10 | 39.09 ms (25.58/s) | 38 | 43 | 19.2 % | 3 |
| draw 30, detail 55, peds 10 | 40.61 ms (24.62/s) | 38 | 50 | 40.2 % | **1270** |
| draw 18, peds 14 | 43.56 ms (22.96/s) | 38 | 40 | - | 0 |

Two things the curve says. The compact profile's texture budget (2 MiB) is what ends the Old view, not the CPU: at 30 m
the lane logs 1270 failed texture allocations, a visual failure that a frame-time number would hide. And the crowd is
still expensive: 10 -> 14 peds drops the lane out of 25 fps (43.56 ms), so the Old row keeps 10/10.

So the Old 3DS ships as **`x_preset=compact`** - draw 22, detail 45, drive 30, shadows off, peds 10, traffic 10 - one key
that names the widest view holding a locked 25.00 presents/s with no texture failures. It replaced an 18 m row that was
chosen when the lane could not hold 25 fps at any view at all.

The New lane is deliberately unchanged: it already had the conversion caches, so b204/b205 add nothing to it, and the
same-build control (`wide-base-205`) has to stay at its recorded 40.46 ms / 33.5% for the comparison to mean anything.
