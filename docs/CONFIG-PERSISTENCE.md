# Original UI configuration persistence — 2026-11-01

For the current native editor, see [Control Setup](CONTROL-SETUP.md). Existing saved keyboard controls are imported on entry when the INI override is disabled. A keyboard edit accepted in the native editor enables the INI override.

FOV uses a 4:3 horizontal baseline, defaults to 80°, and accepts 70–90°. Older
91–100° INI values are clamped to 90° on load; they are written back only on an
explicit save. Other out-of-range inputs still fail validation. Graphics Setup
supports click-and-drag numeric sliders; see [the current guide](GRAPHICS-MENU.md).

Graphics Setup uses the same atomic store for all schema-2 controls. It stages
changes until OK, checks external conflicts, and rolls back the runtime on a
rejected save. A resolution preview must be confirmed before it is saved. See
[the current graphics menu contract](GRAPHICS-MENU.md).


## Original audio rates restored — 2026-11-04

The extra `44,100Hz` token and extended CFG codec were removed. The normal
profile and shipped defaults use the original `22,050Khz` token again. Future
menu edits remain authoritative. See [audio settings](AUDIO-SETTINGS.md).
The older volume test below remains evidence for its historical build.


## Haze and Lensflare restoration — 2026-11-03

[Haze and Lensflare](HAZE-LENSFLARE.md) explains the native capability correction,
original region-coloured horizon and flare paths, CFG ownership, verification
and remaining visual limits.

The native game saves and reloads an original sound option through its real UI.
On executable `f5011966ecdc32a9d59a899daa89dba9c0af182bd067d6ac7bff2a4d76a5c51f`,
Options → Sound Setup → SFX volume → Left changed 5 to 4. Clicking the original
**OK** button wrote `FX_Vol = 4` to the private `GPOLICE.CFG`. The subsequent
original Quit Game → Yes path exited normally with status 0 after 21.64 seconds.

A separate native launch used an independent copy of those private saves. Its
original Sound Setup screen showed four SFX bars, with music still at five.
Both saved and reloaded configurations have SHA-256
`17f4622ae4e20dc5c2ec4590f12d3e968d51c55ee40e1f9429a1483afea82d44`.
The reload check used bounded cleanup after UI verification; its scripted quit
did not finish, so only the first apply/quit run is a normal-exit pass.

`evidence/native-config-persistence.json` contains the input/result identities,
exact seed-copy manifest, before/changed/reloaded screenshot hashes, the full
configuration diff and cleanup records. Decoded SFX-row pixels independently
count five, four and four red segments in the three retained UI captures.
Unique byte-identical screenshots are:

- `local/config-options-probe/config-sfx-before-verified.png`
- `local/config-options-v2-probe/config-sfx-changed-verified.png`
- `local/config-reload-probe/config-sfx-reloaded-verified.png`

All runs use private X11 displays and the verified hardware-free audio sink.
All five probe game processes and private audio services were verified gone.
All 39 original asset hashes and their view links remain intact; see
`evidence/config-persistence-asset-preservation.json`. The original configuration
also retains its pre-test hash, link inode and modification times. Normal
launcher settings, original assets and runtime source were not edited.

## Important distinctions

A preceding pause-menu SFX change visibly lowered its meter, but after a
verified natural exit its configuration still contained `FX_Vol = 5`. This
test does not establish that pause-only adjustments persist. The successful
path explicitly accepts Sound Setup with OK.

The accepted write also changed the software 8-bit configuration's
`GFX1_Lensflare`, `GFX1_Filtering`, `GFX1_Haze` and `GFX1_AntiAliasing` from ON to
OFF. These fields were not directly toggled. Their cause was not investigated;
the full diff is retained, and every change is confined to private test saves.

This verifies one original configuration option, not campaign save/load,
mission progression or original-Windows persistence parity. Early exploratory
runs are retained as incomplete: the first mission-exit route missed a second
confirmation, and an initial Sound Setup navigation run reached its time bound
before applying settings.

## Reusing private saves safely

`scripts/probe_native.py --seed-saves local/<completed-probe>/saves` copies the
seed into the new output's empty `saves` directory before starting any game,
display or audio process. `seed-saves.json` records each copied file's size and
SHA-256. Sources are confined to this native project's `local` directory.

The helper in `scripts/private_saves.py` walks source directories with
`O_NOFOLLOW` directory descriptors and opens files without following symlinks.
It rejects file/directory aliases, hardlinks, devices/FIFOs and foreign-owned
entries, checks for changes during copying, and creates independent private
files. A copy failure prevents launch. Original seeds are never reused as the
live write directory, and existing destinations are not overwritten.

`python3 tests/private_saves.py` passes eight checks covering copied bytes,
metadata-marker retention, source preservation, distinct inodes, and rejection
of file symlinks, directory symlinks, aliased parents, hardlinks, nonregular
files, outside sources and nonempty destinations. Output is retained in
`evidence/private-saves-test.txt`.

For menu navigation after an aborted mission: the campaign menu's **Main Menu**
choice opens an additional horizontal confirmation with default No. Select
Right/Yes and Return before navigating the actual main menu's **Quit Game**
choice and its own Right/Yes confirmation. The pause-menu mission-quit prompt
uses vertical Yes/No, where Up selects Yes.


## Removed billboard preference — 2026-11-07

The Racc control, `[Billboards]` INI section and replacement renderer were
removed. Current files omit the section. An imported old file containing it
reports an unknown-section error; remove that obsolete section before loading.
Original billboard artwork and animation remain unchanged. The earlier feature
record in [RACCOON-BILLBOARD.md](RACCOON-BILLBOARD.md) is historical only.

### HUD phosphor startup switch — 2026-11-04

`[HUD] Remastered=true` selects the reconstructed artwork and marked layout.
`PhosphorIntensity=75` is the default, accepting integers 0–100. Zero retains the
remastered HUD without glow; 100 gives intense phosphors. Both are startup
settings. The retired boolean `Phosphor` supplies Remastered only when the new
key is absent; explicit Remastered wins. The shipped/ordinary INI use the new
keys and preserve unrelated values. See [strength, migration, validation and
recovery](HUD-PHOSPHOR.md#digit-weight-and-independent-intensity--2026-11-05).

## Selective bloom — 2026-11-05

Bloom.Enabled and Bloom.Strength are native launch-time settings, defaulting to true and 35. They are not stored in original GPOLICE.CFG. The implementation added only the new section to the existing live INI; other settings were preserved. See [implementation and evidence](SELECTIVE-BLOOM.md).
