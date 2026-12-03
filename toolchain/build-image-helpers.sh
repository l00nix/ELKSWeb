#!/bin/sh
# Build optional, small-model image decoders independently of WebNX.
set -eu
: "${1:?Usage: build-image-helpers.sh DESTINATION_ROOT}"
base=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
dest=$1/lib/web
make -C "$base/helpers/still" elks
make -C "$base/helpers/png" elks
mkdir -p "$dest"
cp "$base/helpers/still/stilldecode.elks" "$dest/stilldecode"
cp "$base/helpers/png/pngdecode.elks" "$dest/pngdecode"
