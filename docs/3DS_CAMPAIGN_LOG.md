# Campaign log

Every unattended measurement this campaign produces, appended automatically by `3ds-work/auto-commit.ps1` and pushed to
`main`. One line per event: `DONE` results carry the frame timing and texture counters, `FAIL` lines name what did not
produce evidence, `STALL` lines record a run that had to be killed.

The full machine transcript lives in `3ds-work/auto-summary.txt` (git-ignored); this file is the durable, reviewable
digest. Analysis, verdicts and preset changes stay in the documents they belong to - `3DS_PRESETS.md`,
`3DS_VALIDATION.md`, `HANDOFF.md`.

<!-- results below are appended by the campaign -->
- 2026-12-12 03:27 FAIL auto-old-balanced: no session.log
- 2026-12-12 03:27 FAIL auto-old-min: no session.log
- 2026-12-12 03:27 DONE auto-new-busy5 | between-presents 32.6 ms | submit 5.0 ms | texture failures 0 | omissions 0 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 03:27 DONE auto-new-qual8 | between-presents 41.0 ms | submit 6.1 ms | texture failures 0 | omissions 0 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 03:27 [02:09:55] build ok: ps2rc-sa-b199-old-profile-emulator-only.cxi
- 2026-12-12 03:27 [02:17:25] DONE old-fresh-balanced | between-presents 41.2 | submit 6.1 | texfail 0 | omissions 0 | 2d-dropped 0 | 3DS resources: old_profile=1 new_hardware=0 heap_KiB=44324 linear_KiB=8192
- 2026-12-12 03:27 [02:25:00] DONE old-fresh-min | between-presents 35.7 | submit 5.3 | texfail 0 | omissions 0 | 2d-dropped 0 | 3DS resources: old_profile=1 new_hardware=0 heap_KiB=44324 linear_KiB=8192
- 2026-12-12 03:27 [02:32:35] DONE auto-perf-mip | between-presents 33.5 | submit 6.7 | texfail 0 | omissions 0 | 2d-dropped 0 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 03:27 [02:40:11] DONE auto-perf-water | between-presents 33.5 | submit 5.8 | texfail 0 | omissions 0 | 2d-dropped 0 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 03:27 [02:47:46] DONE auto-perf-mipwater | between-presents 33.5 | submit 6.7 | texfail 0 | omissions 0 | 2d-dropped 0 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 03:27 [02:55:21] DONE auto-new-busy8 | between-presents 32.5 | submit 5.0 | texfail 0 | omissions 0 | 2d-dropped 0 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 03:27 [03:02:56] DONE old-fresh-balanced2 | between-presents 41.2 | submit 6.1 | texfail 0 | omissions 0 | 2d-dropped 0 | 3DS resources: old_profile=1 new_hardware=0 heap_KiB=44324 linear_KiB=8192
- 2026-12-12 03:27 [03:10:31] DONE auto-new-qual10 | between-presents 34.4 | submit 5.9 | texfail 0 | omissions 0 | 2d-dropped 0 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 03:27 [03:18:32] DONE auto-new-qual10b | between-presents 34.8 | submit 5.3 | texfail 0 | omissions 0 | 2d-dropped 0 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 03:27 [03:20:12] FAIL auto-perf-control: no session.log after the run
- 2026-12-12 03:33 [03:32:13] DONE auto-perf-control | between-presents 34.8 | submit 5.3 | texfail 0 | omissions 0 | 2d-dropped 0 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 03:39 [03:39:48] DONE regress-1212-0332 | between-presents 33.5 | submit 5.8 | texfail 0 | omissions 0 | 2d-dropped 0 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 03:47 [03:47:54] DONE sweep-wide-long | between-presents 31.8 | submit 5.4 | texfail 0 | omissions 0 | 2d-dropped 0 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 03:56 [03:55:30] DONE sweep-wide-short | between-presents 32.9 | submit 6.7 | texfail 0 | omissions 0 | 2d-dropped 0 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 04:04 [04:03:05] DONE sweep-wide-pop15 | between-presents 31.8 | submit 5.4 | texfail 0 | omissions 0 | 2d-dropped 0 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 04:14 [04:12:41] DONE auto-new-qual10b | route-window mean 42.36 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=38 detail=62 drive=45 shadows=on peds=10 traffic=10 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 04:22 [04:20:16] DONE sweep-wide-long | route-window mean 42.46 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=42 detail=66 drive=50 shadows=on peds=10 traffic=10 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 04:28 [04:27:51] DONE sweep-wide-short | route-window mean 40.45 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=36 detail=60 drive=42 shadows=on peds=10 traffic=10 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 04:36 [04:35:27] DONE sweep-wide-pop15 | route-window mean 42.65 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=38 detail=62 drive=45 shadows=on peds=15 traffic=15 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 04:44 [04:43:02] DONE sweep-wide-noshadow | route-window mean 41.99 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=38 detail=62 drive=45 shadows=off peds=10 traffic=10 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 04:44 [04:44:12] FAIL regress-1212-0443: no session.log after the run
- 2026-12-12 04:50 [04:48:39] FAIL regress-1212-0448: no session.log after the run
- 2026-12-12 05:01 [05:00:24] DONE b201-verify-wide | route-window mean 40.45 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=36 detail=60 drive=42 shadows=on peds=10 traffic=10 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 05:09 [05:07:59] DONE b201-wide-lowtex | route-window mean 40.45 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=36 detail=60 drive=42 shadows=on peds=10 traffic=10 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 05:15 [05:15:35] DONE b201-wide-drive0 | route-window mean 40.43 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=36 detail=60 drive=off shadows=on peds=10 traffic=10 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 05:23 [05:23:10] DONE b201-wide-pop25 | route-window mean 47.23 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=36 detail=60 drive=42 shadows=on peds=25 traffic=25 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 05:31 [05:30:45] DONE b201-wide-noshadow | route-window mean 40.4 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=36 detail=60 drive=42 shadows=off peds=10 traffic=10 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 05:40 [05:38:21] DONE b201-wide-mip | route-window mean 40.45 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=36 detail=60 drive=42 shadows=on peds=10 traffic=10 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 05:46 [05:45:56] DONE b201-old-wide | route-window mean 51.76 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=20 detail=45 drive=30 shadows=on peds=10 traffic=10 | 3DS resources: old_profile=1 new_hardware=0 heap_KiB=44324 linear_KiB=8192
- 2026-12-12 05:49 [05:48:06] FAIL regress-1212-0546: no session.log after the run
- 2026-12-12 05:59 [05:59:22] DONE b201-ctl-perf | route-window mean 39.77 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=30 detail=55 drive=30 shadows=off peds=0 traffic=0 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 06:07 [06:06:58] DONE b201-view34 | route-window mean 40.22 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=34 detail=58 drive=40 shadows=on peds=10 traffic=10 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 06:15 [06:14:33] DONE b201-view32 | route-window mean 39.1 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=32 detail=56 drive=38 shadows=on peds=10 traffic=10 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 06:23 [06:22:08] DONE old2-pop10 | route-window mean 50.02 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=18 detail=45 drive=30 shadows=off peds=10 traffic=10 | 3DS resources: old_profile=1 new_hardware=0 heap_KiB=44324 linear_KiB=8192
- 2026-12-12 06:31 [06:29:44] DONE old2-pop15 | route-window mean 60.47 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=18 detail=45 drive=30 shadows=off peds=15 traffic=15 | 3DS resources: old_profile=1 new_hardware=0 heap_KiB=44324 linear_KiB=8192
- 2026-12-12 06:37 [06:37:19] DONE old2-pop25 | route-window mean 69.82 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=18 detail=45 drive=30 shadows=off peds=25 traffic=25 | 3DS resources: old_profile=1 new_hardware=0 heap_KiB=44324 linear_KiB=8192
- 2026-12-12 06:45 [06:44:54] DONE old2-view22 | route-window mean 50.21 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=22 detail=45 drive=30 shadows=off peds=10 traffic=10 | 3DS resources: old_profile=1 new_hardware=0 heap_KiB=44324 linear_KiB=8192
- 2026-12-12 06:53 [06:52:29] DONE old2-view26 | route-window mean 51.15 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=26 detail=45 drive=30 shadows=off peds=10 traffic=10 | 3DS resources: old_profile=1 new_hardware=0 heap_KiB=44324 linear_KiB=8192
- 2026-12-12 06:55 [06:54:10] FAIL regress-1212-0652: no session.log after the run
- 2026-12-12 07:31 [07:30:40] DONE soak-new-30 | route-window mean 40.45 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=36 detail=60 drive=42 shadows=on peds=10 traffic=10 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 08:01 [08:01:16] DONE soak-old-30 | route-window mean 50.22 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=22 detail=45 drive=30 shadows=off peds=10 traffic=10 | 3DS resources: old_profile=1 new_hardware=0 heap_KiB=44324 linear_KiB=8192
- 2026-12-12 08:09 [08:08:51] DONE soak-new-ctl | route-window mean 39.79 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=30 detail=55 drive=30 shadows=off peds=0 traffic=0 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 09:40 [09:39:30] DONE old3-mip | route-window mean 50.02 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=18 detail=45 drive=30 shadows=off peds=10 traffic=10 | 3DS resources: old_profile=1 new_hardware=0 heap_KiB=44324 linear_KiB=8192
- 2026-12-12 08:23 [08:22:43] DONE regress-1212-0815 | route-window mean 38.15 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=30 detail=55 drive=30 shadows=off peds=0 traffic=0 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 08:38 [08:36:33] DONE old3-view14 | route-window mean 47.52 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=14 detail=45 drive=30 shadows=off peds=10 traffic=10 | 3DS resources: old_profile=1 new_hardware=0 heap_KiB=44324 linear_KiB=8192
- 2026-12-12 08:50 [08:49:08] DONE old3-view16 | route-window mean 48.08 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=16 detail=45 drive=30 shadows=off peds=10 traffic=10 | 3DS resources: old_profile=1 new_hardware=0 heap_KiB=44324 linear_KiB=8192
- 2026-12-12 09:02 [09:01:44] DONE old3-view18b | route-window mean 50.02 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=18 detail=45 drive=30 shadows=off peds=10 traffic=10 | 3DS resources: old_profile=1 new_hardware=0 heap_KiB=44324 linear_KiB=8192
- 2026-12-12 09:16 [09:14:19] DONE old3-peds5 | route-window mean 49.36 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=18 detail=45 drive=30 shadows=off peds=5 traffic=5 | 3DS resources: old_profile=1 new_hardware=0 heap_KiB=44324 linear_KiB=8192
- 2026-12-12 09:28 [09:26:55] DONE old3-texfull | route-window mean 50.02 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=18 detail=45 drive=30 shadows=off peds=10 traffic=10 | 3DS resources: old_profile=1 new_hardware=0 heap_KiB=44324 linear_KiB=8192
- 2026-12-12 09:48 [09:47:06] DONE regress-1212-0939 | route-window mean 39.79 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=30 detail=55 drive=30 shadows=off peds=0 traffic=0 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61728 linear_KiB=23552
- 2026-12-12 09:56 [09:56:12] FAIL regress-1212-0949: no session.log after the run
- 2026-12-12 10:10 [10:09:41] DONE hist-new-wide | route-window mean 40.43 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=36 detail=60 drive=42 shadows=on peds=10 traffic=10 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61724 linear_KiB=23552
- 2026-12-12 10:19 [10:17:21] DONE hist-new-perf | route-window mean 39.76 ms over 25 windows | texfail 0 | omissions 0 | 2d-dropped 0 | cfg draw=30 detail=55 drive=30 shadows=off peds=0 traffic=0 | 3DS resources: old_profile=1 new_hardware=1 heap_KiB=61724 linear_KiB=23552
