#!/usr/bin/env bash
# Format and lint the pui sources.
#
#   scripts/lint.sh            # check formatting + run clang-tidy (CI mode)
#   scripts/lint.sh --fix      # rewrite files in place, apply tidy fixes
#
# clang-tidy needs compile flags; we pass the Playdate C_API include and the
# simulator defines directly rather than depending on a compile_commands.json.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

# Locate the LLVM tools (Homebrew llvm@21, or whatever is on PATH).
for d in /opt/homebrew/opt/llvm@21/bin /opt/homebrew/opt/llvm/bin ""; do
  if [ -x "${d:+$d/}clang-format" ]; then
    CLANG_FORMAT="${d:+$d/}clang-format"
    CLANG_TIDY="${d:+$d/}clang-tidy"
    break
  fi
done
: "${CLANG_FORMAT:?clang-format not found (brew install llvm@21)}"

SDK="${PLAYDATE_SDK_PATH:-$HOME/Developer/PlaydateSDK}"
SOURCES=(src/pui/*.c src/pui/*.h example/*.c)
TIDY_FLAGS=(-- -std=gnu11 -DTARGET_EXTENSION=1 -DTARGET_SIMULATOR=1
  -I"$ROOT/src/pui" -I"$SDK/C_API")

FIX=0
[ "${1:-}" = "--fix" ] && FIX=1

if [ "$FIX" -eq 1 ]; then
  echo "==> clang-format --fix"
  "$CLANG_FORMAT" -i "${SOURCES[@]}"
  echo "==> clang-tidy --fix"
  "$CLANG_TIDY" --fix "${SOURCES[@]}" "${TIDY_FLAGS[@]}"
else
  echo "==> clang-format check"
  "$CLANG_FORMAT" --dry-run --Werror "${SOURCES[@]}"
  echo "==> clang-tidy"
  "$CLANG_TIDY" "${SOURCES[@]}" "${TIDY_FLAGS[@]}"
fi
echo "lint OK"
