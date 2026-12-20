#!/usr/bin/env bash
# Build and run the host-side tests (no Simulator needed).
set -euo pipefail
cd "$(dirname "$0")/.."
SDK="${PLAYDATE_SDK_PATH:-$HOME/Developer/PlaydateSDK}"
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
cc -std=gnu11 -g -Wall -Wextra -Wdouble-promotion -Werror=switch \
  -fsanitize=address,undefined -DTARGET_EXTENSION=1 -DTARGET_SIMULATOR=1 \
  -Isrc/pui -I"$SDK/C_API" src/pui/*.c tests/test_pui.c -lm -o "$OUT/test_pui"
"$OUT/test_pui" "$@"
