# Object projection range guard

This minimal upstream variant reserves signed 32-bit headroom before the OEM
object-setup routines 48EF80 and 487988 multiply their translations by the axis
focal coefficient. `src/projection_range.h` returns the smaller of 6,500,000
and `INT32_MAX / abs(coefficient) - 32768`; zero retains the old cap. The
reserved local-corner range prevents both the translation product and the
subsequent corner addition from wrapping. The existing power-of-two reduction,
projection, geometry, material and draw paths remain; this is not clipping or
suppression of suspect geometry.

`integrate_projection_range.py` verifies the supported OEM EXE hash and plans
all changes before writing. It guards 48F184, 48F1C9, 487ECF and 487F14, including
1/1/17/18 known instruction copies. It rejects missing/extra aliases and unknown
integration. `lift.sh` runs it after focal integration and before register-handoff
integration. The native manifest adds one arguments-only helper, declaring 159
entries rather than 158. No Windows host/HLE implementation is imported.

## Linux developer validation — 13 December 2026

Validation used the existing isolated Alpine 3.22.2 x86-64/QEMU environment:
GCC 14.2.0, SDL 2.32.8, Mesa 25.1.9 llvmpipe and private Xvfb. It used one virtual
CPU and 2 GiB RAM, no physical GPU or hardware audio. The tests compiled at
-O0/-g and -O2/-g; these are focused compiler modes, not a fresh full CMake
Debug/Release application build.

The pure range test passed all 262144 signed coefficient/corner/sign boundary
cases in both modes. A bounded Linux ELF32 harness executed the actual supported
OEM shift/multiply/divide/store instruction slices. It reproduced the captured
48EF80 and 487988 addition/product failures and corrected them by changing only
the compare limits through the compiled helper. The exact upstream native C
project() function, with a bounded memory fixture, independently reproduced the
captured overflowing coordinates and agreed with the original-instruction
oracle after correction in both compiler modes.

An isolated replay used the unmodified upstream renderer and the actual captured
untextured six-index quad. Only its XY values changed, using the Linux original-
instruction oracle; depth, reciprocal W, indices, UV and colour stayed the same.
The erroneous lit span was 3121 pixels wide before and 11 pixels after, with
18279 versus 52 lit pixels. Both compiler modes produced identical images.
This was a real software-OpenGL packet replay on an empty background, without
the original scene/occlusion/postprocessing. It was not a complete captured
frame replay or actual Linux mission gameplay and does not establish universal
absence of artifacts.

Six source integration tests passed on Linux. Applying all 37 guards to the two
relevant cached numbered units restored accepted generated text and was
idempotent. **That fixture was not a fresh complete upstream Linux lift.**
Complete regenerated native-handoff checking and a full Linux game build/run
remain unperformed. The included original-instruction Python/Unicorn oracle is
available for a normally bootstrapped developer environment; this isolated
Alpine run instead used the bounded native ELF32 harness, not that Python oracle.
All original inputs, temporary instruction slices, images and binaries remain
private and are not committed.

The portable CMake targets are `light-projection-range` and the existing Python
integration suite is `tests/test_projection_range_integration.py --exe <owned
OEM EXE>`. Before upstream merge, run a fresh full lift, verify the expected
alias counts/manifest, and validate the resulting Linux game. Developer results
support handing the focused source repair to the upstream author for review;
they are not independent Linux campaign/distribution acceptance.
