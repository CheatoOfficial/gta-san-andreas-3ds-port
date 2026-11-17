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
