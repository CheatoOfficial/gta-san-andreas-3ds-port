#!/usr/bin/env bash
# Synthetic stdio/close failure test of the real memory-card core and 3DS file layer.
set -euo pipefail
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
"${CC:-gcc}" -O1 -g -std=gnu11 -Wall -Wno-unused-function -Wno-format-truncation \
  -I"$REPO/hle/core" -I"$REPO/runtime" -I"$REPO/tests/cfg/3ds_backend_stubs" \
  "$REPO/tests/memcard/mc_close_failure.c" "$REPO/hle/core/hle_memcard.c" -o "$OUT/mcclose"
"$OUT/mcclose" "$OUT/card"
