#!/bin/sh
# Stage shared pages and the network-only convenience helper.
set -eu
: "${1:?Usage: stage-runtime.sh DESTINATION_ROOT}"
base=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
sh "$base/toolchain/stage-web-data.sh" "$1"
mkdir -p "$1/bin"
cp "$base/share/webnet" "$1/bin/webnet"
chmod 755 "$1/bin/webnet"
