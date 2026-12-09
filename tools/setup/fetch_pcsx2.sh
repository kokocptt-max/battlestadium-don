#!/usr/bin/env bash
# Fetches PCSX2 (if missing) at the pinned commit and applies the patches listed in
# patches/pcsx2/series. Safe to run repeatedly: a patch that is already applied is skipped.
# An empty series file is valid and applies nothing.
#
# The clone is shallow (only the pinned commit). Submodules: PCSX2 v2.8.2 has none (its
# dependencies come from a prebuilt package or from the build container), so none are initialised.
#
# --reset restores the pinned commit first (discarding local changes to the tracked
# files and untracked files).
#
# Usage, from any directory:  bash tools/setup/fetch_pcsx2.sh [--reset]
set -euo pipefail

PIN=fd9d310ccbb6b8b62c976da8886a3c8fd3a10ff3   # tag v2.8.2
REPO_URL=https://github.com/PCSX2/pcsx2.git
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
DIR=third_party/pcsx2

reset=0
for arg in "$@"; do
  case "$arg" in
    --reset) reset=1 ;;
    *)
      echo "usage: bash tools/setup/fetch_pcsx2.sh [--reset]" >&2
      exit 2
      ;;
  esac
done

# DIR is relative to the repository root.
cd "$ROOT"

if [[ ! -d "$DIR/.git" ]]; then
  mkdir -p "$DIR"
  git -C "$DIR" init -q
  git -C "$DIR" remote add origin "$REPO_URL"
  git -C "$DIR" fetch -q --depth 1 origin "$PIN"
  git -C "$DIR" checkout -q FETCH_HEAD
fi

if [[ $reset -eq 1 ]]; then
  git -C "$DIR" checkout -q -f "$PIN"
  git -C "$DIR" clean -fdq
fi

head="$(git -C "$DIR" rev-parse HEAD)"
if [[ "$head" != "$PIN" ]]; then
  echo "error: $DIR is at $head, expected $PIN. Run this script with --reset." >&2
  exit 1
fi

while IFS= read -r line || [[ -n "$line" ]]; do
  if [[ -z "$line" ]]; then
    continue
  fi
  if [[ "$line" == "0011-android-target-architecture.patch" ]]; then
    # Apply this after 0005, which edits the same CMake file. Exact replacements
    # avoid brittle unified-diff context across the ordered patch series.
    python3 - "$DIR/cmake/BuildParameters.cmake" <<'PY'
import pathlib
import sys

path = pathlib.Path(sys.argv[1])
text = path.read_text()

replacements = [
    (
        'if("${CMAKE_HOST_SYSTEM_PROCESSOR}" STREQUAL "x86_64" OR "${CMAKE_HOST_SYSTEM_PROCESSOR}" STREQUAL "amd64" OR\n'
        '   "${CMAKE_HOST_SYSTEM_PROCESSOR}" STREQUAL "AMD64" OR "${CMAKE_OSX_ARCHITECTURES}" STREQUAL "x86_64")',
        'set(PCSX2_TARGET_PROCESSOR "${CMAKE_SYSTEM_PROCESSOR}")\n'
        'if(NOT PCSX2_TARGET_PROCESSOR)\n'
        '\tset(PCSX2_TARGET_PROCESSOR "${CMAKE_HOST_SYSTEM_PROCESSOR}")\n'
        'endif()\n'
        'if(ANDROID AND ANDROID_ABI STREQUAL "arm64-v8a")\n'
        '\tset(PCSX2_TARGET_PROCESSOR "aarch64")\n'
        'endif()\n\n'
        'if("${PCSX2_TARGET_PROCESSOR}" STREQUAL "x86_64" OR "${PCSX2_TARGET_PROCESSOR}" STREQUAL "amd64" OR\n'
        '   "${PCSX2_TARGET_PROCESSOR}" STREQUAL "AMD64" OR "${CMAKE_OSX_ARCHITECTURES}" STREQUAL "x86_64")'
    ),
    ('if(NOT APPLE OR "${CMAKE_HOST_SYSTEM_PROCESSOR}" STREQUAL "x86_64")',
     'if(NOT APPLE OR "${PCSX2_TARGET_PROCESSOR}" STREQUAL "x86_64")'),
    ('elseif("${CMAKE_HOST_SYSTEM_PROCESSOR}" STREQUAL "arm64" OR "${CMAKE_HOST_SYSTEM_PROCESSOR}" STREQUAL "aarch64" OR',
     'elseif("${PCSX2_TARGET_PROCESSOR}" STREQUAL "arm64" OR "${PCSX2_TARGET_PROCESSOR}" STREQUAL "aarch64" OR'),
    ('message(STATUS "Building for Apple Silicon (ARM64).")',
     'message(STATUS "Building for ARM64 target (${PCSX2_TARGET_PROCESSOR}).")'),
    ('if(LINUX)\n\t\tdetect_page_size()',
     'if(LINUX AND NOT ANDROID)\n\t\tdetect_page_size()'),
    ('message(FATAL_ERROR "Unsupported architecture: ${CMAKE_HOST_SYSTEM_PROCESSOR}")',
     'message(FATAL_ERROR "Unsupported architecture: ${PCSX2_TARGET_PROCESSOR}")'),
]

if "set(PCSX2_TARGET_PROCESSOR "${CMAKE_SYSTEM_PROCESSOR}")" in text:
    print("already applied: 0011-android-target-architecture.patch")
    raise SystemExit(0)

for before, after in replacements:
    count = text.count(before)
    if count != 1:
        raise SystemExit(
            f"Android architecture patch refused: expected one exact match, found {count}: {before[:100]!r}"
        )
    text = text.replace(before, after, 1)

if "if(LINUX AND NOT ANDROID)" not in text or 'message(FATAL_ERROR "Unsupported architecture: ${PCSX2_TARGET_PROCESSOR}")' not in text:
    raise SystemExit("Android architecture patch validation failed")

path.write_text(text)
print("applied: 0011-android-target-architecture.patch")
PY
    continue
  fi
  patch="$ROOT/patches/pcsx2/$line"
  if git -C "$DIR" apply --recount --reverse --check "$patch" 2>/dev/null; then
    echo "already applied: $line"
  elif git -C "$DIR" apply --recount --check "$patch" 2>/dev/null; then
    git -C "$DIR" apply --recount "$patch"
    echo "applied: $line"
  else
    echo "DOES NOT APPLY: $line" >&2
    git -C "$DIR" apply --recount --check "$patch" || true
    exit 1
  fi
done < "$ROOT/patches/pcsx2/series"

exit 0
