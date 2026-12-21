#!/usr/bin/env bash
# Format and lint the pdui sources.
#
#   scripts/lint.sh            # check formatting + run clang-tidy (CI mode)
#   scripts/lint.sh --fix      # rewrite files in place, apply tidy fixes
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

# Homebrew does not link LLVM into PATH.
PATH="/opt/homebrew/opt/llvm@21/bin:/opt/homebrew/opt/llvm/bin:$PATH"

SDK="${PLAYDATE_SDK_PATH:-$HOME/Developer/PlaydateSDK}"
SOURCES=(src/pdui/*.[ch] src/pdui_test/*.[ch] example/*.[ch] tests/*.c)
TIDY_FLAGS=(-- -std=gnu11 -DTARGET_EXTENSION=1 -DTARGET_SIMULATOR=1
  -I"$ROOT/src/pdui" -I"$ROOT/src/pdui_test" -I"$SDK/C_API")

FIX=0
[ "${1:-}" = "--fix" ] && FIX=1

if [ "$FIX" -eq 1 ]; then
  echo "==> clang-format --fix"
  clang-format -i "${SOURCES[@]}"
  echo "==> clang-tidy --fix"
  clang-tidy --fix "${SOURCES[@]}" "${TIDY_FLAGS[@]}"
else
  echo "==> clang-format check"
  clang-format --dry-run --Werror "${SOURCES[@]}"
  echo "==> clang-tidy"
  clang-tidy "${SOURCES[@]}" "${TIDY_FLAGS[@]}"
fi
echo "lint OK"
