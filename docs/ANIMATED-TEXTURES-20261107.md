# Animated Textures options and the native capability mismatch

**Status:** The mismatch below is repaired. Extreme now selects Very High assets;
see [current graphics options and validation](GRAPHICS-OPTIONS.md). The following
assessment and its pre-fix evidence are preserved as history.

Assessment dated 7 November 2026. The saved native profile currently requests
`GFX1_AnimTextures = V_HIGH`, but the current native capability callback reports
zero for the legacy memory field used to select animation assets. Source tracing
and isolated execution confirm that this causes all four requested settings to
select the original Low fallback during the inspected gameplay setup path.
This is a discovered implementation mismatch, not an installed repair. No game
was launched and no runtime source, executable, settings or saves were changed.

## What the setting is intended to control

Animated Textures is a combined asset-detail choice. It selects explosion
sequences, level-specific scenery replacements and normal/low cockpit resources.
It is not a general frame-rate slider, texture-filtering setting, traffic control
or switch for every moving object. The original CFG enum has four choices:
LOW=0, NORMAL=1, HIGH=2, V_HIGH=3. `41DF94..41DFC1` loads the selected word into
`504FE1`; `504D60` references the four-entry text table.

With at least 16 MiB reported to the original selector, the choices behave as
follows. The scenery examples use Mission 4's original selection slot 3; other
missions have their own replacement lists.

| Option | Explosion detail | Scenery selection | Cockpit resources |
| --- | --- | --- | --- |
| Low | Shortened alternate-frame sequences; EXPLPC3 contains 15 shape references total | Many animated adverts are replaced with static versions; 54 Mission 4 replacement entries | GYRO_COCKPIT_LOW and VENOM_COCKPIT_LOW |
| Normal | Expanded effects, including a 28-frame fireball and 25-frame bomb explosion; EXPLPC1 has 64 references | Keeps the level's base models without an additional replacement list at sufficient memory | Normal cockpit tables |
| High | Same effect tier as Normal | Applies a higher-detail advert selection to selected models; 11 Mission 4 replacement entries | Normal cockpit tables |
| Very High | Four alternative 28-frame fireball families, plus other expanded effects; EXPLPC2 has 148 references | Applies the most extensive high-detail advert selection; 51 Mission 4 replacement entries | Normal cockpit tables |

The replacement counts are table entries, including some identity replacements,
not numbers of visible billboards, unique animations or extra objects. Higher
tiers choose authored alternatives; they are not simply a superset of every
lower-tier advert. Total EXPLPC references span multiple effect families, not
one animation with 148 frames.

For a specific original explosion descriptor, mode -1 (Low) replaces its
15-frame `GpExp2` sequence with 8 alternate frames. Modes 1 (Normal/High) and
2 (Very High) instead use a 28-frame `GpKlm` fireball. Very High selects among
four distinct `GpKlm1..4` families. A second descriptor changes from 13 frames
to 7 at Low or to the 25-frame `GpFbmbx` sequence at Normal/High/Very High.
Other inspected effects include a different shockwave family. These are asset
and frame-selection facts, not measured playback durations or frame rates.

The scenery changes are concrete. At Low, `GpAdboard1` becomes `GpAdboard1a`:
the source model references ATX hsign10/hsign30/sign10 animations, while the
replacement references fixed TEX images. Very High instead selects `GpAdbrdc1`,
referencing ATX desl001/gd01/mam1. Sample base sign animations use 64×64 images;
those three richer animation families reference 128×128 images. Their stored
count fields are 204, 96 and 145 respectively. This is a bounded asset sample,
not a claim that every animated texture becomes larger or that all entries
have distinct pixels. Timing fields and exact live playback rates were not
reassessed here.

There is also a non-Low auxiliary registration enabled at a reported budget of
at least 3.5 MiB (`457F8C..457FA1`). Its flag makes the level loader substitute
`SHP GpwreckWreck` for a particular `SHP ctrashCtrash` secondary model. This study
traces the registration and substitution but does not assign an unverified
on-screen behavior to that object.

## Why a rotating sign can still have static artwork

Animated TEX frame selection and physical model rotation are separate. Low
replaces many ATX-bearing models with static-TEX variants; it does not turn off
all model transforms. The established rotating strip mechanism and native
raccoon image selection can therefore continue while the chosen advert image
has no internal animation. Low is not a universal animation-off switch: some
replacement models still contain ATX references, and other effects have their
own sequences. See [billboard structure](BILLBOARDS-20261103.md) and
[the raccoon presentation addition](RACCOON-BILLBOARD.md).

## Memory-dependent selection and the current native bug

The original selector at `457F78..458161` reads offset `0x38` from the renderer's
68-byte capability structure. The menu-limit routine `43DAFC` reads the same
field at `5319DC`, inside the capability copy beginning at `5319A4`. It permits
Low through 2 MiB, Normal above 2 MiB, High from 10 MiB, and Very High from
16 MiB. Gameplay setup has additional fallbacks: Normal gains the expanded
effects from 6 MiB; intermediate budgets can retain EXPLPC0 and substitute
less costly scenery. A CFG word alone therefore does not prove an effective tier.

The native backend installs the original callback table through `493D28`.
That table routes capability queries to `4949D4`, which the generated native
integration redirects to `gp_native_session_entry()` in
`src/render/native_session.c`. Its capability case clears all 68 bytes and sets
only the identification, native mode, blend and haze-related fields. It leaves
offset `0x38` at zero. This is the legacy compatibility report, not a measurement
of the computer's real GPU memory.

Game setup calls that callback with a local structure at `ebp+0x12`, then reads
`ebp+0x4A`, which is exactly offset `0x38`. With zero there, every requested
option takes the branch that selects EXPLPC3, both low cockpit tables,
effect mode -1 and the Low mission replacement table. Independently, the menu's
maximum-setting routine returns Low when given that same zero field. Menu
navigation uses the maximum, so changing the saved word does not resolve the
capability mismatch. The exact interactive display/edit behavior was not tested.

The current native capability statements were extracted verbatim, compiled and
executed against scratch memory. Their emitted field was zero. The unchanged
original x86 selector was then executed for all four options at that value,
confirming identical Low choices. A second set with adequate memory confirmed
the distinct intended choices above. This provides stronger evidence than
inferring the tier from the saved V_HIGH string, but remains an isolated-code
finding rather than a live visual comparison of the ordinary executable.

## Recommendation and performance implications

The first implementation task should restore truthful capability handling so
the four original options select their intended assets. It should not introduce
an invented fifth setting or overwrite the user's saved V_HIGH request. A repair
needs to consider both the menu capability copy and game-entry callback, preserve
the native filtering/AA policy, and choose a validated compatibility budget rather
than blindly reporting all physical VRAM to a legacy shared allocator.

Very High uses substantially more original imagery, including longer advert
sequences and additional explosion variants. More source resources, decoded
images and GPU uploads can increase memory use and loading cost; runtime cost
depends on the visible animations, cache behavior and effects. No FPS estimate
or issue-free Very High gameplay claim follows from these probes. The repair
should compare all four choices in private silent runs with copied saves and
settings, including Mission 4 adverts, combat explosions, cockpit presentation,
mission reload and resource teardown. Wider campaign coverage remains separate.

No behavior changed in this assessment. Restoring the intended option could
change currently familiar advert artwork and effects, so a concrete visual
comparison should accompany implementation.

## Evidence and reproduction

Run `.venv/bin/python local/animated-textures-20261107/probe.py` from the native
repository. [Evidence (reference)](HISTORICAL-REFERENCES.md#ref-e99ca9805c6b) records 52
selection cases across 13 memory boundaries and four settings, 13 menu-limit
cases, 15 effect-selector cases, exact archive identities and sampled ATX sizes.
Resource-loading and auxiliary-registration calls are stubbed; the effect RNG
is explicitly stubbed to exercise each of four fireball choices. These tests
do not load the complete mission or measure animation timing.

Resource handles are decoded through the original non-contiguous 256-entry
pages at `51DAF0/51DAF4`, as in `scripts/audit_campaign.py`. A single linear
handle-to-ID formula is invalid outside individual contiguous ranges. Resources
are read through `scripts/bloom_resources.py`; no original archive is edited.

Relevant current source paths are `generated/recomp_0017.c` (CFG),
`generated/recomp_0028.c` and `generated/recomp_0038.c` (menu/maximum),
`generated/recomp_0050.c` (capability query and asset choice),
`generated/recomp_0000.c` (effect descriptor substitutions),
`generated/recomp_0073.c` (level model substitutions), and
`src/render/native_session.c` with `generated/recomp_0092.c` (native capability
integration). This follow-up resolves the previously unassigned EXPLPC tier
mapping in the [historical effects study](EFFECTS-STUDY-20261105.md); that study's
original validation boundary remains historical evidence.

During final verification the live native INI changed relative to its probe-time
hash; this investigation did not write it. The evidence retains both hashes.
The executable, capability source, saved CFG and five original archive hashes
still matched. No whole-workspace immutability claim is made; the finding is
about the verified capability source and original selection logic.
