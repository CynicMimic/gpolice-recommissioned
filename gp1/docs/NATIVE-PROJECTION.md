# Native Hor+ and baseline FOV

`src/projection.c` ports the prior mod's `mod/src/display/display.c`
`gp_adjust_focal()` calculation into native C. It changes the focal input to
the original camera constructor, so the original projection and visibility
frustum are built from the same value. It does not scale a finished frame,
stretch the viewport, change the depth test, or replace the camera math.

Call `gp_projection_configure(HorPlus, FOVScalePercent)` after snapshot memory
initialization and before original startup. Its default is disabled with scale
100. Invalid scales are rejected before either preference changes. The supported
range remains 75–150 and the scale applies only when HorPlus is enabled, matching
the previous mod. Changing this preference requires the next mission camera
initialization; an explicit numpad FOV choice remains independent.

For actual gameplay width `w`, height `h`, and original focal `f`, the adjusted
focal is rounded to the nearest integer:

```text
focal = f × (4h / 3w) × (100 / FOVScalePercent)
```

The calculation uses 64-bit intermediate values. Width must be 640–8192, height
480–8192, aspect ratio at least 4:3, and the result must be 1–16383. Unsupported
inputs retain the original focal exactly. With HorPlus disabled, even an unused
non-default scale leaves the original focal untouched. At 4:3 and scale 100,
enabled HorPlus also retains it exactly. Wider aspects retain the 4:3 vertical
view, within integer rounding, and show more of the scene horizontally. Larger
scales widen both axes.

| Actual original gameplay viewport | Original V_FAR focal | HorPlus, scale | Applied focal |
|---|---:|---:|---:|
| 640×480 | 460 | disabled, any valid scale | 460 |
| 640×480 | 460 | enabled, 100 | 460 |
| 640×480 | 460 | enabled, 125 | 368 |
| 3200×2000 fixture | 2300 | enabled, 100 | 1917 |
| 3200×2000 fixture | 2300 | enabled, 125 | 1533 |

The native helper reads the original gameplay dimensions at `531938/53193C`.
Requested presentation or window dimensions do not enter the calculation.
The direct OpenGL renderer supplies the configured gameplay viewport; the current
profile and observed original camera use 3200×2000 with focal 1917. The frontend
keeps its separate 640×480 logical layout and centred 4:3 presentation. The
selectable software reference renderer still uses 640×480 gameplay even with a
larger presentation window. Window size alone does not establish a larger game
viewport. These distinctions are measured in the original dimensions and camera
state, rather than inferred from the wrapper's former requested-display mode.

## Original source seam and interaction with other options

`scripts/integrate_projection.py` replaces only the original focal transfer at
`469F5B` (`EDX = EAX`) with `EDX = gp_projection_adjust_focal(EAX)`. The following
original arena argument and call to `492610` remain intact, including the
original callee's stack cleanup. The original camera stores its focal at
`541D28`; the following original call to `458E10` rebuilds the viewport and
projection matrix. Original ViewDepth presets still choose their original
width-dependent focal before this adjustment.

The native world option at `469F62` adjusts the separate range arguments. The
camera tools teardown after that call clears its host debug state. Neither
competes for this focal transfer. Numpad FOV writes its explicit focal and calls
the original `458E10` rebuild; it does not pass through the baseline adjustment
again. A subsequent mission initializes the configured baseline normally.

The integrator pins OEM executable SHA-256
`7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`
and validates the original focal transfer, arena argument and camera-call bytes.
It requires all six lifted copies, rejects partially edited owned integrations,
plans changes before writing, and is idempotent. `--check` validates without
changing generated files. Existing world and camera hooks are retained.

## Verification and remaining evidence

`tests/projection.c` checks original selection, exact 4:3 identity, all four
original ViewDepth focal multipliers over seven aspects and every scale from
75 to 150, rounding bounds, unsupported dimensions, zero and oversized results,
atomic configuration rejection, and the actual-viewport diagnostic adapter.
`tests/test_projection_integration.py` has five passing tests for read-only check
mode, idempotence, adjacent owner preservation, alias/header failures, partial
edits and executable rejection.

`tests/projection_original_calls.py` compiles 14 hash-pinned, unchanged original
lifted functions. The actual original `492610` camera constructor and
`458E10 → 48FC04 → 48F494/48FC3C` viewport/projection chain run in a private memory
fixture, including the original matrix normalization functions. Only the
display-capability callback and an unrelated arena allocation are fixture
substitutes; unexpected renderer setup paths abort. Ten camera setups and one
numpad override/rebuild pass, covering original byte-identical projection state,
scale 125, widescreen fixtures, return to original selection, original inclusive
viewport bounds, the focal-dependent matrix element, preserved registers and
original stack cleanup. The original inclusive right/bottom bounds are width−1
and height−1; the test preserves that behavior rather than substituting a new
viewport convention.

Those initial checks are source and original-call validations. Later native GPU
tests and private gameplay establish actual 3200×2000 rendering; see
NATIVE-RENDERER.md and the dated edge/performance reports. The diagnostics expose
actual viewport dimensions, the most recent
original and applied focal, setup/adjusted/unsupported counts, and configuration.
The stored applied focal describes the last baseline setup; it does not claim
to be the current focal after an explicit numpad override. A real gameplay
probe should also read `541D28`. The historical 640×480 scale-125 run below is
separate from the current 3200×2000 scale-100 native profile.

## Future Windows port

The calculation and original source-level seam are platform-independent. A
Windows backend should supply its actual gameplay viewport and call the same
configuration interface. It should not restore the old DLL hook, depend on
requested window size, or assume presentation size equals render resolution.
The original 4:3 path and explicit debug FOV precedence should remain selectable.

## Bounded live verification, 2026-11-01

With HorPlus=true and FOVScalePercent=125, the actual640×480 reference camera
changed its original focal460 to368 in Mission2. Diagnostics recorded five
adjusted setups and zero unsupported inputs; all post-start observations kept
focal368. The captured cockpit/world frame showed the wider field while the
normal keyboard fire and pause path remained usable. This does not establish
high-resolution widescreen rendering: the actual game viewport was still4:3.
See `evidence/keyboard-projection-stage3.json` for the private34-second run and
its source/configuration identity.

## Current GPU edge handling — 2026-11-02

The original camera, frustum and near-plane preparation remain in place. Native
projected polygon adapters retain offscreen XY instead of independently moving
corners onto viewport edges; the GPU clips geometry and interpolates attributes.
Projected 3D texture submissions explicitly use reciprocal-depth-correct UVs,
even when the original logical material requests affine interpolation. UI and
sprite material policy is preserved. This does not adjust FOV or object culling.
The bounded upstream projection trace did not justify modifying original
`48B9EC`. See `EDGE-RENDERING-20261102.md` for the source, pixel and runtime proof.
