# GTA San Andreas 3DS Port

**Unofficial, experimental, and slow.** An experimental port of *Grand Theft Auto: San Andreas* (PS2, PAL disc
**SLES-52541 v2.01**) to the **Nintendo 3DS family - New 3DS / New 3DS XL / New 2DS XL and Old 3DS / 3DS XL / 2DS** -
built on the [PS2RC](https://github.com/SandstoneDev/PS2RC) PlayStation 2 recompiler runtime (devkitPro, libctru,
Citro3D, PICA200). You supply your own copy of the disc; no game files are included.
One build picks its profile at start-up: the full profile on New 3DS models (804 MHz, L2 cache, more memory) and a
[compact profile](docs/3DS_OLD_MODEL.md) on Old 3DS models (16-bit textures, smaller buffers, a static geometry
budget, modifier controls). New 3DS is the main target: the game runs on real New 3DS hardware with Luma3DS, at a
playable-but-low frame rate. Old 3DS is supported by the same universal build, emulator-checked only, with a
Circle Pad Pro driver for extra inputs.

> Based on PS2RC by SandstoneDev
> https://github.com/SandstoneDev/PS2RC
> Community: https://discord.gg/wV8x46ZTDu

This repository is a derived work of PS2RC and is distributed under the [PS2RC License](LICENSE) (source-available,
free of charge, no game data). The original README is kept as [README.PS2RC.md](README.PS2RC.md).
It is an independent fan project: **not affiliated with, authorised or endorsed by** SandstoneDev, Rockstar Games,
Take-Two Interactive, Sony Interactive Entertainment or Nintendo. "Grand Theft Auto", "San Andreas", "PlayStation" and
"Nintendo 3DS" are trademarks of their owners, used only to say what the software works with.

## Status: playable on a New 3DS, still slow

| Area | State |
|---|---|
| Translation + build | Works: the translated game builds as a 3DSX or an installable CIA with devkitPro |
| Rendering | Draws the city, HUD/radar, characters, vehicles, fog, sky and cutscenes; GPU vertex lighting and skinning |
| Speed (Azahar, New 3DS mode) | **~19-20 presents/s** with the shipped defaults (52.1 ms/frame on the profiling build every gate uses; the profiler is ~1.75 ms of that, so the shipped artifact is about 50 ms). A measured preset (`draw_distance=30 detail=55 drive_distance=30 textures=full shadows=1 peds=0 traffic=0`) reaches **24.2 presents/s** with full textures and shadows, and **25.0 - the game's own PAL limit** with shadows off; emptying the population alone gives 21.6. One line picks a preset: `x_preset=performance|balanced|quality`. [docs/3DS_PRESETS.md](docs/3DS_PRESETS.md) has the presets, what each looks like and the 30/60 fps arithmetic |
| Speed ceiling | **25 presents/s**, the game's own PAL limit (50 Hz VBlank, two per game frame). 30 and 60 are out of reach on this hardware: a frame costs ~40 ms of which ~29 ms is the translated game's own code, so even deleting the whole renderer would stop at ~34 fps, and raising the cadence means switching the guest to its 20 % faster NTSC timeline - a physics change, not a rendering one |
| Speed on real hardware (New 3DS) | Boots and plays: walking, driving, combat, missions, cutscenes, hospital respawn. Frame rate is low and is set by the console's CPU, not the GPU |
| Input | Real buttons; New 3DS C-stick; Circle Pad Pro on Old 3DS (infrared; emulator-tested only). PS2 prompts redrawn as 3DS buttons |
| Audio | Audible on hardware; the mixer runs at most 24 of the 48 PS2 voices |
| Saving | Memory-card files in `3ds/ps2rc-sa/mc/`; write/close errors are handled. Not yet verified with a real in-game save |
| Suspend / exit | The HOME button suspends and resumes: the disc reader parks while the system has the app suspended and resumes on wake. Closing from the HOME Menu stops the reader, flushes the log and exits through `aptExit` without touching the GPU or the DSP, because that teardown ran while the app was still parked (the ErrDisp-on-HOME hunt; see docs/3DS_STATUS.md) |
| Memory | The New 3DS CIAs request 96 MiB through the "Legacy" exheader mode. Console logs before that change showed 64 MiB; a fresh console log is needed to confirm it took |
| Long play (Azahar) | A 30-minute async-disc soak of the b153 source ran with zero sampled render or texture errors |
| Old 3DS / Old 3DS XL / original 2DS | **The same CIA runs on both families**: the auto build picks its resource profile at startup (compact on Old hardware, full/mid on New) and only enables the 804 MHz speedup on New. Emulator-checked in Old mode: **19.5 presents/s** with the balanced preset (`draw_distance=18 detail=45 drive_distance=30 textures=low shadows=0 peds=10 traffic=10`) and 21.6 at minimum geometry, with zero texture failures or omissions. Not yet run on real old hardware; the forced-compact `ps2rc-sa-b164-old-legacy64.cia` remains only as a regression artifact |

Details, measurements and the open work list: [docs/3DS_STATUS.md](docs/3DS_STATUS.md). Performance specifics (what a frame costs, every lever already measured and rejected, and how to run the optimisation loop): [docs/3DS_PERFORMANCE.md](docs/3DS_PERFORMANCE.md). The planned on-console menu and trainer, and why they are not rows inside the game's own Options screen: [docs/3DS_MENU_AND_TRAINER.md](docs/3DS_MENU_AND_TRAINER.md).

### Recent updates (2026-12-01): frame-rate presets and the performance ceiling

* **The game's own PAL limit is reached.** With the measured performance preset (short view, the drive cut, empty
  population) the fixed street route measures **40.03 ms/present = 25.0 presents/s** (was 52.11 ms = 19.2 with the
  shipped defaults); keeping full textures is free, and keeping car/ped shadows costs 1.3 ms for 24.2 presents/s. That
  is the game's own 25 fps limit (`x_pal50=1`), i.e. full speed; the remaining ~39 ms is the game's per-frame code, not
  the port. Emptying peds and traffic alone is the biggest single step (46.38 ms = 21.6/s); shortening the view or the
  LOD or turning shadows off measured *slower* on their own (54.37 ms), because the game streams heavier models for a
  shorter view.
* **30 and 60 fps are out of reach by settings, and here is the arithmetic.** (The one remaining route - a renderer
  rewrite that replaces the game's per-frame world walk while keeping the 25/30 Hz simulation untouched - is scoped with
  its measured budget in [docs/3DS_RENDERER_REWRITE.md](docs/3DS_RENDERER_REWRITE.md).) With the frame cap removed the floor is
  39.3 ms/frame (measured with `fps_cap=60`, whose frame-counted logic also runs at 2x speed and is marked
  experimental). 30 fps needs 33.3 ms and 60 fps 16.7 ms. Cutting geometry further does not help - the minimum-geometry
  run measured 40.01 ms, identical to the mild preset - and the AI-freeze style throttles measured *slower* (52.95 ms,
  because they make the game stream heavier models). The Old-model lane was measured too: 64.79 ms (15.4/s)
  with a moderate preset, 51.34 ms (19.5/s) balanced, 46.20 ms (21.6/s) at minimum geometry. See
  [docs/3DS_PRESETS.md](docs/3DS_PRESETS.md).


* **Performance campaign:** the fixed 420-second street route went from **65.5 to 53.4 ms per present** (about
  18.7 presents/s), an 18.5% cut, with every retained step gated on pixel-identical captures plus matching workload
  samples (clipping steps use a separate visual gate).
* **Retained:** versioned vertex-cache entries and a hit path that skips the primitive walk (no per-frame re-hashing of
  mesh bytes); a larger texture-lookup hint; table-driven and CLUT texture decoding; an ARM float clamp (`ca3`) and
  shift-based timer conversions for the translated code; a faster ADPCM decoder; a 24-voice mixer limit; skipped
  redundant shader flag writes; near-safe GPU X/Y clipping (the CPU clipper keeps near-plane-crossing geometry); and
  native replacements for the two VU0 macro-mode helpers the camera and visibility code call most
  (`HOOK(00110310)` matrix × vector, 0.51 ms per present, measured twice with pixel-identical captures). Each of those
  helpers is verified against the translated original on millions of random cases with the whole CPU state and the
  game's memory compared, so the numbers they produce are bit-identical.
* **Measured and rejected** (documented so nobody repeats them): skipping the translated mesh node once the hook has
  drawn an atomic (3.1 ms slower, and it changes which pipelines draw), chunk size and chunk-group sweeps (no draw-count
  change), merging adjacent draw batches (only 2-5 neighbours can merge), packing the cache to enable merging (no
  additional merges), full GPU clipping and near-only triangle clipping, uniform de-duplication, `-O3`, a smaller-code
  build, and inlining the float helpers.
* **Gameplay and console fixes:** the port's own performance settings (draw distance, peds, traffic, detail) now apply
  on the 3DS instead of being PSP-only; screenshots are off by default (each one cost seconds on the SD card); game
  files are read with direct filesystem calls and 64 files stay open; quitting to the HOME Menu shuts the subsystems
  down cleanly; the 96 MiB profile no longer caps static scenery at 10,000 vertices.
* **Still open:** console frame times after those fixes (the last console log predates them), a real in-game save/load,
  and the remaining per-function work on the translated game code.

### Recent updates (2026-11-17, all measured in the Azahar emulator)

* **Stability:** the gameplay stall at 315 s of game time is fixed at its source (an uninitialised point in a ped
  task fed a line-of-sight walk); a guard stays as a backstop.
* **Bottom screen:** an optional dual-screen HUD (radar, money, clock, wanted level, health/armour, weapon/ammo on the
  lower screen; `hud_layout = classic` restores the original layout).
* **GPU geometry, converted once and reused** (the idea REGTA/librw use): lit vehicles and props are lit by the GPU,
  peds are skinned by the GPU, and static buildings are transformed by the GPU; converted meshes are cached across
  frames and drawn by reference. Static conversion went from ~17 to ~5 ms per frame, busy-scene lit conversion
  roughly halved, and frames got 6-10% faster per step (14-17% on Old 3DS).
* **Frame pacing:** frames no longer wait for the 60 Hz cadence before rendering (-5..-11% per frame).
* Rejected after measurement (documented in the status page): `-O3` for the translated code, a frame-time detail
  controller, per-batch state de-duplication.

![Pipeline: your disc to a 3DSX, all on your machine](docs/img/pipeline.svg)

*Screenshots:* this repository intentionally contains no game screenshots or captures, because anything rendered
from the game is game-derived material the PS2RC license does not let us distribute. Diagrams and measurements only.

## What you need (and what you must not do)

* **Your own legally obtained copy of the disc: PAL "SLES-52541", version 2.01** (check with `verify-disc` below).
  Dump your own disc with an optical drive. This repository does not link to, host, or describe where to find disc
  images, and issues or pull requests that do will be closed.
* A PC (Windows 10/11, Linux or macOS), about **15 GB** free disk space, Python 3.11+, git, devkitPro, and
  WSL2 with pspdev (installer script included), or Docker, or a native pspdev toolchain for the conversion step.
* For hardware: a New 3DS / New 3DS XL / New 2DS XL (recommended) or an Old 3DS / 3DS XL / 2DS, with custom
  firmware, the Homebrew Launcher and about 4 GB on the SD card.

Everything made from your disc (translated C, staged assets, 3DSX builds, logs, captures) stays on your machine
under `3ds-work/`, which is git-ignored. **Never share, commit or upload any of it.** A heuristic guard script
(`3ds-port/scripts/check-no-game-data.py`, also run by CI) rejects common game-derived file types, personal paths and
encoded blobs; it is a safety net, not proof, so review your own changes too. Share logs only through
`3ds-port/scripts/summarize-log.py`, never raw.

## Quick start

Bring your own disc: nothing game-derived is in this repository or in its releases.

```bash
git clone https://github.com/CheatoOfficial/gta-san-andreas-3ds-port.git && cd gta-san-andreas-3ds-port
python 3ds-port/ps2rc3ds.py doctor --fix          # checks/installs Python packages and 3DS libraries
python 3ds-port/ps2rc3ds.py all "path/to/your-disc.iso" --sd-root E:/ --yes
```

`all` runs verify, convert, build, CIA packaging and the SD copy in one go (drop `--sd-root` to stop after the build;
add `--model old3ds` for an Old 3DS / 2DS). The same steps one at a time:

```bash
python 3ds-port/ps2rc3ds.py verify-disc "path/to/your-disc.iso"
python 3ds-port/ps2rc3ds.py convert     "path/to/your-disc.iso" --use wsl   # ~10-30 min; or --use docker --pull
python 3ds-port/ps2rc3ds.py build                  # release 3DSX  (add --mode profile for the timing build)
python 3ds-port/ps2rc3ds.py cia                    # installable CIA (needs makerom; --model old3ds for Old 3DS)
python 3ds-port/ps2rc3ds.py test                   # host tests, no game data needed
python 3ds-port/ps2rc3ds.py azahar --azahar path/to/azahar.exe      # private emulator profile, minimized
python 3ds-port/ps2rc3ds.py stage-sd E:/ --yes     # copy the runtime to YOUR SD card
```

Full walkthrough, per-OS notes and troubleshooting: [docs/3DS_SETUP.md](docs/3DS_SETUP.md). Real-hardware test
plan (we especially need real frame-time logs): [docs/3DS_HARDWARE_TEST.md](docs/3DS_HARDWARE_TEST.md).
Legal notes: [docs/3DS_LEGAL.md](docs/3DS_LEGAL.md).

## Where things are

| Path | What |
|---|---|
| `hle/3ds/` | 3DS platform layer: boot, memory, input mapping, filesystem, timing |
| `games/SLES-52541_v2.01/engine/render/3ds/` | Citro3D renderer: vertex conversion, texture cache, state batching, PICA shader |
| `games/SLES-52541_v2.01/engine/sound/3ds/` | NDSP audio output |
| `mk/Makefile.3ds`, `mk/build.sh` | 3DS build rules |
| `3ds-port/` | Setup/build/test tooling, docs, developer tools |
| everything else | PS2RC itself (modified only where the 3DS port needed hooks) |

## Development and AI disclosure

Almost all of the 3DS port code, build tooling and documentation was written by AI coding agents — **Claude Code
(Anthropic), ChatGPT Codex (OpenAI) and OpenCode (DeepSeek)** — working under human direction; a human supplies the disc,
sets the goals, runs the emulator/hardware tests (playtests, crash dumps, `session.log`) and reviews results. It is not
fully human-reviewed. Treat unverified claims in the docs accordingly, and please
report anything that is wrong. Contributions are welcome (see [docs/3DS_STATUS.md](docs/3DS_STATUS.md) for open
work); please say in your pull request if AI tools were involved.

Codex, Claude Code and OpenCode share [AGENTS.md](AGENTS.md). Start there and read [docs/HANDOFF.md](docs/HANDOFF.md)
before continuing work.

## License

[PS2RC License 1.2](LICENSE) (unchanged), third-party notices in [NOTICE.md](NOTICE.md). No game data may ever be
added to this repository.
