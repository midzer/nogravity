#!/bin/bash
# Web build, everything a web server needs will be in build-web/dist
#
# usage: web/build.sh [Release|Debug|RelWithDebInfo]
#
# EMSDK - path of the Emscripten SDK (https://emscripten.org), ~/git/vendor/emsdk by default
# DATA  - the game's data, NOGRAVITY.RMX in the project's folder by default (see README.TXT)

set -e

TYPE="${1:-Release}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$ROOT/build-web"
DIST="$OUT/dist"
EMSDK="${EMSDK:-$HOME/git/vendor/emsdk}"
DATA="${DATA:-$ROOT/NOGRAVITY.RMX}"

if [ ! -f "$DATA" ]; then
	echo "The game's data is missing: $DATA" >&2
	exit 1
fi
mkdir -p "$DIST"

# Takes a while, but only once
if [ "$DATA" -nt "$DIST/NOGRAVITY.RMX.gz" ]; then
	(gzip -9 -n -c "$DATA" > "$OUT/data.tmp" && mv "$OUT/data.tmp" "$DIST/NOGRAVITY.RMX.gz") &
else
	true &
fi
PACKING=$!

# shellcheck disable=SC1091
source "$EMSDK/emsdk_env.sh" 2> /dev/null
emcmake cmake -S "$ROOT" -B "$OUT/$TYPE" -DCMAKE_BUILD_TYPE="$TYPE" > /dev/null
cmake --build "$OUT/$TYPE" -j"$(nproc)"
cp "$OUT/$TYPE"/nogravity.{js,wasm} "$DIST/"

wait "$PACKING"

# The page. The hashes make browsers keep the files until there are new ones.
hash() { cat "$@" | sha256sum | cut -c1-16; }
sed -e "s/@DATA_HASH@/$(hash "$DIST/NOGRAVITY.RMX.gz")/" \
    -e "s/@DATA_SIZE@/$(stat -L -c %s "$DATA")/" \
    -e "s/@GAME_HASH@/$(hash "$DIST"/nogravity.{js,wasm})/" \
    "$ROOT/web/page.js" > "$DIST/page.js"
SIZE="$(( ($(stat -c %s "$DIST/NOGRAVITY.RMX.gz" "$DIST"/nogravity.{js,wasm} | paste -sd+) + 500000) / 1000000 ))"
sed -e "s/@DOWNLOAD_SIZE@/$SIZE/" "$ROOT/web/index.html" > "$DIST/index.html"
cp "$ROOT"/web/{touch.js,icon.png,GPL-3.0.txt} "$DIST/"
cp "$ROOT/GNU.TXT" "$DIST/GPL-2.0.txt"
echo "Done, see $DIST"
