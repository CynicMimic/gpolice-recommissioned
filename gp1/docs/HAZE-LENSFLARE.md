# Native Haze and Lensflare

## Distance update — 2026-11-07

The later [player-centred distance update](PLAYER-DISTANCE-20261107.md) separates
the Haze colour switch from distance fading. Haze OFF removes coloured atmosphere
while the native world still fades by distance from the player.

As of 2026-11-06, Haze uses [world-anchored dome atmosphere](WORLD-HAZE-20261106.md)
by default. The active dome supplies its original colour, and density increases
with world altitude and viewing distance. The current guide covers ordering,
controls, validation and limitations. Lensflare retains its independent original
option. The sections below preserve the 2026-11-03 capability restoration and
original-gradient evidence; they are historical, not a description of the new
world atmosphere. `GP_HAZE_MODE=original` selects that gradient for comparison.

The restoration build's later reported first-shot crash is addressed by the
[linked textured edge-stream correction](NATIVE-TEXTURED-VARIANTS.md#combat-edge-stream-correction--2026-11-03).
Its validation and build identity supersede that executable; the Haze capability
change and the historical effect checks below remain unchanged.

Haze and Lensflare are available again in Graphics Setup as of 2026-11-03.
The missing coloured gradient across the upper view is the original Haze
horizon overlay. It is not a replacement sky texture or a fixed olive tint:
the original level/region data supplies red, green and blue components, and
original camera orientation and altitude calculations shape and attenuate it.
The private Mission 4 capture confirms the olive-to-black gradient. Other
colours are retained by the same RGB path; a red-region visual comparison has
not been performed.

## Why both effects disappeared

The native session's `4949D4` capability query returned mode 8 but zeroed all
remaining capability fields. Original startup code at `424EAC..424EC8` requires
blend bit 4 at capability offset 8 and mode bit 8 at offset 4. When either is
missing, it clears both active option bytes: Haze at `504FDC` and Lensflare at
`504FD9`. Subsequent saves can therefore turn previously enabled options OFF.
The menu also tests these capabilities when drawing and accepting mouse or
keyboard selections. This was an availability declaration error; repainting
the menu labels would not have restored the effects.

`src/render/native_session.c` now supplies bit 4 at offset 8 and a nonzero
value at offset 24. The latter is required by the original initial/keyboard
row-selection paths for Haze. Mode 8, the structure identifier and the other
fields remain unchanged. In particular, the original Filtering and
Anti-Aliasing rows remain unavailable and their native INI controls retain
ownership. The change does not select a legacy renderer or create Direct3D
objects. It advertises the blending already implemented by native OpenGL.

## Rendering and colour ownership

The original frame loop calls `451430` when Haze is enabled. That routine reads
the current atmosphere entry through `514D38`, selects the entry for the current
region and consumes its three colour bytes at offsets 16–18. Original tilt,
altitude and viewport calculations determine the four horizon corners and
colour attenuation. `455AB4` prepares a coloured-top/black-bottom quad, and
`49F330` is handled by `engine_general_polygon_entry.c` and the existing native
general-polygon decoder and material owner. The native GPU interpolates those
vertex colours. No artificial colour constant, new fog distance or whole-screen
post-processing pass is introduced.

Lensflare's independent option byte gates original routine `457600` at frame
call site `458A98`. Its existing source visibility, source colour and sprite
submission rules remain authoritative. Enabling the option does not imply a
flare is visible in every view. The restored horizon has been inspected in
flight; individual flare sources and occlusion have not received a new visual
acceptance pass in this change.

## Settings, operation and recovery

Use Options → Graphics Setup → Haze or Lensflare, then Left/Right to toggle.
Choose **OK** to accept or **Cancel** to discard the staged changes. These
remain original `GPOLICE.CFG` profile settings, not new INI keys. The normal
native launch uses the `GFX1_Haze` and `GFX1_Lensflare` choices. The shipped
native CFG already starts both ON. The user's current saved profile had both
OFF; this request changes only those two lines back to ON. Other preferences,
control bindings, campaign progress and saves are preserved. Restart the game
to load the rebuilt renderer and saved choices.

The pre-change binary, native INI, session source, session test and user CFG
are retained under `local/haze-flare-20261103/baseline/`. To undo this specific
change, restore the saved binary and those two CFG choices while the game is
closed. Do not replace the entire CFG after later user changes. Future builds
must also revert the two capability writes to undo the implementation.

## Validation and limits

The native-session regression checks the capability fields and verifies that
Filtering/AA remain unadvertised. The focused native-session GPU fixture passes at 0×, 2× and 4× samples.
The separate complete 112-test suite passes on an
owned offscreen GPU display. A private silent Mission 4 run loads, renders the
restored horizon during cockpit and free-camera views, and completes bounded
cleanup without remaining private audio processes. The graphics menu visibly
shows both options ON, accepts keyboard selection, and toggles each OFF. Choosing OK writes both OFF choices to the private CFG;
a separate launch reloads both OFF and saves both back ON. A copied OFF profile
removes the coloured horizon in the same Mission 4 starting view.
Evidence, build identity, private settings and capture paths are recorded in
[evidence/haze-lensflare-20261103.json (reference)](HISTORICAL-REFERENCES.md#ref-a985d4017414).
These results do not establish every region/mission colour, individual flare
occlusion, Windows behavior or performance gains. The private test's lower
traffic/distance settings are not the user's normal saved profile.
