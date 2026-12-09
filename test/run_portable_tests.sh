#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
OUT=${TMPDIR:-/tmp}/raft360-portable-tests
mkdir -p "$OUT"
cc -std=c17 -Wall -Wextra -Werror -I"$ROOT/src3d" \
  "$ROOT/tests/test_gameplay.c" "$ROOT/src3d/gameplay.c" "$ROOT/src3d/math3d.c" \
  -lm -o "$OUT/test_gameplay"
cc -std=c17 -Wall -Wextra -Werror -I"$ROOT/src3d" \
  "$ROOT/tests/test_wave.c" "$ROOT/src3d/water.c" "$ROOT/src3d/math3d.c" \
  -lm -o "$OUT/test_wave"
"$OUT/test_gameplay"
"$OUT/test_wave"
cc -std=c17 -Wall -Wextra -Werror -I"$ROOT/src3d" \
  "$ROOT/tests/test_save.c" "$ROOT/src3d/savegame.c" "$ROOT/src3d/gameplay.c" "$ROOT/src3d/math3d.c" \
  -lm -o "$OUT/test_save"
"$OUT/test_save"
