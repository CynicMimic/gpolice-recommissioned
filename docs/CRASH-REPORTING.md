# Native crash reporting

## Expanded engine context — 2026-11-07

Reports now retain effective graphics/mission state, eight timestamped screen and
resource transitions, and precise resource-acquisition failures. The short error
summary includes the latest mode transition and resource reason. The real
Extreme return-to-menu reproduction identifies a full 4,096-entry native copy
cache, repaired by safe reuse of unleased dependency entries. See [cause, ownership,
validation and recovery](MENU-RETURN-CRASH-20261107.md). Earlier failure records
below remain historical evidence for their named builds.

The two reported firing crashes already retained an identical diagnostic in
`local/play-runs/20261101-152333/run.log` and `20261101-152426/run.log`:

```
ICALL: unresolved VA 0x00417D08 from 0x0047DB90
```

Both exited with SIGABRT (`returncode: -6`) on build
`0d7e8df5304f009e404b31877a60b6f9a6a994192b4b3488ad226232bef7dadf`.
The logging work below makes future failures easier to report; it is separate
from correcting that missing dispatch target or proving combat acceptance.

## What the launcher retains

Each normal launch creates its own private directory under `local/play-runs/`,
with a timestamp and unique suffix. Concurrent launches cannot replace each
other's evidence. Existing run directories and logs are never rewritten.

- `run.log` retains all native stdout/stderr, including the original fatal
  ICALL/ITAIL message. Its header records the exact executable SHA-256; its end
  records the return signal or ordinary exit status.
- `crash.txt` receives the bounded native crash report. It is empty after an
  ordinary clean run. The same report also appears in `run.log`.
- `result.json` exists before launch, is updated while running, and records
  PID, executable device/inode/SHA-256, paths, times, elapsed seconds, status,
  raw return code and decoded signal. Updates replace a temporary JSON file.
- `crash-summary.txt` is written on failure, preserving the last fatal message
  and pointing to the full run directory. Startup exceptions are also retained.
- `notification.log` records errors from the desktop notification program.

The launcher hashes an opened ELF and executes that same file descriptor through
`/proc/self/fd`, so a rebuild replacing the pathname cannot change the identity
of the launched file. It passes a validated hash and already-open private crash
file descriptor to the native process; the signal handler never opens a path.

After cleanup and log persistence, a normal desktop launch displays a Zenity
error dialog. If Zenity is unavailable, it requests a critical desktop
notification; stderr always receives the summary. `--notification none` is only
for controlled background tests. The ordinary application-menu entry requires
no change. Clean exits and an explicit launcher keyboard interrupt do not show
a crash dialog. A system with no display or notification program still retains
the failure on disk and records why no visual notification was requested.

## Native diagnostics and bounds

`src/crash.c` is installed at the start of native `main`, before SDL/runtime
initialization. It handles SIGABRT, SIGSEGV, SIGBUS, SIGILL and SIGFPE. An alternate
64 KiB stack protects main-thread stack-overflow reporting. Other threads inherit
the handlers but do not acquire their own alternate stack.

The handler formats at most 16,384 bytes with local integer formatters and writes
them directly to stderr and the inherited report descriptor. It uses no stdio,
allocation, unwinder, locks, symbol lookup or guest-memory dereference. A
lock-free atomic guard bounds repeated/concurrent fatal-signal handling. Only
the Linux scalar thread identity comparison and documented async-signal-safe
library calls are used. After writing, it restores the original fatal signal's
normal termination behavior rather than returning success or continuing a
damaged guest execution.

The report includes signal/`si_code`, fault address where relevant, native IP/SP
on x86-64 Linux, the current guest function, eight modeled integer registers,
prepublished engine context, and the newest 32 entries of the existing 128-entry indirect-call history in
oldest-to-newest order. The original ICALL error is not intercepted or suppressed.

The guest register file is shared by the runtime: this is explicitly a
**best-effort snapshot**, not an atomic snapshot, precise x86 instruction PC,
complete call stack or native backtrace. A worker failure may observe another
thread's guest machine state. Direct calls do not appear in the indirect-call
history. SIGKILL and catastrophic worker-stack corruption cannot be handled;
the surviving launcher still records termination status. Kernel/system core-dump
policy remains external; this reporter does not create a memory dump, copy the
4 GiB guest address space, upload evidence, or change host debugging policy.

Direct native launches without the launcher still write a report to stderr.
`GP_BUILD_SHA256` can supply the launch hash to private probes; otherwise the
native report explicitly says that the launcher did not supply it. The native
process fails setup explicitly if an inherited crash descriptor is invalid.

## Verification

`tests/crash_harness.c` contains synthetic state and real forced failures; it
does not load game code or assets. `tests/crash_reporting.py` verifies:

1. Real strict-dispatch abort retains the original fatal message and exact
   caller/target, registers, wrapped call ring, hash and SIGABRT status.
2. Explicit abort, protected-memory SIGSEGV, main-stack overflow, worker SIGBUS,
   SIGFPE and SIGILL all produce complete bounded reports and retain their
   original signal status; clean exit writes no crash report.
3. Replacing an executable's pathname immediately before launch still executes
   and identifies the opened original file.
4. The full launcher retains two separate synthetic failures and requests each
   notification only after its summary/result files exist.
5. Desktop error command construction uses plain text, and an invalid report
   descriptor is rejected explicitly.

All 12 cases pass; reports measure 1294–1328 bytes. The repeatable CTest mode
`--temporary-output` removes only its own temporary directory. An explicit
`--output NEW_DIRECTORY` retains full evidence. The standalone build uses
`-Wall -Wextra -Werror`, and the ordinary launcher `--check` succeeds without
starting the game or creating saves.

A separate real notification test opened the error dialog after a synthetic
strict-dispatch crash on a private Xvfb display. The corrected run uses Cairo
for GTK rendering on this private display, visibly shows the failure and log
location, accepts Return, and cleans up both dialog and Xvfb. The first private
attempt selected unsupported Vulkan/DRI3 and produced a black screenshot; it is
retained as an unsuccessful visual check, not counted as proof. Normal desktop
renderer settings were not changed. No game, audio or user save was used.

Exact tests, source identities and the private dialog capture are referenced
by `evidence/crash-reporting.json`. Full synthetic artifacts are under
`local/crash-tests/`. The visible GNOME application-menu error flow itself has
not been deliberately triggered in the user's session.
