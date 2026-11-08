# Language decision: retain generated C, allow Rust at explicit interfaces

The immediate objective is faithful native execution of the PC release. Keep
pcrecomp's generated C while measuring the translated logic against the original.
Switching the output language requires a new lifter/runtime integration and does
not recover missing indirect targets, implement DirectInput/early Direct3D, or
repair x87 precision automatically.

Initial measured example: 59 controlled original instruction-block cases gave
56 passes upstream. Implementing FNINIT state reset improves this to 58 passes.
The remaining case uses an original CRT 80-bit multiplication whose low mantissa
bit is lost by the runtime's double storage. Neither C double nor Rust f64
represents that input exactly. A correctly modelled extended-precision path and
rounding control are required regardless of host language. These tests use
Unicorn as the reference, not physical x87 hardware, and are not whole-game proof.

The resumed implementation repairs that mismatch using an opt-in x86 extended
precision backend: all 272 expanded OEM block cases now pass at O0 and O2,
alongside 804 synthetic arithmetic/conversion cases. The backend also respects
guest precision and rounding control while restoring the host environment.
Full x87 status/exception fidelity and non-x86/Windows portability remain open.
This reinforces the need to model the original machine semantics explicitly;
changing language alone would not have fixed the defect.

Rust is a good candidate for independently rewritten resource parsers,
configuration, and host services with clear ownership. It can link to the C core
through a small C ABI. Use validated slices/owned data on the Rust side; keep guest
addresses and cross-language object lifetimes explicit. Merely translating raw
guest memory accesses into unsafe Rust would retain their hazards. A safe wrapper
does not establish that the foreign implementation itself is memory safe.

Do not adopt Rust as a speculative speed optimisation. There is no performance
comparison for this game. Do not start a whole-engine rewrite before the native
startup/renderer/input/mission path is understood and accepted. Revisit a mixed
architecture when a concrete component has a stable behavioural contract.

Primary references:
- https://github.com/sp00nznet/pcrecomp (local pinned revision in evidence)
- https://doc.rust-lang.org/nomicon/ffi.html (C ABI and safety boundary)

This is a recommendation, not an implemented Rust migration.
