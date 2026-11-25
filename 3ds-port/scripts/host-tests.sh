#!/usr/bin/env bash
# Host-side (x86) unit tests for the 3DS layer: no 3DS toolchain, no game data, no emulator.
# Needs only gcc (or $CC) and a POSIX shell (Linux, WSL, macOS or devkitPro/MSYS2 on Windows).
set -euo pipefail
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
CC="${CC:-gcc}"
OUT="$(mktemp -d)"; trap 'rm -rf "$OUT"' EXIT
R="$REPO/games/SLES-52541_v2.01/engine/render"
T="$REPO/tests/cfg"
CF=(-O1 -std=gnu11 -Wall -Wno-unused-function "-I$R" "-I$R/3ds" "-I$REPO/hle/3ds")
fail=0
run() { # name, sources...
  local name="$1"; shift
  if "$CC" "${CF[@]}" "$@" "$REPO/hle/3ds/hle_3ds_profile.c" -lm -o "$OUT/$name" 2>"$OUT/$name.err" && "$OUT/$name" >"$OUT/$name.out" 2>&1; then
    echo "PASS  $name"
  else
    echo "FAIL  $name"; sed -n 1,12p "$OUT/$name.err" "$OUT/$name.out" 2>/dev/null; fail=1
  fi
}
run pad_map        -I"$T/stubs" "$T/pad3ds_main.c" "$REPO/hle/3ds/hle_3ds_padmap.c"
run cpp_protocol   "$T/cpp_3ds_main.c"
run audio_packets -I"$REPO/games/SLES-52541_v2.01/engine/sound/3ds" "$T/audio_3ds_packet_main.c"
run clock_exact "$T/clock_3ds_main.c"
run profiler_clock -O2 -fwhole-program -DHLE_3DS \
    -I"$T/prof_clock_stubs" -I"$REPO/hle/core" -I"$REPO/runtime" "$T/prof_clock_3ds_main.c"
HLE_PROF_TEST_OUT="$OUT/synthetic-prof.bin" run profiler_capture -O2 -fwhole-program -DHLE_3DS \
    -I"$T/prof_clock_stubs" -I"$REPO/hle/core" -I"$REPO/runtime" "$T/profiler_capture_3ds_main.c"
run frame_matrix -O2 -fwhole-program -DHLE_3DS -I"$REPO/hle/core" -I"$REPO/runtime" "$T/frame_ltm_3ds_main.c"
run spu2_mix_limit -I"$REPO/audio" "$T/spu2_mix_limit_main.c" "$REPO/audio/spu2_lite.c"
run spu2_voice_selection -I"$REPO/audio" "$T/spu2_voice_selection_main.c"
run spu2_adpcm -O2 -fno-strict-aliasing -I"$REPO/audio" "$T/spu2_adpcm_main.c" "$REPO/audio/spu2_lite.c"
run cpp_transport -I"$T/cpp_stubs" "$T/cpp_transport_3ds_main.c" "$REPO/hle/3ds/hle_3ds_cpp.c"
run profile_plan -DHLE_3DS_AUTO_MODEL=1 "$T/profile_3ds_main.c"
run heap_startup -DHLE_3DS_AUTO_MODEL=1 -I"$T/3ds_heap_stubs" "$T/heap_3ds_main.c" "$REPO/hle/3ds/hle_3ds_heaps.c"
run lighting_prepare -O2 -fno-fast-math -frounding-math -ffp-contract=off "$T/lighting_3ds_prepare_main.c" "$R/3ds/w3d_citro3d_adapter.c"
run lighting_prepare_debug -O2 -DHLE_3DS_LIGHTING_DEBUG=1 "$T/lighting_3ds_prepare_main.c" "$R/3ds/w3d_citro3d_adapter.c"
run homogeneous    "$T/homogeneous_3ds_main.c"
run gpu_clip_fog   "$T/gpu_clip_fog_3ds_main.c"
run fog_linear     "$T/fog_linear_3ds_main.c"
run screen         -DHLE_3DS_GPU_CLIP=1 -fno-fast-math "$T/screen_3ds_main.c" "$R/3ds/w3d_citro3d_adapter.c"
run texture_layout "$T/texture_3ds_layout_main.c"
run texture_cache -I"$T/3ds_texture_stubs" -I"$R/psp" "$T/texture_3ds_cache_main.c" "$R/3ds/hle_3ds_texture.c" "$R/psp/texconv.c"
run texture_cache_old -DHLE_3DS_OLD_MODEL=1 -I"$T/3ds_texture_stubs" -I"$R/psp" "$T/texture_3ds_cache_main.c" "$R/3ds/hle_3ds_texture.c" "$R/psp/texconv.c"
run texture_cache_auto -DHLE_3DS_AUTO_MODEL=1 -I"$T/3ds_texture_stubs" -I"$R/psp" "$T/texture_3ds_cache_main.c" "$R/3ds/hle_3ds_texture.c" "$R/psp/texconv.c"
run backend_world  -I"$T/3ds_backend_stubs" "$T/backend_3ds_world_main.c" "$R/3ds/w3d_citro3d_backend.c" \
                   "$R/3ds/w3d_citro3d_adapter.c" "$T/3ds_backend_stubs/platform_stubs.c"
run backend_old3ds -DHLE_3DS_OLD_MODEL=1 -I"$T/3ds_backend_stubs" "$T/backend_3ds_world_main.c" "$R/3ds/w3d_citro3d_backend.c" \
                   "$R/3ds/w3d_citro3d_adapter.c" "$T/3ds_backend_stubs/platform_stubs.c"
run backend_budget -DHLE_3DS_OLD_MODEL=1 -DW3D_C3D_STATIC_VERT_BUDGET=3 -I"$T/3ds_backend_stubs" \
                   "$T/backend_3ds_budget_main.c" "$R/3ds/w3d_citro3d_backend.c" "$R/3ds/w3d_citro3d_adapter.c" "$T/3ds_backend_stubs/platform_stubs.c"
run backend_distance -DHLE_3DS_OLD_MODEL=1 -DW3D_C3D_STATIC_VERT_BUDGET=3 -I"$T/3ds_backend_stubs" \
                   "$T/backend_3ds_distance_main.c" "$R/3ds/w3d_citro3d_backend.c" "$R/3ds/w3d_citro3d_adapter.c" "$T/3ds_backend_stubs/platform_stubs.c"
run backend_mid_geometry -DHLE_3DS_AUTO_MODEL=1 -I"$T/3ds_backend_stubs" \
                   "$T/backend_3ds_mid_geometry_main.c" "$R/3ds/w3d_citro3d_backend.c" "$R/3ds/w3d_citro3d_adapter.c" "$T/3ds_backend_stubs/platform_stubs.c"
run cache_safety -DHLE_3DS_GPU_CLIP=1 -fno-fast-math -ffp-contract=off -I"$T/3ds_backend_stubs" \
                   "$T/cache_safety_3ds_main.c" "$R/3ds/w3d_citro3d_backend.c" "$T/3ds_backend_stubs/platform_stubs.c"
if bash "$REPO/3ds-port/scripts/mcfs-checks.sh" >"$OUT/mcfs.out" 2>&1; then
  echo "PASS  mcfs_close_errors"
else
  echo "FAIL  mcfs_close_errors"; head -20 "$OUT/mcfs.out"; fail=1
fi
exit $fail
