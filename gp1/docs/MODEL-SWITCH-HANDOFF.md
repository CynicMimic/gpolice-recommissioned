# Stage 3 completed engineering handoff — 2026-11-02

**Historical handoff.** Its final commit, executable and INI hashes identify
the Stage 3 sign-off only. Later native work and user reports supersede it as a
current task list. `native-recomp/` is now the sole active development baseline;
the former Wine/DLL mod is read-only reference material. Start with
[NATIVE-BASELINE.md](NATIVE-BASELINE.md) and the latest DEVELOPMENT.md entries
before using the recovery and testing detail below.

Read [STAGE3-ACCEPTANCE.md](STAGE3-ACCEPTANCE.md) and
[STAGE-STATUS.md](STAGE-STATUS.md) first, then the latest DEVELOPMENT.md entries.
Stage 3 Linux engineering is signed off. The existing G-Police: Recommissioned shortcut
uses `build/gpolice-native` with `build/GPoliceNative.ini`, now `Renderer=opengl`.
The user's next work is campaign progression testing; Windows is deferred.

Final source commit: `171930270755d61081c63b440a60f6a0d19cd25f`.
Normal binary SHA-256: `182e31e1ad7a192aefd1904bab17e71370e7ef79cbbf1faf95ddd474cb22cff3`.
Live INI SHA-256: `79b2517159e3864047f75863c5cec867709a440dcb4688db6ea6984db3d21280`.
The acceptance and sign-off evidence contain the remaining artifact identities.

All 85 host tests and 14 exact-2× Intel GPU fixtures passed. Clean run05 passed
with 178 identical generated files, no source drift and 82 tests plus three
expected GPU skips under SDL dummy. The exact final binary/config passed the
ordinary launcher: loadout, native 3200×2000 flight, campaign menu, normal Quit.
The formerly failing loadout-Escape callback path passed separately. No pending
build or activation gate remains. These are bounded tests, not full campaign
completion or a controlled desktop performance benchmark.

The user's M2-completed save and preferences were preserved byte for byte.
Private copied-save M3 entry passed on the documented earlier candidate, not a
full M3 objective run. Keep these evidence identities distinct. User-confirmed
Options selection works; synthetic private clicks failed identically in both
renderers and did not justify an input change.

For recovery with the game closed, restore binary and INI from
`local/stage3/pre-native-activation/` to `build/`; saves are separate.
`Renderer=reference` also retains the software comparison path.
The Stage 2 baseline remains in `local/stage3/baseline-17233dc/`.
Preserve user saves, original media/assets, four supplied menu masters and synced
sources. Background gameplay must use copied saves and isolated silent audio.
The repository is local-only Git. See STAGE4-PREPARATION.md for optional later
work. The [historical paused handoff](history/model-switch-renderer-checkpoint.md)
is retained for provenance and does not describe current outstanding work.
