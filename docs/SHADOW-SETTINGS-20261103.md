# Shadow coverage and relative draw distance — 2026-11-03

The native INI now selects six shadow modes, a separate shadow range and an
opacity percentage. This
implements the requested 0–5 progression from off through vanilla projection,
player-only stencil, mission vehicles, civilian traffic and individual debris.
The ordinary profile and template use Setting=5 and DrawDistancePercent=100,
preserving the previous all-vehicle/debris coverage. Hard edges, 179/255 opacity,
straight-down projection and experimental-only softness are unchanged.

The [current shadow guide](SHADOWS.md#ini-coverage-and-distance) explains the exact
mode table, runtime classification, fade curve, CPU/GPU responsibilities,
configuration migration and limits. [Native configuration](NATIVE-CONFIG.md)
explains where the live INI is and how to validate it.

## Implementation decisions

Previously, extra offscreen casters were bounded by the world range while
visible draws retained the game's own eligibility. That split would make a new
shadow range camera-dependent. Both now pass through the vehicle manager's
camera-centred distance policy. The active world range is multiplied by the
integer percentage, using a widened intermediate to avoid overflow. The upper
bound stays at the established 8,388,608 world units. Zero produces no shadows.

For a reduced range, the inner 85% keeps the configured opacity and the outer
15% uses a smooth cubic falloff. The factor reaches zero at the range boundary;
the GPU composites using the rounded per-caster alpha. No geometry simplification,
mask-resolution change, pose quantization or update throttling is introduced.
The retained CPU path applies the same alpha to its generated receiver mesh.
Vanilla projection packets use a separate, tightly scoped vertex-alpha multiplier
before batching. Their full-opacity material is unchanged, and later ship/HUD
packets regain their own state.

The mode filter follows original model ownership to the vehicle entity. CivCar
constructor 41337F installs runtime type 50066C, which distinguishes ambient
civilian traffic from mission-controlled vehicles. This avoids misclassifying a
mission vehicle merely because it shares an asset with a civilian. Mode 3 includes
mission-controlled vehicles on either side; this is a runtime population
classification, not an attempt to infer narrative roles. Polygon-selected debris
is independently rejected below mode 5, retaining the individual-fragment repair.
Vehicle surfaces still receive and block shadows even when their own casting is
excluded. The same mode filter and reduced radius govern extra offscreen pose
updates; recorded demo animation decisions keep their existing replay behavior.

Setting=0 suppresses the original player projection as well as enhanced shadows.
Setting=1 permits only that projection. F4 mutes/restores the configured choice;
from startup setting 0, it temporarily enables 5. It never writes the INI.
Legacy Enabled=true maps to 5 and false to 1 only if Setting is absent. An explicit
Setting wins. `OpacityPercent=0..100` defaults to 70 and applies to vanilla, hard and soft
shadows. Zero is invisible; 100 gives full enhanced coverage or original vanilla
material strength. Explicit OpacityPercent wins over legacy Opacity=0..255; absent
percentages are migrated to the nearest whole percent. At 70, rendering still
uses exactly alpha 179. The unconfigured parser baseline remains vanilla mode 1; the
tracked template and live file explicitly select 5. Invalid values and duplicate
keys fail transactionally, without partial configuration changes.

## Validation and evidence

The final rebuilt ordinary executable, including the opacity-percentage
follow-up, has SHA-256
`426cafe50b2d9db90de0b45746d06a04a45498d0b82e3c3394153de66a144929`.
The complete suite passes all 104 CTests. New assertions exercise all six modes
with shared-model mission/civilian owners, intact and fragment geometry, original
projection suppression, scoped vanilla fading, hidden animation policy and
percentage limits. The opacity follow-up additionally checks 0/100% vanilla
endpoints, fractional/out-of-range rejection, legacy 0–255 conversion and explicit
OpacityPercent precedence. Manager tests check near/midpoint/edge/outside positions for
visible and offscreen casters, 100% without extra fading, zero range, overflow-safe
limits and a monotonically decreasing fade. Configuration tests cover legacy
migration, explicit precedence, all modes, invalid ranges and fractions.

Six private Intel GPU pixel cases pass: MSAA 0, 2 and 4, each with hard and
six-pixel experimental feathered shadows. They check actual composited brightness
at full strength, half fade and the cutoff, plus vanilla alpha fading and state
restoration. Existing coverage, receiver blocking, debris selection and soft-edge
checks also pass. Address/undefined-behavior sanitizer runs pass for the live seam
and vehicle manager with leak detection disabled. These are correctness checks;
no rendering-cost benchmark was run.

The private gameplay and sanitizer checks below used the preceding binary
`8fb90ef65a39d2618ee23ff4fc898009b2bc6a2f9ccbb99fd63759d707bdde54`.
The later opacity-percentage change retains the same default enhanced alpha 179;
the final 104-test suite passes, and the GPU fixture binary is unchanged. A new
private gameplay run was not made solely for this scalar-setting follow-up.

A private 36-second gameplay run used setting 3, shadow distance 50%, hard edges,
MSAA2, AF4 and copied saves. It reached city gameplay, read a shadow radius of
148,368 (half the active 296,736 world range), and processed F4 off/on. Captures
were inspected; this is a startup/control check, not exhaustive visual acceptance
of the fade or every mission's vehicle classifications. Its compositor and silent
audio cleaned up normally with no remaining native child.

An additional 30-second setting-5/100% run looked downward, captured gameplay,
exercised unseen caster collection and matched original player-projection
suppression. Its final capture completed and no native child remained, but the
private compositor emitted `corrupted double-linked list` during owned teardown
and returned -6. Silent audio cleanup passed. This is recorded as a compositor
shutdown failure, not a clean runtime pass; it does not establish a native-game
heap failure or its cause. No user's running game was controlled.

Intermediate failures are retained. The first live unit fixture needed its
refresh counter reset for newly explicit vanilla startup. An initial GPU test
insertion also entered the custom-width early-return block and failed to compile;
the final fixture was rebuilt before GPU execution. The first private candidate
INI accidentally changed the Camera section's similarly named distance key and
was rejected before startup. The corrected edit is section-scoped and passes
configuration validation. None of those attempts is counted as successful.

[Machine-readable evidence (reference)](HISTORICAL-REFERENCES.md#ref-416a77f194f3) links the
logs, settings identities, checks and cleanup results under
`local/shadow-settings-20261103/`. All eleven normal save/profile hashes are
unchanged. All previous live INI values except the replaced legacy Enabled and Opacity keys
are unchanged. Their previous appearance remains mode 5 and opacity 70%. The
requested keys and their comments were added only to the
Shadows section. Full-campaign coverage, subjective fade acceptance and Windows
remain outside this bounded verification.

## Recovery and maintenance

The pre-change relevant source, documentation, executable and INI are retained
under `local/shadow-settings-20261103/before/`. Restore only this change's files
or hunks when rolling back, preserving subsequent user edits and the unrelated
work already present in the repository. An old executable will reject the two
new INI keys; pair a binary rollback with the prior Shadows section. Setting=1
provides an immediate vanilla comparison in the new executable.

Future vehicle types must be checked against runtime ownership and added to the
existing source catalogue as necessary. Do not replace the mode filter with an
asset-name heuristic, skip receiver capture for excluded casters, or gate caster
membership on camera visibility. Keep distance policy shared between visible,
unseen and player paths, and preserve the original projection's scope restoration.
