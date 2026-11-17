# Experimental Circle Pad Pro input

Old 3DS/XL can optionally use the infrared Circle Pad Pro. New hardware continues
to use libctru's native C-stick and ZL/ZR. No SDK installation is modified.

The accessory stick maps to the PS2 right stick with a radial deadzone and full
travel, without the New 3DS nub's extra gain. ZL/ZR map to L2/R2, accessory R to
R1. The D-pad becomes the PS2 digital pad while fresh accessory input is present.
SELECT shoulder and stick-click chords remain available. Without fresh input,
the original Old 3DS D-pad camera/modifier mapping returns automatically.

`hle/3ds/hle_3ds_cpp.c` owns a 4 KiB shared region and one optional `ir:USER`
session. The guest pad path polls a bounded receive queue; it never sleeps or
waits for an accessory event. Packets must pass framing, size and CRC validation.
Calibration records must have valid CRCs, centers and finite positive scales.
Only read-calibration and read-input accessory commands are issued; no accessory
calibration writes are implemented. No input received for 500 ms means neutral
accessory state. Lost connections are retried at most once a second. Exit closes
the session and releases its memory/handles.

A CIA needs **`ir:USER` in ServiceAccessControl**, in addition to the existing
services. A 3DSX launcher must grant that service; failure is optional and retains
the modifier controls. An older CIA manifest cannot gain access just because its
ELF contains this driver. The test manifest is
`3ds-port/probes/cpp-input/cpp-input.rsf`, unique ID `0xF5A37`.

## Standalone test

Run `make` in `3ds-port/probes/cpp-input` with devkitPro configured. This links the
production driver into a CPU-framebuffer-only 3DSX, independent of game data,
Citro3D and the current hardware game hang. It shows driver availability, fresh
calibrated input, axes and ZL/ZR/R. Wake the accessory with a shoulder button;
X retries the service connection, START exits. The test overwrites only its own
`sdmc:/cpp-input.log`. Test neutral, gradual stick travel, all three buttons,
disconnect, wake/reconnect and HOME/suspend/resume on an actual Old 3DS/XL.

Private CIA packaging used makerom 0.19 with:

```sh
makerom -f cia -o cpp-input.cia -elf cpp-input.elf \
  -rsf cpp-input.rsf -icon icon.smdh -banner banner.bnr \
  -exefslogo -target t -ignoresign
```

The icon/banner are locally generated diagnostic labels, not game assets.

## Evidence and limits (2026-11-17)

- Host protocol and transport tests pass, including wrapped/extended packets,
  corrupt CRCs and sizes, invalid calibration, active-low buttons, stale input,
  unavailable service, New-model bypass, idempotent init and cleanup.
- Pad mapping tests include CPP analog travel without nub gain, D-pad, shoulders
  and SELECT chords. Existing Old/New mapping assertions still pass.
- Native ARM11 compilation passes for auto and both forced model profiles.
- In isolated Azahar Old mode, the standalone 3DSX initializes `ir:USER`, obtains
  calibration and repeatedly reports fresh neutral stick/button packets.
- The integrated auto-profile game build links. Its Old-mode startup smoke ran
  to the configured 120-second host limit, rendered to present 1591 and reached
  virtual 65.62 s, then exited with code 0. The existing GPU watchdog falsely
  reports a stage-0 hang while waiting at the intentional exit screen; that is
  distinct from the hardware startup GPU timeout. Python checks: 11 pass.
- Physical accessory communication, analog feel, suspend/resume and CIA
  installation have **not** been tested. This is experimental support.

## Protocol provenance

This is an independent implementation of IPC and wire facts, not a copied driver.
The installed libctru headers were inspected first; they expose IRU/IRRST but no
IRUSER wrapper. References inspected:

- [3dbrew: Circle Pad Pro](https://3dbrew.org/wiki/Circle_Pad_Pro): request IDs,
  response IDs, packed 12-bit axes and active-low buttons.
- [IRUSER shared memory](https://3dbrew.org/wiki/IRUSER_Shared_Memory) and
  [IR services](https://3dbrew.org/wiki/IR_Services): IPC/shared-buffer protocol.
- [libctru IRUSER proposal #568](https://github.com/devkitPro/libctru/pull/568):
  cross-check of IPC command numbers and packet framing.
- [CPP example](https://github.com/tristangnl/Circle-Pad-Pro-3ds-homebrew-example):
  cross-check of calibration wire layout. Its Red Viper-derived implementation
  is not incorporated, and no claim of compatible licensing is made for it.

The receive descriptor ring, CRC and calibration decoding are isolated from the
3DS service layer so malformed-data behavior can be checked on a host.
