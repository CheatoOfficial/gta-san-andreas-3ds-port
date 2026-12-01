# Renderer rewrite: scope, budget and staged plan (2026-12-01)

This is the plan for the one remaining route to 30 presents/s. It is written before any code because the measured
budget says only one class of change can reach the target, and it is the expensive class.

## Hard constraint: the simulation cadence does not change

The game's physics and logic advance once per main-loop iteration at the game's own timestep (`x_pal50=1` = the PAL
25 Hz limit, `game_fps=30` = the NTSC 30 Hz limit; the timestep is the game's, not the port's). The rewrite must not
change *when* the simulation ticks:

- **Keep** the game's frame limiter at 25 or 30 Hz. A cheaper renderer then either earns headroom (25 Hz) or makes the
  30 Hz rate reachable (the game's native NTSC mode, with its own correct timestep).
- **Do not** use `fps_cap=60`: the port's own log marks it experimental because frame-counted game logic then runs per
  frame, i.e. at twice the speed. Measured at 60 Hz the frame still costs 39.3 ms, so it would not reach 60 anyway.
- **Do not** decouple the render rate from the simulation (render at 60, simulate at 25): every physics, AI and script
  system in this engine is frame-counted, so that changes gameplay rather than just presentation.
- **b187 proved** the simulation cannot be decimated instead: gating the script VM (`x_scriptskip=2`) deadlocks the
  game at vtime 45 s, and `N=3` completes but draws 0 triangles against 12,137 in the control. The tick is load-bearing.

So the rewrite's job is exactly: **same ticks, same results, fewer CPU cycles to draw the frame.**

## The measured budget a rewrite must beat

Recommended preset, shipped (non-profiler) build, per present (round numbers from the profile runs):

| Part | ms | Whose code |
|---|---|---|
| Game world traversal (`camera_show`, `render_scene`, `entity_render`) | ~16 | the game's, per frame |
| The port's 3D hook (per-mesh cull, convert-cache lookup, batch build) | ~5.5 | ours |
| Citro3D submit (state + draw commands for ~200 draws) | ~2.2 (shipped) / 4.5 (profile) | ours |
| Disc streaming | ~4.5 | the game's reads, per call |
| Script VM, AI, audio, fading, overlay | ~13 | the game's |
| **Total** | **~41.3** | |

30 presents/s needs **33.3 ms**: a **−8 ms** cut. Nothing in our own share (5.5 + 2.2) can yield 8 ms, and content is
already at its minimum (the extreme preset measures 40.0). **The 8 ms can only come from the ~16 ms guest traversal**,
i.e. from replacing "the game walks the world every frame and hands us atoms" with "we walk a retained structure and
emit the draws". That is the rewrite.

## Step 1 result: the walk, measured (b188 probe)

`x_w3d_sectorprobe=1` - a counter-only probe, off by default, costing 0.024 ms/frame at this load (41.344 vs 41.32) -
counted every mesh the guest traversal hands the hook over a full route on the recommended preset:

- **161.9 mesh visits per 3D frame, 37.6 % culled** by the box test, i.e. about **101 draws per frame**.
- Only **8 of 256** cells of a 64 m world grid are ever used, ~20 meshes per used cell per frame: the visible meshes
  cluster tightly around the viewer.

Both numbers change the plan for the better:

1. **Increment 1 is worth less than estimated.** Inside a cell of ~20 meshes the state differences (texture, blend,
   alpha class, world matrix) that b157/b163 already measured prevent most merging, so retained per-sector lists save
   the per-mesh bookkeeping but not the draw count: expect about -0.5 to -1 ms, not -4 to -5.
2. **Increment 2 is the whole prize.** 162 mesh visits cost the ~16 ms of guest traversal, i.e. ~100 us per visited
   mesh, and the submit path keeps its ~101 draws unless states also merge. Replacing the walk is where the 8 ms has
   to come from.

The probe stays in the tree (default 0) so these numbers can be re-taken after any change.


## Step 2a result: the premise is falsified (b189, 2026-12-01)

Increment 2a was to be "our own sector visibility, proven draw-for-draw before optimising it". The proof was taken
before writing the walk, and it says the walk cannot win:

- **The converted-mesh cache holds 1024 resident meshes** (it is full).
- **The game visits 161.9 of them per 3D frame - 15.8 % of the resident set.** Its own traversal prunes 84 % of the
  meshes *before* the hook is called at all.
- 37.6 % of the visited meshes are then culled by the box test, i.e. ~99 draws per frame.

Consequences:

1. **A registry walk would touch 6.3x more meshes than the guest** (1024 boxes per frame against 162) unless it
   replicates the game's pruning, which is that traversal - the thing the rewrite was meant to delete.
2. **The 16 ms is not culling.** At 162 visits it is ~100 us per visited mesh, two orders of magnitude more than a
   view-space box test (~1 us). It is the game's per-atomic work: LOD choice, instance matrices, packet/atomic building
   and the streaming/entity bookkeeping tied to it. Replacing it means reimplementing GTA SA's per-atomic renderer
   exactly - LOD, draw order, alpha two-pass, the lot - and proving parity against a moving target.
3. The b188 probe's other number agrees: the visible meshes sit in **8 of 256** 64 m cells, so a sector grid has nothing
   to prune with; the pruning that matters is entity-level, inside the game.

So the promised -8 ms does not exist at the visibility layer, and the rewrite would be a renderer reimplementation with
a real chance of never passing the pixel gate. **Recommendation: stop here.** The measured ladder (24.2 / 25.0
presents/s, the latter the game's own PAL limit) stands as the ceiling, and the honest remaining work is hardware
verification, not a rewrite.

The probe stays in the tree (`x_w3d_sectorprobe`, default 0) so these numbers can be re-taken if the game's traversal
is ever revisited.


## Why the guest traversal cannot simply be optimised

The game's renderer walks its atomic/entity structures every frame, culls them, and calls the port's hook per mesh
(`mesh_node_body`, 0x391398) and per world pass (`world_process`, 0x283900). The hook already caches converted meshes,
batches and textures; the remaining per-frame cost is the walk itself plus our per-atomic bookkeeping. Optimising the
bookkeeping has been measured to death (b149-b168, all in 3DS_PERFORMANCE.md); the walk is the game's own code.

## Architecture options

### A. Retained per-sector display lists (increment 1, low risk)

Build, once per sector/LOD level, a converted geometry block plus its draw state (texture, blend, alpha class), grouped
so one PICA call covers a whole run of meshes. Per frame the hook then answers each atomic with "this sector's list,
offset X" instead of rebuilding batches, and the submit becomes a handful of large draws per sector.

- **Touches:** `hle_w3d.c` batch building, `hle_3ds_gfx.c` submit, the mesh cache's lifetime rules.
- **Physics:** none - the game still decides what is visible; only the drawing is restructured.
- **Target:** the hook 5.5 -> ~2 ms and submit 2.2 -> ~1 ms, i.e. −4 to −5 ms. **Not enough alone** (0.4-0.5 ms short of
  33.3 with the current preset), but it is the foundation the bigger step needs, and it is independently gated.

### B. Replace the world walk (increment 2, the real 30 fps path)

Take over `world_process` (0x283900, already a HOOK) and drive the draw list from the port's own retained world: a
sector grid built from the game's already-converted meshes and their bounding boxes, with the camera frustum test done
once per sector and per chunk. The game's traversal is then bypassed entirely for the 3D world; the port emits the
sector draws directly.

- **Touches:** a new world module, the hook, the submit path, the streaming interplay (sectors must follow the game's
  entity stream-in/out and its day/night re-bakes).
- **Physics:** none directly, but indirect: if the port's visibility differs from the game's, the *entity* simulation
  keeps running regardless (it is separate from drawing), so the risk is visual and behavioural (things drawn that the
  game had culled, or missing), not physical. That is what the visual gate is for.
- **Target:** the ~16 ms traversal replaced by ~4-6 ms of our own sector culling, i.e. **−10 to −12 ms** -> ~29-31 ms
  = **32-34 presents/s**, which is 30 with headroom.
- **Cost and risk:** this is the multi-week part. It must be built behind its own key, staged under the exact gate
  (pixel-identical captures + identical sampled workload), and it can be abandoned at any point without touching the
  shipped path.

### C. Decouple render from simulation (rejected)

Rejected by the constraint above: frame-counted physics would change.

## Staged plan with gates

1. **Instrument the walk (1 day).** Sample `world_process`, `mesh_node_body` and the per-sector distribution of atoms
   per frame, so increment 2's culling can be designed against real numbers, not the profile's averages. Evidence only,
   no behaviour change.
2. **Increment 1: retained display lists (1-2 weeks).** Behind `x_w3d_retain` (default off). Gate: exact route, pixel-
   identical captures, identical workload, >= 0.05 ms in two pairs, then a 30-minute soak. Expected -4 to -5 ms.
3. **Increment 2a: our own sector visibility (2-4 weeks).** Behind `x_w3d_ownwalk`. First milestone: the same draws in
   the same order as the guest traversal for a recorded frame set, compared frame by frame against a dump (the port
   already has the W3D dump facility). Only then optimise the cull.
4. **Increment 2b: replace the guest traversal.** Only after 2a is pixel-identical for the whole route and a soak. Gate
   as above; measure at the recommended preset against the 33.3 ms target.
5. **Re-run the ladder.** If 30 becomes reachable, re-measure every preset; the "quality" preset can then keep more
   draw distance for the same 30 fps.

## What must not change

- `x_pal50` / `game_fps`: the simulation stays at 25 Hz (PAL) or 30 Hz (NTSC). Never 60.
- No script-AI or streaming decimation (b187).
- No extra frame-time knob that alters the timestep.
- The default path stays the shipped renderer until a stage passes the exact gate twice plus a soak.

## Honest expectation

**Status: stopped at step 2a by measurement.** The b188/b189 probes show increment 1 is worth ~0.5-1 ms, and increment
2's premise - that the 16 ms guest traversal is culling we can replace more cheaply - is falsified: the game prunes 84 %
of its resident meshes before we see them, and the 16 ms is ~100 us per visited mesh of per-atomic render work, not box
tests. A port-side walk would do 6.3x more classification and still owe the game's exact per-atomic behaviour. Nothing
in this document should be started again without a measurement that contradicts step 2a.
