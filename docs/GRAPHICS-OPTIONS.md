# Native graphics options: effective settings and repairs

The implemented [Graphics Setup menu](GRAPHICS-MENU.md) now owns the current
menu and schema-2 settings. The installed Medium profile uses SMAA, Trilinear,
Further range, Original haze, Medium shadows, bloom On, HD HUD and
Recommissioned menus. The audit below is historical evidence for the earlier
build/profile; its 2× MSAA / nearest / AF 4× settings are superseded.

## Historical follow-up before Racc removal — 2026-11-07

Longer use exposed a native resource-copy bookkeeping limit when returning from
Extreme gameplay to the menu. Safe reuse of unleased dependency copies repairs this without
raising the 4,096-entry bound or lowering Extreme. The expanded crash report
records that transition and the exact resource failure automatically. Extreme
also deliberately replaces sumo boards with other original animated adverts,
which explains why the sumo-specific raccoon addition disappears there. See
[repair, asset mapping and current validation](MENU-RETURN-CRASH-20261107.md).
The earlier 120-check and short-scene results below remain their original scope;
they did not cover this exit transition.

Updated 7 November 2026. **Animated Textures → Extreme now selects the original
Very High assets.** The graphics audit also found and repaired a separate issue:
changing Gamma Correction could leave bloom enabled while preventing it from
recognizing most of its reviewed luminous textures. The two fixes are installed
in `build/gpolice-native`. Restart the game to use that executable. The user's
native INI, original CFG choices and save files were not edited.

This is the current guide. The earlier [animation assessment](ANIMATED-TEXTURES-20261107.md)
preserves the pre-fix finding and explains the authored asset tiers in detail.
[Evidence (reference)](HISTORICAL-REFERENCES.md#ref-9fdce45d365a) identifies the tested
binaries, settings, observations and private captures.

## Animated Textures and Extreme

The original game stores the fourth tier as `GFX1_AnimTextures = V_HIGH` and
labels it **EXTREME** in Graphics Setup. It controls selected animated scenery,
explosion families and cockpit resource tables. It does not set traffic density,
texture filtering or every object's animation speed.

Previously, `gp_native_session_entry` in `src/render/native_session.c` returned
zero at offset `0x38` of the original renderer capability record. Both the
original menu maximum routine (`43DAFC`) and mission asset setup (`457F78..458161`)
read that field as available texture memory. The result was a Low asset fallback
even when the profile requested Very High.

The native callback now reports a **16 MiB compatibility budget**, the smallest
threshold that permits all four authored choices. This value describes support
for the original selection rules; it is not a GPU memory measurement or a new
allocation limit. Existing native image/resource bounds remain in force. No
legacy Direct3D device is created, and no generated gameplay routine was changed.
The original option still selects the actual tier, so Low remains a supported
choice rather than all settings being forced to Extreme.

| Selected tier | Effective effect mode | Mission 4 replacement entries | Observed registered textures |
| --- | --- | --- | --- |
| Low | Shortened effects, low cockpit tables | 54 | 914 |
| Normal | Expanded effects, normal cockpits | 0 | 1,127 |
| High | Same effect tier as Normal; higher scenery selection | 11 | 1,238 |
| Extreme / V_HIGH | Four alternate expanded fireball families, normal cockpits | 51 | 1,344 |

The replacement counts include identity entries and are not visible-object or
animation-frame counts. Registration counts are observations from the bounded
Mission 4 runs. Extreme also loaded in Mission 35 with 844 registrations and
51 replacement entries. Both observed counts fit the existing 2,047 nonzero
registration slots. They do not establish capacity safety for every mission or
long session. Higher tiers load more authored content and can cost more memory
and rendering time; this change has no whole-game performance guarantee.

## Other graphics controls audited

The selected value and the renderer consuming it can belong to different
configuration layers. This table records the current user profile as read on
7 November, not parser defaults or a request to change preferences.

| Control | Effective behavior and evidence |
| --- | --- |
| Haze ON; Lensflare ON | Native blend capabilities preserve both original options. All four ON/OFF combinations survive original startup validation. Both stay ON during the private gameplay runs. Haze uses the current world atmosphere. Flare visibility still depends on original source/occlusion rules; no new all-source visual certification is claimed. |
| Traffic Density HIGH | The original High setting is effective; it is not downgraded by this capability field. The earlier [density assessment](TRAFFIC-DENSITY-20261106.md) remains applicable: increasing beyond High needs a collision-capacity repair and measurements. No density increase is installed. |
| View Depth V_FAR | This is the original value required for the native extended-distance branch. Camera `DrawDistanceMode=atmosphere` and `DrawDistanceScalePercent=1` determine the extended range. The Mission 4 log reports far 296,736, fade 248,352 and black boundary 276,736 in the original coordinate domain. Source and existing range regressions cover other modes. |
| Screen Resolution 640×480 in the old menu | The saved legacy value is not the effective output. Explicit native `GameWidth/Height` and `OutputWidth/Height` are 3200×2000. Gameplay observations and renderer logs confirm that resolution. The menu retains its original logical layout. |
| Anti-Aliasing Unavailable in the old menu | Native `ModernAA=msaa`, `MSAASamples=2` is effective. Actual gameplay targets report two samples. The lifecycle fixture passes at 0, 2 and 4 samples; unsupported exact requests fail rather than silently changing sample count. |
| Filtering Unavailable in the old menu | Native `TextureFilterMode=nearest` and `Anisotropy=4` own sampling. Ten real GPU queries cover nearest, bilinear and crisp modes, optional mipmaps and forced-nearest UI textures. Requested world AF 4 and UI AF 1 are confirmed. |
| `MipmappedFiltering=true` with nearest | Nearest mode selects the base-level nearest sampler; generated mip levels are not used by that sampler. Bilinear can use trilinear mipmaps, and crisp requires mipmaps. This precedence is now explicit; the user's nearest appearance was preserved. |
| `TextureFiltering=false` | This older INI key is retired. `TextureFilterMode` owns native sampling. It does not disable the separate AF setting. |
| `ScalingFilter=nearest`; `ColourDepth=32` | ScalingFilter belongs to reference presentation. Native OpenGL draws at the drawable resolution using RGB8 colour. Unsupported native 16-bit colour is rejected by configuration validation. |
| VSync false | The isolated GPU fixture reads an actual swap interval of zero. Display/compositor scheduling can still affect observed pacing. |
| FullDetail true; HorPlus true; FOV 100 | Configuration reaches native world-detail and projection adapters; their existing regressions pass. The 3200×2000 Mission 4 projection log confirms the aspect adjustment and active full-detail decisions. |
| Shadows 4, distance 75%, opacity 70%, softness 0 | These reach the native shadow configuration: all vehicles excluding debris, restricted shadow range, existing opacity and hard edges. Source wiring and the regression suite were checked; this audit does not replace earlier geometric/occlusion acceptance. |
| Bloom ON, strength 70; CRT ON; remastered HUD ON, phosphor 75 | Native configuration and runtime startup are active. Gamma-dependent bloom recognition is repaired below. Existing CRT/HUD/shadow behavior is not redesigned. |

The audit found no additional forced Low fallback in these paths. This is a
bounded assessment of the checked settings, source consumers and test scenes,
not a claim that all graphics combinations or all campaign visuals are bug-free.

## Gamma and bloom repair

Gamma Correction itself already works. The original code constructs a 256-entry
transfer table at `5423D0` and mutates texture palettes before native decoding
(`493974`, `492D0C`). The native decoder reads those adjusted RGB6 colours. The
first failed isolated emulator attempt was discarded; read-only observations
from actual private game processes confirm the tables and visible brightness
changes at settings 6, 10 and 20 (menu -4, Normal and +10).

The separate bloom catalogue previously identified images by their decoded
colour pixels, allowing only the original 0/4 black-floor adjustment. Gamma
changes many more channels. Before repair, the private Normal capture identified
190 emitting uploads, while the dark/bright captures identified 0 and 2. These
are per-run upload counts, not fixed scene inventories; the lost identification
was independently confirmed by source tracing.

`scripts/catalog_bloom_gamma.py` now generates exact expected image fingerprints
for all 15 original gamma settings from the same reviewed assets. It reproduces
the original palette transform, leaves palette index zero untouched, and retains
alpha and image layout. The resulting 25,907 sorted signatures point into the
existing mask/gain catalogue. `engine_texture.c` first tries the original image
identity, then this exact-variant lookup. A binary search selects the existing
reviewed gain and mask; uploaded artwork is never changed by the matcher.

This preserves selective bloom rather than admitting generally bright surfaces.
The offline catalogue contains 26,370 reviewed texture/setting cases. An
independent compiled-matcher audit checks all 3,682 decodable original textures
at all 15 levels: **55,230 cases**, including unselected artwork and malformed
colour mutations. Seventeen alias cases become completely black after palette
quantization; the existing emission gate rejects their maximum 4/255 intensity.
No nonblack image changes its reviewed gain or mask. The previously known sparse
resource 7054 remains excluded from this decode census.

After repair, the three live gamma runs share 589 uploaded texture handles,
including 188 emitters. Every shared handle has the same emission gain in all
three runs. All 64 sampled RGB6 mappings match the generated tables at each of
the three gamma levels. Shadows, haze, strength 70 and the selected native AA
remain active. The tests do not claim a whole-screen gamma transform: this is
the original texture-palette behavior.

## Validation, regeneration and recovery

The maintained animation regression executes the native capability statements
in scratch C memory and then the original x86 selection/menu/startup slices.
It fails against the saved pre-fix source and passes after repair. Resource
loads in that isolated test are bounded mocks; the separate live runs establish
actual loading and rendering. The native-session GPU test checks the real
callback at 0/2/4 samples. Bloom regressions cover every gamma level for an
original tracer, reject altered artwork, and guard the exact base catalogue
hash, variant header hash, sorted keys and mask-index bounds.

The complete final suite contains 120 checks. Private runtime evidence uses
headless Gamescope/Xwayland on Intel Iris Xe, copied settings/saves and a
hardware-free silent sink. Owned child processes and audio are cleaned up.
Normal INI and CFG hashes match the saved baseline. The initial menu probes
reached Sound/Control; the final Graphics Setup capture visibly shows EXTREME.
The runtime scenes are bounded Mission 4 and Mission 35 checks, not campaign,
Windows, long-session or normal desktop interaction acceptance. Some diagnostic
runs overlap; their FPS overlays are not comparative performance measurements.

After changing the base bloom selection, regenerate it with
`scripts/catalog_bloom.py`, then run `scripts/catalog_bloom_gamma.py`. The latter's
`--check` reproduces the variant header and evidence without overwriting them.
The integrity test refuses a stale gamma-to-mask mapping after a base catalogue
change. Generation uses the existing C compiler for a small temporary hashing
helper; the runtime has no Python or compiler dependency. See
[selective bloom](SELECTIVE-BLOOM.md) for emission ordering and mask ownership.

The pre-task executable and changed existing source files are saved under
`local/graphics-options-fix-20261107/baseline/`, with a SHA-256 manifest. A narrow
rollback restores those implementation files and rebuilds, or restores that
saved executable while the game is closed. Do not restore the whole working
tree or overwrite later user settings. The capability change and exact image
identity logic use portable C; no Windows build/run acceptance is claimed.
