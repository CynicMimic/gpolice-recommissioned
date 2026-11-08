#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cmake -S "$root" -B "$root/build" -DCMAKE_BUILD_TYPE="${GP_BUILD_TYPE:-RelWithDebInfo}"
cmake --build "$root/build" -j "${GP_BUILD_JOBS:-4}"
ctest --test-dir "$root/build" --output-on-failure
