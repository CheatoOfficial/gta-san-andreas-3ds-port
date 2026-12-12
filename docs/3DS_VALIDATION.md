# Validating New 3DS and Old 3DS support without the consoles

The port targets two console families from one CIA: a `MODEL=auto` build picks full/mid resources on New hardware and
the compact profile on Old hardware, and only enables the 804 MHz speedup when it detects New. This page is the
repeatable check for both, and it is explicit about what an emulator can and cannot prove.

## What "supported" is checked to mean

| # | check | how |
|---|---|---|
| 1 | the build starts and selects the right profile for the console it thinks it is on | `3DS resources: old_profile=… new_hardware=…` in `session.log` |
| 2 | it reaches gameplay (not just the intro) on the deterministic route | the route's fixed window frames 1441-4440 in the log |
| 3 | the game runs at the expected rate for that profile | `Citro3D timing` lines: between-presents + submit + FrameEnd |
| 4 | nothing is dropped silently | `texture pressure … failures=0`, `texture omissions=0`, `capacity-dropped=0` |
| 5 | the HUD/radar path is clean | `2D overlay frame … dropped=0`, and `radar lost` only where frames legitimately have no radar |
| 6 | it survives a long run | a 30-minute soak with `validate-soak.py` |

## Running it

Emulator, New mode (the default) and Old mode (`--hardware old3ds` sets the emulated model to an Old 3DS, which is what
makes the auto build pick the compact profile):

```bash
python 3ds-port/ps2rc3ds.py azahar --azahar path/to/azahar.exe                  # New mode
python 3ds-port/ps2rc3ds.py azahar --azahar path/to/azahar.exe --hardware old3ds # Old mode
```

Deterministic route with the profiler build (what the numbers below come from):

```powershell
powershell -File 3ds-work/run-render-route.ps1 -Build b198-profile -RunName <name> `
  -DeadlineSeconds 720 -AsyncDisc -ExtraCfg 'x_shots=0;draw_distance=18;detail=45;drive_distance=30;textures=low;shadows=0;peds=10;traffic=10;w3d_bb=0'
# add -OldModel to emulate an Old 3DS
```

Two rules that have already cost time when missed: pass `w3d_bb=0` (the published tables use it; without it the GE
back-end path differs and the scene itself changes), and give every key explicitly (a leftover key from a killed run
misleads the next table).

## What the emulator cannot prove

* **Clock and thermal behaviour.** Azahar runs the ARM11 at a fixed rate; a real Old 3DS throttles and has half the
  memory bandwidth. The presents/s figures are a *proxy*, consistent with hardware to within ~10 % so far (New 3DS:
  emulator 19.2 vs console 22 at the same preset).
* **SD I/O.** The async reader's 5 ms per read on hardware is not modelled; a route that is smooth in Azahar can hitch
  on the card.
* **Suspend/resume.** HOME, lid close and the power button are system behaviour; the APT hooks can only be exercised on
  a console.
* **GPU quirks.** Citro3D on PICA200 has cases Azahar tolerates (the b105 start-up crash was exactly that).
* **The launcher's memory grant.** A HOME-menu CIA on New hardware is granted 96 MiB through the Legacy exheader; an
  emulator launch decides its own memory, so the profile actually selected on a console can differ.

Anything marked "hardware" in the matrix below stays hardware-only until a console run says otherwise.

## Current matrix

| check | New (emulator) | Old (emulator) | New (hardware) | Old (hardware) |
|---|---|---|---|---|
| starts, selects profile | yes - mid profile (61.7 MiB heap / 23 MiB linear) | yes - compact, old_profile=1 new_hardware=0, 43 MiB heap / 8 MiB linear, 64 MiB commit limit | yes (console log) | **not run** |
| reaches gameplay | yes | yes - full 420 s route window | yes | **not run** |
| frame rate | 19.2 / 24.2 / 25.0 presents/s by preset; 26 at balanced-5 | **20.0** at the Old balanced preset (route-window mean 50.02, repeated 50.01) and **22.7** at the minimum preset (43.98), b199 campaign build with the async reader | ~22 at the quality preset | **not run** |
| textures clean | yes | yes - failures 0, omissions 0, 2D drops 0 | yes | **not run** |
| 30-minute soak | **yes** - b201 at `x_preset=wide`, 8/8 checks, 44 040 frames, zero render/texture errors | **yes with a caveat** - b201 Old at 18/45/30, 33 600 frames, zero texture failures, 7/8 checks: 5 sampled frames dropped 5-28 triangles (76 in total) as rare capacity spikes, plus the compact profile's intended static distance cut | not run | **not run** |
| suspend / HOME exit | cannot | cannot | **open** (ErrDisp reported) | **not run** |

Numbers and their sources are in [3DS_PRESETS.md](3DS_PRESETS.md) and [HANDOFF.md](HANDOFF.md); the results of the
unattended validation batch are appended to `3ds-work/auto-summary.txt` and summarised here.

## Old-mode validation needs the Old exheader (found 2026-12-12)

A New-mode build cannot stand in for an Old-mode run: `3ds-port/cia/emulator-new3ds-uncompressed.rsf` declares
`Platform: snake`, so with the emulator set to Old hardware the application never launches and no `session.log`
appears at all (the run just times out). The Old lane is built with `MODE=profile MODEL=old3ds` and
`emulator-old64-uncompressed.rsf` (64 MiB, no platform flag); `3ds-work/build-b199-old-route.sh` does that, and the
campaign watchdog builds it on demand while no emulator is running.

Same rule for the shipped CIAs: `release-new3ds-96-legacy.rsf` is New-model only, `release-old64.rsf` is the Old
one. "One CIA for both models" means one *auto* build that picks its profile at runtime - not one exheader for both.
