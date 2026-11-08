# Removed feature: historical raccoon billboard record

Removed on 2026-11-07 at the user's request: menu control, INI section, runtime
selector, embedded replacement pixels and generator. Original billboard
artwork/animation remain. The guide below preserves the earlier implementation
and its evidence; none of its activation instructions apply to the current build.
See [the current graphics guide](GRAPHICS-MENU.md).

# Extra raccoon picture in the sumo billboard family

## Extreme replaces the sumo boards — 2026-11-07

Extreme selects original replacement billboard models whose animated adverts do
not include the sumo image. `Racc=1` therefore cannot display the raccoon on those
boards. Low, Normal and High retain the rotating sumo family; High also replaces
some standalone boards. The supplied artwork and matcher are unchanged. See
[the asset-table assessment](MENU-RETURN-CRASH-20261107.md#raccoon-assessment).
The appearance description below applies wherever the sumo family is loaded.

The supplied `racc.png` joins the animated sumo face of the rotating billboard.
The renderer alternates the original sumo and the supplied raccoon on complete
appearances of that face. It selects the next picture only after **all eight
strips have settled on the red-and-white emblem**, when the sumo face is hidden.
The chosen picture stays fixed through its incoming turn, full display and
outgoing turn. There is no independent image timer.

The character and emblem faces retain their original artwork. Both the base
sumo texture and its ATX frames can appear on rotating panels. This is a native GPU presentation
addition; the original ATX animation and archived resources are unchanged.
The previous six-second schedule caused visible popping and is superseded by
the rotation-based selection described here.

## Image and selection ownership

The source is preserved byte-for-byte in `assets/billboards/raccoon.png`. It is
64×64 RGB with 1,313 distinct colours. The native upload preserves every supplied
RGB value; it does not silently quantize the image to 16 colours. The build helper
preserves the PNG row order and adds opaque alpha. The first implementation
reversed the rows based on an exported sumo reference; actual Mission 4 rendering
showed the raccoon upside down. The corrected upload uses the supplied
PNG row order directly. Runtime placement, rather than the reference export's orientation,
is authoritative for this draw path.

`src/render/engine_texture.c` identifies the sumo family only after ordinary
TEX/PAL/BMP acquisition and decoding. It requires the 64×64, 16-colour,
opaque packed-four-bit descriptor and byte-identical original bitmap 5513,
and a known sumo slot: base TEX 5507 (`0x5134fc`) or one of the four ATX
TEX 8122–8125 slots (`0x5161d8` through `0x5161e4`, four-byte aligned).
The base texture has no ATX picture animation, but is used on the physically
rotating Mission 4 panels. Texture animation and geometry rotation are distinct.
The full bitmap header and all 2,048 packed pixel bytes must match. Valid
palette variations are allowed: the image identity is the indexed artwork,
not its current colours. Ordinary decoding still validates the palette span,
header, colour count and RGB6 range before this check. Changed bitmap data
fails membership even if its resource handle or address is reused.

This supersedes the first version's archive-palette equality check. In a private
Mission 4 diagnostic, all five sumo textures (static 5507 and animated
8122–8125) had the exact archived bitmap and expected descriptor. Static 5507
and three animated frames failed the old palette comparison; only 8124 passed.
The source of those runtime colour changes was not traced. The initial unit
fixture used unchanged archived palettes and therefore missed this failure.
Matching the full image bytes retains a strong content guard while allowing
colours to change. The check does not select by mission number or merely by
resource address. The recognition correction included base TEX 5507; that membership is retained.

Each texture cache owns one additional GPU image, uploaded when its first matching
sumo image is registered. Ordinary texture metadata, registration tokens and
original GPU images remain authoritative and unchanged. Actual image lookup
selects the extra GPU image only for matching family entries during the raccoon
appearance. The extra image is released on cache destruction or GPU suspension;
prepare/re-registration recreates it. No per-frame uploads are needed. Texture
coordinates, scene lighting, fog, depth, sampling preferences and geometry remain
on the existing draw path. The supplied image introduces no transparency.

`src/render/native_session.c` samples the eight original strip angles at
`0x5365a6` through `0x5365b4` once per gameplay render frame. The texture cache
changes its choice on entry to the all-eight-at-`0xaaa8` pose. Repeated samples
of that pose do not change it again. Partial/staggered turns cannot trigger it.
The state survives GPU suspension and palette changes, and a new cache starts
with the original sumo. Outside gameplay the observer is suspended. Time-stop
therefore holds both the strips and their chosen image. Demo seek/replay has
not received separate visual acceptance; selection follows observed rotations,
not a reconstructed count of skipped cycles.

## Original animation trace

The earlier [billboard investigation](BILLBOARDS-20261103.md) left animation
rates unresolved. The relevant routine is now identified: `sub_004D4938`
initializes ATX resources and preloads their frame textures; `sub_004D4988`
selects frames in `generated/recomp_0146.c`. At OEM address `0x4d4a37`, it
reads a TEX handle from the current frame's eight-byte record. ATX header +4
is frame count, +6 is frame interval in milliseconds, +8 is last-step time and
+14 is frame index. Original advancement uses strict elapsed > interval and
catches up over skipped intervals; a clock rollback resets the frame state.
The sumo list contains eight entries at 600 ms each.

World update `sub_00475B14` copies simulation time `0x509e90` to `0x53512c`.
It ultimately comes from `sub_00482540`, which accumulates `timeGetTime` deltas
only while the original nested pause counter is zero. This still drives ATX colour animation, but no longer selects the extra picture.
No generated OEM function was patched for this feature.

Physical panel motion is separate: `sub_0047A8B0` initializes it and
`sub_0047A98C` advances eight staggered strips. `sub_0047AB80` exposes their
angles to the model transform. Each strip has a delay, velocity and phase in
the eight six-byte records at `0x536268`. Updates advance acceleration and
deceleration by fixed steps, so a wall-clock estimate drifts with update rate.
The resting front-view poses are `0x5554` (sumo), `0xaaa8` (red-and-white
emblem) and approximately zero, often `0xfffc` (character). Private Mission 4
captures correlated all eight recorded angles with each visible face.
`GP_BILLBOARD_TRACE=1` logs each safe selection change for diagnostics.

## Operation, validation and recovery

The normal native executable includes the image. In `build/GPoliceNative.ini`,
use the following setting and restart the game after changing it:

```ini
[Billboards]
Racc=1
```

`1` enables him; `0` keeps the original billboard artwork. The template, live
profile and parser fallback all use `1`, preserving the previous enabled
behaviour when the key is absent. Only integer values 0 and 1 are accepted;
invalid values fail normal configuration validation before gameplay. The native
host reads the setting once at startup and passes it through the renderer session
options to the existing per-frame billboard enable gate. This changes image
selection, not the original animation, source assets or saves. The existing
`GP_RACCOON_BILLBOARD=0` diagnostic switch can still disable him for a session,
but cannot force him on when `Racc=0`. There is no in-game menu or live reload
for this option. The software
reference renderer remains original; this addition belongs to the native GPU
texture owner. It does not add billboards to levels without the sumo family.

The focused texture-owner regression checks eight staggered rotations and
8,000 repeated paused samples, both draw lookup paths, all five eligible slots,
new-cache reset, all five original palette variants and valid changed palettes,
exact bitmap recognition, disabled selection, metadata preservation, changed
bitmap rejection, GPU suspension/recreation and complete image release.
All 112 CTests pass after the rotation fix. Runtime evidence is recorded below.
Generated pixels preserve the supplied image without changing row order. Earlier
evidence remains in `evidence/raccoon-billboard-20261103.json`,
`evidence/raccoon-billboard-fix-20261103.json` and
`evidence/raccoon-transition-video-20261103.json`.

The previous executable and configuration are retained under
`local/raccoon-billboard-20261103/baseline/`. Restoring that executable reverses
this addition; the config backup is provenance, not a requirement to overwrite
later settings. Original game archives, user saves and supplied PNG are preserved.
No Windows test or all-mission visual acceptance is claimed.

### First-build runtime boundary (superseded)

Two isolated Mission 2 runs reached gameplay and completed compositor/native/audio
cleanup with no remaining owned processes. Neither logged a matching sumo image
upload, so these runs do not establish that the raccoon appeared on a billboard.
The first camera remained inside the hangar. At that checkpoint the user elected to perform the
visual check. The user subsequently reported that Mission 4 showed the sumo but not the
raccoon, triggering the live palette investigation described above.

### Earlier appearance/orientation check (timer superseded)

The final native build `f5f4d511beb4b808b7e92e279c90da476f465c92bd8306cdc9d89ec92872acfe`
was tested in Mission 4 using a private 1600×1000 display, copied saves and
hardware-free silent audio. The target is the billboard on the right when facing
the closed gate, opposite the cake billboard. Capture
`local/raccoon-billboard-fix-20261103/upright/upright-frame-53.png` shows the
raccoon upright on the actual rotating strips; frame 56 shows the original sumo.
Other captures retain the original character and emblem faces. Let the billboard
continue rotating: the added six-second clock interval only changes the sumo
faces, which are not always pointing toward the viewer.

The earlier `portrait` run established visibility but exposed inverted artwork;
that build was rejected and the row reversal removed. The final `upright` run
exited with compositor status zero, no native child remaining and successful
owned-audio cleanup. Normal configuration bytes and supplied source pixels are
unchanged. Temporary forced texture loading and diagnostic traces were removed
before the production build; the final capture uses ordinary scene loading.

Restart through the normal native shortcut before checking Mission 4. No other
mission is claimed as visually verified. Pause/time-stop use the existing game
clock and unit-tested selection, but were not separately exercised in this
visual correction. The immediately preceding failed build is preserved under
`local/raccoon-billboard-fix-20261103/baseline/`; the older pre-feature rollback
listed above removes the feature entirely. See the correction evidence JSON for
exact hashes, test logs, rejected runs and cleanup records.

### INI control — 2026-11-03

The INI control was added after the visual correction above. Configuration
validation covers default-on behaviour, both numeric choices and rejection of
out-of-range/non-numeric values. The existing billboard test covers disabled
image selection. All 112 CTests passed, and the final executable accepted INI
values 0 and 1 and rejected 2 using `--check-config`. The live file was validated
and its other bytes were preserved. Current build/test evidence is in
`evidence/raccoon-ini-20261103.json`. This small settings change uses the prior
Mission 4 visual evidence; no new gameplay capture is claimed. The prior binary
and live INI are retained in `local/raccoon-ini-20261103/`. To use that older
binary, remove only the new `[Billboards]` section from the current INI because
its older strict parser does not know `Racc`; retain any later unrelated edits.

### User-video transition diagnosis (subsequently fixed) — 2026-11-03

The user's 28.234-second recording `2026-11-03 21-37-03.mkv` confirms the
remaining timing defect. At about 6 seconds the sumo becomes the raccoon while
the billboard faces remain pointed toward the viewer. At about 21.5 seconds the
raccoon is revealed by a normal strip rotation. Near 24 seconds he switches back
to the sumo partway through the outgoing rotation. These differences explain
why some transitions look natural and others skip.

`src/render/billboard_sequence.h` selects the extra image with
`game_ms % 12000 >= 6000`. Both texture lookups in `engine_texture.c` apply
that choice immediately. The original panel geometry rotates independently;
sharing the simulation clock does not synchronize the image swap with a safe
point in the panel motion. This is an implementation timing defect, not evidence
of a bad PNG or an INI parsing failure.

The required correction is to select one picture for each complete appearance
of the sumo face and hold it through that face's incoming rotation, dwell and
outgoing rotation. Selection must change while the face is hidden, with the
strips kept coherent. The physical rotation owner and safe change point still
need tracing; changing the arbitrary six-second delay is not a verified fix.
This pass observed the video and inspected source only. No executable, INI,
save or original resource was changed and no new gameplay was launched.
Evidence and timestamped frame sheets are recorded in
`evidence/raccoon-transition-video-20261103.json` and
`local/raccoon-transition-video-20261103/`. Audio was not part of this visual
investigation.

### Rotation synchronization fix — 2026-11-03

The six-second selector is replaced by the observed all-eight-strip safe pose
explained above. Build
`056221dac1e18663bad2acaeb754deceb20624af2c3db3de90b4eb3beeedf181`
passed all 112 CTests and a private native GPU Mission 4 run at 1600×1000,
using copied saves and hardware-free silent audio. Normal scene loading logged
base TEX 5507 as the matching draw texture; no forced texture loading was used.
An initial candidate incorrectly excluded that base texture on the assumption
that a static picture implied static geometry. Its private run showed no
raccoon, so it was rejected and the base texture restored before this final build.

Sixty closely spaced compositor captures over approximately 12.3 seconds show
nine consecutive sumo-face appearances alternating between him and the sumo.
The selected picture persists through the visible incoming and outgoing strips;
no mid-appearance swap is present in this sampled sequence. Original character
and red-and-white emblem faces remain intact. The contact sheets are
[`panels-0.jpg` (reference)](HISTORICAL-REFERENCES.md#ref-6378bef5665f) and
[`panels-1.jpg` (reference)](HISTORICAL-REFERENCES.md#ref-2284a59be3de).
These are sampled frames, not a continuous every-frame recording. An attempted
X11 recording captured black instead of the OpenGL surface and is explicitly
excluded from visual evidence.

T time-stop was engaged at 64 seconds and released at 72 seconds. Observations
at 64, 66 and 70 seconds held all eight angles at `0xaaa8` and the original
update clock at 46,701 ms, with unchanged emblem artwork. Subsequent captures
show rotation resumed and him displayed again. The sequence test separately
checks that a held safe pose cannot toggle the choice repeatedly. The final
run logged 44 safe selection changes over its full duration. Compositor and
native cleanup completed, all owned audio process groups stopped and the
private runtime directory was removed.

The live INI is byte-identical to the pre-change backup and still has `Racc=1`.
The checked-in supplied PNG retains its previously recorded hash; no image
pixels or original game archives were changed. To disable him, set `Racc=0`
and restart. To restore the previous timer implementation instead, restore only
`local/raccoon-rotation-20261103/baseline/gpolice-native` to the normal build
executable while the game is closed; the current INI remains compatible. That
rollback restores the known transition defect and is retained for provenance.

See [rotation evidence (reference)](HISTORICAL-REFERENCES.md#ref-c602b4a0f66f) for hashes,
logs, rejected checks and cleanup records. Acceptance is limited to this
private Mission 4 camera and the focused regressions. This texture-family
selection is shared; independently moving geometry or nonrotating signs using
the same textures have not been audited across every mission. User desktop,
all-mission, demo-seek and Windows visual acceptance remain separate.
