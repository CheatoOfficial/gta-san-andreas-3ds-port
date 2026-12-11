# 3DS port: setup guide

Everything is driven by one script: `python 3ds-port/ps2rc3ds.py <command>` (run it with `-h` for options).
The first run of `doctor` tells you exactly what is missing.

## 0. One command, disc to playable card

Once the tools from section 1 are installed, the whole path is one command:

```bash
python 3ds-port/ps2rc3ds.py all "your-disc.iso" --sd-root E:/ --yes
```

It runs `verify-disc` (is this the right disc?), `convert` (the 10-30 minute translation), `build` (the 3DSX),
`cia` (an installable CIA, if `makerom` is available) and `stage-sd` (copies the game data to the mounted SD card).
Add `--model old3ds` for an Old 3DS / 2DS, `--mode profile` for the timing build, `--no-cia` to stop after the 3DSX,
`--audio min` to stage less sound. Without `--sd-root` it stops after the build and prints what to run next.

The rest of this page is the same path step by step, with the details and the failure modes.

## 1. Install the tools (once)

| Tool | Windows | Linux / macOS |
|---|---|---|
| Python 3.11+ and git | python.org, git-scm.com (tick "Add to PATH") | your package manager |
| **devkitPro** (devkitARM, libctru, citro3d) | the official installer from https://devkitpro.org/wiki/Getting_Started - it also installs the MSYS2 bash the build uses | devkitPro's `dkp-pacman` ([guide](https://devkitpro.org/wiki/devkitPro_pacman)) |
| 3DS libraries | `python 3ds-port/ps2rc3ds.py doctor --fix` (runs `dkp-pacman -S 3ds-dev`) | same |
| **PSP toolchain** for the `convert` step: **WSL2 + pspdev** (recommended on Windows), or Docker, or native pspdev | `wsl --install -d Ubuntu`, then `wsl -e bash 3ds-port/scripts/install-pspdev-wsl.sh` (downloads the pinned pspdev release, ~170 MB, into `~/pspdev`) | run `bash 3ds-port/scripts/install-pspdev-wsl.sh`, or Docker, or [pspdev](https://pspdev.github.io/installation.html) |
| Python packages | `doctor --fix` installs `pyelftools pillow pytest` | same |

The PSP toolchain is only needed for the `convert` step, because PS2RC compiles its PSP reference build there; the 3DS
build itself uses only devkitPro.

### Ubuntu / Linux specifics

```bash
python3 -m venv .venv && . .venv/bin/activate && pip install pyelftools pillow pytest   # Python deps in a venv
bash 3ds-port/scripts/install-pspdev-wsl.sh                  # installs ~/pspdev (works on any Debian/Ubuntu x86_64)
export PSPDEV="$HOME/pspdev" PATH="$HOME/pspdev/bin:$PATH"   # needed so the converter finds psp-gcc
```
Then use `convert ... --use native` (the `wsl` mode exists only on Windows) and run `doctor` from the same shell. On
Windows with WSL2, nothing needs exporting: the converter runs `wsl.exe` and finds `~/pspdev` itself.

## 2. Check your disc

```bash
python 3ds-port/ps2rc3ds.py verify-disc "your-disc.iso"
```

Expected: `Serial: SLES-52541`, `Version: 2.01`, PAL, boot program `SLES_525.41` (5,684,848 bytes) with SHA-256
`67458503d86d3000546cbccc5a7b2746b4c5172e7c787c24d74424ea01a8a85c`, matched pack `SLES-52541_v2.01`.
Any other disc (other region, version 1.0x, other game) is not supported by this port.
These identifiers are facts used to recognise a disc; they are not game data.

## 3. Convert (translation + staged data, about 10-30 minutes)

```bash
python 3ds-port/ps2rc3ds.py convert "your-disc.iso" --use wsl      # Linux: --use native; or: --use docker --pull
```

This runs PS2RC's own converter (`python -m ps2rc.convert`) into `3ds-work/work` (analysis, translated C, generated
modules) and `3ds-work/package/PS2RC_SLES52541` (the staged data folder the 3DS runtime reads). With `--use docker`, `--pull` allows it to
download the `pspdev/pspdev` image the first time. `--audio min|none` stages less sound data (default `all`,
about 2.9 GB). Output is large (about 4 GB) and game-derived: keep it private.

## 4. Build

```bash
python 3ds-port/ps2rc3ds.py build                    # release build -> 3ds-work/dist/ps2rc-3ds-auto-release.3dsx
python 3ds-port/ps2rc3ds.py build --mode profile     # timing/diagnostic build (scripted pad route, profiler, captures)
python 3ds-port/ps2rc3ds.py build --model old3ds     # forced compact regression target
python 3ds-port/ps2rc3ds.py build --model new3ds     # forced full regression target
```

The default `--model auto` produces one binary for both console families. At startup it selects compact resources on
Old hardware, or full resources on New hardware with at least 56 MiB normal and 32 MiB linear heap. A New-model
launch with less memory uses compact resources and retains New-model controls. The pre-main allocator reserves
8 MiB linear below an 88 MiB remaining process allowance, otherwise 32 MiB. Insufficient normal heap stops startup.
These are memory policies, not evidence of real-hardware compatibility.

The first build compiles about 11,000 translated functions (several minutes at `--jobs 8`); later builds reuse
objects. Options: `--vert-budget N` (cap static vertices converted per frame, 0 = off), `--max-seconds N`
(real-time cap of a session; the release build has none).
See [3DS_OLD_MODEL.md](3DS_OLD_MODEL.md) for its limits, controls and outstanding validation.

### Installable CIA (HOME Menu, no Homebrew Launcher)

```bash
python 3ds-port/ps2rc3ds.py cia                    # New 3DS CIA -> 3ds-work/dist/ps2rc-sa-new3ds.cia
python 3ds-port/ps2rc3ds.py cia --model old3ds     # Old 3DS / 2DS CIA (64 MiB exheader)
```

`cia` packages the ELF that `build` left behind with the exheader templates in `3ds-port/cia/` (`release-new3ds-96-legacy.rsf`
asks the launcher for the 96 MiB "Legacy" application memory a New 3DS needs; `release-old64.rsf` is the 64 MiB Old-3DS
exheader). It needs `makerom` — not part of devkitPro: put it on `PATH`, set `PS2RC_MAKEROM=/path/to/makerom`, or pass
`--makerom`. Optional `--icon file.smdh` and `--banner file.bnr` change the HOME Menu artwork; without them the console
shows the default icon. The game data still lives on the SD card, so `stage-sd` is still required.

## 5. Run it

**Emulator ([Azahar](https://github.com/azahar-emu/azahar)):**
```bash
python 3ds-port/ps2rc3ds.py azahar --azahar path/to/azahar.exe
```
Uses a *portable* profile (a `user/` folder next to the executable, New 3DS mode, JIT, 100% clock), stages the runtime
with hard links where possible, and starts minimized. Use a copy of Azahar that is not your everyday install.
The log is `<azahar>/user/sdmc/3ds/ps2rc-sa/session.log`; profile builds also write `gpu-frame-*.ppm` captures there.
Copy the log right after each run: the next run overwrites it, and old files from other builds mislead.
To test the same auto binary in Old mode, pass `--hardware old3ds`; use `--hardware new3ds` for New mode.
`--model old3ds` or `--model new3ds` instead selects a forced regression artifact.
Stop the emulator before switching settings and use a dedicated copy.

**Real 3DS:** see [3DS_HARDWARE_TEST.md](3DS_HARDWARE_TEST.md). `stage-sd SD_ROOT` copies everything to
`SD:/3ds/ps2rc-sa/` (dry run unless you add `--yes`; it checks FAT32's 4 GB file limit; content is compared using
SHA-256 before skipping an existing file, but files that no longer exist after a reconversion are NOT deleted, so
remove `SD:/3ds/ps2rc-sa/` first when you reconvert).
Staging defaults to the auto artifact. Pass `--model old3ds` or `--model new3ds` only for a forced build.
Artifact names are distinct; a legacy New-model build is never mistaken for the universal binary.

## 6. Tune the frame rate

The shipped settings draw the best image (about 19 presents/s on the reference route in Azahar). The fastest way is one
line in `ps2rc.cfg`:

```
x_preset=performance      # 25.0 presents/s, the game's own PAL limit (empty streets, no shadows)
# x_preset=balanced       # 23.3 presents/s, some traffic and shadows
# x_preset=wide           # 24.6-24.8 presents/s, longer view and full traffic - the best image that holds the cap
# x_preset=quality        # 19.2 presents/s, the shipped look
```

The preset overrides the six keys it names; delete the line to go back to the individual settings. There is no in-game
settings menu on the 3DS yet (the menu code is the PSP's ImGui), so the choice lives in the config file.

The same set written out, if you would rather tune it by hand (the same presets are documented at the top of
`player_en.cfg`):

```
draw_distance=30
detail=55
drive_distance=30
textures=full
shadows=1
peds=0
traffic=0
```

That is 24.2 presents/s with full textures and shadows; `shadows=0` in the same block gives the game's 25.0 PAL limit,
and `peds=0` / `traffic=0` alone (keeping the shipped view) give 21.6. On an Old 3DS use
`draw_distance=18 detail=45 drive_distance=30 textures=low shadows=0 peds=10 traffic=10` instead. The measured trade-offs, the Old
presets and why 30 / 60 fps are out of reach by settings are in [3DS_PRESETS.md](3DS_PRESETS.md).

## 7. Tests (no game data needed)

```bash
python 3ds-port/ps2rc3ds.py test
```
Runs the 3DS host unit tests, a randomised equivalence test of the vertex converter, the game-data guard and PS2RC's
quick pytest set. Run it before every commit.
With devkitPro installed, `bash 3ds-port/scripts/native-checks.sh` also compiles the native ARM11 sources for all three
build targets without accessing disc data or translation outputs. This does not link or run the full game.

## Troubleshooting

* *`No translation found`*: run `convert` first; it must finish successfully.
* *`python3: command not found` inside the build*: set `--python-bin` to the folder holding your Python.
* *devkitPro not found*: set `DEVKITPRO` (Windows default `C:\devkitPro`, Linux `/opt/devkitpro`).
* *Azahar prints an NDSP error and plays no sound*: known; audio output is unverified.
* *Out of memory on the 3DS*: the game is tight on RAM (linear free dips under 1 MB). Report the reviewed allowlisted summary, never the raw log.
