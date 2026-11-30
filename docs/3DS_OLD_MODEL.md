# Old 3DS / Old 3DS XL / original 2DS experiment

The universal default (`--model auto`) selects the compact resource and input profile on Old hardware.
The forced `--model old3ds` target remains available for regression checks.
It is **experimental and not established as playable**. Full builds and Old-mode Azahar city runs exist; original-model
hardware remains untested. New 3DS emulator measurements do not predict Old 3DS speed.

## Build and select the model

After the normal local conversion step, on an explicitly authorized machine with your own disc data:

```bash
python 3ds-port/ps2rc3ds.py build                 # universal
python 3ds-port/ps2rc3ds.py azahar --hardware old3ds --azahar <DEDICATED_AZAHAR_EXECUTABLE>
# Optional forced regression target:
python 3ds-port/ps2rc3ds.py build --model old3ds
python 3ds-port/ps2rc3ds.py build --model old3ds --mode profile --max-seconds 1500
python 3ds-port/ps2rc3ds.py stage-sd <SD_ROOT> --model old3ds --yes
python 3ds-port/ps2rc3ds.py azahar --model old3ds --azahar <DEDICATED_AZAHAR_EXECUTABLE>
```

Outputs are `3ds-work/dist/ps2rc-3ds-old3ds-release.3dsx` and `ps2rc-3ds-old3ds-profile.3dsx`.
Objects use `3ds-work/build-3ds-old3ds`, separate from New-model objects. Pass the same model to build, staging and Azahar.
An explicit `--3dsx` overrides automatic artifact selection. Launch that file from Homebrew Launcher.
Stop Azahar before changing models; this command updates its portable config's model setting even when the file already exists.
An emulator in Old-model mode still cannot prove hardware memory or performance behavior.

## Resource policy

| Resource | New-model default | Old-model profile |
|---|---:|---:|
| CPU/GPU world vertex capacity | 196,608 each | 32,768 each |
| Temporary mesh vertices | 32,768 | 8,192 |
| World batches | 4,096 | 2,048 |
| Overlay vertices / batches | 16,384 / 2,048 | 4,096 / 512 |
| Texture cache | 20 MiB / 384 slots | 2 MiB / 512 slots |
| Uploaded texels | RGBA8 | RGB565 / RGBA5551 / RGBA4 by alpha class |
| Texture detail ceiling | existing level policy, up to 512 | world: 64 pixels / 8 KiB; HUD: 128 pixels / 32 KiB |
| Static vertices converted per frame | unlimited release / 20,000 profile | 10,000 |
| Linear heap reservation | auto: 32 MiB when remaining allowance is at least 88 MiB | auto: usually 8 MiB; forced Old: 8 MiB |

The shared 32 MiB guest address window is preserved. Reduced buffers and draw budgets can omit meshes/textures;
they do not preserve full scene detail. `--vert-budget` overrides the static draw budget, including `0` to disable it.
Old-profile texture overrides cannot exceed the documented cache/slot cap.
Capture memory is allocated only in builds that enable captures.

Old-model textures use stored smaller levels or point decimation when necessary. Opaque images use RGB565, cutouts
use RGBA5551 and blended images use RGBA4. This trades detail/color precision for scene coverage; the New-model path
continues to use RGBA8. World and HUD copies are cached separately so a low-detail world image cannot replace a HUD atlas.
The Old-model decode scratch buffer is 69,632 bytes instead of 1,052,672 bytes. The 2 MiB cache cap and 8 MiB linear
reservation are unchanged. Neither cache resizing nor the smaller scratch proves that the whole game fits on hardware.

Raster creation/destruction, unlock and texture-read hooks now invalidate all matching 3DS cache copies. Already-used
snapshots survive until their GPU work completes; new draws may be refused temporarily rather than sampling stale data.
The static draw budget still skips whole meshes in draw order. A rejected static mesh no longer consumes the remaining
frame buffer, so later immediate/lit draws retain their space. These are separate limits from texture residency.

Available normal heap depends on the full linked code/data/BSS and the homebrew launcher's memory allowance.
Startup refuses a normal heap smaller than 40 MiB for compact resources (56 MiB for full resources); this is only an initial floor, not a guarantee that later allocations fit.
If this fails or a later allocation fails, record the numeric resource summary and test a supported launch with a larger
application memory allowance. Do not infer compatibility from the console's physical RAM or remove bounds checks to force boot.
Forced New-model builds refuse old hardware with an explanatory message. New 3DS speedup is requested only on new hardware.

## Controls without extra hardware

| Physical input | Guest action |
|---|---|
| Circle Pad | Left analog stick |
| D-pad | Right analog stick / camera |
| SELECT + D-pad | Guest digital D-pad; SELECT is consumed |
| L / R | L1 / R1 |
| SELECT + L / R | L2 / R2; SELECT and the first shoulder are consumed |
| SELECT + A / X | L3 / R3 stick clicks; SELECT and the face button are consumed |
| SELECT alone | SELECT |
| A / X / B / Y | Cross / Circle / Square / Triangle |
| START | START |

Camera movement is digital. Circle Pad Pro is not required and is not integrated by this profile.
Release builds are needed to test physical controls; profile builds use the scripted input route.

### Installable Old-mode artifact (2026-12-01)

Until now the Old lane was the universal 3DSX only. A release build for the Old models now exists:

| Artifact | What it is | SHA-256 |
|---|---|---|
| `ps2rc-sa-b164-old-legacy64.cia` | installable CIA: `MODE=release MODEL=old3ds` (compact profile compiled in) with the 64 MiB Old-compatible exheader (`release-old64.rsf`) and the standard icon | `ea17eb07...ac192fee` |
| `ps2rc-3ds-old3ds-release.3dsx` | the same build as a Homebrew Launcher file | `fca722ce...269c9fd02d` |

Smoke-tested in Azahar's Old-model mode: `old_profile=1 new_hardware=0 heap_KiB=44340 linear_KiB=8192`, the game
reached the world and drew (frame 2520, 9,964 triangles, 211 batches), texture cache 841/2048 KiB with **zero decode
failures**. Not yet run on a real Old 3DS or 2DS - that remains the acceptance step.


### Measured with the compact profile (2026-12-01)

The compact profile was measured end to end on the same deterministic 420-second city route used for the New-model
performance work. The image was built with `MODEL=old3ds` and an Old-3DS-compatible exheader
(`emu-old64-uncompressed.rsf` plus the standard `icon.smdh`) so Azahar accepts it in Old-model mode; the log confirms
`old_profile=1 new_hardware=0 heap_KiB=44324 linear_KiB=8192` and a 2 MiB texture cache.

| Settings | ms per present | presents/s |
|---|---|---|
| `draw_distance=20 detail=40 drive_distance=30 textures=low shadows=0 peds=15 traffic=15` | 64.8 | 15.4 |
| `draw_distance=18 detail=45 drive_distance=30 textures=low shadows=0 peds=10 traffic=10` (balanced, recommended) | 51.3 | 19.5 |
| `draw_distance=12 detail=30 drive_distance=30 textures=low shadows=0 peds=0 traffic=0` (floor) | 46.2 | 21.6 |

All three runs held textures with **zero decode failures and zero texture omissions**, with the linear heap at
2.0-2.3 MiB free, so the compact profile's old texture starvation does not return at these draw distances. The shorter
view is what buys the frame time, and it also reduces texture pressure, so the two effects help each other here.

Caveat: Azahar's Old-model mode is a valid *target* check but not a speed proof - the emulator need not charge the
Old-3DS clock. Treat 15.4-21.6 presents/s as the shape of the curve, not as console numbers.


## Acceptance checks still required

1. Follow the latest full-build/emulator evidence in [3DS_STATUS.md](3DS_STATUS.md); repeat longer scenes and streaming
   transitions rather than extrapolating a short city run to the whole game.
2. On Old 3DS/Old 3DS XL/original 2DS, verify boot and sustained allocation headroom under the documented launcher setup.
3. Check every modifier and camera direction in a release build, then audio and sustained gameplay.
4. Share only the reviewed allowlisted timing summary from `summarize-log.py`; never upload the game build, captures or raw log.

Until these pass, describe this as an experimental compatibility profile, not confirmed Old 3DS support.


### Constrained startup memory (2026-11-17)

A physical New 3DS launch received only 43,544 KiB normal / 8,192 KiB linear heaps,
selected compact resources and exited 4 while allocating the 128 KiB stack for
guest thread 3. The same packaged CXI reproduces it in Old-mode Azahar. The
compact profile now uses 32,768 frame vertices per CPU/GPU buffer and caps the
optional converted world cache at 512 KiB (previous default 1,792 KiB). Together
these save 2,688 KiB normal and 1,408 KiB linear memory. Existing range guards
can omit geometry when the smaller frame buffer fills; the smaller cache uses
existing eviction. Full-profile capacities and the 32 MiB guest window are unchanged.

The CIA's emitted extended header requests 124 MiB on New hardware. The effective
64 MiB launch allowance is observed, but why that request was not used on the
console is not yet established. The kernel allowance, rather than hardware type
alone, must continue to select resources. Do not force full resources into that
constrained launch.
