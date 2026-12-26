#!/bin/sh
# Stage one set of pages for both browsers. Each runtime asset is installed once.
set -eu
: "${1:?Usage: stage-web-data.sh DESTINATION_ROOT}"
base=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
dest=$1
mkdir -p "$dest/lib/web"
cp "$base/share/welcome.htm" "$dest/lib/web/welcome.htm"
cp "$base/share/color.htm" "$dest/lib/web/color.htm"
cp "$base/share/keys.htm" "$dest/lib/web/keys.htm"
cp "$base/share/memory.htm" "$dest/lib/web/memory.htm"
cp "$base/share/elksweb.gif" "$base/share/elkswebc.gif" "$base/share/chart.gif" \
   "$base/share/nanox/webnx.gif" "$dest/lib/web/"
mkdir -p "$dest/lib/man1"
cp "$base/man/web.1" "$dest/lib/man1/"
