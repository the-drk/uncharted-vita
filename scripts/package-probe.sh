#!/usr/bin/env bash
# Package an uncharted-vita PS4 eboot.bin into an installable fake-PKG using ps4-kit's make-pkg.sh.
#
#   scripts/package-probe.sh <eboot.bin> <TITLE_ID> <title> <version XX.YY> <content-label> <out-dir> [icon0.png]
#
# Example:
#   scripts/package-probe.sh build/uv_d1_boot_eboot/eboot.bin UVIT00001 "UV D1 Boot" 00.01 UVD1BOOT out
set -euo pipefail

if [ "$#" -lt 6 ] || [ "$#" -gt 7 ]; then
    echo "usage: $0 <eboot.bin> <TITLE_ID> <title> <version XX.YY> <content-label> <out-dir> [icon0.png]" >&2
    exit 1
fi

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
EBOOT="$1"
TITLE_ID="$2"
TITLE="$3"
VERSION="$4"
LABEL="$5"
OUT_DIR="$6"
ICON_PNG="${7:-}"

PS4_KIT="${PS4_KIT:-$ROOT/upstream/ps4-kit}"
[ -f "$EBOOT" ] || { echo "missing eboot: $EBOOT" >&2; exit 1; }
[ -f "$PS4_KIT/scripts/make-pkg.sh" ] || { echo "missing ps4-kit make-pkg.sh at $PS4_KIT; run scripts/fetch-upstreams.sh" >&2; exit 1; }

STAGE="$(mktemp -d "${TMPDIR:-/tmp}/uv-pkg-stage.XXXXXX")"
trap 'rm -rf "$STAGE"' EXIT

mkdir -p "$STAGE/sce_sys" "$OUT_DIR"
cp "$EBOOT" "$STAGE/eboot.bin"

if [ -n "$ICON_PNG" ]; then
    [ -f "$ICON_PNG" ] || { echo "missing icon: $ICON_PNG" >&2; exit 1; }
    cp "$ICON_PNG" "$STAGE/sce_sys/icon0.png"
elif command -v rsvg-convert >/dev/null 2>&1; then
    rsvg-convert -w 512 -h 512 "$ROOT/assets/uncharted-vita-icon.svg" -o "$STAGE/sce_sys/icon0.png"
elif command -v convert >/dev/null 2>&1; then
    convert -background "#1a222c" "$ROOT/assets/uncharted-vita-icon.svg" -resize 512x512 "$STAGE/sce_sys/icon0.png"
else
    echo "no icon0.png provided and neither rsvg-convert nor convert is installed" >&2
    exit 1
fi

NO_RIGHT_SPRX=1 bash "$PS4_KIT/scripts/make-pkg.sh" "$STAGE" "$TITLE_ID" "$TITLE" "$VERSION" "$LABEL" "$OUT_DIR"
