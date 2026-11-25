#!/usr/bin/env bash
# Randomised equivalence test: the optimised vertex converter (w3d_citro3d_adapter.c) must match the reference
# implementation kept in 3ds-port/tests/adapter-equiv/old_adapter.c (colours within 1 rounding level).
# Runs both present-pass variants: HLE_3DS_GPU_CLIP=0 and =1 (the 3DS builds' setting; only it screens vertices
# against the near plane, which the cache-hit checks compare).
set -euo pipefail
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
CC="${CC:-gcc}"
R="$REPO/games/SLES-52541_v2.01/engine/render/3ds"
RR="$REPO/games/SLES-52541_v2.01/engine/render"
T="$REPO/3ds-port/tests/adapter-equiv"
OUT="$(mktemp -d)"; trap 'rm -rf "$OUT"' EXIT
for clip in 0 1; do
  echo "== HLE_3DS_GPU_CLIP=$clip"
  "$CC" -O1 -I"$R" -I"$RR" -DHLE_3DS_GPU_CLIP=$clip -Dw3d_citro3d_convert_mesh_range=old_mesh \
        -Dw3d_citro3d_convert_lit_range=old_lit -Dw3d_citro3d_convert_tris=old_tris -c "$T/old_adapter.c" -o "$OUT/old.o"
  "$CC" -O1 -I"$R" -I"$RR" -DHLE_3DS_GPU_CLIP=$clip "$T/equiv.c" "$R/w3d_citro3d_adapter.c" "$OUT/old.o" -lm -o "$OUT/equiv"
  "$OUT/equiv"
done
