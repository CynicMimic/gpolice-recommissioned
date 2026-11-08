# INI-selectable GPU shadow softness — 2026-11-03

**Historical configuration checkpoint.** The later [orientation correction](SHADOW-ORIENTATION-20261103.md)
sets hard edges (`SoftnessPixels=0`) as the parser/template default and retains
positive widths for experimental/debug use. The original defaults, live trial,
hashes and test results below describe the width update, not today's setting.

The user requested 12, 24 and 48-pixel softening, then custom numbers up to 512.
`[Shadows] SoftnessPixels` now accepts **any whole number from 0 to 512**. Zero
selects hard edges. Six preserves the previous appearance and remains the parser
and template default. The actual `build/GPoliceNative.ini` is set to 12 for the
first trial. Change that one value and restart to try another width:

```ini
[Shadows]
Enabled = true
Opacity = 179
SoftnessPixels = 12
```

Keep the existing section rather than adding a duplicate. Values such as 17, 37
or 511 are valid; fractions, negatives and values above 512 produce a configuration
error. Missing keys in older files default to 6. The width is a physical-pixel
radius per axis, independent of logical resolution and camera distance. It changes
the GPU feather only, not stencil resolution, MSAA, opacity or draw distance.
F4 still toggles all enhanced shadows. `GP_SHADOW_FEATHER=0` forces hard edges;
unset or `1` respects the INI, including zero. The retained CPU backend ignores
the width setting. There is no live reload or menu control.

## Implementation

The [current shadow guide](SHADOWS.md) describes the full source, receiver,
ownership and rendering flow. `config_schema.inc` validates the new integer;
`main.c` passes it through `gp_render_options.shadow_softness`, and the renderer
also rejects a radius greater than 512. `stencil_open` fixes the width and
diagnostic override for the lifetime of that context.

The existing six-pixel shader remains unchanged. For other positive widths,
`native_shadow_stencil.inc` evaluates the same family of normalized Gaussian
filters using two GPU passes: horizontal filtering into a full-resolution R16F
texture, then vertical filtering in the final receiver composite. The standard
deviation is radius/3 and integer support is −radius through +radius. Pairing
adjacent taps uses bilinear texture filtering without skipping intermediate
pixels. An odd last tap remains a single sample. Only the coefficient preparation
runs on the CPU, once per context; no gameplay pixels are blurred or read back
there. This avoids expanding the old two-dimensional sample loop quadratically
or stretching sparse taps into visible gaps.

The R8 source mask still represents the completed stencil union. Flat coverage
writes it in the existing source draw; volumes copy the surviving stencil bit
after blockers are applied. The new intermediate stores one 16-bit floating-point
channel to retain precision in broad gradients. The horizontal draw temporarily
disables depth, stencil and blending; final receiver replay restores exact depth
and stencil protection, keeping softening inward. Scissor padding follows the
chosen radius. Both filters reject coordinates outside initialized mask bounds,
preventing stale pixels from earlier casters entering a later shadow. Repeated
triangles cannot darken internal seams because filtering operates on a union.

The intermediate is shared across casters, recreated with mask size/sample
changes and released with the GL context. At 3200×2000 it adds nominally 12.8 MB
to the existing 19.2 MB of feather coverage at 2× MSAA, for 32 MB before driver
layout overhead. This allocation does not increase with radius. Six pixels
retains its original allocation and hard mode skips all feather storage. No new
OpenGL entry points or platform-specific GPU API were introduced. Windows and
other drivers remain unverified.

Interior opacity remains 179/255, approximately 70%, when the filter footprint
is fully covered. A very broad feather can cover an entire small or distant
shadow, making its centre lighter: there is then no unaffected interior. It
still projects straight down and preserves selected-distance/offscreen eligibility.
Existing limits concerning unsubmitted roofs, keyed cutouts and exactly vertical
walls remain unchanged.

## Validation and evidence

The final normal executable and private candidate are byte-identical:

`2a5af619eebc90523fe9770f50a76e9b21a399a71c7a7a0ec75462c941ed13bf`

The final GPU fixture SHA-256 is:

`ddecedb33298317b6efd7dee3081a642967ebf902fb1525f148d607b48ce7768`

The build and **104/104 CTests** pass. Configuration coverage includes custom
values, zero, the upper boundary, invalid fractions/ranges and older files with
the key absent. **30 GPU correctness cases** pass on Intel Iris Xe (RPL-P), Mesa
26.0.8, OpenGL 4.6: the six existing hard/six-pixel cases plus widths
0, 1, 12, 17, 24, 48, 511 and 512 at each of 0/2/4 samples.
All six baseline hard/six-pixel fixture images are byte-identical to the previous
six-pixel build's images. The normal executable also validates the live INI
through its `--check-config` entry point without starting the game.

The custom-width fixture compares every pixel of an integer-aligned rectangle
against an independently calculated discrete Gaussian. Maximum error is one
8-bit colour level; pixels outside hard coverage remain unchanged. Additional
checks cover duplicate/mixed-winding source faces, owner protection, agreement
between flat and volume coverage, reused mask/intermediate storage and UI drawn
after shadows. At 12/24/48, the fixture's centre remains 36 on a 120-grey
background. At 511/512 it is 112, consistent with a filter much wider than this
small rectangle. These are pixel-correctness results, not performance results
or acceptance of every gameplay view.

A private 3200×2000, 2× MSAA game reads `SoftnessPixels=12` from the candidate's
INI and reaches gameplay. Inspected captures at 39/42 seconds show F4 off/on;
no shadow failure, receiver overflow or OpenGL error is logged. Saves/settings
were copied and audio used a private silent sink. The ordinary user's game was
not controlled. The compositor remained running through capture but aborted
with `corrupted double-linked list` during owned termination (exit −6), matching
the earlier recorded test-tool failure. Its native child and owned audio groups
were removed and the private runtime was deleted. This does not establish a
normal gameplay exit or the compositor fault's cause.

The initial private attempt exited before gameplay because the candidate lacked
its relative menu artwork pack. Supplying a private copy of that unchanged pack
allowed the completed run; the early attempt remains in the evidence. An initial
build emitted working-directory warnings; a confirming build completed cleanly.
No source changes were needed for either test-environment issue.

The [evidence record (reference)](HISTORICAL-REFERENCES.md#ref-dc940b183c65) links all results,
identities, captures and cleanup. Raw files are under
`local/shadow-widths-20261103/`, including the before-change source/binary/INI
snapshot, `gpu-final`, `game12-ready`, build logs and the CTest log. The first GPU
run passed before the fixture gained the explicit custom-width UI check; it is
retained as `gpu`, with `gpu-final` providing final validation.

**Rendering-cost checks were explicitly excluded by the user.** No benchmark was
run and gameplay performance logging was disabled. Earlier six-pixel timings
must not be treated as measurements for these widths. All widths in the range
are supported, but the named fixture values are the ones directly exercised;
every integer, live resize, every gameplay camera/overlap and Windows were not
newly tested. Appearance acceptance remains the user's check.

## Recovery

Set `SoftnessPixels=6` and restart to restore the previous soft appearance, or
set 0 for hard edges with the same opacity. The only live INI change adds the
width and its comment; other settings and normal save hashes are preserved.
For binary rollback, restore the saved binary and remove the new key (the older
parser rejects unknown options), preserving any later user edits. Do not restore
unrelated repository files: this workspace also contains other ongoing features.
