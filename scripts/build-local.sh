#!/usr/bin/env bash
# A4: One-command local build script (bring your own legally dumped game + firmware).
# Produces an installable PS4 fake-PKG locally without uploading game data anywhere.
#
# Usage:
#   scripts/build-local.sh <path-to-recomp-dir> [out-dir] [icon0.png]
#
# Environment:
#   OPENORBIS       OpenOrbis SDK root (default: /opt/pacbrew/ps4/openorbis)
#   PS4_SYSROOT     ps4-kit sysroot with libc-overlay, libc++ 21, libz
#   PS4_MESA_BUILD  ps4-kit Mesa/RADV build directory
#   UV_SDL3_INCLUDE Path to SDL 3.4.20 include/ directory
#   UV_ZLIB_INCLUDE Path to zlib 1.3.1 source/include directory
#   UV_TITLE_ID     PS4 title ID (default: UVIT00100)
#   UV_VERSION      Package version XX.YY (default: 00.01)
set -euo pipefail

if [ "$#" -lt 1 ] || [ "$#" -gt 3 ]; then
    echo "usage: $0 <path-to-recomp-dir> [out-dir] [icon0.png]" >&2
    exit 1
fi

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
RECOMP_DIR="$(readlink -f "$1")"
OUT_DIR="$(readlink -f "${2:-$ROOT/out}")"
ICON_PNG="${3:-}"
TITLE_ID="${UV_TITLE_ID:-UVIT00100}"
VERSION="${UV_VERSION:-00.01}"

OPENORBIS="${OPENORBIS:-/opt/pacbrew/ps4/openorbis}"
PS4_SYSROOT="${PS4_SYSROOT:-$HOME/ps4kit-build/sysroot}"
PS4_MESA_BUILD="${PS4_MESA_BUILD:-$HOME/ps4kit-build/build/mesa}"

[ -d "$RECOMP_DIR" ] || { echo "missing recomp directory: $RECOMP_DIR" >&2; exit 1; }
[ -f "$ROOT/upstream/ps4-kit/ps4-kit.cmake" ] || { echo "run scripts/fetch-upstreams.sh first" >&2; exit 1; }
[ -d "$ROOT/src/core" ] || { echo "run scripts/import-abyssport.sh first" >&2; exit 1; }
[ -n "${UV_SDL3_INCLUDE:-}" ] || { echo "set UV_SDL3_INCLUDE to SDL 3.4.20 include/" >&2; exit 1; }
[ -n "${UV_ZLIB_INCLUDE:-}" ] || { echo "set UV_ZLIB_INCLUDE to zlib 1.3.1 directory" >&2; exit 1; }

BUILD_DIR="$ROOT/build-local"
cmake -S "$ROOT" -B "$BUILD_DIR" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$ROOT/upstream/ps4-kit/toolchain/ps4-kit-toolchain.cmake" \
    -DUV_RECOMP_DIR="$RECOMP_DIR" \
    -DUV_SDL3_INCLUDE="$UV_SDL3_INCLUDE" \
    -DUV_ZLIB_INCLUDE="$UV_ZLIB_INCLUDE" \
    -DUV_PS4_SYSROOT="$PS4_SYSROOT" \
    -DPS4_MESA_BUILD="$PS4_MESA_BUILD" \
    -DPS4_KIT_NETFS=OFF \
    -DUV_BUILD_APP=ON

ninja -C "$BUILD_DIR" uncharted_vita uncharted_vita_eboot

mkdir -p "$OUT_DIR"
if [ -n "$ICON_PNG" ]; then
    "$ROOT/scripts/package-probe.sh" "$BUILD_DIR/uncharted_vita_eboot/eboot.bin" \
        "$TITLE_ID" "Uncharted: Golden Abyss" "$VERSION" "UVGA0100" "$OUT_DIR" "$ICON_PNG"
else
    "$ROOT/scripts/package-probe.sh" "$BUILD_DIR/uncharted_vita_eboot/eboot.bin" \
        "$TITLE_ID" "Uncharted: Golden Abyss" "$VERSION" "UVGA0100" "$OUT_DIR"
fi
