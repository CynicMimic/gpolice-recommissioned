#!/bin/sh
set -eu
base=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
mkdir -p "$base/build"
exec 9>"$base/build/core.lock"
flock 9
exec python3 "$base/build_core.py" "$@"
