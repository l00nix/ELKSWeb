#!/bin/sh
# Stage into a fresh root. A single client never needs the other client's files.
set -eu
: "${1:?Usage: stage-web-data.sh DESTINATION_ROOT [web|webnx|both]}"
base=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
dest=$1
case ${2:-both} in
    web|webnx) clients=$2 ;;
    both) clients="web webnx" ;;
    *) echo "Expected web, webnx or both" >&2; exit 2 ;;
esac
mkdir -p "$dest/lib/man1"
for client in $clients; do
    dir="$dest/lib/$client"
    mkdir -p "$dir"
    if [ "$client" = web ]; then
        cp "$base/share/welcome.htm" "$base/share/elksweb.gif" "$dir/"
        cp "$base/share/elkswebc.gif" "$dir/"
    else
        cp "$base/share/nanox/welcome.htm" "$base/share/nanox/webnx.gif" "$dir/"
    fi
    # Resolve common help links when staging each independent package.
    sed "s|/lib/web/|/lib/$client/|g; s|man web<|man $client<|g" "$base/share/keys.htm" > "$dir/keys.htm"
    cp "$base/man/$client.1" "$dest/lib/man1/"
done
