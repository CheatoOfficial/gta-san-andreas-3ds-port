# RESA-3DS compared with this port

RESA-3DS (github.com/Epic0522/RESA-3DS) is REGTA's fork of the same PS2RC engine, for the **New 3DS only**. It is
not a superset of this port: the two forks solved the 3DS port independently and their 3DS layers are different
implementations. This file records what was taken from it, what was evaluated and declined, and what this port has
that it does not.

Source trees compared three ways against upstream PS2RC 0.2.1 (`SandstoneDev/PS2RC`):
- base -> ours: 46 changed files, 174 added
- base -> RESA-3DS: 72 changed files, 124 added (plus vendored `common/citro3d` and `common/libctru`)

Both forks carry the same PS2RC License v1.2, so code can be shared with attribution.

## What was ported

| Improvement | RESA source | Here | Notes |
|---|---|---|---|
| Cheat keyboard | `hle/3ds/sa_cheats_3ds.c`, `sa_cheats_data.h` | `hle/3ds/hle_cheats.c`, `hle_cheats_data.h` | L + R + ZL + ZR opens the 3DS software keyboard; the typed PC alias is looked up and each character is fed to the game's own PAL cheat-input routine `0x59DB40` with the guest context saved/restored around it. This is the path the pad trainer (`hle_trainer.c`) could not find: it types into the pad, and the game's detector never saw those synthetic presses. The keyboard time is removed from the pacer. `x_cheats=0` disables it. |
| Nintendo button prompts | `hle/3ds/hle_controls_text_3ds.c`, `sa_control_text.h` | `hle/3ds/hle_controls_text.c`, `sa_control_text.h` (hooks `0x2a71f0` draw, `0x2a7aa0` width) | PS2 tokens become 3DS labels (cross A, circle X, square B/Y, triangle Y/B, L/R/ZL/ZR, d-pad, L3/R3), analog sticks become CIRCLE PAD/C-STICK, PlayStation/memory-card wording becomes Nintendo 3DS/SD card. Same substitution runs in the width and the draw entry so measured width matches drawn text; the replaced string lives on the guest stack for the call. Lowrider right-stick help is left alone (this port keeps the stick for the lowrider game). |
| Mission titles in the vehicle-name font | `hle_controls_text_3ds.c` (`mission_title`) | same file | `0x2a71f0` on the mission-title buffer switches CFont to FONT_MENU, shrinks long titles to fit x=620 and restores the font. |
| Touch controls (L3 / R3 + camera pad) | `hle/3ds/sa_touch.c`, `sa_touch.h`, `sa_bottom_layout.h`, `bottom_touch.png` | `hle/3ds/sa_touch.c/h`, `sa_bottom_layout.h`, `sa_touch_art.h` (cooked parts), `hle_3ds_platform.c` (pad read), `hle_3ds_gfx.c` (overlay) | Tap the bottom screen to reveal L3 / R3 buttons and a camera pad; a second tap on them presses L3/R3 (DualShock bits 1 and 2) or drags the right stick. The art is drawn as a tiled RGBA8 texture in the bottom-screen pass while visible; `x_touchdemo=1` forces it visible for capture checks. Verified upright in a bottom-screen capture (touch-demo7). |
| `x_preset=auto` | - (ours) | `hle_settings.c` | Not from RESA: added here so the shipped cfg template picks `wide` on New hardware and `compact` on Old. RESA has no Old 3DS support to need it. |

## What RESA has that was evaluated and not ported

| RESA feature | Why not |
|---|---|
| Its whole PICA GPU backend (`hle/3ds/hle_gpu.c`, ~61 KB) for the PSP GE | This port's renderer is a different design (the Citro3D path in `engine/render/3ds/` with its own vertex conversion, caches and shaders). Porting it would mean replacing the renderer, not adding a feature. |
| Lower-screen map / HUD relocation (`hle_bottom_3ds.c`) | This port has its own dual-screen HUD layout (`hle_hud.c`); only their touch controls were taken. |
| Redrawn button icons (`sa_controls_3ds.c`, `sa_controls_art.h`) | The text replacement is ported above; drawing the actual Nintendo-logo icon atlas needs their PICA raster hook (`hle_raster_button_art`). |
| ABXY for dancing / lowrider (`sa_lowrider.h`, `hle_mission_stall_3ds.c`) | Small input remap, but it reads the script VM state (`lowgame` locals) through a hook style particular to their generated code; adapt to this port's hook tables. |
| Streaming batching / deferral / preload radius (`hle_stream_3ds.c`, `prepare_3ds_streaming.py`) | Patches the generated streaming function (4-resource batches, 2 ms yield under pressure, 60% prefetch radius). This port has its own generated-code pipeline and streaming path; would need a fresh measurement and visual gate before adopting. |
| FX cycle budget (`hle_fx_3ds.c`, `sa_fx_cycle.h`, `sa_fx_budget.h`) | Same: generated-code patches against their FX manager, not yet evaluated here. |
| Hardware video playback and the 18 kHz stereo radio / BGM stack (`sa_movie_3ds.c`, `sa_bgm_3ds.c`, `hle_audio_io_3ds.c`, `scripts/radio.py`) | Their own audio device layer and asset pipeline; a different subsystem from this port's NDSP audio. |
| Standalone frontend (`sa_frontend*.c`) | Retired in RESA's own build (`prepare_3ds_hle.py` skips it). |
| PS2 save compatibility (`hle_memcard_host`/saves mapping) | This port already keeps memory-card files in `3ds/ps2rc-sa/mc/`; a real-hardware save round trip is still on our validation list. |
| `HLE_MESH_GUEST=0`, `HLE_W3D_KB=12288`, `HLE_X_PACE=2`, `HLE_X_FPSCAP=25` in `game_main.c` | Different renderer budget: this port measured `mesh_guest=0` as 3.1 ms slower (b161) and keeps `w3d_kb=1792`, `x_pace=0` in profile builds. |

## What this port has that RESA-3DS does not

- **Old 3DS support.** One CIA, profile selected at launch. b204's `lit_cache_kb` fix on the compact profile took the
  Old lane from 50.03 ms (20.0/s) to a locked 40.00 ms (25.00/s), p50 49 -> 39 ms, over-40 ms 99.5% -> 14.3%, at the
  full Old settings. RESA is New 3DS only.
- **Native Citro3D renderer**: GPU vertex lighting and skinning, GPU near clipping, guard-band classification, chunked
  culling, lit/world conversion caches (keyed on a hash of the vertex stream), texture pre-conversion and packing, sky,
  fog, HUD.
- **Performance engineering**: deterministic route harness with fixed route window, frame-time histograms, PS2RC
  profiler zones, the campaign tooling, 200+ measured builds, the preset ladder (`performance`, `balanced`, `compact`,
  `wide`, `quality`, `auto`).
- **Suspend / HOME handling**: APT hooks that park the disc reader and hang watchdog, reduced HOME teardown, HUD hold
  for the minimap during tips.
- **PS2RC homebrew/profiler infrastructure** kept intact (zones, profiler, boot pace, scripted pad).

## Performance standing (New 3DS lane, Azahar, fixed route window)

- This port, `x_preset=wide`: 40.46 ms, p50 39, p90 46, 33.5% of frames over 40 ms (24.7 presents/s).
- RESA-3DS publishes no frame-time numbers; its README claims "smoother map streaming and fewer frame drops in busy
  scenes" only qualitatively. Nothing in the repository lets that be compared without running it on the same route.
