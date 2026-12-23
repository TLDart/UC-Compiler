#!/bin/sh
set -eu
if [ "$#" -eq 0 ]; then
    echo "Usage: $0 input.uc [option]" >&2
    exit 2
fi
exec 0< "$1"
shift
cd "$(dirname "$0")/.."
make -s uccompiler >&2
exec ./uccompiler "$@"
