#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
build="$root/build"
if [ "${1:-}" = --32 ]; then
    shift; build="$root/build32"
    set -- -DCMAKE_TOOLCHAIN_FILE="$root/cmake/linux-i686.cmake" "$@"
fi
cmake -S "$root" -B "$build" "$@" -DCMAKE_BUILD_TYPE="${GP_BUILD_TYPE:-RelWithDebInfo}"
cmake --build "$build" -j "${GP_BUILD_JOBS:-2}"
if [ "${GP_BUILD_TESTS:-1}" != 0 ]; then
    ctest --test-dir "$build" --output-on-failure
fi
