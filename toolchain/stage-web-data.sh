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
    cp "$base/man/$client.1" "$dest/lib/man1/"
done
