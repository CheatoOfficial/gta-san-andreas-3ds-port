# Codex / Claude Code handoff

Updated 2026-11-19. Read `AGENTS.md` first. Private build outputs remain local/ignored; do not commit or publish them.

## Active unattended continuation (2026-11-19)

Branch `codex/hardware-gpu-wait`, HEAD `1ed6cfd`; pre-existing uncommitted work is preserved. The user authorized
continuous unattended improvements and choosing the best supported option without asking. Do not restart an
experiment solely because a previous turn ended; inspect its live process/shell and retained evidence first.

- **Latest SD release: b146.** Four CIAs plus README/SHA256 were copied to G: and source/read-back hashes matched.
  All four release variants booted to the 3D world; compiled shaders and restored source were verified. b142 and
  earlier fallbacks and card configuration remain intact. See `3ds-work/b146-staged-readback.txt` and its separate
  release-validation record. Do not repeat completed staging.
- **Measured source in b146: b145.** Fixed Azahar profile-route time fell from b124 65.476 to 53.848 ms/present;
  this includes cheaper profiling and is not console FPS. All retained steps matched eight raw captures and 25
  workload samples. Transform reuse repeated savings of 0.060/0.068 ms/present. Latest host suite: 30 pass; frozen
  release b146 log has its then-current 29. Synthetic profiler capture/independent parser also pass.
- **b147 soak passed:** full1800s reached,316 render samples through frame36480, zero sampled render/texture errors, settings restored. Its controller
  shell `e7673e4f-8e8c-4e56-a268-830e37a67e14` (parent 41508) owns it. The initial validator false-positive on startup text was corrected against the actual HANG: fault format; do not rerun the completed soak.
- **b148 is experimental, built and now running its first matched route.** Actual graphics source contains the shader-boolean proposal;
  SD b146 does not. Controller `32f814c1-5f06-4ab9-8c6f-6a20f3c3e705` (parent 37708) waits for the soak, validates
  it, then runs matched/repeated routes. Reject/error restores only its exact graphics baseline. Do not edit
  `hle_3ds_gfx.c` while this controller owns it. 55 state comparisons, six ARM configurations and independent
  source/installed-SDK review passed; no b148 performance or hardware claim yet.
- **b149 is queued, not applied.** Controller `70ed9f07-8606-4778-b7b7-0e60e816639d` (parent 45832) waits for b148,
  selects its accepted graphics state, then tests local checked RAM reads. Bounds checks remain identical. ARM
  prototype removes 48 call sites at a 1,104-byte text cost; only route evidence can justify retaining it. Do not
  edit `hle_w3d_lit.c` while that controller owns it. Existing source is unchanged until its guarded application.

Each controller has a scoped system-awake helper; display sleep is allowed. All emulator work uses one owned
isolated profile sequentially. Do not launch another run on that profile. Candidate source hashes, gates,
rollback decisions and exact run names are under `3ds-work/`; source guards refuse to overwrite other edits.
The later notes retain the detailed chronology; older sections below are historical and may describe superseded
builds, branches and settings. Physical-console performance/audio/stability/save-load remain separate evidence.

## Historical state (2026-11-16)

PRs #1-#7 are merged; `main` is `39a9571` (GPU clipping with the PR #7 fog fallback, switch still off by default).
Current continuation: `claude/shader-fog-uv`, based on Codex's local `codex/gpu-lighting-probe` docs commits
(`a1f27e1`..`a34b35d`, never pushed separately). It moves world fog/UV scale into the shader and adds Codex's
game-free GPU lighting probe. See "Claude: shader-side fog and UV scale" at the end.
The user authorized suitable private conversion/build workspaces for local full builds and emulator checks.
The repository remains public; no game data, generated game source, binaries, raw logs or captures belong in git.
LICENSE and NOTICE.md remain identical to upstream `8cd56bb`.
Neither console is established as playable. Hardware, physical controls, audio and sustained gameplay remain unverified.
Saving is disabled by the memory-card configuration and filesystem stubs; this pass does not implement saving.

## Universal runtime (merged PR #3)

- `hle_3ds_heaps.c` overrides libctru's weak pre-main allocator for the auto target. It queries remaining process commit
  allowance without libc or services, reserves 32 MiB linear only when at least 88 MiB remains, otherwise 8 MiB, and
  gives normal memory the remainder (capped at 96 MiB). Failed queries/mappings stop startup. It does not guess hardware.
- After APT identifies hardware, `hle_3ds_profile.c` chooses immutable renderer capacities before allocation. Old hardware
  always uses compact resources. New hardware uses full resources only with at least 56 MiB normal and 32 MiB linear;
  otherwise it uses compact resources while retaining New controls. Startup requires 40 MiB normal for compact resources.
- CPU vertices, batches, overlay arrays, texture slots and decode scratch are allocated for the selected profile. GPU buffers
  and texture policies preserve PR #2's capacities/formats and deferred invalidation. Shutdown waits for queued GPU work
  before releasing images/buffers; partial initialization frees allocated storage. Never change profiles with live storage.
- The default build/staging model is now `auto`, with distinct `ps2rc-3ds-auto-<mode>.3dsx` artifacts and `build-3ds-auto`
  objects. Forced `old3ds`/`new3ds` targets remain for regressions. Old legacy filenames cannot be mistaken for auto artifacts.
- `azahar --hardware old3ds|new3ds` selects hardware independently from the artifact target. Auto defaults to New mode.
  Auto rejects per-model texture budget overrides; use a forced target for those. Explicit static budgets work on all targets.
- Tests exercise heap alignment/limits, production startup mappings and failure handling, generous Old allowances,
  low-memory New fallback/controls, both production texture policies in one executable, and artifact selection.

## Verification

- Eleven host executables, eleven selected Python tests and 6,000 adapter equivalence cases pass.
- ARM11 native-source compilation passes for auto and both forced targets. The existing posix_memalign nonnull warning remains.
- Full translated-game auto profile/release and forced Old/New release builds link in the authorized private workspace.
  Universal release BSS is 2,061,688 bytes; moving arrays out of BSS does not remove their runtime memory cost.
- Final same-binary emulator results are in the newest section of `docs/3DS_STATUS.md`. They are scripted diagnostic runs,
  not normal-controller play or a performance comparison. Both emulator modes were run concurrently on the host.
- The final normal release artifact also booted/rendered in both modes for about 115 seconds; no input was exercised.
- Raw logs and captures remain private. Only reviewed numeric summaries may be shared. Hardware is still untested.

## Next work for Claude

1. (Done: #4-#7 landed.) Next renderer step is zero-copy world vertices; see the last Claude section.
2. Test real Old/New memory and normal release controls. Old-mode Azahar grants roughly 75 MiB normal heap here; a real
   Old launch may grant much less. The synthetic 64 MiB total-budget allocator test is not a hardware-fit test. Compact
   capture runs can have only a few hundred KiB linear headroom; test sustained texture streaming and allocation failures.
3. Attribute render_scene/camera_show guest self time and optimize measured conversion bottlenecks. Preserve New quality.
   Static mesh omission is still draw-order based; add a distance/priority policy separately with comparable scene evidence.
4. Implement and test memory-card save/load support, then validate audio and longer play/streaming. Check texture writes
   that bypass raster lifecycle/unlock hooks if stale images appear. Keep the full 32 MiB guest address window.

## Claude update (2026-11-16)

PR #3 was reviewed and merged as `6fed0a1` after a clean-clone universal release ran in both Azahar modes (Old chose
compact, New chose full; 0 texture omissions, no fatal entries). Then `claude/present-fast-path` cut the CPU present
pass by about 33% with identical output; numbers are in `docs/3DS_STATUS.md` ("Present-pass fast path").

Recommended next performance step (larger, not started): move the world transform to the PICA vertex shader. Today the
CPU computes world x projection, near clip, perspective divide and fog for every triangle vertex, and expands strips to
three vertices per triangle. Sending object-space positions with a per-batch matrix uniform lets the GPU transform and
clip (the PICA clips in hardware), and an index buffer avoids strip expansion. Risks to check: GE reversed depth and the
current OrthoTilt/DepthMap mapping, fog in view space, and per-batch uniform/command-buffer cost for 700+ batches.
Do it behind a build switch first and compare captures privately with the CPU path. Lit colour could follow later.

Smaller leads from the same profile: `hle.memtrap` sampled up to ~20 ms per iteration in busy windows; lit conversion
(~1.5 us per output vertex in Azahar) recomputes per-call lighting constants per vertex.

## Codex continuation after the present fast path

Independent PR #4 source review found no confirmed defect. A private synthetic harness compiled its actual helpers
with strict float flags: 100,000 old/new finite classifications agreed, and 11,034 fully-inside triangles preserved
the clipper's output ordering/attributes. This is host evidence, not PICA/hardware validation.

PR #5 prepares invariant lit-material terms once per conversion call. It preserves the directional arithmetic order,
all skinning/transform work and all draw/detail policies. No cross-call cache is introduced: every material/light-state
change gets a fresh prepared value. See `docs/3DS_STATUS.md` for the New-mode comparison (about 10% less lit-conversion
time, identical workloads, four byte-identical captures). Do not describe this as a 10% total-frame speedup.

Verification: thirteen host executables (including normal/debug exact lighting tests), eleven selected Python tests,
6,000 existing adapter equivalence cases, and 6,000 extra bitwise comparisons against the immediate pre-change converter.
ARM11 compilation passes for auto/forced Old/forced New, with the existing posix_memalign nonnull warning. The full
universal profile and release builds link; the release was not runtime-tested in this pass. All game-derived evidence stays local and private.

The same candidate profile binary ran sequentially in New and Old modes. Each recorded 28 periodic frame lines through
1,920, zero sampled texture omissions/adapter errors, and no fatal/abort/crash/panic guest-log entries. Old retains its
existing geometry budget (up to 153 skipped meshes sampled); the fresh frame-1,720 city/HUD capture was inspected.
Old is a regression run, not a before/after speed comparison. Only the recorded, identity-checked private emulator PIDs
were stopped. No regular emulator profile or real SD was changed.

Claude: independently review the prepared lighting state/rounding and run the tests, then review both PRs before merging.
The next larger performance step remains a switchable GPU transform/clip prototype with independent depth/fog probes;
no production GPU transform was attempted here. Material constants are now prepared, but per-vertex normalisation,
skinning, transforms, clip checks and strip expansion remain on the CPU. Saving, audio, normal controls, sustained play
and hardware memory/performance still need work. Preserve private process identity checks during any emulator reruns.

## Claude: GPU near-clip prototype (PR #6, stacked on PR #5)

Claude reviewed PR #5 (same expression order, debug/null-light paths unchanged; full tests pass; the adapter
equivalence rounding count is identical to PR #4's: 537,190). Merging #4/#5 was blocked by Claude's permission mode,
so the user merges them.

`claude/gpu-clip-prototype` adds `HLE_3DS_GPU_CLIP` (default 0): world vertices go to PICA as raw clip coordinates and
the GPU does the near clip. In Azahar it cut present-pass time ~54% in both modes with near-identical captures,
including a frame with 11 near-plane crossings (numbers in `docs/3DS_STATUS.md`). Before making it the default:
review the depth/clip derivation in `hle_3ds_homogeneous.h`, and accept that beyond-far geometry is clipped, not
clamped. Real PICA clipping behaviour still needs hardware evidence.

Next steps, in order of measured cost on the busy window (~337 ms/frame with the switch on):
1. Lit conversion (~125 ms, ~1.4 us per output vertex): normalisation, skinning and strip expansion on the CPU.
   Candidates: compute lighting in the vertex shader from object-space normals, or cache per-input-vertex results.
2. Present pass (~67 ms): make it zero-copy. The adapter could write `Hle3dsVertex` straight into a double-buffered
   linear buffer, with fog and UV scale as per-batch shader uniforms. Linear memory is tight on Old (8 MiB).
3. Game-side time between presents not explained by conversion (~120 ms).

## Codex: fogged near crossings (PR #7, stacked on #6)

Found a confirmed source/math mismatch: PR #6 computes fog before clipping, but the reference computes it at generated
vertices. Because the shader builds projective coordinates from visibility(view_z)*W, interpolation can give roughly
half visibility at a near-plane edge where the reference gives full visibility. The new synthetic regression uses
positive W and non-degenerate side-plane-inside geometry; no game input is required to reproduce the calculation.
See `docs/3DS_STATUS.md` for the formula, limits and emulator observations.

Fogged crossing triangles now share the reference CPU clipper, recompute fog and pass raw clip coordinates through
the GPU projection. Non-crossing and unfogged triangles stay on the GPU path. No default switch, depth mapping, shader,
texture policy or buffer budget changed. The prototype's far-plane/clamp difference remains open. Its clipping counters
now describe CPU fallback work; GPU submissions are not a count of final post-hardware-clipping triangles.

Verification: fourteen host executables, eleven selected Python tests, 6,000 adapter cases; native ARM compilation
with off/on GPU paths for all targets; full on/off profile and default release links. The same on binary ran in both
isolated emulator modes concurrently, with zero sampled texture omissions/adapter errors, no fatal/crash entries,
and 11 CPU fallback crossings at frame 1,920 in each mode. Fresh captures target 1,900..1,930 using an ignored build
script copy; public capture defaults are unchanged. No hardware, release controls, audio or saving was tested.
The old performance table predates this fix. Run a separate matched benchmark before asserting its exact speedup.

A fresh New-mode CPU-reference run also completed the four near captures. They match the previous CPU reference
byte-for-byte. Fixed prototype vs fresh reference: 3/0/8/1 changed pixels at 1,900/1,910/1,920/1,930; maximum channel
delta one. The near-camera wall at 1,920 was inspected privately. The reference log has zero sampled texture
omissions/adapter errors and no fatal/crash entries. These are limited scene checks; the extreme fog-gradient issue
is established by the synthetic shader-coordinate case. All owned emulator processes were stopped after verifying
recorded PID/path/start time. No normal emulator profile or physical SD was changed.

Claude: review the crossing predicate, the unchanged reference clipping/interpolation, fan capacity checks, and raw
coordinates after CPU fog generation. Keep the prototype off by default. Repeat a game-free synthetic GPU fog probe
on real hardware if possible, then boundary/depth/far-geometry tests before enabling it. GPU lighting/caching and
zero-copy work are still next performance candidates; this pass focused on correctness of the proposed clipping path.
All private processes must be stopped by verified recorded identity, not by executable name.

## Reproduction and ownership

Set PS2RC3DS_WORK to an explicitly authorized private conversion workspace. Do not share cached objects across targets.

```bash
python 3ds-port/ps2rc3ds.py test
bash 3ds-port/scripts/native-checks.sh
python 3ds-port/ps2rc3ds.py build
python 3ds-port/ps2rc3ds.py build --mode profile --max-seconds 300
python 3ds-port/ps2rc3ds.py azahar --hardware old3ds --azahar <PRIVATE_OLD_COPY>
python 3ds-port/ps2rc3ds.py azahar --hardware new3ds --azahar <PRIVATE_NEW_COPY>
python 3ds-port/ps2rc3ds.py build --model old3ds
python 3ds-port/ps2rc3ds.py build --model new3ds
```

Staging selects the newest auto artifact, including profile builds; use an explicit release `--3dsx` for controller tests.
Use separate portable emulator copies/profiles. Record executable path, PID, start time and artifact hash; verify identity
before stopping only that owned PID. Never stop all Azahar processes or change the everyday profile. Do not restage a
running process's data. Archive old captures and check timestamps. No real SD staging was performed in this pass.


## Codex: landed-main normal-control hardware build (2026-11-16)

Separate worktree/branch codex/hardware-main is based on landed main 39a9571, excluding the parked
long-strip candidate. A fresh private auto/release build linked in 448 s (two jobs), with GPU clipping
at its default off, scripted pad/captures disabled, and no short runtime cap. No scripted pad object
was present. Artifact size 11,663,216 bytes, SHA-256
a34e6d9e7652d49a870d72c93766bb7b4b9071967cef3ad5e55a6a30cfc4f888.

The exact release artifact booted in isolated New-mode Azahar without supplied input: 25 periodic
frame samples through 1560, five with nonzero submitted geometry, zero sampled texture omissions/
adapter errors, no fatal/abort/crash/panic lines and zero scripted-pad lines. This is log-based boot/
submission evidence, not visual capture or physical-controller validation; release captures are off.
NDSP again returned 0xd880a7fa and audio state ran silently. The owned emulator was stopped after
verifying recorded PID, path and start time. Raw evidence and manifests stay private.

The private package preflight found all required runtime items, 287 files totalling 3,823,573,102 bytes,
largest file 478,615,552 bytes, no FAT32-size violation, and supported boot ELF hash match. A private
PowerShell staging helper was parsed and dry-run against a private PC folder: exit 0, destination not
created. It defaults to dry-run, accepts an explicit SD root, and only copies with its explicit Copy switch.
No physical card or existing installation was accessed. Console availability/SD path was requested;
staging and hardware execution still await the user's identified target and physical action.

The private release package has READ-ME-FIRST.txt covering Homebrew Launcher startup, physical controls,
log collection and limits. START is game pause during normal operation, not an unconditional quit key.
Saving is unimplemented. Need real New 3DS LL memory/performance, controls, sound and sustained gameplay
before any playable/validated claim. Further renderer work can proceed independently from this hardware gate.


## Codex: rejected ambient-only lighting micro-optimization (2026-11-16)

Candidate 2bf848b precomputed flat ambient colour and skipped unused normal decode/skin/transform when
there were no directional lights. Fourteen host executables, 6000 adapter cases, 11 selected Python tests
and all three native targets passed, and the full profile build linked. Tests alone did not justify it.
The isolated New-mode same-route measurement was slower at matching vertex/call counts:
53131/243: 68.0 -> 68.7 ms; 89706/501: 124.9 -> 127.0 ms; 51071/267: 73.6 -> 75.2 ms.
Baseline is the previous uninstrumented long-strip candidate run, whose long path was never used in the
measured route. These are single-run stage measurements, not a broad statistical performance claim.
Three fresh captures (1360/1480/1600) matched baseline byte-for-byte. The run was deliberately stopped
after the busy windows, by verified PID/path/start time; raw evidence and diagnostic builds stay private.

Reverted the candidate as 3adcf06. Runtime source (games/hle/mk) again matches origin/main 39a9571 exactly.
Do not merge 2bf848b. The original hardware-test release hash/package remain unchanged. Neither this
candidate nor the parked long-strip change solves the measured lighting bottleneck. Prefer a larger,
switchable GPU transform/lighting approach with independent correctness probes over additional speculative
normal-loop tweaks. Hardware results and physical controls/audio are still pending the user's console.


## Claude: shader-side fog and UV scale (2026-11-16, branch claude/shader-fog-uv)

Continued while Codex was out of usage. Codex's GPU lighting probe (`3ds-port/probes/gpu-lighting`, game-free,
committed here unchanged) ran in the private Azahar: 64 of 64 cases exact (`max_channel_delta=0`). Azahar only.

Measured before choosing the next step (private, deterministic route, New mode, GPU clip on, busiest window):
- Skipping directional lighting on lit vertices only: lit conversion 124.6 -> 94.5 ms. So GPU lighting saves at most
  ~30 ms of a ~337 ms frame; the other ~94 ms is decode, skinning and transform.
- Present submit (72.1 ms) splits into world vertex loop 55.5, world state/draws for ~600 batches 14.3, rest small.
  A plain-memcpy experiment still cost ~44 ms in the loop: the copy itself is the cost.
- `mul255` division-free form: ~0.3 ms (most draws skip it). Not committed.
- `hle.memtrap` (~22 ms/iteration): all hardware-register class; it is D8 (scratchpad->RAM) DMA registers and D_STAT,
  ~730 kicks per iteration. Likely includes interrupt work at those safe points. No cheap fix found.

Committed: world fog and UV scale in the vertex shader (numbers in `docs/3DS_STATUS.md`, "Shader-side fog and UV scale").
The GPU vertex layout now equals `W3dC3dVertex` (compile-time asserts), which is the precondition for:

Then committed: screened batch copy (`HLE_3DS_GPU_CLIP=1` only; `docs/3DS_STATUS.md`, "Screened batch copy").
Conversion screens every vertex (finite, in front of near plane); clean batches are copied with one memcpy instead of
per-triangle checks. Busiest window submit 58.4 -> 32.5 ms New, 35.6 -> 20.1 ms Old; captures byte-identical,
including the fogged-crossing frames. With GPU clipping, that window is now ~305 ms/frame vs ~343 ms on `main`.

Zero-copy (drawing straight from conversion output) was dropped for now: it needs a second 8.25 MiB linear vertex
buffer and the full profile only had 6.4 MiB linear free at the route's texture peak. It would need smaller vertices
(e.g. RGBA8 colour, 32 bytes) or a smaller texture budget first. Separately, nothing flushes the data cache for
`vertex_buffer` before the GPU reads it (Citro3D's frame end flushes only its command list, per its headers); Azahar
does not model caches. If hardware shows torn or stale world geometry, add `GSPGPU_FlushDataCache` on the written range.

Suggested next steps, in order:
1. Hardware run of the GPU-clip build (it is now ~11% faster per frame in Azahar than default `main`). If clipping,
   fog and depth look right on a real console, consider making `HLE_3DS_GPU_CLIP=1` the default.
2. Remaining CPU renderer cost in the busiest window: lit conversion ~128 ms (directional lighting ~30 ms of it; the
   GPU lighting probe is ready), static ~17 ms, world state/draws ~14 ms for ~600 batches, game side ~130 ms.

## Claude: static budget distance priority (2026-11-16, branch claude/distance-cut, stacked on #8)

The user pointed at github.com/sammwyy/gtasands (a DS reimplementation, no license: ideas only, clean-room).
Measured which of its ideas apply (`docs/3DS_STATUS.md`, "Distance priority"): a distance cap saves little here
(the PS2 game already limits draw distance; lit cost is all within 50 m), but distance-ordered dropping fixes the
compact profile's holes. Implemented in `w3d_citro3d_depth.h` + `w3d_citro3d_backend.c`; Old captures improved.

Other gtasands ideas not done yet:
- Bottom screen HUD: route the 2D overlay layer (radar, money, clock, wanted level) to the bottom screen, which now
  shows only the debug console. Menus/subtitles share that layer: needs a screen-region split or a toggle.
- Hide tiny props by projected size (their wires/clutter filter), and GPU colour multiply for prelit geometry.

## Claude: dual-screen HUD (2026-11-17, branch claude/bottom-hud, stacked on #9)

Required by the user: bottom-screen HUD like the reference video, reversible. Implemented through the existing HUD
call sites (semantic, not screen-position guesses); details and evidence in `docs/3DS_STATUS.md`, "Dual-screen HUD".
Files: `src/hle_hud.c/.h` (groups, element placement table, bounds log), `sites.def` (hud_sub_0..31),
`engine/render/3ds/hle_3ds_gfx.c` (bottom target, batch screen tag, scissor, capture), `hle/3ds/hle_3ds_platform.c`
(console hand-back), settings entries. Captures: `CAPTURE_START/CAPTURE_MAX/CAPTURE_INTERVAL` build variables write
`gpu-frame-*` and `gpu-bottom-*` PPMs.

Open: confirm ammo/armour/breath/wanted placement when those appear (read `hud bounds ... element N` lines and adjust
`sub_place` / the G_TR box); a loading-screen map on the bottom screen (the video shows one); Old mode check.


## Claude: GPU lighting (2026-11-17, branch claude/gpu-light, stacked on claude/bottom-hud)

`HLE_3DS_GPU_LIGHT=1` (with `HLE_3DS_GPU_CLIP=1`) moves the lit meshes' camera/world transform and lighting into the
vertex shader; -33% lit conversion, -13% busiest frame, captures within 2 levels. Evidence in `docs/3DS_STATUS.md`.
Both switches stay off by default until a hardware run. Next: Old mode check; consider enabling both after hardware.

Audio (Claude, 2026-11-17): with a placeholder `dspfirm.cdc` in the private emulator profile NDSP works and the full
SPU2 path costs ~11 ms/frame; output drops ~60% during the unpaced intro and will underrun in gameplay (details in
`docs/3DS_STATUS.md`, "Audio output path in the emulator"). Next: pace or resample audio to real time, or decide the
audio policy for slow frames. Old mode: the gothic zone-name font is garbled in every compact-profile build checked
(predates the HUD work; likely the 128x128 compact decode limit on a larger font texture).

Pacing (Claude, 2026-11-17): 3DS release builds now default to x_bootpace=1 and x_pace=2 (real time), profile builds
keep the deterministic defaults; NDSP queue 96 buffers. See `docs/3DS_STATUS.md`, "Real-time pacing and the audio
queue". Performance comparisons must use profile builds (or set x_pace=0).

Soak stall (Claude, 2026-11-17, branch claude/soak-stall): deterministic main-loop stall at virtual 315.76 s in the
world-sector line walk 0x27E180 (start vector 1.62e29); bounded by `src/hle_world_guard.c`. Root cause: 0x50DAA0 can return 0 without writing its output and callers 0x40DAB0/0x40E2F4 use it anyway
(uninitialised stack); fixed by pre-filling the output (hook in the same file). See `docs/3DS_STATUS.md`, "Soak stall".

Lit / static geometry on the GPU (Claude, 2026-11-17, branch claude/perf-attrib, PR #13): with GPU lighting, converted
lit ranges are cached across frames (content-hashed key), skinned ranges are blended in the shader (up to three bone
weights per vertex, `HLE_3DS_GPU_SKIN`), and static ranges are sent as object-space vertices for the shader's
`objmode` (cached too; 5 MiB on the full profile, no cache on compact). Azahar, same frames: lit conversion roughly
-30..-36%, static -52%, frame -6..-10% each step; Old mode frame -14..-17%; captures pixel-identical or <= 21 pixels one
level apart. Host tests in `adapter-equiv` emulate the shader arithmetic. `x_texup=0` (skip the driver's GS texture
upload) is an unvalidated opt-in experiment. Next candidates: drop the double copy of cached vertices (draw from the
cache), indexed strips instead of expanded lists, then attribute the remaining guest self time (render_scene,
entity_render, camera_show). Nothing here has been measured on hardware.

Hardware profile CIA (Claude, 2026-11-17): a private test CIA of the profile build (scripted route, 15-minute cap,
no captures; New 3DS 124 MB / 804 MHz / L2, Old 3DS 64 MB) is built outside the repo from this branch with makerom
and an rsf adapted from the owner's own MKW-3DS one (not committed; no packaging is added to the repo). It reads the
existing `sdmc:/3ds/ps2rc-sa/` data. An identical-build Azahar reference log is kept privately for a line-by-line
comparison once the owner returns `session.log` from a New 3DS LL. Later on 2026-11-17 the branch also gained: cache
hits drawn by reference (one copy per frame) and `C3D_FrameBegin(0)` (no 60 Hz begin wait); rejected with
measurements: per-batch state dedupe, `-O3` for the generated code, frame-time static-detail controller (see
`docs/3DS_STATUS.md`). Next after the hardware log: build-time texture conversion (ETC1 needs an offline encoder and
runtime raster matching), then the guest hot spots the hardware profile ranks highest.


## Codex: hardware flat-fog failure and split/safe diagnostics (2026-11-17)

Owner hardware evidence: original hardware-2d and SHADER_FLAT_FOG variants both
complete stages 0-2, then log GPU_TIMEOUT_after stage=3. Removing shader flow
control alone does not fix the New 3DS GPU stall. Root cause remains open.

New source changes (preserve pre-existing CPP/flat-fog/clear-colour changes):
- hardware-2d probe: optional PROBE_SHADER_SPLIT=1, three additional shaders,
  twelve named stages described in its README; absent uniform locations skipped.
- Full-game HLE_3DS_FLAT_SHADER=2 diagnostic: vshader_safe.v.pica has simple
  outputs, no texture-W or fog arithmetic; renderer disables fog combiner.
  CPU lighting/skinning and texture-1 UV scale retained. Default remains 0;
  mode 1 remains branch-free fog. Script validates 0/1/2 and rejects GPU lighting
  with either diagnostic mode. Makefile and native-checks include mode 2.

Private ignored outputs:
- 3ds-work/probes/hardware-2d-split/gpu-stage-split.cia
  SHA256 058191330cf3b774b35d3a80a4681da086d0ec80a6eb8b4f35595df80a9c65d2
  Same separate GPU Stage Test title ID as prior probes; no game data.
- 3ds-work/safe-hardware-cia/ps2rc-sa-safe-hw-profile.cia
  SHA256 6bccd2948f4eb15691dcb90bdf4cee2da9c744dcb30b2ad0d2c292fca0d731e0
  Existing private game title ID. Reads existing SD data. Profile/scripted route,
  120-second cap, captures off, fog disabled, CPP retained. Diagnostic, not release.

Checks actually performed:
- Split probe ARM build and packaged CXI: twelve stages completed in isolated
  New-mode Azahar. Final label is SELECTED_PRODUCTION_SHADER (stage 6);
  explicit PRODUCTION_SHADER=flat-fog.v.pica was used.
- Original nine-stage mode still builds in a fresh output directory.
- Native ARM11 checks pass forced New, forced Old and auto profiles, including
  safe renderer compile and all shader assemblies. Existing SDK warnings remain.
- Full auto/profile safe game links; 3DSX SHA256
  1c6a2fbfda289ab7563ed0f979c0050d9d12a071a51e86d0b2636b86aac3f548.
- That 3DSX completed its 120-second cap in isolated New-mode Azahar: virtual
  58.901 seconds, frame 2945, no HANG or fatal lines. This is startup/runtime
  evidence, not hardware, physical CPP, audio or visual parity validation.
- Independent focused source review found misleading stage-6 label for arbitrary
  PRODUCTION_SHADER overrides; corrected label. No other confirmed new defect.
- git diff --check passed (line-ending notices only). No SD card writes.

Reproduction: use the README split command. For full safe game, call
3ds-port/scripts/build-3ds.sh with existing authorized WORK/PKG, MODEL=auto,
MODE=profile, BDIR pointing to this checkout's private build-cpp-auto cache,
DIST to dist-safe, HLE_3DS_FLAT_SHADER=2, HLE_3DS_GPU_LIGHT=0,
HLE_3DS_GPU_CLIP=1, MAX_SECONDS=120 and CAPTURE_MAX=0. On Windows provide
PYTHON_BIN for native Python. Private evidence remains under ignored 3ds-work.

Next: owner can test safe game CIA to try bypassing the first-overlay hang,
or split CIA to identify earliest failing shader checkpoint. Preserve the
console log before another run. Do not treat emulator passes as hardware proof.


## Codex: hardware exit 4, compact normal-heap fix (2026-11-17)

Owner supplied the safe-game hardware log. Original preserved under ignored
3ds-work/hardware-evidence/safe-exit4-20261117-172231/session.log;
SHA256 377591471e506bcecb4063445ba7c291a5011c2617c64de5c05ed7709cd08aa2.
It reports New hardware with compact resources: normal 43,544 KiB, linear 8,192
KiB; guest thread 3 cannot allocate its 128 KiB host stack and exits 4 before
any game draw. This does not test the safe shader against the original GPU hang.
No card files were modified.

Reproduced with the original packaged CXI in isolated Old-mode Azahar at exactly
the same heap sizes. Added heap checkpoints: before scheduler used 43,263 KiB;
at thread-3 failure used 43,395 KiB, only 32 KiB free malloc bins. Bins exclude
heap not yet grown through sbrk. A plain 3DSX Old-mode run gets a larger allowance
and is not a valid reproduction of this constrained condition.

Changes: hle_3ds_profile.c/.h compact CPU/GPU frame capacity 65,536 -> 32,768,
new world_cache_kb ceiling compact 512 / full 4,096; hle_w3d.c clamps the optional
cache after existing config bounds. Saves 2,688 KiB normal and 1,408 KiB linear
with defaults. Guest RAM and host stack sizes preserved; compact can drop more
geometry or evict more cache entries. Full resources unchanged. main.c adds heap
checkpoints; platform.c adds allocation failure diagnostics. Independent test
worker extended tests/cfg/profile_3ds_main.c with production-layout budgets and
observed constrained-New controls/profile assertions.

New private build 102: HLE_3DS_FLAT_SHADER=2, CPU lighting, GPU clip, auto/profile,
120-second scripted route, capture off. Reuse prior safe build env with
DIST=3ds-work/dist-safe-memory and HLE_BUILD=102. Packaged using same RSF and
existing private banner/icon. Files:
3ds-work/safe-memory-hardware-cia/ps2rc-sa-safe-memory.cia
SHA256 244ba211b14dc98ef200ad2588cce076393b403a52c0cf89f9ff6e255fe1c408.
3DSX SHA256 c5d2e6dae864b9a0383fa7eb215231edf0c3ad83e2a4e67af7e535609a2736bb.
README next to CIA describes tradeoffs and launch/log instructions.

Checked actual CIA/CXI headers: both main ACI and access descriptor request
SystemModeExt=1 (124 MiB). New-mode CXI emulator gets 80,408 KiB normal / 32,768
KiB linear. Physical 64 MiB launch cause remains unproven: launch flags or
installed/overridden metadata need observation. Source review identified PM's
FORCE_USE_O3DS_APP_MEM flag as one possible mechanism, not evidence it occurred.
Do not change metadata or assert firmware fault based on that hypothesis.

Checks: all 19 host executables pass, including new profile budget assertions;
native checks pass all three profiles and shader variants. Constrained patched
CXI passes the previous thread-3 failure with scheduler-time malloc use reduced
to 40,575 KiB; final runtime evidence recorded below. Raw hardware/emulator logs
stay private and ignored. Physical retest of build 102 remains pending.


Build-102 final constrained-CXI result: 120-second cap, exit code 0; virtual
59.822 seconds, frame 2991, 489 main-loop iterations, zero HANG/fatal lines.
It uses the same 43,544 KiB normal / 8,192 KiB linear allowance as the owner
hardware failure (emulator hardware identity was Old). Source host profile test
also covers constrained New selection and physical controls. Raw session and
emulator logs plus whitelisted summary are under safe-memory-hardware-cia.
Only the owned test process was stopped; the isolated emulator configuration was
restored from its pre-test backup. No physical card writes or install performed.
Next: install build 102 over existing GTA CIA; return HOME and launch its icon;
read the owner hardware log from the existing data directory afterward. If the
original shader hang persists, use the separate split probe.


## Codex: b107 hardware feedback and b108 candidates (2026-11-17)

Owner confirms b107 HOME/suspend/resume work. Occasional minimap flicker,
vanishing/reappearing models and crackly speech persist. SD drive is now G:.
Original b107 evidence preserved privately under ignored
3ds-work/hardware-evidence/b107-20261117 (session, cfg and GPU probe log).
No newer Luma dump than the previous floating-point crash was found.

The V1 GPU split test completes stage 3 (full-vector texture-W export), then
GPU_TIMEOUT_after stage=4 (separate component exports). New split default logs
SHADER_SPLIT_VECTOR_FIX_V2 and replaces stage 4 with the working vector shader,
so later fog/output tests can run. Original failing shader remains opt-in via
PROBE_REPRODUCE_COMPONENT_HANG. Production vshader and branch-free flat shader
now calculate packed texture coordinates in a temporary and export with one MOV.
The b108 gameplay candidate still uses safe mode 2, CPU lighting, GPU clip;
do not enable the corrected production path before console verification.

Audio: snd_glue advances the SPU in 64-frame chunks (further split at timer
boundaries). The sink previously gave each chunk a 256-frame wave-buffer slot,
reducing the nominal 96-buffer queue to about 128 ms or less. New portable
packetizer coalesces contiguous PCM into full 256-frame packets before copying
into a free/DONE NDSP slot. Overflow drops complete packets; queued PCM remains
untouched. Adds 1 KiB normal staging storage, no extra linear allocation.
Synthetic test verifies exact stereo ordering for 64- and 48-frame updates,
24,576-frame queue capacity, full-queue drops and slot reuse/boundary crossings.
This does not solve slow-game-time audio underruns or establish listening quality.

Constrained New hardware with >=42 MiB normal / >=8 MiB linear now uses
49,152 frame vertices instead of 32,768. Adds 704 KiB normal and linear each.
Old hardware and smaller heaps retain 32,768; full profile remains unchanged.
Vertex-cache/texture budgets unchanged. Capacity can still exhaust in busy scenes;
this is a bounded mitigation, not a complete visibility or FPS fix.

Private output, copied to the SD root and read-back SHA256 verified:
- ps2rc-sa-b108-play.cia, SHA256
  c2215bbd5cc249da932046cf0a9766f0ecd19e397e48616837ab8fa9451ebc6e
- gpu-stage-vector-b108.cia, SHA256
  8353f0cbc32160e456d10db8758c0aa7bfc6e1fe60d35ef9b9ee64e69a238e18
Existing card config/data were preserved. Same respective game/probe title IDs.

Checks actually performed:
- All 20 host cases pass; additional targeted packet test after adding realistic
  64-frame coverage passes. Native ARM11 checks all three profiles pass.
- New probe packaged CXI completes 12 stages in isolated New-mode Azahar,
  with current V2 marker verified. No unmapped-access error lines observed.
- b108 code tested in a private emulator-only CXI copy with both New system-mode
  nibbles set to Legacy, forcing 43,552 KiB normal / 8,192 KiB linear while
  retaining New hardware identity. It ran over 3 minutes, reached the 3D world,
  virtual 170 s / frame 8500 / 1110 iterations in the last complete progress line.
  No observed HANG/fatal/allocation failure. Test was intentionally stopped;
  this was not a normal-exit test. The two metadata edits are not in the SD CIA.
- That run's scheduler-time malloc use was ~41,396 KiB. Frame submissions reached
  49,152 vertices, proving the constrained-New capacity selected. Busy scenes can
  still hit the cap; texture pin failures also remain possible.
- Owned emulator processes closed and emulator cfg restored; no Azahar left open.
- git diff --check passes (line-ending notices only).

Rebuild: private ignored 3ds-work/build-b108.sh, invoked from devkitPro MSYS2
bash directly from PowerShell (not nested through Git Bash). Use explicit
DEVKITPRO=/c/devkitPro and the private python3 shim to the installed native
Python 3.14. The first attempt through the WindowsApps python3 launcher triggered
its installer (manager update and a local Python 3.15 runtime). The new local
Python/ directory was moved intact into ignored
3ds-work/unintended-python-launcher-install; the working build bypassed it and
uses the pre-existing Python 3.14. Preserve cached generated objects.
No changes committed or published.

Next: owner tests b108 sound/visibility, then vector probe PASS/timeout stage.
Read fresh session.log and hardware-2d.log from the card. Memory still arrives as
64 MiB on hardware despite New title flags; cause unproven. Saving, button-prompt
replacement, rare minimap flicker and performance remain open.

## Claude: memory mode, async disc, saving, GPU-light candidate (2026-11-18, b109/b110)

Hardware facts (owner's New 3DS LL, Luma): b108 still started with 64 MiB. Comparing the owner's nsfb.cia and
nsfb_himem.cia showed the only meaningful exheader difference is the Old-3DS system mode (Prod vs Dev2). Luma PM
(sysmodules/pm/source/launch.c) applies the Old-3DS mode whenever the launcher passes
PMLAUNCHFLAG_FORCE_USE_O3DS_APP_MEM, which the HOME Menu evidently does for these homebrew titles: 64/96/80 MiB for
Prod/Dev1/Dev2; the N3DS 124 MiB mode is only kept when the flag is absent. Who sets it (and when) is not proven.

- Packaging: `3ds-work/himem-cia/` (ignored): `release-n3ds-96.rsf` (SystemMode 96MB, SystemModeExt 124MB),
  `emu-96.rsf` (SystemModeExt Legacy, emulator-only: Azahar then applies the same 96 MiB), `package.sh <bdir> <name>`.
- `hle_3ds_profile.c`: heap plan 20 MiB linear at >=76 MiB available, 14 MiB at >=62; profiles `mid`
  (98,304 frame vertices, 9 MiB textures, 2 MiB world cache, 3 MiB lit cache) and `mid-lite`; new `lit_cache_kb`
  field replaces the compact-implies-no-lit-cache rule in `w3d_citro3d_backend.c`. Host test covers 96/80/64 launches.
- `engine/iop_rpc/3ds/hle_cdasync_3ds.c`: the PSP async disc-stream reader ported (core 2 on New, core 0 otherwise;
  cfg x_disc_async, default 1). `hle_iop_servers.c` host experiment guard excludes HLE_3DS. Open-file LRU 8 -> 16.
- `hle_3ds_platform.c`: memory card on sdmc:/3ds/ps2rc-sa/mc/ (x_memcard, default 1), port of hle_mcfs_host.c.
- `hle_3ds_gfx.c`: x_shots=N playtest screenshots into shots/<date-time>/ (read lazily: cfg loads after gfx init).
- `vshader.v.pica`: position and texcoord1 also written once as whole vectors (r14/r15) - the shape the
  `math-vector-pos` probe stage tests. GPU probe `PROBE_MATH_VECTOR=1` (math-vector*.v.pica) staged as
  gpu-stage-mathvec-b109.cia. Memory probe apps: `3ds-port/probes/memprobe/` (5 variants staged).
- Hardware b108: GPU split probe passed stage 4 (vector layout) and timed out at stage 5 (fog math with
  per-component output writes); the vector rewrite of that math is the pending test.

Checks: 20 host cases, adapter-equiv (lit/skin/static/by-ref 0 mismatches), ARM builds b110 release (safe shader,
FLAT_SHADER=2) and b110 GPU-light (GPU_LIGHT=1, FLAT_SHADER=0) and a GPU-light profile build. Azahar with the
96 MiB emulator CXIs: heap 64,020 KiB normal / 20,480 linear, `mid` selected, 3D world reached, no fatal/HANG;
GPU-light: 0 CPU fallbacks, lit cache ~90 hits/frame; profile route (383 s): reader on core 2, 4,207 reads,
0 errors, game-thread Sync waits 3.4 s total; memory card folder created as a formatted empty card. Not hardware-tested.

Staged on the owner's card: ps2rc-sa-b110-himem96.cia, ps2rc-sa-b110-gpulight-himem96.cia (only after the mathvec
probe passes), memprobes, ps2rc-sa-b110-README.txt; ps2rc.cfg gained x_shots=60 and x_clocklog=20.
Open: who sets the force-O3DS flag (memprobe results), PS2 button prompts, rare minimap flicker, blue-tinted distant
objects seen in a GPU-light emulator frame (fog colour? unverified), present-pass copy (zero-copy from linear cache).

Button prompts (data, any build): `3ds-port/tools/ps2btns-3ds.py <PS2BTNS.TXD> <out>` repaints the help-box sprites of
MODELS/PS2BTNS.TXD in place: face buttons (32x32 PSMT8 swizzled as PSMCT32, CSM1 palette) as Y/B/A/X per
hle_3ds_padmap.c, shoulder bars (32x16 PSMT4 uploaded as PSMCT16 - the GIF packet has no BITBLTBUF, only CT16 fits
the byte count; GS block/column tables, all 10 4-bit sprites round-trip byte-exact) as L/R/ZL/ZR. L3/R3 and arrows
unchanged. Azahar profile route with the face patch: "To pedal hold down" shows the red A. Staged on the owner's card
with the original kept as 3ds/ps2rc-sa/PS2BTNS.TXD.ps2-original. Disc files in the Azahar copies / package folders
are hard links of each other: rm before replacing one.
GPU-light variant B (`3ds-work/build-release-gpulight-b`, shader edited only for that build, source restored):
position by four direct dp4 writes (probe stage 4 shape) for the case stage 4 passes and stage 5 fails. Azahar:
renders, 0 CPU fallbacks. Staged as ps2rc-sa-b110-gpulight-B-himem96.cia with a decision table in the card README.

## Claude: Azahar-only overnight continuation (2026-11-18, b111)

- Memory card layer moved to `hle/3ds/hle_3ds_mcfs.c`; `3ds-port/probes/mcfs-test` (game-free 3DSX) exercises it on
  sdmc: 34 checks pass in Azahar (198 KB save in 2 KB chunks, overwrite, crash-safe rename incl. EEXIST, listing
  sizes, truncation, rmdir). No in-game save tested.
- Lit cache hits (profile timers `Citro3D lit split`, profile builds only): 4-lane hash and per-entry bounds for the
  near screening; see docs/3DS_STATUS.md. adapter-equiv now runs GPU_CLIP=0 and 1 and compares hit screening under
  new cameras.
- Zero-copy (`HLE_3DS_ZERO_COPY`, default 1, GPU-light builds): cache entries in linear memory (adapter storage hooks
  `w3d_citro3d_cache_alloc/free/flush`, flushed once when stored, pinned 2 frames because the next frame's
  conversions run while the GPU may still draw the previous one); the present pass binds the entry as the vertex
  buffer instead of copying it. mid heap plan 20 -> 23 MiB linear, mid-lite 14 -> 15, profile test counts the lit
  cache in the linear budget. adapter-equiv: a hit survives the next frame's pressure and is released after;
  mutation (1-frame pin) is caught. Script: 3ds-work/mutation-pin.sh (ignored).
- Emulator A/B: `x_disc_async=0` in the Azahar copy's cfg (determinism); route.sh / boot.sh in the session scratch.
- Rejected: uniform de-dup (no gain, reverted). Not tried: LLVM (clang rejects -mword-relocations).
- Staged: ps2rc-sa-b112-gpulight(-B)-himem96.cia (hash/box + zero-copy; b111 removed from the card), README updated.
  Boot-checked in Azahar with the console defaults (async disc on): 3D world reached, heap 60,884 / 23,552 KiB.
  Deterministic A/B results in docs/3DS_STATUS.md ("Zero-copy cache hits").
- GPU probe `PROBE_REAL_SHADER=1` (hardware-2d/Makefile, main.c): stages 3-6 run the game's vshader.v.pica with no
  branch / objmode (post) / litmode (light: cmp+ifc, rsq) / litmode+skinmode (mova bone rows) - the procedures no
  hardware probe had exercised; log sdmc:/hardware-real.log (PROBE_LOG keeps the other probes' hardware-2d.log).
  Azahar: 12/12 stages. Staged as gpu-stage-real-b112.cia, README step 1b.


## Codex: b113 safety continuation, Azahar only (2026-11-18)

User is asleep; Azahar is the sole emulator. No physical-console request blocks this work.
Resumed the interrupted fixes without reapplying the completed shader/cache edits.

- The existing cache epoch move is retained: advance after C3D_FrameBegin's completion wait,
  never from frame_reset/empty presents. Synthetic regression executes 100 empty resets.
- The existing bbox fix uses product-first arithmetic and a conservative FLT_EPSILON margin.
  Regression covers the exact finite cancellation counterexample from the review.
- Memory-card release now returns close/flush status on 3DS/host/PSP. stage_commit refuses
  promotion on failure; copy_file checks its final close. Pending writers remember write
  failures and interleaved close errors. No per-chunk reopen is added.
- New tests: tests/cfg/cache_safety_3ds_main.c and tests/memcard/mc_close_failure.c;
  3ds-port/scripts/mcfs-checks.sh is included in the normal host test runner. The latter
  runs the real core with the 3DS stdio layer against synthetic host files and injects
  fclose failure (data, empty create, interleaved operation, then successful recovery).
- mcfs-test probe checks close status and no longer logs through an already-closed FILE.

Completed checks: all 22 host cases, adapter equivalence clip=0/1 (0 mismatches),
all six existing host memory-card modes, 11 selected Python tests (20 deselected),
all three native ARM11 model profiles, heuristic game-data/history scan, diff whitespace.
Temporary mutation checks rejected the original bbox sum, reset-based pin aging and
ignored staged close status. Mutation inputs/output stay in ignored private scratch.

New-profile Azahar route: runtime cap 420 seconds, 3,974 main-loop iterations;
world rendered and adapter-error counters remained zero. This was a correctness run,
not a controlled performance comparison. Deterministic emulator cfg has disc_async=0.
The runtime reached its configured time cap and printed its profiler/statistics summary;
the wrapper's tail-only completion detector missed that summary and reported 'emulator
exited' after the owned process was closed. Full verified game log is archived privately.
The wrapper has been corrected to inspect the full log for future runs. Its host-emulator
log capture raced the following probe, so it is not evidence for the completed game route.
12 pinned texture-cache refusals remain in the route (not a clean texture-pressure result).

Rebuilt mcfs probe in Azahar: 38 checks, 0 failures. No in-game safehouse save tested.
Release candidates A, B and safe rebuilt/stamped 113. B uses its prior direct-dp4 position
shader; the working source shader was restored byte-identically afterward. Private build
and run helpers are 3ds-work/build-b113*.sh, azahar-suite-b113.ps1 and run-b113.ps1.
Old64 and release boot checks are in progress; final outcomes will be appended below.
No commit, push or publication. Existing console probe requirements remain in force.

Old-profile Azahar boot also reached world frame 1440 (10,921 triangles, adapter error 0),
with new_hardware=0, heap 43,460 KiB and linear 8,192 KiB. The test was intentionally
stopped after this observation; it was not a completed route or hardware measurement.
The wrapper was resumed using a shared-file-compatible log reader after .NET ReadAllText
failed/blocked against the running emulator's writable log. This is a harness issue;
its status codes alone are not the test outcome. Captured program evidence is retained.
The b112 zero-copy baseline has the same final 12 pinned-cache refusals as b113.


b113 final emulator/staging outcome:
- A (gpulight), safe and B (gpulight-b) all reached rendered world frame 1440
  in isolated New-mode Azahar; no HANG/fatal/nonzero-adapter-error marker observed
  in their captured game logs. These are boot checks, intentionally stopped afterward.
- Old64 was intentionally stopped after world-frame evidence; no Old CIA was staged.
- SD-file probe: 38 checks, 0 failures. Final six host card modes also pass.
- All owned Azahar processes are closed, emulator config restored byte-for-byte,
  production shader restored byte-for-byte. No physical hardware test occurred.
- All three New high-memory CIAs copied to the owner's SD root; source/read-back
  SHA256 matches. New ps2rc-sa-b113-README.txt and ps2rc-sa-b113-SHA256.txt are beside
  them. Earlier files preserved. Old README preserved as pre-b113, with a pointer
  and correction to its unverified 'SAVING WORKS' statement.

Private release hashes (game binaries remain ignored/local, never publish):
- ps2rc-sa-b113-gpulight-himem96.cia:
  5e6b4959a71e61126277b656907640c6575049dd230f8883adc2e836cb293736
- ps2rc-sa-b113-gpulight-b-himem96.cia:
  6920de3d4ab8f2a70a9c10ecd9c4ccf6a8a17de10e5c43962a9bf6998f7c9878
- ps2rc-sa-b113-safe-himem96.cia:
  aaa0c53376fc3a274889774912dea86dd7349ee2d582abe54c3bdec3370fc086

Still open: hardware shader probes/compatibility, actual safehouse save and load,
12 pinned texture refusals, visibility/white textures, rare minimap flicker and
listening quality. Current experiments do not establish hardware performance.
The b113-profile.cia/.cxi from the initial packaging attempt predates the final
interleaved-error bookkeeping; it was NOT staged or used as final evidence. The
final emulator-only profile CXIs and all three release CIAs contain the final code.
No commits, pushes or public artifacts containing game data were created.

## Codex: b114 texture snapshots (2026-11-18)

The b113 matched New-mode route reported 12 pinned texture refusals by frame 4920
while cache occupancy was well below its byte limit. The texture cache now keeps
the old submitted-frame snapshot alive and prepares a separate replacement when
the raster changes before that GPU frame finishes. A texture already referenced
by the current frame still refuses replacement, because batches resolve by raster.
Lookup prefers a clean replacement over the retired dirty snapshot; the existing
GPU completion fence retires the old snapshot. No GPU lifetime was shortened.

Checks: all 22 host checks passed, including a synthetic old/new snapshot and
deferred retirement regression. Adapter equivalence passed GPU clip off/on, and
native ARM compilation passed Old, New and auto (existing nonnull warning).
Matched New-mode Azahar profile ran to its 420-second cap: at frame 4920 the
texture counters were 12 -> 0 pinned refusals, with equal decoded, cache and
invalidation counts. This does not establish a hardware fix or FPS improvement.
Old64 Azahar profile and safe release reached world frame 1440; those are boot
checks, not complete routes. The first Old test accidentally used an icon with
the New-only flag and was repackaged with the correct Old-compatible icon.

Four b114 local packages were prepared: safe-old64 and the existing safe,
GPU-light, and GPU-light-B New high-memory variants. New GPU shaders still need
the previously described physical probe; safe variants disable fog. Actual
hardware, audio and in-game save/load remain unverified. Emulator input/data and
processes belong to isolated test copies; do not publish private game builds.

Final b114 staging: Old64 safe release and New high-memory GPU-light-B release
each reached world frame 1440 in Azahar; the full matched New profile route used
GPU-light A. These are emulator observations, not real-console validation. The
four b114 CIAs and their README/checksums were copied to the existing SD root;
source and read-back SHA-256 matched for every file. Earlier builds were kept.
The Old-compatible package uses the ordinary (not New-exclusive) icon and the
64 MiB Old memory mode. Azahar's temporary model settings were restored.

A further b114 New-mode Azahar route with x_disc_async=1 ran to the 420-second
cap: the reader ran on emulated core 2, completed 4,199 reads with zero reported
errors, and the last sampled texture pressure line showed zero failures. The
game thread spent 3,416 ms in Sync over the whole run. This asynchronous route
is not a deterministic frame-for-frame performance comparison with the sync run.
The wrapper mistakenly reported failure after the inner route returned success
because its PowerShell LASTEXITCODE was unset; the saved result and complete log
confirm completion, and the wrapper now checks the saved result directly. The
isolated config was restored with a matching SHA-256, and the owned emulator exited.

Handoff requested during the next experiment: texture-cache find_slot now also
has an uncommitted 256-entry validated lookup hint (b115). This is experimental,
not included in the staged b114 CIAs. The Azahar b115 comparison was intentionally
stopped at user handoff after frame 3360; it did not reach its runtime cap, so no
performance conclusion is supported yet. Its partial output is under ignored
emu-logs/b115-lookup-route. Host suite passed before the final added collision
assertions; rerun it. The b114 profile and release binaries remain available.
Next: compare b114 and b115 matched timing windows and scene/counter consistency;
keep the hint only if the gain is meaningful, then verify Old and New and rebuild
before staging. Preserve the independently tested b114 texture-snapshot fix.

b115 decision (2026-11-18): KEEP the lookup hint. The full matched New-mode route
(emu-logs/b115-main-route) completed. Its per-frame scene counters match
b114-final-route exactly in all 41 matched 120-frame windows, and the texture
pressure at frame 4920 is identical. Between-presents was lower in 31 of 41
windows (every gameplay window except the frame-3000 fade; the other 10 are
boot and loading windows within 0.1 ms, plus the first window at +1.1 ms) (world mean 84.1 -> 83.1 ms, -1.2%), and submit fell about 1 ms per frame
in busy scenes. This is a small but consistent gain, not a playability change.
Still to do: Old 3DS profile run, then rebuild and stage. A visible run with
screenshots is in emu-logs/b115-profile-visible (run-visible-route.ps1 -Build <name>).
Dark section, frames 1770-2970 (investigated 2026-11-18): it is the location,
not a renderer fault. The scripted route walks CJ through a wall opening into an
enclosed, roofed space, and the camera follows him in. Brightness-boosted raw frames
(sdmc shots, x_shots=30) show normal textures, walls on every side and no sky. The
b114 and b115 raw frames are pixel-identical for frames 1740-3060. A diag build
(build-b115-diag.sh, CAPTURE_START=2280; hle_w3d.c now logs "diag colour" every
240 frames in RENDER_DIAG builds) shows the game's colour inputs are normal through
the darkening: day/night balance falls 0.12 -> 0 (full day colours) and the
building ambient stays 04-08, the same as the bright frames before it. So the
darkness comes from the area's baked day vertex colours. The game also lowers the
lighting it applies to characters in there (lemis 090909 at frame 1360 ->
030607 at 2280), which is why CJ goes dark with the walls. Not verified against
real PS2 output.
Build note: the devkitPro bash needs TMPDIR=/tmp, or gcc fails with "Error 3"
(it cannot create temporary files in C:\Windows).

## b115 open-street route and release staging (2026-11-18)

The owner requested a route that avoids the covered yard/death, then a build and
SD-card staging. `3ds-port/tools/hle_dev_pad_probe.c` now hands off at virtual
58.1 s to a camera-relative stick driver following pavement waypoints: first
(2268,-1262), then (2268,-1175), (2268,-1120), and back between the last two.
It reads `w3d_cam.camera` because the driver's active-camera global is cleared
between draws. The driver's view-X includes half of depth, so the horizontal
camera basis is recovered as 2*X-Z before projecting the desired direction.
The route changes only controller input; it does not write player/world state.
A short jump pulse and reversal after two seconds without meaningful movement
avoids repeatedly pushing into traffic or fences. The later pause, HUD-cheat and wanted-level sequence is removed
from this performance route. Normal release controls are unaffected.

Calibration found a closed west alley, an unavailable draw-time camera pointer,
traffic blocking a road-crossing point, and a retaining wall north of the usable
pavement. Those runs were intentionally stopped; isolated configs were restored
with matching hashes. They are not completed-route or crash evidence.
The calibrated route completed its 420-second cap under
`3ds-work/emu-logs/b115-street-patrol`: 21 captures, no failure marker,
112/121 sampled intervals moving after the waypoint handoff (about 93%),
and no observed death/respawn. At final texture sample frame 4440, failures
and pinned refusals are zero. All sampled omission/capacity/adapter counters
are zero. A private contact sheet and analysis.json accompany the run.
Synthetic execution of the actual route source passes projected-basis, retained-
camera, waypoint, stuck-jump and neutral-fallback checks (`route-synthetic.c`, ignored).

Current checks: 22 host cases; adapter equivalence clip=0/1, zero mismatches;
11 selected Python tests (20 deselected); three native ARM11 model compiles;
heuristic game-data/history scan passed. Four b115 release CIAs were built using
`3ds-work/build-b115-release.sh`: safe-old64 plus safe/GPU-light/GPU-light-B
New high-memory variants. The safe Old64 package uses the universal safe ELF,
64 MiB Old metadata, 268 MHz/no L2/no core 2 and the ordinary compatible icon.
Release ELFs have no scripted-controller implementation. The temporary variant-B
source shader was restored with a matching SHA-256. The final profile was rebuilt
separately; route edits do not enter release objects.

All four same-ELF release emulator CXIs reached rendered 3D scene frame 1440,
with zero sampled adapter errors. Old64 used old_profile=1/new_hardware=0;
the New variants used new_hardware=1. These were intentional boot checks.
The four CIAs, README and checksum manifest were copied to the existing SD
root, with matching source/read-back SHA-256 for every copied file. Earlier
builds were preserved. Helpers are
`run-b115-boots.ps1`, `stage-b115.ps1`; staging checks results before copying and
verifies source/read-back hashes. Earlier SD builds must remain intact.
No commit, push, publication or new physical-console test.
The old b114/b115 speed comparison remains tied to the ORIGINAL route; do not
compare the new street-route timings directly against that baseline.
Frame analysis limitation: late outdoor captures tagged 4080/4320 visibly show
missing road/ground and building surfaces, including floating roof fragments.
Zero omission/adapter counters do NOT establish visual correctness. The cause
was not investigated in the route/staging task; visibility/culling remains open.
Profile route settings were restored with matching hashes. Release boot checks
use same-ELF uncompressed emulator CXIs; they are not hardware install tests.
Final cleanup: every final route/release boot runner reports matching config
restore hashes. All owned Azahar processes are closed; no unrelated process was
stopped. Remaining boot checks were backgrounded/hidden at the owner's request.
Final source shader hash matches its pre-build backup. No commit or push.
## b116 missing ground/building geometry (2026-11-18)

User requested fixing the geometry gaps observed in the new route. Root cause
of the verified missing surfaces: the New96 mid profile retained a compact
10,000-static-vertex budget. Whole draws were cut by origin-depth bands, and
separate window counters reported ~160-250 distance omissions per frame even
while the main per-frame meshes-skipped counter printed zero.

Isolation: existing b115 street baseline, w3d_cull=0, still loses the road at
exact raw frame 3000 (completed capped run, configs restored). Normal culling
plus VERT_BUDGET=0 restores the road/pavement at that exact frame and nearby
building/ground surfaces in late matched captures. The diagnostic completed
through frame 4440, with no recorded capacity/mesh/texture/adapter errors in
sampled output. 3000 drawn tris 15241->20164, 4440 18713->30764. Do not claim
an isolated FPS comparison: other host checks/builds overlapped these runs.
Private evidence: emu-logs/b116-cull-off and emu-logs/b116-nobudget, with raw
capture directory references and matching settings-restore hashes.

Fix: hle/3ds/hle_3ds_profile.c sets only mid.static_budget=0; actual vertex/batch
capacities remain 98304/4096 and allocations do not change. Lower-memory
profiles retain their budgets. Backend adds a per-frame static skip counter
(distance + written-count rejection) to frame_meshes_skipped, independent of
the destructive interval-report counters. No GPU lifetime changes.

Tests: updated model/counter assertions plus independently authored
backend_3ds_mid_geometry_main.c (actual auto mid selection, 12000 static verts
over two frames, rejection at vertex capacity with a later immediate draw,
and batch saturation). All 23 host checks pass; adapter clipping off/on zero
mismatches; 11 selected Python tests pass (20 deselected); all three native ARM
profiles compile; game-data/history heuristic scan passes. Independent fresh
review found no verified material defect; no hardware claim follows from it.

Three New96 b116 releases are building and will be boot-checked before SD
staging. Old64 b115 remains unchanged on the card; its constrained detail cap
is not solved by this New96 policy change. Existing shader-probe requirements,
actual in-game save/load and audio-listening validation remain outstanding.
All source/artifact/game build outputs remain local; no commit or push.
b116 follow-up: all three New96 boots passed (distance cut off). Safe CPU-renderer route (emu-logs/b116-safe-full-geometry) reached frame 3000, no texture/adapter/capacity errors; hit the 98304-vertex frame cap in 5/25 sampled windows (40-224 late draws skipped), but captures at those frames show ground, buildings, CJ and traffic. If late-draw loss shows up on hardware, consider a static reserve for lit draws in the non-GPU-light path. b116 CIAs, README and SHA256 staged on G: with matching read-back hashes.

## b117 hardware memory mode, SD reads, HOME exit (2026-11-19, Claude, user asleep)

Hardware b116 (owner, all three himem96 CIAs): stutters/freezes on loading screens and in play, safe worst,
gpulight froze then crashed on HOME Menu exit. Evidence: 3ds-work/hardware-evidence/b116-20261118/ (session.log,
shots, luma config). The log shows `heap_KiB=43480 linear_KiB=8192`: a 64 MiB launch, compact-new profile; the
96 MiB tier never ran on hardware (no earlier himem hardware log existed; memprobes were never run).

Cause (Luma3DS master pm/source/launch.c, quoted by a research agent): setAppMemLimit from the exheader's Old-3DS
SystemMode runs only if the launcher passes FORCE_USE_O3DS_APP_MEM or `n3ds_system_mode == SYSMODE_O3DS_PROD`
(Legacy). With SystemModeExt 124MB and no force flag PM changes nothing, so the app inherits the limit left by an
earlier launch (64 MiB here; reslimit.c never resets it). Azahar's emulator-only CXIs (emu-96 / emu-uncompressed
rsf, SystemModeExt Legacy) always took the switch, so every emulator run was 96 MiB. Fix: `himem-cia/
release-n3ds-96-legacy.rsf` (SystemModeExt Legacy, SystemMode 96MB, 804 MHz + L2 unchanged; decoded exheader
n3ds_mode=0 o3ds_mode=2 flag1=03). Luma's plugin loader (enabled on the owner's console) takes 5 MiB of the app
region on N3DS. hle_3ds_main.c now logs `3DS memory grant: commit_limit_KiB=... APPMEMTYPE=... APPMEMALLOC_KiB=`.

Loading screens on hardware: 115 ms between presents vs 8.7 in Azahar; boot to the first main-loop iteration 131 s vs
37 s. hle_3ds_platform.c disc reads: native FSUSER_OpenFile / FSFILE_Read at the offset (stdio fallback), a 32 KiB
block LRU cache (16 blocks with >= 56 MiB normal heap, else 4) for game-thread reads under 4 KiB or continuing the
previous read (caching every read under 32 KiB over-read random streaming: Azahar io 5-6.5 -> 7-9.8 ms/it), open-file
LRU 16 -> 64 with close-oldest-and-retry above 16, per-window "3DS disc reads" lines (game thread / stream reader:
reads, KiB, ms, max, cache hits/misses, opens) in the 120-frame timing block, HITCH_DISC / HITCH_LOG on the 3DS.
Azahar boot: 1213 reads, 22.6 MB, 5.7 s reading, 215 opens 3.7 s (17 ms each); Azahar's cost is per byte, so the
emulator shows no boot gain - the hardware log decides.

HOME exit: present's !aptMainLoop() path (quit_to_home, hle_3ds_gfx.c) stops the disc reader (hle_cdasync_shutdown,
detached thread, exit flag, <= 1 s), runs hle_iop_report (ndspExit) and hle_disc_report, C3D_Fini, gfxExit, exit(0).
Not exercisable in Azahar.

Lit cache: lc_shrink scanned all 2048 slots per eviction (25-58 evictions/frame); now one pass + qsort, same order.
mid lit_cache_kb 3072 -> 5120 (Azahar: cache full at 3 MiB, >= 10 MiB linear free, textures peaked 2.7/9 MiB; the
profile test's linear model still has >= 1 MiB spare). adapter-equiv 0 mismatches, 23 host tests pass.

Card cfg (G:\3ds\ps2rc-sa\ps2rc.cfg, backup in the evidence folder): x_shots 60 -> 0 (two ~0.5 MB SD writes every
60 presents), x_pace=2 / x_bootpace=1 appended (release defaults; the profiler CIA otherwise paces deterministically).
build-3ds.sh accepts EXTRA_DEFS; build-b117-release.sh builds gpulight, safe, gpulight-b and gpulight-prof
(release + -DHLE_3DS_PROF=1: real controls with zone tables) and restores the shader before every variant.
b116 ELFs repackaged with the legacy rsf are on the card as ps2rc-sa-b116-*-legacy96.cia (fallback).

Validation: Azahar route b117-route-v2 (profile, 420 s, sync disc): no fatal/hang/texture/adapter/disc errors, min
linear free 8.4 MiB, same frames as b117-route (identical vertex counts): io 7-9.8 -> 4-6.5 ms/it, static convert
in the busiest windows 13.9/16.5/16.7 -> 9.3/10.5/9.1 ms per frame, lit 29.2 -> 18.0, evictions 7021 -> 687 per 120
frames. run-b117-boots.ps1 (new -AsyncDisc switch on run-render-route.ps1): all four release CXIs reach frame 1440 with
commit 98304 KiB, native FS, reader on core 2 (its native reads ~9.5 MB, 0 errors). Staged on G: with read-back
hashes: ps2rc-sa-b117-{gpulight,gpulight-b,safe,gpulight-prof}-legacy96.cia, ps2rc-sa-b117-README.txt / -SHA256.txt.
Hardware: not run. Next hardware log answers: memory grant line, SD read/open ms on the console, HOME exit, and (prof
CIA) the console's per-zone frame time.

b118 = b117 + two stdio fixes. devkitARM newlib's BUFSIZ is 1024 (sys/config.h sets __BUFSIZ__ only for PPC), and a
buffered fread refills its FILE buffer per call, so the pre-b117 disc path (fseek + fread) most likely split every
read into 1 KiB FS requests (whether libctru's sdmc fstat reports a larger st_blksize is unverified: no libctru
source here). That fits the hardware boot profile: frame 250 at 25 s on both console and Azahar, then the loading
phase 105 s vs 12 s while gameplay was ~1.5x slower than Azahar in earlier hardware logs. b118: load_elf_data's FILE
is unbuffered (_IONBF: newlib reads straight into the destination; logged "boot ELF read from SD in N ms", Azahar
195 ms) and session.log gets a 16 KiB buffer. run-b118-boots.ps1: all four reach frame 1440, commit 98304 KiB.
Staged on G: as ps2rc-sa-b118-*-legacy96.cia with README / SHA256 (read-back matches); b117 kept as the fallback.

Loading-screen lag root cause (found after b118 was built): b105 (profile, hardware, no x_shots, x_bootpace 0) and
b116 (release, x_shots=60, x_bootpace 1) run identical guest work through the loading screens (switch / syscall
counts equal per frame line), but frames 500-2000 took 3.1 s on the console in b105 and 88.9 s in b116. The b116
shots folder (G:\3ds\ps2rc-sa\shots\20261118-144850, also in the evidence folder) has a top/bottom PPM pair every 60
presents (~7-8 s), the bottom file stamped ~2 s after the top: save_target wrote 720-byte rows through newlib's 1 KiB
FILE buffer (~280 SD writes per file). So the x_shots playtest captures (on since b109) froze the game for ~2-4 s every
~7 s, on loading screens and in play. Card cfg now x_shots=0 and x_bootpace=0 (b105 reached the main loop in 24.6 s;
bootpace 1 holds the 40 s of loading-screen virtual time to real time). save_target now uses a 64 KiB FILE buffer
(source only, after b118). Hardware b105 also shows the console is not slower than Azahar at boot game code
(game_loop boot self 5.3 s vs 9.1 s in Azahar); the hardware/Azahar gap there was the screenshot and SD path.

b119 = b118 + session.log FSFILE_Flush every 10 s once the main loop runs (1 s during boot) + the 64 KiB screenshot
buffer. Azahar async-disc route (emu-logs/b118-route-async vs b119-route-async-sync10, profile builds, 420 s): log
1.58 -> 0.35 ms per iteration, log inside spikes 1128 -> 152 ms; reader 3632 reads, 0 errors; no fatal/hang.
3ds-work/hw-log-summary.py summarises a console session.log (memory grant, boot, SD reads, frame windows, hitches,
profiler zones). run-b119-boots.ps1: all four reach frame 1440 (async disc), commit 98304 KiB, ELF read 195 ms;
shader binaries checked per variant (gpulight / prof = original, gpulight-b = variant B). Staged on G: as
ps2rc-sa-b119-*-legacy96.cia + README / SHA256 (read-back matches); b118 / b117 / b116-legacy kept as fallbacks.

b120: hle_tune.c opt_load read ps2rc.cfg only under HLE_PSP; every other target (the 3DS included) took the host
branch (HLE_TUNE_* environment variables), so the card's draw_distance=40 / peds=25 / traffic=25 / fog=250 /
fog_limit=80 / drive_distance=75 (mapped to tune_* in the cfg table, listed in the "cfg keys" line) never reached the
game: every 3DS log says "tune: ... original game (nothing written)". Now `#if defined(HLE_PSP) || defined(HLE_3DS)`.
Azahar, profile, same route, x_shots=0 (new run-render-route.ps1 -ExtraCfg 'k=v;k=v'): emu-logs/b119-route-noshots
113.3 ms/it, 3440 iterations -> b120-route-tune 75.2 ms/it, 5097 iterations; windows 79-146 -> 66-89 ms; far clip
450 -> 180, ped / car density 0.25; no fatal. Captures frames 1360-1720 tune off vs on
(emu-logs/b120-route-tune/tune-vs-notune.png): same near geometry and HUD, distant haze, less traffic.
Same env-only pattern (not changed, the card sets none of their keys): hle_postfx.c, hle_sky.c, hle_water.c.
Emulator ps2rc.cfg (verify/azahar-.../user/sdmc) has x_shots=30: earlier route timings include its captures
(x_shots=0 on the same route: 121.2 -> 113.3 ms/it). A detail=70 route before this fix matched the baseline to
0.1 ms per window - the same bug (detail is a tune key); not re-measured with the fix.
run-b120-boots.ps1: all four reach frame 1440, commit 98304 KiB, "tune: ... CHANGED"; shaders per variant checked.
Staged on G: as ps2rc-sa-b120-*-legacy96.cia + README / SHA256 (read-back matches). b120 is the build to test first.
With the fix, detail=70 (tune_lod 70): emu-logs/b120-route-detail70 68.6 ms/it, 5665 iterations vs 75.2 / 5097
(-9 %); captures 1360 / 1600 nearly identical (detail100-vs-70.png). Card cfg now has detail=70 (commented).
Per-iteration zones with the preset (b120-route-tune vs b119-route-noshots): render_scene 32.2 -> 20.2, camera_show
15.6 -> 10.5, entity_render 10.3 -> 6.5, world_process 3.8 -> 0.6, hot_259870 4.4 -> < 0.5 ms.
Rejected (same route, detail=70 base 68.6 ms/it): shadows=off (x_fxskip=1) 71.0 ms/it - no gain. tune_strmem=10240
tune_strfree=1024: world-model loads 117.5 -> 71.2 per 100 frames, reader busy 100 -> 73 %, but 68.0 ms/it (no
gain) and the game heap's free minimum fell to 931 KB (missions / cutscenes need room) - not applied. The 9000 KB
streaming budget is full in normal play (8951 KB used). Host tests: 23 pass on the final b120 tree.

b121: hle_3ds_gfx.c world draw loop caches fixed-function state per pass (cull, depth, alpha test, blend, texture
object + data/dim/fmt + filter/wrap, tex env stage 0 textured/untextured, fog stage enabled/colour) and skips setters
equal to the previous batch's; reset at the loop start; disabled under the colour / depth debug builds. Uniforms
untouched (de-dup measured no gain twice). Same route (x_shots=0, detail=70): all 8 captures byte-identical to
b120-route-detail70; world draw calls 4.6-7.8 -> 3.8-6.4 ms per frame, 68.6 -> 67.5 ms/it.
Sampled zones now (b121-route-statecache, per iteration): mesh_node 6.7 ms (64 calls), guest per-mesh callback
hot_4ceff0 3.9 (190), hle.memtrap 1.7, hot_2713b0 1.4, hle.vu0 1.3, VU0_matvec 1.1 - the rest is translated game code.
run-b121-boots.ps1: all four reach frame 1440 (commit 98304 KiB, tune CHANGED); shaders per variant checked. Staged on
G: as ps2rc-sa-b121-*-legacy96.cia + README / SHA256 (read-back matches). b121 is now the build to test first.

b122: audio_3ds.c sets Spu2.mix_limit from ps2rc.cfg audio_voices (default 24, 0 = all; the PSP's key and code path,
default 16 there): only the N loudest sounding voices are interpolated and summed per block, the others advance with
exact IOP-visible state. Hardware b105 profile: hle.audio 4.9 ms/it vs 1.4 in Azahar, whose NDSP is unavailable so it
runs state-only (no mixing) - this cannot be measured or heard in Azahar. New host test tests/cfg/spu2_mix_limit_main.c
(registered in host-tests.sh, 24 pass): 20 / 24 sounding voices bit-identical output, 40 voices (16 quiet) ENVX / NAX /
ENDX identical every block and error energy 1.9e-5, host mix time 74 % (40 voices) / 65 % (48) of mixing all.
The NDSP log lines now carry the peak sounding voices and the limit.
run-b122-boots.ps1: all four reach frame 1440, commit 98304 KiB, tune CHANGED; shaders per variant checked. Staged on
G: as ps2rc-sa-b122-*-legacy96.cia + README / SHA256 (read-back matches). b122 is now the build to test first.
Rejected: draw_distance=30 (vs 40, detail=70): 66.4 vs 67.5 ms/it (-1.6 %), not worth the shorter view.
hle_postfx.c now reads ps2rc.cfg on the 3DS too (source only; the card sets no postfx keys). Finding: on the 3DS the
PS2 colour filter (0x51A760) and radiosity glow (0x518280) are NOT drawn - both hooks draw only through
hle_raster_postfx_* when hle_raster_is_open(), which is a 0-returning stub on the 3DS, and skip the guest original
(postfx_guest / postfx_rad_guest 0). The "postfx: ... is drawn" startup line is wrong for the 3DS. A visual gap
(not a frame-time cost); a Citro3D implementation would add GPU passes.

## Overnight continuation: b123/b124 experiments (2026-11-19, Codex)

Continuing the user's request for sustained FPS work. Branch codex/hardware-gpu-wait at 1ed6cfd;
all existing uncommitted changes preserved, no commit/push/publication. b122 remains the staged fallback.
The pending postfx cfg edit and handoff finding were already present and were not repeated. The
existing b117-profile emulator CXI was built at 07:27 with the b122-era sources plus the postfx cfg fix;
the filename/build number is historical. Do not confuse it with the earlier b117 measurements.

Running run-b123-bb-ab.ps1: sequential 420-second async-disc profile routes with detail=70, x_shots=0,
w3d_bb=0 / 3 / 0 / 3. Bits 1 and 2 sample hook clocks and use the existing clean frame-matrix getter;
dirty/invalid matrices fall back to the guest. No default/config change yet. run-render-route.ps1 now
archives only raw captures whose frame numbers occur in the current log, before another route overwrites
the fixed gpu-frame/bottom names. The initial base captures were preserved manually before the next run.

New source experiment for b124: hle/3ds/hle_3ds_clock.h provides exact full-range system tick -> microsecond
conversion through a high multiply and one remainder correction. hle_3ds_platform.c uses it with a
compile-time check against libctru SYSCLOCK_ARM11=268111856. Old ARM disassembly calls __aeabi_uldivmod twice;
new ARM probe contains no divisions/calls. tests/cfg/clock_3ds_main.c compares against the original formula
across >5 million inputs/boundaries and passes (MSYS2 gcc -O2). Registered as clock_exact in host-tests.sh.
Full suite, ARM integrated build and matched-route timing remain pending. No hardware/FPS gain claimed yet.
Prepared 3ds-work/build-b124-profile.sh; run only after the current timing series finishes, so compilation
does not compete with the benchmark. It reuses the same auto-profile build directory without copying objects,
and writes a distinct b124-profile CXI. Baseline b117-profile CXI remains intact.
Overnight continuation follow-up: frame_ltm_3ds_main.c now exercises the actual w3d_frame_ltm from hle_w3d.c
against synthetic RAM (whole-program compilation discards unrelated renderer entry points). It passes dirty-bit
and invalid/frame/root boundary checks, all 128 clean flag values, unchanged RAM and unchanged context.
spu2_voice_selection_main.c checks the existing selector against an independent rank oracle over 1024 fixtures
and every limit 0..48, including tied scores and zero-envelope attacks; it passes. Both registered in host-tests.sh.
A proposed audio early-return/state-only optimization exists ONLY in ignored 3ds-work/spu2-selection-candidate.c;
audio/spu2_lite.c remains unchanged. Its checks and a two-unit -O2/-Os size study are queued after b124 validation,
before b124 gameplay timings. The optional compiler study must not alter existing cached objects.
The exact-clock ARM microbenchmark (ignored clockbench.c, no game input) is also queued: 8 alternating paired
rounds of 250k conversions, equal checksums required. It measures conversion cost, never console FPS.
Active Traycer shells: e8db3aa9 (four b123 routes), b1ba4b4a (wait for that exact owned process, then host/native,
b124 build, microbenchmark, audio candidate checks, compiler size study, two b124 routes and comparison JSON).
Progress artifact: artifacts/overnight-fps-nov19 in the current epic, generated by update-overnight-report.py.
Clock validation completed: all 27 host checks pass; native ARM checks pass for forced New, forced Old and auto.
b124 profile builds successfully. clockbench-result.log has eight alternating pairs with identical checksums;
reference 178678024 vs candidate 14051109 system ticks per 250000 conversions (12.7x faster conversion in Azahar,
not 12.7x FPS and not a console measurement). b124 gameplay routes are in progress.
b123 A/B final results: 63.7 / 63.4 / 63.7 / 70.1 ms per iteration. First three raw capture sets match; final bb3 repeat
differs and the late route diverges. No w3d_bb default or card config change: result too small/inconsistent to adopt.
b124 first raw captures also differ slightly in player/camera position, so do not claim byte identity for that build.
Visual check of 1360 / 1600 shows the same ground/buildings/character and no obvious missing-surface regression;
math correctness is separately proven by differential full-range tests. Keep timing claims qualified by route variation.
Audio candidate oracle/mix-limit tests pass (ignored candidate only); timing against the exact same original limited
mixer remains needed before applying it. Two-unit strict-FP compiler study: main_016 text 116406 -> 83323 bytes
(-28.4%) and main_062 134021 -> 112717 (-15.9%) with -Os. This is size evidence, not FPS. Prepared isolated
build-b125-size-profile.sh for a full -Os profile experiment AFTER current measured runs and b124 packaging.
Next measurement decision: async routes show distinct workloads (b124 bb0 69.7 ms with 80621 lit atomics vs
base 63.7 ms and fewer lit atomics), preventing an isolated small FPS claim. Full b124 async bb0 completed,
settings restored, no fatal markers. Queue run-b125-next.ps1 AFTER shell b1ba4b4a/owned PID 18160 ends: old
baseline b117-profile sync -> b124 clock sync -> original/candidate audio differential+timing -> isolated -Os
b125 build -> -Os sync route. These are controlled timing experiments; prior async runs remain stability evidence.
No b124 release/staging yet: wait for controlled comparison rather than presenting the 69.7/63.7 workload
change as a clock regression or claiming a frame-time gain from microbenchmark results.
Background continuation shell 652c76d5-b3fe-4123-a95e-88153ce1933d owns PID 35500 and waits for b124 shell PID18160.
It carries the next controlled/size experiment pipeline above. Goal remains active for sustained autonomous work.
On completion inspect b125-controlled-comparison.json, audio-selection-differential.log and b125-size-build.log;
retain only measured worthwhile changes. Update report, then release/boot/stage a validated improvement with exact
source/read-back hashes while keeping b122 and all earlier fallback packages. No user approval is pending.
Fixed-frame comparison added to compare-routes.py: sum the logged between-presents/wait/submit/end times for
25 windows ending 1560..4440 (exactly presented frames 1441..4440). Compare sampled drawn/input triangles and
batches at every window plus the eight raw captures. This avoids real-time-capped runs weighting later route
segments differently. b124 bb3 and b123 bb3 first run have all geometry samples and eight captures identical:
65.00 -> 64.51 ms/present (~0.8% lower). b124 bb3 420-s main-loop mean 62.8 is not directly comparable to earlier
63.4 over a different number of iterations. Default-setting controlled sync comparisons remain pending.
run-render-route.ps1 config restoration now has its own nested finally, so an evidence-copy failure cannot skip
restoring original cfg/ini bytes. PowerShell parser passes. No game/runtime source changed for this harness fix.
Further independent audio prototype prepared, not applied to runtime: decoder-candidates.h / decoderbench.c in
ignored 3ds-work. Compare the original PS-ADPCM decoder against portable two-nibble unrolling and an ARMv6 SIMD32
SMLAD/SSAT version, retaining a scalar fallback for non-s16 starting histories. Synthetic coverage includes all 256
headers, all pairs of seven boundary histories, 100k random cases, exact samples/final histories, then alternating
microbenchmarks. Host and actual ARM instruction checks are queued AFTER all b125 timing work, never concurrently.
Current source audio/spu2_lite.c remains unchanged. The two voice-selection candidates are also still ignored only.
Synchronous baseline completed (b125-control-old-sync): 67.6 ms/loop; fixed presented frames 1441..4440 average
66.10 ms/present, cfg x_disc_async=0, restoration true. New-clock sync control is running. Decoder synthetic
prototype was expanded to 130976 cases: all 256 headers crossed with 11x11 boundary/wide-but-safe history pairs,
plus 100k randomized s16 cases. Wide histories exercise the scalar fallback; no runtime source edit yet.
Controlled default-setting clock result: both runs completed/restored, all 25 sampled workload tuples and all
8 raw captures identical. Old fixed frames 1441..4440: 66.10 ms/present; new clock: 65.48 (-0.94%). Full-loop
means 67.6 -> 67.0. Retain exact-clock source change. Audio phase-count and gather selectors both pass independent
rank and complete output/state differential tests, but full mixing times were ~100% of original (within noise).
Do not apply either selector just for the 1-4% state-only (emulator/no-NDSP) gain. audio/spu2_lite.c unchanged.
The first full -Os build reached a linked ELF, but the PowerShell wrapper treated layout_apply's nonfatal
stderr warning about fn_0050daa0 as NativeCommandError and aborted before packaging. No live compiler remains;
last sync route restored settings True. Resume only unfinished size build/package, size route and decoder probe
with resume-b125.ps1: native stderr redirected by bash, then exit status checked. Earlier controls/audio tests
must not be repeated. Original queued decoder shell was gated on a size route that never started; it exited
cleanly without opening an emulator. No staging or source rollback occurred.
The isolated -Os build is now complete: pinned /usr/bin/make through an exported experiment-local function,
which preserves the devkitPro environment (no global setting changed). Original failure under the ambient make
resolution was real (DEVKITPRO empty), separate from PowerShell's native-stderr handling. The local explicit-make
build succeeds; root cause of the ambient executable/environment mismatch is not fully established.
b125-debug-build.log: text 9211540 bytes vs b124 11630964 (-20.8%, ~2.3 MiB); BSS unchanged 2327872.
b125-profile CXI exists, 9321984 bytes, built 08:51. Skip rebuilding it; resume only route+decoder probe via
resume-b125-route.ps1. Production source flags remain unchanged until FPS/visual evidence justifies -Os.
ACTIVE release/staging queue: Traycer shell e1661c5e-1e79-47cf-bd9a-07d03a70c99d, PID37036 waits for current
measurement shell PID45028. It runs release-stage-b124-next.ps1 after the size route + decoder probe finish.
Runtime source must stay FROZEN until its four variant builds complete; any extra audio/DSP work stays in ignored
prototype files only. It pins MSYS make locally, builds HLE_BUILD=124 with the ordinary O2 game flags, verifies
four shader binaries and exact source restoration, boots all four releases to the world, fills validation text,
then stages 4 CIAs + README + SHA256 with source/read-back hashes. Existing different card targets cause a refusal;
existing matching copies are verified idempotently. No old CIA deletion/overwrite; ps2rc.cfg hash must remain equal.
Current size route b125-size-sync started 08:52:13; the previously queued b126 shell d3bd9590 exited without running
because it was gated on a route that had not started. Its decoder task is now part of resume-b125-route.ps1.
Next follow-up after results: inspect b125-controlled-comparison.json and decoderbench-result.log, retain only
justified changes. Do not re-run completed control/audio-selection tests or rebuild the completed size CXI.
Toolchain root cause found: native Bash -c wrappers invoked an unqualified nested `bash` before resetting PATH;
the inherited Traycer/Git PATH could select Git Bash. Its /usr/bin lacked make, and devkitPro gcc under that
root could not find stdint.h. Direct devkitPro script invocation worked; now outer -c wrappers explicitly call
/usr/bin/bash before any script body. No global environment edit. Retry only decoder probe and release build;
all completed size/clock routes and audio selector checks remain retained, never restarted.
-Os route completed/restored: all 8 captures and 25 sampled geometry tuples equal the sync controls. Fixed-frame
cost 68.70 vs O2 clock 65.48 ms/present (4.9% slower), despite 20.8% smaller text. Do not adopt -Os as default.
Fresh read-only correctness review by Codex Sol medium (agent362f639b) found no confirmed decoder defect.
Reviewed caller invariants, predictor bound abs<=5963808, lane order, saturation, overlap directions/endpoints,
shared history pointer final-store order and deferred history/source writes. It found the standalone benchmark
logged a timing checksum mismatch without marking failure; both decoder bench drivers now set good=0 and stop
on any mismatch. Prior results have all identical=1, so this does not invalidate their data.
Exact final decoder remains ignored/not applied; its host regression passes wide histories and overlaps.
Same child is now Terra medium, authoring only tests/cfg/spu2_adpcm_main.c with independent boundary/alias fixtures;
lead owns registration/runtime and final ARM validation. No additional model instance spawned (root + one child).
Test author (Terra medium, same child) added tests/cfg/spu2_adpcm_main.c ONLY and verified it against both unchanged
baseline and ignored proposed decoder with -O2 -Wall -Wextra -Werror. Its independent int64/floor-division oracle
avoids signed-overflow inputs. Coverage: 130976 disjoint, 2048 overlap/touching and 1024 shared/history-source
alias cases, exact whole buffers/output/histories. Child now archived; root remains sole active model.
Prepared final ARM bench now links this exact repo regression (main renamed decoder_regression_main) against the
proposed final source, plus the original compiled decoder renamed before_spu2_*. It will exercise the final overlap
and history guards on ARM before timing. Do not infer its result from the earlier prototype. Lead owns registration
and applying runtime source after b124 staging; source remains unchanged until final ARM passes.
b126 (decoder applied): host 28/28 pass (spu2_adpcm registered), native checks pass, full original/candidate SPU2
state equivalence passes; profile CXI built 09:20; sync + async routes running under shell 652c76d5.
b127 candidate (source edited after b126 CXI was built): w3d_citro3d_adapter.c lc_words hides the FNV prime behind an
empty asm so GCC emits MUL instead of 5 shift-adds per lane (+ a stack staging stmia): inner loop 34 -> 17 ARM
instructions per 16 bytes, values bit-identical (3ds-work/hashcheck: 200000 random lengths/offsets equal). Why: on the
b125 sync route the vertex-cache lookups hash every source byte each frame: lit hash 1.16 ms/frame (24 us/batch),
static conversion 4.2 ms/frame for 137 mostly-hit calls. Shell 44f9037b waits for b126, then builds b127 and runs
b127-hash-sync; compare with b126-decoder-sync via b127-route-comparison.json / b127-convert-stats.json.
b127 also carries (all output-identical by construction): (2) hle_3ds_texture.c find_slot hint table 256 x u32 ->
4096 x u16 with a multiplicative hash. ~240 live rasters in 256 direct-mapped hints collided; each miss scans all
512 slots; at most one valid non-dirty slot exists per (raster, overlay), so a hint hit returns exactly what the
scan would. (3) profile-only "Citro3D static split" log line (static hash / hit screen / miss conversion buckets
4-6 of lp_ticks) to locate the rest of the 4.2 ms static conversion. Note: these extra tick reads add a little
profile-only overhead to b127 vs b126.
b128 candidate: new runtime-header lever "ca3" (ps2rc/pipeline/patch_rt_header.py; mk/build.sh adds it for TARGET=3ds
only when Y_CA3=1, default off): f_in5 as 6 branch-free ARM instructions (bic ip / cmp / andlo / cmp FMAX / andhi /
orrhi; single output + ip clobber so GCC CSEs it like the C form), vu0_clamp = f_in5. GCC's C form on ARMv6 loads
0x7F800000 + FMAX from the literal pool and branches. Exhaustive host model check: all 2^32 inputs equal f_in5. The
patched base header (no ca3) reproduces the build's header byte-for-byte. Static effect on gen/main_023.c: text
188162 -> 164706 (-12.5%), render_scene body 1897 -> 1525 instructions. ARM execution bench (3ds-work/hashcheck/
ca3bench.c, the exact asm extracted from the patched header) + build in fresh BDIR build-profile-ca3 + route
b128-ca3-sync queued in shell 7b0e337b after b127. Adopt only if captures are byte-identical and ms/present drops.
Added after b127 was built (so it lands in b128 with ca3): hle_3ds_texture.c psp_texel_rgba no longer divides
level->bytes / level->rows (and %) per texel - the ARM11 has no divide instruction, so every decoded texel paid two
__aeabi_uidiv calls. decode_to_texture checks/divides once and passes row_bytes; same TC_ERR_FORMAT for an invalid
level. texture_cache / _old / _auto host tests pass. Attribute via "Citro3D texture decode time" lines.
Also queued into b128 (source edits after b127's build, all exact): (a) hle_mmio.c timer_count: EE timer dividers
1/16/256 as shifts instead of a 64-bit __aeabi_uldivmod per timer read (9372 keeps the division). (b) spu2_lite.c
env_counter_advance: power-of-two steps (all of fast_env_cinc's) use ctz shifts / mask instead of three divisions;
exhaustive check 3ds-work/hashcheck/envadv.c (365,953,024 cases equal); mix_limit, adpcm and the full original/
candidate SPU2 state equivalence driver pass. Audio gains only show on hardware (Azahar runs audio state-only).
Also into b128: hle_sky.c / hle_postfx.c now_us on HLE_3DS uses the tick clock (w3d_plat_us / hle_3ds_platform_us)
instead of newlib clock_gettime (software 64-bit divisions; ~50 sky timer calls per frame). Stats only.
NOT yet done (would shift every profile measurement, do as its own labelled step): hle_prof.c pz_now uses
clock_gettime on the 3DS for every zone enter/leave - likely most of the profile build's "instrument ~3.7 ms/it".
RESULT b127 (lit/static cache hash via MUL, texture hint table 4096, static split log): b127-hash-sync vs
b126-decoder-sync: all 8 captures byte-identical, all 25 sampled workload tuples equal; fixed frames 1441-4440
65.476 -> 64.464 ms/present (-1.55%); full loop 67.0 -> 65.8 ms/it. Lit hash 1.16 -> 0.69 ms/frame. New static
split (per frame): hash 1.54 ms (139 calls), hit screen 0.23, miss conversion 0.24, rest 2.0 ms. RETAINED.
b128 (ca3 + texture decode division hoist + EE timer shifts + envelope shifts + sky/postfx tick clock) built 09:45 in
build-profile-ca3; ARM ca3 bench PASS (6,104,320 inputs identical, loop 761636 -> 655724 ticks). Route running.
b129 queued (shell after b128): static vertex-cache keys by block generation instead of hashing the bytes.
hle_w3d_int.h Ent.gen (new value from ent_gen on every convert() and at the start of an in-place rebake(), before any
write); draw_classified sets w3d_citro3d_content_version = e->gen (0 when vover, a re-baked scratch copy) only around
its w3d_be_mesh / w3d_be_range calls and clears it after. Adapter: versioned keys use vtype | 0x100, key.version =
gen, key.hash = PRIM offset in the sub-list; lc_same compares version, lc_slot mixes it. Not a field of W3dMeshView
on purpose: several constructions leave it uninitialised. 28 host tests pass; ARM compile prof 0/1 clean. Adopt only
with byte-identical captures vs b128 (re-bakes occur on this route: colour changes).
RESULT b128 vs b127: 8/8 captures byte-identical, 25/25 workload tuples equal; fixed frames 64.464 -> 63.316
ms/present (-1.78%), loop 65.8 -> 64.6 ms/it. RETAINED. ca3 is now the 3DS default in mk/build.sh (Y_CA3=0 restores
the C form). Release builds must be rebuilt fully (header change) - automatic via the header dependency.
RESULT b129 (versioned static cache keys) vs b128: 8/8 captures byte-identical (route includes re-bakes), 25/25
workload tuples equal; fixed frames 63.316 -> 61.680 ms/present (-2.58%), loop 64.6 -> 63.1 ms/it. Static hash
1.547 -> 0.204 ms/frame (the remainder: re-baked copies and non-building callers), static convert 4.02 -> 2.69.
RETAINED. Cumulative tonight vs b124 control 65.476: -5.8% in Azahar.
svcGetSystemTick costs 353 ticks per call in Azahar (3ds-work/svcbench-result.log; a simple loop iteration is 4).
b130 = b129 + w3d_citro3d_backend.c conversion timing sampled 1 in 8 (x8; ms in the "Citro3D convert" line are now
estimates, verts/calls exact; ~330 fewer SVCs per frame). Shell runs run-b130.ps1: host tests, b130 profile build,
b130-sync route, b130-gate.py (identical captures + workload, ms <= b129 + 0.05), then 4 release variants (ca3 now the
default), boots, README fill (ps2rc-sa-b130-README.txt), stage-b130.ps1 to G: with read-back hashes. b124/b122 kept.
Source is FROZEN until the release builds finish.
NEXT (b131, after b130's release builds copy the sources): version the lit cache too. Lit blocks are written only by
hle_w3d_lit.c lit_convert (fresh arena block each time): set e->gen = ++gen there, set w3d_citro3d_content_version
around the lit w3d_be_mesh (hle_w3d_lit.c ~1430, verts from the arena), and in adapter lit_range use key.version /
key.hash = PRIM offset when the hint is set and there is no verts_override. Lit hash is 0.69 ms/frame on b127/b128.
RESULT b130 (conversion timing 1-in-8) vs b129: gate PASS, 61.680 -> 61.180 ms/present, captures/workload identical.
Release: 4 b130 CIAs built 10:22, all shaders + restored source verified; boots + README + G: staging running in
shell bbce2200. b131 (lit cache versioned: lit_convert sets e->gen via w3d_ent_gen_next(); hle_w3d_lit.c sets
w3d_citro3d_content_version around its w3d_be_mesh; adapter lit_range uses key.version / PRIM-offset hash; the
extern moved to hle_w3d_int.h) - 28 host tests pass, ARM prof 0/1 compile clean; shell 2f7a1212 builds/routes it
after b130 staging, compare vs b130-sync.
STAGED b130 on G: 10:27: 4 CIAs + README + SHA256, all read-back hashes match, all four release boots reached the
world (98304 KiB, tune CHANGED), ps2rc.cfg unchanged. b124 / b122 and earlier remain as fallbacks. b130 is now the
build to test first on the console.
RESULT b131 (versioned lit cache) vs b130: 8/8 captures identical, 25/25 workload equal; 61.180 -> 60.540 ms/present
(-1.05%); lit hash 0.707 -> 0.075 ms/frame; hook lit/skinned 4.53 -> 3.74 ms. RETAINED. Cumulative vs b124: -7.5%.
Next: texture decode (~1.1 ms/frame on this route, also the source of first-sight hitches): per-texel morton
loop and per-texel row/format work in decode_to_texture.
RESULT b132 (decode_to_texture: Morton index from 8-entry tables with the tile row hoisted; compact flag / format
hoisted; table form == hle_3ds_texture_texel_index for all 4,161,600 texels of every pow2 8..1024 size) vs b131:
8/8 identical, 60.540 -> 60.252 ms/present; texture decode 130.0 -> 99.0 ms per 120 frames. RETAINED.
b133 (running, shell 9ec4b95f): CLUT textures decoded through a per-texture table of packed GPU texels (palette
expanded once); only when width <= bufw and every selectable entry lies inside plan.total_bytes, else the per-texel
path. Differential harness 3ds-work/hashcheck/texclut.c (includes hle_3ds_texture.c): 6000 random textures,
125.7M texels identical incl. compact formats and RGBA8. 28 host tests pass.
RESULT b133 (CLUT table decode) vs b132: 8/8 identical, 25/25 workload; 60.252 -> 60.028 ms/present; texture decode
99.0 -> 74.7 ms per 120 frames. RETAINED. Cumulative vs b124: -8.3%.
b134 release (= b133 source, HLE_BUILD 134) running in shell (run-b134.ps1): host tests, 4 variants, boots, staging
to G: with README ps2rc-sa-b134-README.txt. Source FROZEN until the release builds finish (~8 min).
FOUND: with ca3, GCC stopped inlining F5 (asm lines count as cost): 4368 out-of-line F5 call sites across obj/gen
(0 with the C form). ca3 lever now also makes F5 always_inline (gen/main_023.c: 37 -> 0 calls, text +1.1 KB). New lever
"aiq" (Y_AIQ=1, off by default): rmb_lq / rmb_sq always_inline (~3200 out-of-line call sites in both builds).
b135 = b133 + both, full gen rebuild in build-profile-ca3, queued after b134 staging (shell 8e68e9b5); compare vs
b133-clut-sync. Note b134 (staged) has ca3 WITHOUT the F5 fix.
STAGED b134 on G: 11:08 (4 CIAs + README + SHA256 read-back OK, 4 boots to world). b130/b124/b122 kept.
RESULT b135 (F5 always_inline + aiq) vs b133: captures identical, 60.028 -> 60.124 ms/present (+0.16%, worse).
REVERTED the F5 always_inline (ca3 lever back to the b134 form; header verified equal to the b134 release header);
aiq stays an off-by-default experiment. The out-of-line F5 calls are evidently not hot; code growth costs more.
b136 (running, shell 10831463): static versioned keys looked up BEFORE the PRIM walk (key.count 0 for versioned;
walk runs on a miss; a hit returns ERR_CAPACITY when e->written > output_capacity, as the walk's need check would;
versioned requires lit_cache_budget and cache_by_ref). 28 host tests pass. Compare vs b133-clut-sync (b135 rejected).
RESULT b136 (versioned static hit before the PRIM walk) vs b133: identical; 60.028 -> 59.428 ms/present (-1.0%); static convert 2.68 -> 2.26 ms. RETAINED. Cumulative vs b124 -9.2%.
b137 (running): the same early versioned lookup in lit_range (skin_ok/versioned computed before the walk; hit capacity check; walk on miss). 28 host tests pass; prof 0/1 and the safe (GPU_LIGHT=0) adapter compile clean. Compare vs b136-early-sync.
RESULT b137 (versioned lit hit before the walk) vs b136: identical; 59.428 -> 59.304 (-0.2%). RETAINED. Cumulative -9.4%. Release b138 = b137 source.
b139 (queued after b138 staging): static GPU-light struct no longer cleared (660 B) per call; only mode/skin/world/proj/post_mul/post_add written (all set_lit_uniforms reads for mode 1). host 28 + adapter-equiv.sh (both clip modes, 0 mismatches) pass.
STAGED b138 on G: 11:53 (4 CIAs + README + SHA256 read-back OK, 4 boots to world). Fallbacks b134/b130/b124/b122 kept.
RESULT b139 vs b137: identical; 59.304 -> 59.112 (-0.3%). RETAINED. Cumulative -9.7%.
b140 (queued): hle_w3d.c host checks at cpu_tri (accepted triangle), cpu_range (span) and draw_classified (every GE chunk-run vertex against its box, per frame) compiled out on HLE_3DS (were #ifndef HLE_PSP = host AND 3DS); log-only, 0 hits on the routes.
RESULT b140 (host-only diagnostics off on 3DS) vs b139: identical; 59.112 -> 58.448 (-1.1%). RETAINED. Cumulative -10.7%.
b141 (queued): hle_w3d.c arena_check (every block + entry per conversion) and hle_sched.c pending_work alarm-count check (64-entry scan at every safe point) host-only. 28 host tests pass.
RESULT b141 (arena_check + pending_work alarm scan host-only) vs b140: identical; 58.448 -> 56.444 (-3.4%). RETAINED. Cumulative -13.8%.
STAGED b142 (recovered evidence): 4 CIAs + README + SHA256; b142-staged-readback.txt and four completed
b142-boot-* routes retained. Release build verified all shaders and restored source. Do not repeat completed staging.
b143 resumed from the interrupted source edits: render GUEST_CALL times 1/16 of calls, world mesh hook times 1/8
on 3DS regardless of w3d_bb. Sources snapshotted in 3ds-work/b143-resume-snapshot. Profile build complete;
b143-sampled-sync route running under shell 1e51841e. Compare against b141-nodiag2-sync with route-gate.py.
b144 candidate (not in b143 binary): hle/core/hle_prof.c uses svcGetSystemTick / SYSCLOCK_ARM11 directly;
calibration multiplies before division for the non-integral ns/tick ratio. hle_prof.h documents tick units.
New profiler_clock synthetic regression checks native low-bit preservation, conversion, calibration and event
attribution across slots; host-tests.sh now passes 29 checks. ARM build and route still required.
RESULT b143 vs b141: route-gate.py PASS; 56.444 -> 56.204 ms/present (-0.425%); 8/8 identical raw captures,
25/25 sampled workload tuples equal; completed, configs restored. RETAINED. b143-gate.json stores exact windows.
b144 profile built and route b144-native-prof-sync running in shell 2c5ba5f0. Fresh independent Codex Sol medium
review found no confirmed new defect in native-tick clock/calibration/capture units. Review gaps: capture reader
not present in this checkout; full capture roundtrip not independently tested. No hardware claims.
b145 candidate (after b144 binary built): hle_3ds_gfx.c caches only CPU combined transform between adjacent byte-equal
world/projection inputs; reset before each world draw loop; all GPU uniform writes retained. Baseline saved in
3ds-work/b145-before/hle_3ds_gfx.c. Test author owns only an isolated proposal folder outside the repo; lead owns
source and integration. Native ARM checks running. Do not adopt until equivalence and matched b144 route pass.
b145 validation: all 3 native ARM11 model configurations compile (plus GPU-light and safe shader configurations).
Independent Terra test author extracted the exact old/new set_lit_uniforms and actual W3dGpuLight declaration;
75 differential cases passed ordered uniform/bool/bone payload bytes, transform changes, signed zero, mode/skin,
state-only changes and frame cache resets. Multiplication count falls only on equal transform repeats. Test files
in epic-local transform-cache-test, intentionally not published (private source extracts). GPU/emulator still pending.
route-gate.py additionally requires zero capacity drops, texture omissions, skipped meshes and adapter errors in
all sampled Citro3D frame lines of both runs. Near clipping is intentionally not a failure.
RESULT b144 vs b143: gate PASS; 56.204 -> 53.908 ms/present (-4.085%); 8/8 raw captures identical,
25/25 workload samples equal; zero sampled render errors; complete/configs restored. RETAINED. Calibration
clock read 3239 -> 1312 ns, empty zone 7567 -> 3552 ns. This is cheaper profiling, not the same gain in a
profiling-disabled release. b144-gate.json stores all windows. b145 transform route running in shell 404b136f.
Prepared b146 scripts (not started): gate + 29 host tests + all four release builds/shader verification + async
boots + README generated from accepted gate metrics and boots + SD read-back staging. Do not run until b145
result reviewed. All source stays frozen if b146 release build begins. Current latest card release remains b142.
RESULT b145 first route vs b144: gate PASS; 53.908 -> 53.848 ms/present (-0.111%); 8/8 captures and 25/25 workload
match, no sampled render errors, configs restored. Gain is too small to accept from one pair. NOT YET ADOPTED:
run-b145-repeat.ps1 runs the existing immutable b144/b145 binaries into NEW repeat run directories, then gates.
Keep source candidate as-is for now. Do not start b146 until the repeat is reviewed. If not repeatable, restore only
hle_3ds_gfx.c from 3ds-work/b145-before, preserving every other pre-existing change, then package b143/b144 without
cache. README script must describe whichever source actually ships. Do not overwrite first-route evidence.
Continuation controller shell e7673e4f owns continue-b146-b147.ps1. It waits for repeat shell parent PID3920 (start
identity checked), retains matrix cache only if BOTH pairs save >=0.05 ms/present and correctness gates pass;
otherwise restores only the saved b144 hle_3ds_gfx.c. It records source SHA256 + required gates in a decision JSON,
then runs b146 host/build/shader/boot/staging checks and the independent b147 1800-second async-disc soak. If card
staging fails after release validation, the soak still runs; stage read-back remains a separate requirement.
Source is FROZEN for this controller until the release build log says all shaders/restored source PASS. Do not
start another emulator on the shared isolated profile while the repeat/controller owns it. Controller and test
shells run on this agent and deliver output/exit notifications. Source decision, validation and staging records
are separate; do not infer staging from the validation JSON or README.
Independent Sol source review of b129/b131/b136/b137 found no confirmed production-path defect: generation bumps,
copy-override fallback, synchronous hint clearing, early keys and hit capacities are coherent. No extra build/test
was claimed from that review. Earlier whole-cache lifetime changes were outside its scope.
b144 repeat control completed: 53.908 original vs 53.912 repeat ms/present (+0.004 ms, +0.007%); 8/8 captures,
25/25 workload equal, zero sampled render errors and configs restored. b144-repeat-control.json records it.
Keep-awake helper shell 68156529 holds only ES_SYSTEM_REQUIRED while controller parent PID41508 with its start
identity remains alive; display is allowed to sleep. It releases the request at pipeline exit. No power-plan edit.
b146 source decision: Both matched pairs saved at least 0.05 ms/present (0.060 / 0.068); retained transform cache. Exact source hash and required gates: 3ds-work/b146-release-decision.json. Source frozen through release builds.
IMPORTANT runtime-source freeze extends THROUGH b147 soak binary packaging: queued b147 must use the same
runtime source as b146. run-b147-soak.ps1 now checks gfx SHA256 against the release-validation record before
building. Test-only additions can be integrated after b146 host/build snapshot; do not change runtime until
b147 build is done and its emulator route is live. Existing immutable binaries remain usable for comparisons.
b145 repeat passed: 53.912 -> 53.844 ms/present (0.068 saved, 0.126%); first pair saved0.060. Matrix cache RETAINED.
b146 decision JSON source SHA256 a996aa7afa4136f45e3fb1930bd20aeec33b545a713d6571ef9e41a29dda3480. 29 release
host checks passed; four release builds in progress. README decision JSON reader handles Windows PowerShell UTF8
BOM. No completed builds/stages were repeated.
Standalone profiler-capture-test (epic-local) passed real init/switch/sample correction/iteration/final writer
flows, unchanged hle_vtime sentinel and independent synthetic-prof.bin parse (268111856 Hz, 1200 iteration ticks,
200 tree ticks, 1 sampled call). Capture header/record units verified; external reader and hardware remain separate.
Next b148 PROPOSAL ONLY: 3ds-work/b148-proposed-hle_3ds_gfx.c skips redundant shader boolean state writes, based on
installed Citro3D BoolUnifSet always marking its block dirty. Baseline saved in b148-before. Actual source untouched.
Independent Terra author is writing effective GPU-state/dirty-consumption differential tests outside the repo.
Do not apply until those pass AND b147 binary is packaged. Profile b148 separately after the owned soak finishes.
STAGED b146: 4 CIAs + README + SHA256 on G:, all source/read-back hashes match; source shaders verified/restored;
4 release boots completed. b146-staged-readback.txt and b146-release-validation.json are separate proof. Prior
b142/b138/b134/b130/b124 fallbacks preserved; card cfg unchanged. Normal CIA SHA256 da5579ecc1248412fbabe44c406930f98c52ee78936bb6a0584ae0334c25856a.
b147 1800-second async soak binary built from exact b146 graphics hash and is LIVE in owned Azahar PID24240
(start15:35:08), so runtime source can now advance independently. Do not start another shared-profile emulator.
b148 applied AFTER b147 binary was loaded; source record stores hash and baseline. 55 effective-GPU-state
synthetic cases pass; ARM gfx proposal compiled all6 New/Old/auto x GPU-light off/on. Independent Sol review found
no confirmed defect and inspected installed SDK uniform/context ARM code: draw consumes dirty flag, preserves
CPU boolean shadow; no world-loop program binds. This is not hardware or FPS proof.
Added portable profiler_capture_3ds_main.c + independent optional parser to tests/cfg; host-tests.sh now passes30
including public init/switch/sample/capture flow with isolated temp output and no Python dependency. Release b146
host log remains29 (test added after its build snapshot), correctly reflected in its immutable README.
continue-b148.ps1 builds candidate now, waits for controller1 to exit, validates full1800-second baseline soak,
then compares b148 against immutable b145. Gain>=0.05ms required; if below0.2ms it repeats A/B. Reject/error restores
only the exact b148-before graphics file with hash guard. Do not edit actual gfx until this controller decides.
b148 actual profile binary now PACKAGED (controller32f814c1 parentPID10076); it waits for controller1 and the
owned b147 soak to finish before touching the shared emulator. Its 420-second cap is explicit. Build log and
source-record hashes retained. Actual gfx is experimental until b148-decision.json; do not modify gfx meanwhile.
b149 PROPOSAL ONLY: hle_w3d_lit.c checked gwk reads reuse its existing identical ram_ok(a,4) locally under HLE_3DS,
instead of crossing to w3d_gwk; all bounds checks and non-3DS behavior retained. Core/lit ram_ok bodies match.
Prototype ARM text33209->34313 (+1104 bytes), out-of-line checked-read call sites62->14 (cold dump references stay).
This is no performance claim: code growth may hurt cache. Actual lit source is unchanged; proposal/baseline are
in b149-proposed-hle_w3d_lit.c / b149-before. continue-b149.ps1 waits for b148 decision, refuses unresolved errors,
selects its accepted parent binary (b148 if retained, otherwise b145), applies only hash-matching lit source,
builds/routes/gates and repeats small gains. Reject/error restores only the exact lit baseline. Do not modify
actual lit source until that controller decides. Existing SD release b146 stays unchanged during experiments.
b149 continuation shell70ed9f07 parentPID25092 is live, waiting for b148 parent10076. The lit proposal remains
unapplied until b148 decides. It will use whichever graphics baseline was accepted, preserving independent
comparisons and rollback. Keep-awake requests follow each controller lifetime. Do not run an extra shared-profile
emulator or modify either candidate-owned source file during these controllers.
b147 SOAK COMPLETE/PASS after validator correction: full1800s reached, final sampled frame36480,316 render samples,
all sampled capacity/texture/mesh/adapter errors zero, texture failures zero, settings restored. Initial validator
mistook startup `hang watchdog: on` for a HANG due broad case-insensitive HANG-word regex. Saved initial rejection
record separately; corrected to actual `HANG:` fault format from gfx source, added watchdog-start requirement and
checked synthetic positive/negative fault markers. Do NOT repeat this completed soak, staging, or b148 build.
Initial b148 controller correctly restored source and terminated before any benchmark; b149 never applied. Their
terminal errors are test-orchestration false-positive fallout. Saved initial abort record. Reapplied exact b148
proposal after source hash check, recorded existing CXI SHA256 for ResumeBuilt. Resume b148 packaged binary;
then point b149's wait PID to the NEW b148 controller before restarting. Old controller PIDs are terminal.
RESUMED after false-positive fix: shell32f814c1 parent37708 uses -ResumeBuilt with recorded existing CXI hash;
no b148 rebuild and no b147/SD-stage repeat. Shell70ed9f07 parent45832 waits for NEW parent37708 before b149.
Keep-awake helpers99e2757e/889b5693 updated to new PIDs. Old PID10076/25092 observations are historical/terminal.
b150 release controller shell 08a685ec (parent PID 48276) waits for b149 (PID 45832). Release only if b148/b149 retained; host tests, 4 release builds + shader verify, 4 async boots, README from gates, SD stage with read-back. No-op if neither retained.
b151 PROPOSAL (not applied): hle_w3d.c runtime option w3d_gband (3DS default 0, other targets 1). With 0 and gnear=1,
partly visible boxes skip the PSP GE guard-band test and go to the GPU (hardware clip) instead of the CPU clipper
(b145 log: CPU clipping 13.1 s of 82.8 s hook time, ~1.9 ms per 3D frame). Backend still falls back to the CPU
converter for fogged near-plane / non-finite batches. ARM compile passes. continue-b151.ps1 waits for b150 (PID 48276),
hash-guards and applies, builds b151-profile, proves w3d_gband=1 reproduces the parent run exactly, then compares
gband0 vs gband1 on the same binary with route-gate-visual.py (near-identical captures, >=0.2 ms gain, twice).
Reject/error restores exact baseline. b149/b151 proposal files normalised to LF (originals are LF).
b151 controller shell 2e4954af (parent PID 35784) waits for b150 PID 48276. Do not edit hle_w3d.c while it owns it.
b148 result: RETAINED: Shader-flag pair savings 0.072 / 0.056 ms/present; both must save at least0.05. Details: b148-decision.json and route gate JSON. Latest SD release remains b146.
b149 result: REJECTED/RESTORED: Checked-read pair saved -0.008 ms/present. Details: b149-decision.json and route gates. Latest staged release remains b146.
b150 STAGED on G: (b148 retained=True, b149 retained=False); see b150-staged-readback.txt / b150-release-validation.json. b146 kept as fallback.
b151 result (w3d_gband, 3DS GPU clipping instead of PSP guard-band CPU clipper): REJECTED/RESTORED: GPU-clip pair 1 gain -4.26 ms/present. Gates: b151-plumbing-gate.json, b151-gate.json, b151-repeat-gate.json.
b151 REJECTED/RESTORED: w3d_gband=0 (all partly visible boxes to GPU) was 4.26 ms/present SLOWER. Plumbing gate (gband=1) reproduced b148 exactly. Cause: near-plane-crossing chunks went to GPU static path; ~19 fogged batches/frame fell back to full-range CPU reconversion (static convert 2.0->5.7 ms, state+draw 2.69->6.86 ms per 3D frame).
b152: same option, but only boxes wholly in front of the near plane skip the X/Y guard band; near-crossing keeps CPU clipper. continue-b152.ps1, same gates (exact plumbing vs b148-flags-sync, visual gate >=0.2 ms twice).
b150 STAGED on G: = b146 + b148 shader-flag skip (53.776 ms/present); b149 rejected (-0.008).
b152 result (w3d_gband near-safe: X/Y guard band skipped for boxes in front of the near plane): RETAINED: GPU-clip gains 0.404 / 0.404 ms/present; both must be >=0.2 with near-identical captures. Gates: b152-plumbing-gate.json, b152-gate.json, b152-repeat-gate.json.
b152 RETAINED: near-safe GPU X/Y clipping (w3d_gband default 0 on 3DS) saved 0.404 / 0.404 ms/present vs w3d_gband=1 on same binary; captures pixel-identical; plumbing exact vs b148. Route now ~53.372 ms/present. b153 release controller 9e27297c restarted (PID 44168) after fixing a PowerShell stderr redirect error before any build.
b153 STAGED on G: (b150 + b152 near-safe GPU X/Y clipping); see b153-staged-readback.txt. b150 kept as fallback.
b153 STAGED on G: (b150 + b152). Route 53.388 ms/present (18.5% below b124). Release boots 4/4, 30 host checks.
b154 = 30-minute async-disc soak of exact b153 source, shell b1e3462a (PID 36592), started ~17:48. Do not start another emulator run until it exits.
Ideas evaluated, not pursued: w3d_chunk < 24 (clamped to 24 in code; MAXCHUNK limit), near-crossing chunks to GPU (fog fallback reconverts on CPU; b151 showed loss).
b155 controller 87204115 (PID 48080) waits for b154 soak PID 36592, requires soak pass, then tests w3d_gtri (CPU clipper clips triangles only at near plane on 3DS; GPU clips X/Y). Plumbing: w3d_gtri=1 must reproduce b152-gband0 exactly; gate >=0.1 ms twice, near-identical captures. Do not edit hle_w3d.c meanwhile.
b154 30-minute async soak of exact b153 source: PASS.
b155 result (w3d_gtri: CPU clipper clips triangles only at the near plane, GPU clips X/Y): REJECTED/RESTORED: GPU-clip pair 1 gain 0.1 ms/present. Gates: b155-plumbing-gate.json, b155-gate.json, b155-repeat-gate.json.
b155 REJECTED/RESTORED: w3d_gtri=0 saved 0.10 ms/present but frame captures differed (up to 11% of pixels by 1 level, 14 px >32); not worth loosening the visual gate. b153 remains best (53.388). b154 soak of b153 source PASSED (1800 s, 317 samples, zero errors).
b156 cfg-only experiment shell 09c9a2f4 (PID 36912): w3d_vframe=1 vs default on b152-profile binary (= b153 source), strict gates, two pairs.
b156 (cfg-only, no source change): w3d_vframe=1 pair 1: 0.008 ms/present (strict gate accepted=True); adopt as 3DS default = False.
STATE 2026-11-19 18:55: latest SD release b153 (route 53.388 ms/present, b124 65.476). Source = b153 (gfx b148 + w3d b152). No controller running; emulator free.
b156 (cfg-only w3d_vframe=1): +0.008 ms, captures identical; NOT adopted (no meaningful gain). Control reproduced 53.388 exactly.
Remaining per-frame costs (b152-gband0 profile): world/effects 2ef270 ~10.3 self (contains the 3D hook ~11.6/3D frame:
lit/skinned 3.7, state+draw cmds 2.8, CPU near-plane clipper 1.56, classification 1.0, texture bind 1.0), flip/present ~7.8
(submit 9.0 of which world draw calls 6.5 for ~260 batches), sync disc 5.1 (route only), entity_render 4.5, list build 3.0.
Already tried/no-go: float-uniform caching (earlier, no gain), checked-read inline (b149), full GPU clip (b151, -4.26),
near-only triangle clip (b155, pixels differ for 0.10), w3d_chunk<24 (clamped), vframe (b156).
Next candidates: (1) reduce per-batch Citro3D submit cost by merging adjacent batches with identical state/texture/uniforms
(GPU static batches with same world matrix); (2) profile hle_w3d_lit.c lit_draw per-group overhead (64% of lit time "draw").
Gate tools: route-gate.py (strict), route-gate-visual.py (near-identical + min gain), plumbing check via cfg option on same binary.
b157 (user-requested batch merging): continue-b157.ps1 owns hle_w3d.c + hle_3ds_gfx.c; plumbing w3d_merge=0 vs b156-control strict; candidate strict gate >=0.05 twice.
b157 result (w3d_merge: one draw call for adjacent identical world batches): REJECTED/RESTORED: batch merge pair 1: 0.000 ms/present (strict gate True)
b158 diagnostic (no source change kept): with contiguity ignored, only 2-5 adjacent world batches/frame are fully identical (same as already merged by b157); 40-82/frame share texture+state but differ in uniforms (world matrix/material). Cache packing therefore cannot enable merging; NOT built. Merging those would need CPU pre-transform (the opposite of GPU static). b153 remains release.

b159 continuation under Sol: proposed adapter sampling applied with source hash guard; 4 ARM compile configurations and exact-macro sampling test pass. Controller continue-b159.ps1 builds b159 then fresh b152-profile control / b159 candidate under strict gate plus true no-slowdown. Controller shell a97c505f owns adapter until b159-decision.json; shared Azahar profile reserved. Summary b159-lit-profile.json follows automatically. Release b153 untouched. Candidate baseline/proposal in b159-before and b159-proposed-w3d_citro3d_adapter.c. No runtime edits while controller owns the source.
b159 control PASS: fresh b152-profile route reproduces b156-control exactly (53.388 ms/present, 8 captures, 25 workload samples, zero sampled render errors). Candidate route running. Non-profile adapter ARM objects byte-identical before/after for all6 model/lighting configurations (b159-release-equivalence.log). Timer synthetic PASS (b159-timer-test.c).
b159 result: RETAINED: split-timer sampling, profile only; 53.388 -> 52.64 ms/present; strict gate True; no-slowdown True. Release b153 unchanged; no hardware performance claim.
b160 PROPOSAL ONLY: skin_box_front derives conservative transformed-coordinate extrema, accepts only finite bounds passing original weight margin, otherwise runs exact original 8-corner test. Original screen_sum accumulation/order retained. Baseline/proposal in b160-before and b160-proposed-w3d_citro3d_adapter.c. Production adapter remains retained b159. Four ARM configurations PASS. Independent Terra test author b435f7f4 owns only 3ds-work/b160-tests; await its synthetic results, then fresh Sol source review before applying/building/routing. Lead owns source and gate controller. Strict exact captures/workload/errors and >=0.05 ms gain in two pairs required. No SD/release change.
b160 independent synthetic PASS: 1,200,099 cases, zero screen_behind/bitwise screen_sum differences; 947,576 helper-true per-bone checks zero unsafe. Test owner completed and archived. Fresh Sol reviewer 10db38e7 owns read-only analysis; proposal hash85621e1d0b4162d52d23c01f07f62e589f84c050c0756146098dc69484dccccd. Production remains b159. Round-to-nearest host synthetic evidence is not ARM/hardware proof.
b160 fresh Sol medium independent source review PASS (10db38e7): no confirmed defects; original-order monotone extrema proof, nonfinite/overflow fallback and sum/NaN early-return preservation checked; ARM strict FP flags + FPSCR nearest/FZ/DN verified. Host tests do not execute ARM FP. Sticky FP exception flags may differ, but no consumer/traps found. Prechecks hash record b160-prechecks.json. Starting continue-b160.ps1: exact gates + >=0.05 ms gain twice, hash-guarded rollback; no SD staging.
b160 controller shell30483a34 parentPID31340 owns experimental adapter; build packaged and b160-skin-bound route running. Shared isolated Azahar profile reserved until controller decision. Do not edit adapter meanwhile. Prechecks pass hash record; comparison parent b159-sampled, repeat uses immutable b159-profile/b160-profile binaries. Automatic restore retains b159 on failure. Scoped awake helper follows controller lifetime.
b160 result: REJECTED/RESTORED: skin bound pair1 saved 0.044 ms/present; exact gate True. Latest staged release remains b153; no console performance claim.
b161 PROPOSAL (cfg-only, no source): 3DS defaults w3d_opt_guest=1 (hle_w3d.c:128), so every hook-handled atomic ALSO runs the translated guest node body; the header (hle_w3d.c:12-14) says its only output is a VU1 DMA packet the HLE drops and its side effects are read only by the PS2 back-end. Profile measured mesh_node 65.63 calls/iteration at 88.81 us = 5.82 ms/iteration. mesh_guest=0 (the PSP default) should remove it. Testing as a cfg A/B on the immutable b159-profile binary: control mesh_guest=1 vs candidate 0, strict gate, adopt needs >=1.0 ms. No source edit, so nothing to restore. Controller: 3ds-work/continue-b161.ps1.
b161 result (REJECTED: mesh_guest=0 pair1 saved -3.116 ms/present; exact gate False; adopt needs gate + >=1.0). cfg-only mesh_guest A/B on b159-profile; no source change; b153 remains staged release.
b161 DETAIL (negative, do not repeat): mesh_guest=0 (skip the translated node for handled atomics) is 3.116 ms/present SLOWER (55.76 vs 52.64 control) and the scene changes: GE groups 461k->563k, lit triangles 37.3M->45.0M, driver-lit atomics 651->4404, CPU-path groups 609->2463. So on 3DS the guest node body is load-bearing for game state (which atomics/pipelines are drawn), not merely a dropped VU1 packet: the hle_w3d.c:12-14 note is true for the PS2 back-end only. mesh_guest stays 1. b161-control reproduced 52.64 ms/present exactly, so the emulator route is deterministic and comparable across sessions.
b163 result (REJECTED: chunk_group=16 saved 0.22 ms/present, gate False; needs gate + >=0.3). cfg-only w3d_chunk_group 16 vs b161-control; no source change.
b162 DETAIL (negative, do not repeat): w3d_chunk=48 (from the 24 default) is 0.132 ms/present SLOWER (52.776 vs 52.644) and the captures/workload differ; CPU-path triangles 530->834 per 3D frame, hook 10.54->10.81. Chunk size does NOT set the draw count: runs of GE chunks already merge into one range draw (hle_w3d.c:1683-1685), and the observed ~315 batches per present are ~1 draw per mesh (193 meshes/3D frame x 0.88 3D frames per present). Bigger chunks only coarsen culling and push more triangles into the CPU clipper. chunk=96 was not run (same trend, larger effect). Chunking is closed as a lever.
b163 DETAIL (rejected trade-off): w3d_chunk_group=16 saves 0.22 ms/present (52.424 vs 52.644) with pixel-identical captures, but every sampled window draws 5-9% MORE triangles (e.g. 19121->20926 at frame 1560) at the same batch count: a bigger group box answers inside/outside for the whole group, so individually-culled chunks get drawn. Under the project rule (workload must match; a workload change needs the visual gate and a real gain) 0.22 ms does not justify it. Recorded, not adopted. group=1 (per-chunk culling, least geometry) would cost more classification than it saves.
b164 controller error: Route failed: b164-control-r; source restored, see decision record.
b164 result: RETAINED: vu0_matvec HLE saved 0.512 / 0.508 ms/present; exact gates True / True. VU0 macro-mode matrix x vector HLE (hooks.def + hle_game.c); differential test 2M cases identical (context+RAM); rebuilt binary reproduced the same 3dsx hash after the aborted repeat.
b165 result: REJECTED/RESTORED: vu0_normalize HLE pair1 saved 0.016 ms/present; exact gate True. VU0 normalize HLE on top of retained b164; differential test 3M cases identical (context+RAM).
b164 RELEASE BUILT: four legacy96 CIAs, shaders verified, four async boots reached the world. Staging pending the SD card; see b164-release-validation.json.
b166 PROBE (measurement only): sampled zones added for the six highest-call-site leaf helpers (3fccc0, 264190, 19cc40, 248fc0, 2a55c0, 550a48) in zones.def to see which are hot at runtime; source behaviour unchanged, zones restored after the run. Note: the probe build overwrote the b165 profile binary file; the b165 decision and its gate JSON are the evidence of record for that rejected experiment.
b166 PROBE RESULT (measurement only, zones restored): sampled zones on the six highest-call-site leaf helpers, 1-in-16, on the retained b164 source. Per main-loop iteration: fn_00264190 (indexed table read) 492 calls x 0.25 us = 0.12 ms; fn_0019cc40 76 calls = 0.01; fn_00248fc0 40 = 0.00; fn_002a55c0 38 x 0.24 us = 0.01; fn_00550a48 38 x 0.38 us = 0.01; fn_003fccc0 0.4 = 0.00. So static call sites (up to 1707) do not imply runtime heat, and no remaining leaf helper is worth an HLE: the biggest is 0.12 ms. What is left in the guest time is the large per-mesh/per-object functions (hot_4ceff0 3.28 ms, hot_2713b0 1.19 ms) and the VU0 micro-program HLE (1.32 ms), all of which need semantic work rather than a mechanical fast path. The b166 probe binary overwrote the b165 profile binary file; the b165 decision and gates remain its evidence.
b164 30-minute async soak of the retained source: FAIL - inspect b164-soak-validation.json.
b167 result: REJECTED/RESTORED: VU0 program -O3 pair1 saved -0.008 ms/present; exact gate True. -O3 for the generated VU0 micro-program unit (FP flags unchanged, so bit-exact by construction); zones.def matvec zone gained PZF_GUEST.
b164 30-minute async soak of the retained source (MAX_SECONDS=1800 build): PASS. The earlier attempt used the 420 s-capped profile build and ended at its cap with zero render or texture errors.
b168 PROBE RESULT (measurement only, zones restored): sampled zones on hot_4ceff0 and its callees, 1-in-16, retained b164 source. Per main-loop iteration: hot_4ceff0 190.94 calls x 20.31 us = 3.87 ms; fn_00369740 252.05 calls x 6.15 us = 1.55 ms; fn_0034eaf8 466.59 calls x 2.30 us = 1.07 ms; fn_0038e780 0.06, fn_0038e7d8 0.13, fn_0038e850 0.14, fn_0034fbf8 0.10. So hot_4ceff0 is not a leaf: its cost is a call tree of real work (packet building plus the rc_dispatch'd DMA kick inside fn_00369740, and the 268-line fn_0034eaf8 with its own two callees). An HLE of the body would remove register shuffling worth at most a fraction of one node, not the work; the item is dropped as an optimisation target. Remaining guest time is the game's own per-mesh render pipeline, i.e. inherent work, not translation overhead.
b164 NOTE (not a regression, do not repeat): running the shipped b164 CIAs with Azahar is_new_3ds=false does not reach logging and times out. Those CIAs are built with the N3DS-exclusive icon and release-n3ds-96-legacy.rsf on purpose (the 96 MiB legacy launch path), so an Old-model console is not a valid target for them. The Old/compact lane is exercised by the 3DSX or the old-mode RSF builds (b114-era safe-old64 style), not by these release CIAs. Evidence dir emu-logs/b164-old-check is an invalid-target run and proves nothing about the build.
b169 controller error: the refactored synchronous path does not reproduce b164 (gain -0.848); source restored.
b169 controller error: the refactored synchronous path does not reproduce b164 (gain -0.844); source restored.
b169 METHOD NOTE (corrects the two controller-error lines above): hle_x_opt reads cfg keys named x_<name> only (hle_fast.c x_load strips the prefix). The first routes passed texasync=/texworker=/texcore= and were silently ignored, so every run silently used the default (worker on core 2, async on) and the three looked alike; the controller then rejected the run as if the synchronous refactor had regressed. Control and async are separated properly in b169d.
b169 result: REJECTED/RESTORED: texture decode on a worker thread is 0.82 ms/present slower than the same source decoding inline. Route window 1441-4440, same binary: refactor only, no thread (x_texworker=0) 52.12 ms - accepted vs b164 52.13 (pixel-identical, identical sampled workload), so splitting the conversion out of decode_to_texture is free; async on core 2 (x_texasync=1;x_texcore=2) 52.94 ms - rejected. The worker really did take the work (main-thread decode 0.602 -> 0.242 ms/frame), but the drain waits for it at present, so the time comes back, and the shifted frame timing moves the game's streaming into a different state (decoded 844 vs 2525, no_slot 449,525, invalidations 32,004 vs 2,100), which also fails the workload rule. Core 1 (30% via APT_SetAppCpuTimeLimit) was implemented but never measured: the b169c attempts passed an unprefixed texcore key, which hle_x_opt ignores, so all three of those runs used core 2; a core-1 route would only be slower than core 2, which already loses. Implementation for the record: conversion split into hle_3ds_texture_convert (RasterInfo job copied, source bytes memcpy'd at submit so the worker never reads guest RAM), worker thread in hle_3ds_texwork.c on core 2 or core 1, one job in flight, pending slots not evictable, drain after hle_3ds_texture_gpu_synced() in present; host suite 30/30 PASS including the three texture-cache texel tests; worker source buffer on the linear heap (1 MiB from the normal heap shrank the game's streaming arena 9,460 -> 10,492 KiB and thrashed). Source restored to 7fcdc08.
b170 result: REJECTED/RESTORED: sequential disc read-ahead (cfg io_readahead KiB, linear staging window; a read that continues the file's last read fetches the window once and the following reads come from RAM) is 0.136 ms/present slower - 52.26 vs 52.13 with identical captures AND identical sampled workload. The control build with io_readahead=0 reproduces b164 exactly (52.13, +0.004). The io counters say why: the route's 8446 game-thread reads are random-offset ~24 KiB reads, not a sequential walk - only 301 of them (3.5%) qualified for the window - so io stayed at 42.2 s and the 32 KiB block cache lost hits (1142 -> 661) as the window stole them. Per-call cost is the whole story: ~5.0 ms per FSFILE_Read and ~16.8 ms per open (225 opens = 3.8 s) for 196 MiB in 42 s = 4.7 MB/s, i.e. Azahar's emulated FS IPC latency, not SD bandwidth; the port cannot change how many calls the game makes. Exploded-disc mode reads files on the game thread (the x_disc_async reader thread makes none: no stream-reader io lines on the route), so this is the real file path, on hardware too (b105 measured ~9.8 ms/iteration). Closed as a lever.
b171 NOTE (shipped configuration on the route - attempted, not a measurement): routing the release (non-profiler) build to see what the artifact does. `build-release-gpulight/ps2rc-sa.elf` (the ELF the shipped b164 CIAs came from) made into an emulator CXI runs the route but never stops, because that build has no MAX_SECONDS=420, and its presents-per-main-loop cadence differs, so at frame 1560 it is a different scene (10067 vs 19121 triangles): its 40 ms/frame line is not a shipped-fps number and it timed out at the harness deadline. A release-flagged rebuild with MAX_SECONDS=420 (separate dir, shipped artifacts untouched) failed at the generated-object compile step with no compiler diagnostics, so it was dropped rather than chased. What is established: the profile build's own instrument cost in the gate metric is ~1.75 ms (compare-routes instrument_ms), so the shipped artifact is about 52.1 - 1.75 = 50.4 ms/present on the route, i.e. ~20 presents/s; the 18-19 figure in the README counts the profiler.
b171 NOTE (draw path and memcpy - looked, nothing to change): the world draw loop already dedupes every C3D state per batch, rebinds the buffer only when the range's buffer changes, and binds textures only when they change; `w3d_be_texture` is a state store plus one `hle_3ds_texture_prepare` (hash hint hit); the 2.09 ms "state + draw" per 3D frame and the 1.03 ms "texture" are per-batch uniform/command emission plus the texture decode already measured (0.62 ms), and the sampled zone figures include the sampler's own `svcGetSystemTick` pair (~2.6 us in Azahar). The `hle.memcpy` 0.66 ms / 511 calls is dominated by the same clock pair - the release build has neither scope. No change was made.
b172 result (SUPERSEDED for its preset numbers - see the b176 CORRECTION below, which re-measured with full key sets because the route cfg had drifted): the 30/60 fps target was assessed end to end on the route and the presets that reach the game's own PAL limit are documented (docs/3DS_PRESETS.md, and a copy-paste block at the top of games/SLES-52541_v2.01/cfg/player_en.cfg). Measured on the b164 profile build, window 1441-4440, New 3DS mode: shipped defaults (draw_distance 40, detail 70, shadows on) 52.13 ms = 19.2 presents/s; draw_distance=30 detail=55 shadows=0 -> 40.05 ms = 25.0 (the game's PAL limit, 2 VBlanks at 50 Hz, so full speed); draw_distance=20 detail=40 peds=15 traffic=15 shadows=0 -> 45.64 = 21.9 (slower than the milder preset: the shorter view makes the game stream heavier models); minimum geometry (draw 15, detail 30, peds/traffic 0, drive_distance 30, textures low, shadows 0) -> 40.01 = 25.0; that last one with fps_cap=60 -> 39.31 = 25.4, i.e. the CPU floor with the frame cap removed. Old-model lane measured for the first time, with a build made for it (MODEL=old3ds + emu-old64-uncompressed.rsf + icon.smdh so Azahar accepts it; log confirms old_profile=1, 44 MiB heap, 8 MiB linear, 2 MiB textures): moderate preset 64.79 = 15.4, minimum preset (draw 12, detail 30, peds/traffic 0, shadows 0) 46.20 = 21.6. Verdict: 30 fps needs 33.3 ms, 60 fps 16.7 ms; the floor is 39.3 ms and it is the game's own per-iteration code (script 7.8, traversal 7.5, scene 4.9, entities 3.4, streaming 4.5, audio 1.9), so neither target is reachable by settings - only by decimating the simulation or replacing the renderer. far_ai/far_freeze/far_collision throttles measured harmful (52.95 ms and 60% more vertices). No source change; docs and the player cfg template only.
b173 note: the Old-compact lane was re-measured with a balanced preset (draw_distance=18 detail=45 peds=10 traffic=10 shadows=0): 51.34 ms = 19.5 presents/s, between the moderate 64.79 (15.4) and the minimum 46.20 (21.6). All Old runs held textures with zero failures and zero omissions. The recommended Old preset is now the balanced one (the minimum empties the city); docs/3DS_PRESETS.md carries the table, one top-screen capture of the quality preset, and the recommendation.
b173 repeat: the recommended New-3DS preset measured twice on the route, 40.048 and 40.032 ms/present (25.0 presents/s both), so the published number reproduces to 0.02 ms. The presets page now also maps the quality/performance idea onto what exists: quality = shipped defaults at 19.2/s, performance = the preset at the 25/s PAL limit, Old = 19.5 balanced / 21.6 floor.
b174 note (docs only): the status document's headline performance section still carried the b1xx figure (~336 ms, ~3 fps) and was replaced with the current numbers (52.1 ms defaults, 40.0 ms = the 25/s PAL limit with the recommended preset, 39.3 ms CPU floor, Old profile 51.3/46.2 ms), with pointers to 3DS_PRESETS.md and 3DS_PERFORMANCE.md. 3DS_OLD_MODEL.md gained the first compact-profile measurements (15.4 / 19.5 / 21.6 presents/s, zero texture failures or omissions) and the caveat that Azahar does not prove Old-hardware speed. The four shipped b164 CIA hashes were re-verified against b164-release-validation.json: all OK.
b176 CORRECTION (method, and a real error in the first table): the route harness patches an existing ps2rc.cfg and restores it only on a clean exit. A run I killed mid-flight left `draw_distance=15 detail=30 peds=0 traffic=0 drive_distance=30 textures=low shadows=0` behind, and every later run inherited whatever keys it did not override - so the published "quality preset" number (draw_distance=30 detail=55 shadows=0 -> 40.05 ms) was in reality the full performance set. Re-measured with every key given explicitly, and the two end points repeated in separate sessions (defaults 52.112 / 52.11 ms; performance set 40.032 / 40.05 ms - reproducible to 0.03 ms):
    defaults (draw 40, detail 70, drive 75, textures full, shadows 1, peds 25, traffic 25)     52.11 ms = 19.2/s
    view + LOD shorter, shadows off, population unchanged                                      54.37 ms = 18.4/s (2.3 ms WORSE)
    population emptied only (peds 0, traffic 0)                                                46.38 ms = 21.6/s
    drive_distance=30 + textures=low only                                                     52.13 ms = 19.2/s (neutral)
    performance set (all of the above together)                                               40.03 ms = 25.0/s (the PAL limit)
So: the population is the one large lever, shortening the view or the LOD (or dropping shadows) costs time on its own because the game streams heavier models for a shorter view, and the mapping is not monotonic - a preset cannot be built by adding up its parts. docs/3DS_PRESETS.md was rewritten with the fully specified table (three presets: quality 19.2, balanced 21.6, performance 25.0), and the player cfg block, README, 3DS_STATUS, 3DS_PERFORMANCE, 3DS_SETUP and 3DS_OLD_MODEL were all corrected to match.
b175 note: the shipped release build (the b164 gpulight ELF the CIAs came from, made into an emulator CXI) was booted with the preset settings and rendered the city for 4080+ frames with zero texture failures and no adapter errors, so the presets are valid in the shipped configuration and not only in the profile build. The run was ended by its deadline because a release build has no MAX_SECONDS cap; it is a smoke test, not a measurement.
b177 result: the preset was refined by adding one cut back at a time to the 40.03 ms performance set (every key given explicitly, so nothing was inherited): textures=full is FREE - 40.032 ms, identical to textures=low; shadows=1 costs 1.32 ms (41.32 ms = 24.2 presents/s) with full textures kept; peds=10 traffic=10 costs 2.18 ms (42.21 ms = 23.7 presents/s, measured with shadows off and low textures). So the recommended preset is draw_distance=30 detail=55 drive_distance=30 textures=full shadows=1 peds=0 traffic=0 at 41.32 ms / 24.2 presents/s - only 0.8 presents/s below the maximum and it keeps full textures and car/ped shadows - and the maximum is the same block with shadows=0 at 40.03 ms / 25.0 presents/s (the game's PAL limit). docs/3DS_PRESETS.md was rewritten around this matrix (quality 19.2, population-only 21.6, recommended 24.2, performance 25.0, with-traffic 23.7, Old 19.5 / 21.6), and the player cfg block, README, 3DS_STATUS, 3DS_PERFORMANCE and 3DS_SETUP were updated to match. The page also records that the runs reproduce (defaults 52.112/52.11, performance 40.032/40.03) and warns that presets cannot be composed by adding rows up.
b178 result: the preset matrix is complete. Adding traffic back to the recommended set costs about 1.7 ms either way: draw_distance=30 detail=55 drive_distance=30 textures=full shadows=1 peds=10 traffic=10 measures 42.98 ms (23.3 presents/s), and the same with shadows=0 measures 42.22 ms (23.7 presents/s, identical to the earlier 42.208 with low textures, which re-confirms that textures=low is free). Final ladder, every row measured with all keys given: quality/defaults 52.11 (19.2) | population emptied only 46.38 (21.6) | recommended 41.32 (24.2, full textures and shadows) | performance 40.03 (25.0, the game's PAL limit) | busy 42.98 (23.3) | busy without shadows 42.22 (23.7) | Old balanced 51.34 (19.5) | Old minimum 46.20 (21.6). docs/3DS_PRESETS.md and the player cfg carry the ladder; a note now says the route is a worst-case fast city drive and the numbers are a floor rather than an average over the game.
b178 SOAK PASS (stability of the recommended preset): a 30-minute run of the MAX_SECONDS=1800 soak build with the recommended preset (draw_distance=30 detail=55 drive_distance=30 textures=full shadows=1 peds=0 traffic=0) and the async disc reader completed the full 1800 s of game time: validate-soak.py accepted on all eight checks (completed, settings restored, full duration, no failure marker, watchdog started, render samples present, zero sampled render errors, zero texture failures), 388 sampled frames, last sampled present 45120. Sustained rate over the session: 45120 presents / 1805 s = 25.0 presents/s (the route window itself measures 24.2 at this preset; the rest of the game is lighter). Textures at the end: 244/512 slots, 1915/9216 KiB, 8161 decodes, 0 failures, linear_free 8923 KiB. So the preset is not only faster but has been stable for 30 minutes; the earlier b164 soak validated the default settings, this one validates the recommended preset.
b179 note (closes the shipped-artifact route question): the deterministic route cannot be measured on a release build, and the reason is structural rather than timing. 3ds-port/scripts/build-3ds.sh compiles the scripted pad only for MODE=profile (-DHLE_DEV_PAD_SCRIPTED=1; the release branch sets 0), and the route's inputs come from that pad. A release-flagged build made with MAX_SECONDS=420 and the recommended preset therefore drove nothing: it ran 22000 presents over 8282 main-loop iterations, and its frames 1441-4440 are a different scene from the profile build's (0 of 25 sampled windows match; 55.56 vs 41.32 ms). So the route is a profile-build instrument, every published number comes from it, and the shipped artifact's performance can only be inferred from the profiler's own cost - ~1.75 ms at the shipped defaults, and ~0 at the recommended preset (that release build's own timing line read 38.8 between presents + 2.2 submit + 0.3 FrameEnd = 41.3 ms, the same total the profile build measures). The earlier notes that proposed routing the release build are superseded by this one.
b181 result: the two published numbers that only had one run were repeated in separate sessions and reproduce: busy preset 42.976 then 42.952 ms (23.3 presents/s both), Old-profile balanced 51.34 then 51.352 ms (19.5 both). Together with the earlier repeats (defaults 52.112/52.11, performance 40.032/40.05, recommended 41.32 twice) every main row of the published ladder is now confirmed by two independent runs; the secondary rows (population-only, view-only, drive+textures-only, Old minimum, Old moderate) remain single runs and the presets page says so.
b182 note (feature-completeness audit, docs only): a sweep of the port's own 3DS sources (hle/3ds/** and games/**/3ds/**, 144 files) for TODO / FIXME / XXX / HACK / "not implemented" / "stub" markers finds none - the 3DS lane carries no unimplemented placeholders. The 52 markers in the tree are all in PSP-platform modules (hle_mem_psp.c memory stick, hle_me.c Media Engine, PSP audio) that the 3DS build does not compile. So the remaining work is verification on hardware plus the two decisions recorded under Next actions, not missing features.
b183 note (guidance, docs only, no behaviour change): with the full matrix measured, the best overall compromise for a default is Busy without shadows - draw_distance=30 detail=55 drive_distance=30 textures=full shadows=0 peds=10 traffic=10 - at 42.22 ms / 23.7 presents/s: it keeps traffic and pedestrians at 40 % and full textures, and costs only 0.5 presents/s against the empty-street recommended set (24.2) and 0.7 against the maximum (25.0). The presets page now says so next to the blocks. The shipped default is still the quality set; changing it remains the owner's call.
b185 note (docs only): the out-of-the-box default cannot be changed for the 3DS from this repository. pack.toml [cfg] points its player template at cfg/player_en.cfg, which is shared by the PSP and 3DS packs and whose own comments say its values are tuned for the PSP; a key present in the player file also wins over the developer file, so dev.cfg cannot override it. A 3DS-specific default therefore has to be written by the 3DS staging step to sdmc:/3ds/ps2rc-sa/ps2rc.cfg, outside this repo. This is why the work ships presets to copy (and the measured ladder) rather than a changed default, and it is recorded on the presets page so nobody hunts for a default to edit.
b186 result (new artifact): the Old lane now has its own release build. `MODE=release MODEL=old3ds` (compact profile compiled in) with the 64 MiB Old-compatible exheader (release-old64.rsf) and the standard icon produced `ps2rc-sa-b164-old-legacy64.cia` (sha256 ea17eb07...ac192fee) plus `ps2rc-3ds-old3ds-release.3dsx` (fca722ce...269c9fd02d), built in separate dirs so no New-3DS artifact was touched. Smoke-tested in Azahar Old-model mode: the log shows old_profile=1 new_hardware=0 heap_KiB=44340 linear_KiB=8192, the game reached the world and drew (frame 2520, 9964 triangles, 211 batches), texture cache 841/2048 KiB with zero decode failures; the run ended at its deadline because a release build has no MAX_SECONDS cap. Real Old 3DS / 2DS hardware remains the acceptance step. Recorded in docs/3DS_OLD_MODEL.md and the README's Old row.
b187 result (the authorised 30 fps decimation experiment): REJECTED and REVERTED. A HOOK on the script VM step 0x1FA780 (fn_001fa780: ~27 calls and 7.8 ms per main-loop iteration at the shipped defaults; it returns 0) gated it by the new key x_scriptskip=N: the Nth call runs the guest original, the others return its own zero. Build b187 bound the hook and the control (x_scriptskip=1) reproduced the recommended preset exactly (41.332 ms vs 41.32, so the gate is neutral). x_scriptskip=2 deadlocks the game: the run ends at vtime 45.00 s with 0 triangles drawn and the stall watchdog's "failure marker". x_scriptskip=3 completes the 425 s route but is equally broken: at frame 1560 it draws 0 triangles against 12137 in the control (0 of 25 sampled windows match), i.e. the world stops simulating while virtual time advances. The script VM advances the game every frame and cannot be decimated; the HOOK, the PZF_GUEST zone change and the gate were reverted (tree clean, source back to b164). This closes the last "simulation at a lower rate" path by measurement - the only remaining idea for 30 fps is a renderer that does not walk the world's meshes per frame, which is a rewrite rather than a setting. Recorded in docs/3DS_PRESETS.md under "Why 30 and 60 are out of reach".
b188 note (plan, no code): docs/3DS_RENDERER_REWRITE.md scopes the authorised renderer rewrite under the physics constraint the owner set. The measured budget (41.3 ms at the recommended preset: ~16 ms guest world traversal, ~5.5 our hook, ~2.2 submit, ~4.5 streaming, ~13 script/AI/audio/overlay) says 30 fps needs -8 ms and that no amount of our own share can deliver it, so the rewrite must replace the game's per-frame world walk. The plan keeps the simulation cadence fixed at the game's own 25/30 Hz (never fps_cap=60, never render/simulation decoupling, and no script decimation per b187), stages the work as (1) instrument the walk, (2) retained per-sector display lists (-4 to -5 ms, independently gated), (3) our own sector visibility, (4) replace the traversal (the -10 to -12 ms step that can reach 29-31 ms), and requires the exact gate plus a soak at every stage with the shipped path untouched meanwhile. Linked from README, 3DS_STATUS Next actions and the presets page.
b188 result (rewrite step 1, evidence-only): a counter-only sector probe (x_w3d_sectorprobe, default 0) counted every mesh the guest traversal hands the hook on a full route at the recommended preset - 1491903 meshes over 9216 3D frames = 161.9 per frame, 37.6% culled by the box test (~101 draws per frame), and only 8 of 256 cells of a 64 m world grid ever used (~20 meshes per used cell per frame, so the visible world clusters around the viewer). The probe costs 0.024 ms/frame with it enabled (41.344 vs 41.32) and nothing with it off. Consequences recorded in docs/3DS_RENDERER_REWRITE.md: increment 1 (retained per-sector display lists) is now estimated at -0.5 to -1 ms rather than -4 to -5, because the state differences that b157/b163 measured prevent merging within a cell; increment 2 (replacing the walk) is the whole prize - 162 visits cost the ~16 ms of guest traversal, about 100 us per visited mesh, and the submit keeps ~101 draws unless states also merge. The probe stays in the tree so the numbers can be re-taken.
b188 neutrality gate: the probe build at the shipped defaults (probe off) passes the exact gate against the b164 baseline - captures pixel-identical, all 25 sampled windows with identical workload, 52.152 vs 52.112 ms (0.04 ms, inside the noise the same-config repeats show). So the sector probe stays in the tree as a documented developer probe (x_w3d_sectorprobe, default 0) and the rewrite plan's step 1 is complete.
b189 result (renderer rewrite, step 2a feasibility): STOPPED by measurement before writing the walk. The probe now also counts the converted-mesh cache: it is full at 1024 resident meshes, while the game visits only 161.9 per 3D frame over the whole route (9216 frames, 1491903 visits) - 15.8% of the resident set. So the game's own traversal prunes 84% of the meshes before the hook is called at all, and 37.6% of what it does visit is then box-culled (~99 draws per frame). Two consequences: (1) a registry/sector walk would classify 1024 boxes per frame - 6.3x the guest's 162 - unless it replicates the game's pruning, which is the traversal the rewrite was supposed to delete; (2) the ~16 ms of guest traversal is ~100 us per visited mesh, two orders of magnitude more than a box test, i.e. it is the game's per-atomic render work (LOD choice, instance matrices, packet/atomic building, the streaming/entity bookkeeping tied to it), so replacing it means reimplementing GTA SA's per-atomic renderer exactly and proving parity. The planned -8 ms therefore does not exist at the visibility layer. docs/3DS_RENDERER_REWRITE.md records this as the step 2a verdict and recommends stopping; the shipped ladder (24.2 recommended / 25.0 = PAL limit) stands as the ceiling and the remaining work is hardware verification. The probe stays behind x_w3d_sectorprobe (default 0, neutral when off: the added resident counter runs only inside the probe's report block).

b190 result (the first console session's bug list, three fixes + the hardware profile read): (1) SPED-UP SPLASH MUSIC was cfg, not code: the live ps2rc.cfg carried `x_bootpace=0`, which runs the loading screens and the intro as fast as the console can; the 3DS default is 1 (hle_bootpace.c:60-63) and paces them to the real clock. The SD config now sets `x_bootpace=1` (backup `ps2rc.cfg.bak-20261201b`), with the comment corrected - 0 is the key that speeds the music up, not a fix for it. (2) MINIMAP FLICKER: the bottom screen was cleared on EVERY present (`C3D_RenderTargetClear(bottom, ...)` before `draw_overlay_batches(environment, 1)`) and redrawn only from the current frame's HUD batches, so any frame in which the game does not emit the radar group blanked the radar for a frame; the PS2 keeps the previous framebuffer. b190 leaves the bottom target alone for up to HLE_3DS_BOTTOM_HUD_HOLD (2) presents when the radar disappears from a frame's batch list, then goes back to clearing so a cutscene/menu still turns the screen black. The detection is the same `batch->radar` flag the scissor already uses. The overlay log line now ends `radar lost N (held M)`: on the next hardware session N tells whether the mechanism is a missing radar batch (N>0 on the flicker frames) or a stale texture/scissor inside the batch (N=0), which is the next thing to look at if the flicker survives. (3) ErrDisp ON THE HOME BUTTON (both builds): the port had NO suspend handling anywhere (no aptHook at all; aptMainLoop was only used as a menu pump at hle_3ds_main.c:38, hle_3ds_platform.c:515 and hle_3ds_gfx.c:760), so while the HOME Menu parked the app the async disc reader on core 2 kept issuing FS requests and the PROF hang watchdog kept writing the log - the two things that must not run while suspended. b190 registers APT hooks (ONSUSPEND/ONSLEEP/ONRESTORE/ONWAKEUP/ONEXIT) that set `hle_3ds_suspended`: the reader parks before touching the FS service (and re-checks `quitting` after the park), the watchdog treats a suspension as progress so it stops printing HANG lines, and every quit_to_home step now logs and flushes (reader -> audio -> graphics -> gfxExit), so if the crash is in the teardown the last line in session.log names the step instead of leaving nothing. (4) HARDWARE PROFILE, first real console data (profiler build, quality preset): ~22 fps - `between-presents 36.8-41.0`, `submit 4.4-5.2`, `FrameBegin-wait 0.0` - with the game clock tracking real time (x0.956-0.989), textures clean (`failures=0 omissions=0`, cache 2.1 of 9.2 MiB, linear_free 9.5 MiB) and the ladder's emulator numbers holding (Azahar 19.2 at the same preset). Sampled self time per iteration: `mesh_node` 5.26 ms (71 calls = 74 us each), `hot_4ceff0` 2.93 (179), `game_process` 2.58, `world_process` 1.94, `streaming` 1.51, `render_fading` 1.45, `render_2d` 1.37, `script_run` 1.05, `hle.memtrap` 1.20 (233), `hle.vu0` 0.76 (535); one 202.67 ms iteration was `camera_show` 163.09 (the streaming hitch, not the steady state). The New 3DS launch selects the MID profile, not full: heap 61.7 MiB / linear 23 MiB clears mid_profile's 52 MiB + 23 MiB but not full_profile's 56 MiB + 32 MiB, so the 20 MiB texture cache and 196K vertices are unreachable from a HOME-menu CIA - `old_profile=1` in the resource line is mid's `compact` flag, not the compact profile. (5) ROUTE VERIFICATION OF b190: the change is deliberately not pixel-neutral (held bottom frames), so the strict gate does not apply; what was checked instead is that the deterministic route still reproduces exactly (two runs of the same build give identical workload counters at frames 1560 and 2400) and that timing is unchanged (33.5-34.2 ms between presents vs the control's 34.0 at the recommended preset). NOTE FOR FUTURE ROUTE RUNS: pass `w3d_bb=0` in -ExtraCfg as the published tables did - without it the GE back-end path differs and the scene itself changes, which is what made this run's first comparison look divergent.

b190 route A/B (b189-profile control vs b190-profile, recommended preset, async disc, w3d_bb=0, 420 s each, same harness): the change passes the project's exact neutrality gate. All eight captures (four top, four bottom) are pixel-identical, the workload counters match at every sampled frame (1560: 12225/12225 triangles, 177 batches; 2400: 8055/8054, 113; 3600: 11163/11163, 195; 4320: 8196/8196, 141), and the timing is unchanged within noise (control 34.2+5.7+0.3 = 40.2 ms, candidate 33.9+5.3+0.3 = 39.5 ms against the matched window's 33.9+5.3+0.3). The two runs also confirm the route is deterministic: two runs of one binary reproduce frame-for-frame, which is how the earlier b189-vs-b190 "divergence" was traced to a missing `w3d_bb=0` rather than to this change. The new counter also settles what the hardware flicker is made of: the route drops the radar out of the batch list **33 times** (frames 1320-1680, i.e. around the HUD appearing at the start of the route), and the two-frame hold covers 22 of them; the other 11 are gaps longer than two presents, where the bottom screen really has no radar (the PS2's 3D pass would have overwritten that area) and clearing is right. So the mechanism is confirmed - the port was blanking the radar for a frame whenever the game skipped the radar group - and the fix is scoped to exactly the frames where holding matches the PS2.

b191 (second hardware report: the minimap still flickers around tips, ErrDisp still on HOME): two targeted changes, both aimed at the mechanism the b190 evidence points to. (1) TIPS FLICKER: the help box is its own HUD group (G_TL, HLE_HUD_GROUP_HELP) drawn on the top screen, and the b190 hold was time-limited (two presents), so any tip in which the game leaves the radar group out of the frame for longer than that still blanked it. `hud_call` now sets `hle_hud_help_frame` while the tip group draws, and the present holds the bottom image for as long as a tip is on screen (no timeout in that case) - which is what the PS2 shows: the radar stays visible under a tip. The timeout still applies when no tip is up, so cutscenes and menus still go black. (2) ErrDisp ON HOME: b190 parked the disc reader and the watch dog during APT suspend and the crash survived, which moves the suspect off the threads and onto the teardown - `ndspExit` and `C3D_Fini`/`gfxExit` are run while the system still has the app suspended, exactly the state that is not allowed to touch those services. `quit_to_home` now stops the reader, prints the statistics, flushes the log, calls `aptExit()` (what libctru does at the end of main) and ends the process with `svcExitProcess()`, so no NDSP or GPU shutdown runs on a suspended app. The cost of that bet is that the exit statistics for the IOP/audio are not printed on a HOME close; the disc statistics are, before the flush. If the crash survives this too, the next suspect is the APT hook callback itself (libctru may service notifications on its own thread, and our hook writes the log), and the crash screen's module/PC is what tells us which.

b191 route check (b191-profile vs the b190-ab-ctl baseline, same cfg and harness): neutral again - all eight captures pixel-identical, workload identical at frames 1560/2400/3600 (12225/177, 8055/113, 11163/195), timing identical at 40.2 ms end to end (34.2+5.7+0.3 against the control's 34.2+5.7+0.3), textures clean (failures=0, omissions=0). One honest limitation: the deterministic route never draws a help box, so `radar lost 33 (held 22)` is unchanged from b190 - the new "hold while a tip is up" branch is not exercised here at all. It can only be validated on the console, in free play, where the tips actually appear.
b192/b193 (request: "rewrite the renderer for a 60 fps performance mode, selectable with a 30 fps quality mode, one CIA for both models, no physics change"): the answer to the rewrite is the measurement, not an opinion. A frame is ~40 ms at the cheapest preset (33.5-34.2 between presents + 5.3-6.2 submit + 0.3 FrameEnd, same route, both runs). Of that, everything this port owns is about 10.5 ms (the ~5.5 ms world hook plus the Citro3D submit); the rest is the translated game's own per-iteration code. Deleting the renderer entirely would leave ~29 ms = 34 presents/s, so 60 fps (16.7 ms) is not reachable by any amount of renderer work, and 30 fps (33.3 ms) would need the renderer's whole cost to drop from 10.5 to ~4 ms and the game's 25 Hz PAL timeline to change for the frame to be counted at 30 - which is the physics change the owner vetoed (x_pal50=0 runs the guest timeline 20% faster). What was built instead is the selectable part that is real: `x_preset=performance|balanced|quality` (hle_settings.c, hle_preset_apply, called from hle_3ds_gfx_init before any tune value is read) applies the measured preset as ONE switch - it overrides the six keys it names, and deleting the line returns to the hand-set values, which stay in the file untouched. Verified on the route: `preset: x_preset=performance applied to 6 settings` and the settings line then reads draw_distance=30 detail=55 drive_distance=30 shadows=off peds=0 traffic=0; the frame lands at ~40.0 ms, i.e. the 25 presents/s PAL cap, on the same route that measures 52 ms at the shipped defaults. The same artifact is the single CIA for both models: MODEL=auto compiles one binary that selects full/mid/compact resources at startup from the launcher's grant (Old hardware gets compact), which is what b192/b193 stage - the separate `-old` CIA from b186 was only a forced-compact regression artifact and is not needed to play on an Old 3DS. What the request also assumed - an in-game settings menu - does not exist on this target: hle/psp/hle_menu.cpp is the PSP's ImGui and is not compiled into the 3DS build (only the settings registry, hle_settings_menu.c, is), so the switch lives in ps2rc.cfg. A 3DS menu is a separate feature: it needs its own text drawing, input handling and layout on the bottom screen, and would then call the same hle_cfg_set path.

b199 (unattended campaign, first results + one real bug): the batch's two Old-mode runs produced NO session.log at all (result timeout, emulator log stops after the config dump). Cause, verified from the exheaders: `3ds-port/cia/emulator-new3ds-uncompressed.rsf` carries `Platform: snake` (a New-3DS-only application), so booting the New emulator CXI with `is_new_3ds=false` never launches the app - the Old lane needs `MODE=profile MODEL=old3ds` with `emu-old64-uncompressed.rsf` (no platform flag, 64 MiB), which is what `3ds-work/build-b199-old-route.sh` now produces. The watchdog builds that artifact on demand, only while no emulator is running, so the build cannot disturb a measurement. This is the same class of mistake the b164 note warned about ("a release CIA is New-model only"): the emulator's memory/exheader check is the first thing an Old-mode validation must satisfy. First measured result of the campaign: `auto-new-busy5` (balanced preset with per peds=5 traffic=5, async disc) runs 32.6 ms between presents + 5.0 submit + 0.3 FrameEnd = ~37.9 ms, i.e. ~26 presents/s before the 25 Hz cap, with texture failures 0 and omissions 0 - so a lightly populated street still holds the frame budget, unlike full traffic (42.9 ms). Raised mid profile confirmed again (heap 61.7 MiB / linear 23 MiB).
