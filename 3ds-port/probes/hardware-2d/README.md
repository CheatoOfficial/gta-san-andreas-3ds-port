# Hardware GPU completion probe

Game-free diagnostic; it neither loads nor translates a game. Build with `make` in
this directory with devkitARM, libctru, Citro3D and devkitPro tools installed.
`OUT` overrides the default ignored `3ds-work/probes/hardware-2d` directory.
The production vertex shader is compiled directly from the renderer source.

Stages 0 through 8 test: clear only; simple shader; simple shader with texture 0;
production shader; texture 1; 256-square RGB565 texture; two draws; both screens;
both screens with texture 0 disabled. Textured production draws use modulation.
All draw counts are positive and CPU vertex data is flushed before submission.

Each following frame polls GPU completion with a five-second bound. The probe
writes and syncs `sdmc:/hardware-2d.log` at each transition. Success displays PASS;
START closes the probe. A timeout attempts a CPU text report without another GPU
wait. A hard GPU fault may prevent visible reporting, so inspect the log too.
This diagnostic does not reset or recover a hung GPU.

On 2026-11-17 all nine stages completed in an isolated Azahar profile, both as
3DSX and as a packaged CXI. A separate private CIA was packaged from that ELF
with unique ID `0xF5A36` (title ID `000400000F5A3600`), distinct from the existing
port ID `0xF5A35`. CIA installation and real hardware execution are unverified.
No game data is required or embedded. SDK linking emits the existing toolchain
warning about `crtn.o` lacking `.note.GNU-stack`; C compilation has no warnings.

The hardware game log, separately preserved locally, identifies stage 1 of the
port's present routine: its next `C3D_FrameBegin` waits after the first overlay
submission (two batches, twelve vertices). Guest thread 4 already ran. Watchdog
text is suppressed after the bottom HUD takes ownership, explaining the blue
screen without visible HANG text. The root cause remains unconfirmed.

The owner then ran the original CIA on New 3DS: stages 0, 1 and 2 completed,
and stage 3 (first production-shader draw, untextured) timed out. This isolates
the failure to a difference in the production shader/program state; a basic
triangle and texture-unit-0 path completed on hardware.

The next variant removes all branches and calls while retaining the production
output layout and fog math:

```sh
make OUT="$PWD/../../../3ds-work/probes/hardware-2d-flatfog" \
  PRODUCTION_SHADER=flat-fog.v.pica EXTRA_CFLAGS=-DPROBE_FLAT_FOG
```

Its log includes `SHADER_FLAT_FOG`. Packaged CXI passes all nine stages in
Azahar. The owner also ran this variant on New 3DS: stages 0-2 completed,
and stage 3 timed out again. Branch/call removal alone did not resolve it. Use separate OUT directories: make does not
track changes to the EXTRA_CFLAGS value in existing objects.

## Split shader diagnostic

Build in a fresh output directory:

```sh
make OUT="$PWD/../../../3ds-work/probes/hardware-2d-split" \
  PRODUCTION_SHADER=flat-fog.v.pica PROBE_SHADER_SPLIT=1
```

The `SHADER_SPLIT_V1` log has twelve stages. Stages 0-2 retain the original
baseline. Stage 3 adds texture-W output with a single full-vector write (W=1);
stage 4 writes those same mapped components separately; stage 5 uses the flat
fog arithmetic with ordinary texture outputs (no texture-W semantic). Stage 6
uses the shader selected by `PRODUCTION_SHADER` (flat fog in the command above).
Stages 7-11 add texture 1, larger texture, two draws, both screens, and texture 0
disabled, respectively. Named checkpoints precede the changed shader draws.
A timeout stops the run, so later stages are not tested. These comparisons narrow
the next experiment; they do not individually prove a root cause.

The packaged CXI completed all twelve stages in isolated New-mode Azahar.
The original nine-stage mode still compiles in a fresh output directory.
The shader declaration also matches the installed devkitPro cubemap example;
that example writes a full texture-output vector instead of separate components.

A separate full-game diagnostic uses `HLE_3DS_FLAT_SHADER=2` with
`HLE_3DS_GPU_LIGHT=0`: CPU lighting/skinning, simple shader outputs and no fog.
It preserves texture-1 UV scaling and existing input including experimental CPP.
This is a temporary diagnostic rendering tradeoff, not the release default or
hardware validation. Value 1 retains the previous branch-free fog variant; value
0 retains the production shader. The build rejects other values and GPU lighting
with either diagnostic variant.

### Hardware result and vector-write follow-up (b108)

The owner V1 hardware log completed stages 0-3, then timed out after stage 4
(`LAYOUT_COMPONENT_WRITES`). Stage 3's whole-vector export completed on the same
console. This isolates a reproducible failure in the partial-write variant; it
does not prove that all production paths are safe.

Current split builds log `SHADER_SPLIT_VECTOR_FIX_V2`: stage 4 now repeats the
working vector export, allowing stages 5-11 to execute. The original scalar-write
shader remains available with `EXTRA_CFLAGS=-DPROBE_REPRODUCE_COMPONENT_HANG`
(use a fresh OUT directory; this intentionally reintroduces the console stall).
For the follow-up use the game's corrected `vshader_flat.v.pica` as
PRODUCTION_SHADER, so stage 6 tests fog math plus a single packed-output export.
Both production and flat game shaders now assemble the packed coordinate in a
temporary register and export it with one MOV. The gameplay b108 build retains
the previously working safe shader; it does not enable this fog path.
