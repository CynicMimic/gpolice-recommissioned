# Cooperative guest thread scheduling

The original sound worker's `0x4A8F85 → 0x4A8EAD` loop and movie timer loops
inside `0x4DB6E0` can poll shared flags without calling a Windows API. The HLE
host holds one machine mutex while executing guest code. Without generated
scheduling points, such a loop prevents the thread that changes its flag from
running. Captured examples are in `local/menu-probe-hang-gdb/run.log` and
`local/movie-probe-hang-gdb/run.log`.

The advanced and linear generators now share probes before backward/self
branches and calls, computed transfers, and computed returns. The linear
generator's special rewritten call/jump pair also probes when it closes a
cycle. The normal interval is 65,536 probes; a conditional branch can probe
even when its condition is false. The hook only hands off when another guest
thread is waiting.

The HLE context now preserves all modeled shared CPU registers: general
registers, lazy flags, x87 values/control/top/exact-integer sidecars, MMX, SSE,
MXCSR, segment selectors, FS/GS bases, and current function. Local direction,
FPU comparison and flag temporaries remain on each host thread's C stack.
Local flags are published again after the hook rather than reloaded from
potentially clobbered global scratch. Machine waiter/generation reads use
atomic operations while the machine mutex is released.

Run `.venv/bin/python tests/backedge_yield.py --out local/backedge-tests` after
building the HLE archive. It generates a synthetic x86 polling function and
runs two real guest threads through 32 flag exchanges. It checks every modeled
shared CPU field before and after handoff, including local-register generation
and the production probe interval. `--negative-controls` disables probes to
reproduce starvation; `--old-host PATH` optionally checks an earlier context
saver. The recorded earlier saver fails preservation assertions.

`evidence/backedge-yield-verification.json` records positive/negative results,
original loop addresses, source hashes and regressions. The scheduling patch
must apply **after** existing x87/strict/native-hook patches. A fresh application
of all patches in the recorded order passed. This is scheduling and modeled
state validation, not native gameplay or audio/video fidelity acceptance.
