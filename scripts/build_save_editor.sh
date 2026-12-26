#!/usr/bin/env bash
# Builds build-switch/totk_save_editor.nro. Arguments go to CMake, for example
# -DTOTK_NXLINK_DEBUG=ON.
set -euo pipefail

export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
PROJECT_DIR="$(cd "$(dirname "$0")/.." && pwd)"

# On Windows, devkitPro's tools lose every environment variable when another
# MSYS2 shell, such as Git Bash, starts them. Continue in devkitPro's own shell.
tools="$DEVKITPRO/msys2/usr/bin"
if [[ -x "$tools/bash.exe" && -z "${IN_DEVKITPRO_SHELL:-}" ]]; then
  exec "$tools/env.exe" IN_DEVKITPRO_SHELL=1 DEVKITPRO="$DEVKITPRO" TOTK_BUILD_JOBS="${TOTK_BUILD_JOBS:-4}" \
    ${SOURCE_DATE_EPOCH:+SOURCE_DATE_EPOCH="$SOURCE_DATE_EPOCH"} \
    "$tools/bash.exe" "$PROJECT_DIR/scripts/build_save_editor.sh" "$@"
fi
export PATH="$tools:$DEVKITPRO/tools/bin:$DEVKITPRO/devkitA64/bin:$PATH"
BUILD_DIR="$PROJECT_DIR/build-switch"

fail() { echo "$*" >&2; exit 1; }
[[ "$PROJECT_DIR" != *" "* ]] || fail "The project must be in a folder without spaces in its path."
[[ -f "$DEVKITPRO/cmake/Switch.cmake" ]] || fail "devkitPro was not found at $DEVKITPRO; set DEVKITPRO."
grep -q atlasSrcX "$PROJECT_DIR/lib/borealis/library/include/borealis/views/image.hpp" 2>/dev/null ||
  fail "Borealis is missing or unpatched; see Building in README.md."

mkdir -p "$BUILD_DIR/tmp"
export TMP="$BUILD_DIR/tmp" TEMP="$BUILD_DIR/tmp" TMPDIR="$BUILD_DIR/tmp"

cmake -S "$PROJECT_DIR" -B "$BUILD_DIR" -G "Unix Makefiles" \
  -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/cmake/Switch.cmake" \
  -DPLATFORM_SWITCH=ON -DCMAKE_BUILD_TYPE=Release "$@"
cmake --build "$BUILD_DIR" --target totk_save_editor.nro -j "${TOTK_BUILD_JOBS:-4}"

# Keeps the code and result of recent builds, so a good one can be found again.
backups="$PROJECT_DIR/releases/build-backups"
snapshot="$backups/$(date +%Y%m%d-%H%M%S)"
mkdir -p "$snapshot"
cp -r "$PROJECT_DIR/source" "$PROJECT_DIR/include" "$PROJECT_DIR/CMakeLists.txt" "$BUILD_DIR/totk_save_editor.nro" "$snapshot/"
find "$backups" -mindepth 1 -maxdepth 1 -type d -name '20*-*' | sort | head -n -30 |
  while read -r old; do rm -rf "$old"; done

echo "Built $BUILD_DIR/totk_save_editor.nro"
