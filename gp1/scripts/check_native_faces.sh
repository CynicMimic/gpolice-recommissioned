#!/bin/bash
# Rewrite 2 check (9 December 2026; docs/FRAMERATE-REWRITES.md#rewrite-2--native-face-processing),
# kept for Rewrite 3 stage A2 (11 December 2026; docs/GPU-RESIDENT-GEOMETRY.md#stage-a2).
# Compares the lifted face processing 489434 with the native one on random
# inputs and times both, on x86-64 and i686, with the release compiler flags.
# The lifted bodies (489434 and the helpers it calls that src/native_faces.c
# inlines: 4C2414, 482180, 47F888, 4707BC, 471174) are copied from the ignored
# lift into .local/native-faces-check, which stays private.
#   scripts/check_native_faces.sh [CASES [SEED...]]   default 20000 cases, seeds 1 2
# CC32 overrides the i686 compiler (a worktree without the private toolchain
# can use the main checkout's tools/cc32).
set -euo pipefail
G=$(cd -- "$(dirname -- "$0")/.." && pwd -P)
R=$(dirname -- "$G")
OUT="$G/.local/native-faces-check"
RT="$G/third_party/pcrecomp/runtime"
CASES=${1:-20000}; shift || true
SEEDS=("${@:-1 2}"); [[ $# -eq 0 ]] && SEEDS=(1 2)
mkdir -p "$OUT"
LIFTED="$OUT/lifted_489434.c"
{
    echo '/* Copied by scripts/check_native_faces.sh from the lift (generated/). Private. */'
    echo '#define RECOMP_GENERATED_CODE'
    echo '#include "recomp_types.h"'
    echo 'int gp_model_oracle_enter(uint32_t entry, void (*body)(void));'
    echo '#ifdef RECOMP_LOCAL_REGS'
    echo '#define gp_model_oracle_enter(...) (RECOMP_REGS_OUT(), (gp_model_oracle_enter)(__VA_ARGS__))'
    echo '#endif'
    for f in 0048F2DC 0047F8B8 004D4988 004C2414 00482180 0047F888 004707BC 00471174; do echo "void sub_$f(void);"; done
    for f in 004C2414 00482180 0047F888 004707BC 00471174 00489434; do
        src=$(grep -l "^void sub_$f(void) {" "$G"/generated/recomp_*.c | head -n 1)
        [[ -n $src ]] || { echo "sub_$f not found in the lift" >&2; exit 1; }
        awk -v name="^void sub_$f\\\\(void\\\\) \\\\{" '$0 ~ name {p=1} p{print} p&&/^}/{exit}' "$src"
    done
} > "$LIFTED"
grep -q '^void sub_00489434(void) {' "$LIFTED" || { echo "sub_00489434 not found in the lift" >&2; exit 1; }
I=(-I"$RT/recomp32" -I"$RT/win32hle")
build() {   # build ARCH CC FLAGS...
    local arch=$1 cc=$2; shift 2
    local extra=(); [[ $arch == 32 ]] && extra=(-DRECOMP_FLAT_MEMORY)
    "$cc" "$@" -Wno-overflow "${I[@]}" -DRECOMP_LOCAL_REGS "${extra[@]}" -c "$LIFTED" -o "$OUT/lifted$arch.o"
    "$cc" "$@" -Wall -Wextra "${I[@]}" "${extra[@]}" -c "$G/src/native_faces.c" -o "$OUT/native$arch.o"
    "$cc" "$@" -Wall -Wno-overflow "${I[@]}" "${extra[@]}" -c "$G/tests/native_faces_harness.c" -o "$OUT/harness$arch.o"
    "$cc" "$@" "$OUT/harness$arch.o" "$OUT/lifted$arch.o" "$OUT/native$arch.o" -o "$OUT/harness$arch"
}
build 64 gcc -O3 -DNDEBUG -D_GNU_SOURCE
build 32 "${CC32:-$R/tools/cc32}" -m32 -march=pentium-m -mtune=generic -mfpmath=sse -O3 -DNDEBUG -D_GNU_SOURCE
status=0
for arch in 64 32; do
    for seed in "${SEEDS[@]}"; do
        printf '%s seed %s: ' "$([[ $arch == 64 ]] && echo x86-64 || echo i686)" "$seed"
        "$OUT/harness$arch" check "$CASES" "$seed" 2>/dev/null || status=1
    done
    [[ ${NO_TIME:-0} == 1 ]] || "$OUT/harness$arch" time
done
exit $status
