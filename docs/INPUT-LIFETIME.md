# Original input ownership across movies

The native diagnostic movie displayed changing INTA frames, but closing its
window faulted before video cleanup. A private GDB probe sent a real
`WM_DELETE_WINDOW` client message at eight seconds using dummy audio and copied
saves. This reproduces independently of SIGTERM handling.

The native backtrace ends in `b_GetFrequency` (`dsound.c:406`), attempting to
write44100 to guest address0x10. Its caller is original input teardown483398 at
4833B8, which intends to call DirectInput `Unacquire` through slot0x20. The
address now contains a DirectSound buffer with a different interface.

The second probe records the complete lifetime:

1. Movie transition46AD94 calls469CF0→483398. Keyboard10002AE0, mouse10002B00
   and input owner10002AC0 each have reference count1. Their vtable is10000050.
2. The original routine releases all three but leaves53B8F8,53B8FC and53B8F4
   pointing to the freed objects.
3. Movie audio reuses the keyboard/mouse allocations with vtable10003F60.
4. A real window close invokes4699F4→469CF0→483398 again. It interprets the
   recycled audio objects as input interfaces, calls the wrong signature, and
   faults. The first stale keyboard call also releases an unrelated audio
   object before the mouse call faults.

`scripts/integrate_input_lifetime.py` repairs the engine source ownership at
the three original Release sites4833C4,4834F5 and483502. Each owning global is
cleared after the receiver and vtable are loaded, immediately before Release.
The receiver remains on the original argument stack; callee behavior, ABI,
release order and object allocation remain unchanged. Detaching before the
destructor also prevents a destructor callback from observing the released
owner. The preceding Unacquire remains in its original order; the native input
Unacquire implementation does not dispatch engine window callbacks.

Three original source bodies contain these sites:483398,4833AB and4834E6,
eight guarded insertions in total. The integrator verifies the original EXE
and every whole body before writing; unknown aliases, altered bodies and
missing entries fail without mutation. It is independent of renderer selection
because the original input ownership issue applies to either backend.

`tests/input_lifetime_original.py` executes each hash-pinned original body and
the corrected body against the same isolated memory/interface fixture. It
checks identical first-release order and saved registers, verifies ownership
is already detached when Release executes, recycles every object address into
a different interface, and runs a second canonical close with zero stale
calls. Optimized and ASan+UBSan runs pass. Integration tests cover dry-run,
idempotence and rejection before mutation for changed bodies/unknown aliases.

Private evidence: `local/stage3/native-movie-close-gdb1/run.log` has the exact
native backtrace; `native-movie-close-gdb2/run.log` proves both lifetimes;
`input-lifetime-original.json` and `input-lifetime-original-sanitize.json`
record component results. Copied diagnostic ELF SHA256 is
`3118addd28143ec77c52fdf342e970a934ba15b089ad041bb51f84bb5e1db816`.
The debugger exits0 after reporting SIGSEGV; this is not a clean guest exit.

After root integrated the correction, the same actual window-close event at
8.006 seconds no longer crashed (`local/stage3/native-movie-close-fixed1`).
The copied rebuilt ELF is
`e96c11ca6f6d09bb8f7ef44b12ece42dad4198daf33b39a84092f6f9db018894`.
Input cleanup returns and no crash report or X error occurs. However, the
process remains alive through the20-second observation and the bounded probe
ends it with SIGTERM(-15). This resolves the stale-owner fault; it does not
constitute clean movie shutdown acceptance.

A follow-up debugger observation (`native-movie-close-fixed-gdb1`) locates
the remaining execution in original4D9BF8→4DB6E0→4DF75C after close. Original
4699F4 sets the main exit flag532684 and tears down the window/input, while
the decoder's cancellation flag52A818 is set by a separate4D9860/4ABE50 path.
WM_CLOSE does not invoke that cancellation path. Clean cancellation/unwinding
and avoiding normal postmovie reinitialization after exit remain separate work.

Windows portability: the owner-detach rule also applies to real COM interface
lifetimes; no Windows runtime validation is claimed.
