#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
build_dir=build
cmake_args=()
if [[ ${1:-} == --32 ]]; then
    shift
    build_dir=build32
    cmake_args+=(-DCMAKE_TOOLCHAIN_FILE="$PWD/cmake/linux-i686.cmake")
fi
mkdir -p "$build_dir"
exec 9>"$build_dir/build.lock"
flock 9
case ${1:-} in
    ""|--native)
        cmake -S . -B "$build_dir" -DCMAKE_BUILD_TYPE=Release "${cmake_args[@]}"
        cmake --build "$build_dir" --target woj-native-mission --parallel "${WOJ_BUILD_JOBS:-2}"
        ;;
    *)
        if [[ $build_dir == build32 ]]; then
            echo '--32 supports the native game only' >&2
            exit 2
        fi
        if [[ ${1:-} == --reference ]]; then shift; fi
        ./tools/prepare-core-source
        ./native/build.sh "$@"
        cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
        cmake --build build --target woj-recommissioned --parallel
        ;;
esac
