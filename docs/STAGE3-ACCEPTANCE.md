# Stage 3 Linux engineering acceptance — signed off 2026-11-02

**Naming update — 2026-11-07:** the application shortcut is now **G-Police: Recommissioned**.
Older G-Police Recomp references below describe their recorded checkpoint;
see [current project naming](PROJECT-NAME.md).

This is a **dated acceptance record**, not the current work queue. Native
development continued after the sign-off binary and INI below. The user has
selected this repository as the sole active baseline; the prior Wine/DLL mod is
read-only reference material. [Current native status](NATIVE-BASELINE.md)
records open Graphics Options and broader validation limits, the later edge
fixes, and the current user request enabling C060 shadows, 2× MSAA and 4× AF. Preserve
the exact sign-off identities and scope below as historical evidence.

Stage 3 engineering is complete on the tested Linux host. The existing
**G-Police Recomp** application shortcut now selects the direct native renderer
with the chosen restoration enhancements. Full campaign progression is reserved
for the user; Windows implementation and testing are deferred. This acceptance
covers the engineering and bounded runtime evidence below, not untested campaign
missions or universal hardware compatibility.

## Implementation delivered

The game uses recompiled original logic plus reconstructed platform and renderer
modules. SDL2/OpenGL3.3 core renders original geometry directly into RGB8 output;
45 guarded primitive entries have native implementations. Actual3200×2000
gameplay and exact2× MSAA have run on the current Intel GPU through SDL X11 and
Wayland in private compositors. Original texture and movie data remains intact.

The native INI carries the chosen controls, strafe, full detail and range settings,
Hor+ and FOV, HUD/map, filtering and AA, menu masters and original highlight pulse.
Loadout rotation now uses elapsed time. Exact repeated frontend command streams
reuse pixels and skip presentation with event/periodic refresh. Optional
controller bindings, resource overrides and C060 player shadows are implemented
and disabled by default. Their individual reports state acceptance limits.

## Current evidence

| Check | Result and scope |
|---|---|
| Optimized component suite |85/85 host tests pass, no skips on182e31e1;14 additional hidden Intel GPU fixtures pass at exact2× MSAA; see `evidence/stage3-renderer-component-final.json` |
| Native resolution/AA |3200×2000 logical and drawable game scene, RGB8, exact2×; private X11/Wayland |
| Source behavior |Bounded original-body geometry/material oracles, source hook/hash guards |
| Menu presentation |Intel pixel tests and ASan/UBSan cover exact reuse, changed pulse, texture order, expose and periodic refresh |
| Resource bounds |2047 original registration indexes,2048 TEX cache entries,2303 usable GPU slots;1100 simultaneous GPU images tested |
| Loadout timing |Elapsed-time component tests and actual copied-save loadout observation;30fps reference assumption documented |
| Shadow depth and appearance |Focused GL regression separates the old16× depth error; actual3200×2000/MSAA2 receiver crop has4,595 darkened pixels, zero brightened, with sample pixels retained after HUD; default off |
| Lifecycle |Repeated mission/menu/mission passes on private X11 and Wayland; normal original UI Quit on Wayland; `evidence/stage3-native-lifecycle-final.json` |
| Campaign |M1 historically completed; M2 completed and saved by user on preceding build; copied slot2 loads M3 and completes49seconds of bounded native flight on d0e01274; no M3 completion or full-campaign claim |

## Final build and activation results

Earlier candidate9827d94a repeated mission/menu/mission transitions passed on private X11 and Wayland at
3200×2000 with2× MSAA, returning to640×480 menu coordinates and zero menu MSAA.
The Wayland run also completed the original Main Menu and Quit Game confirmations,
ending with ExitProcess(0) and complete private-service cleanup. X11 ended with
owned compositor cleanup; it is not claimed as a normal menu exit. See
`evidence/stage3-native-lifecycle-final.json`.

The user confirmed Options opens through the existing normal shortcut. That
check used its preceding renderer choice. Synthetic pointer clicks failed the
same way in both private reference and native probes, so no input change was
made without evidence of a native defect.

Final source is committed locally through `171930270755d61081c63b440a60f6a0d19cd25f`.
Final launcher testing found and repaired the omitted original loadout-return
callback `43B7C0`. The unchanged former failing action sequence now returns from
loadout to the campaign frontend and remains alive through the 92-second test,
without an unresolved callback or crash. A separate ordinary-launcher run loads
Mission 1 at 3200×2000 RGB8/MSAA2, returns to the campaign menu and exits through
original Quit Game with `ExitProcess(0)`. Its crash log is empty and its private
silent audio capture contains 5,137,845 nonzero samples. Both used the exact
binary and configuration activated below. See
[normal-launcher evidence (reference)](HISTORICAL-REFERENCES.md#ref-ce4d16f94957).

Clean run05 passed from an empty generated/build tree after fresh pinned-framework
checkout and twice-replayed patches. All 178 generated files and the prepared
snapshot match; no source/framework drift occurred. All targets built and 82
CTests passed, with three expected GPU skips under SDL dummy and zero failures.
The normal host suite independently passed all 85 without skips, plus 14 GPU
fixtures at exact 2× MSAA. This is same-host source-clean proof, not a hermetic or
fresh-machine build guarantee. See [clean-build evidence (reference)](HISTORICAL-REFERENCES.md#ref-6baebeb87033).

| Activated artifact | SHA-256 |
|---|---|
| `build/gpolice-native` | `182e31e1ad7a192aefd1904bab17e71370e7ef79cbbf1faf95ddd474cb22cff3` |
| `build/GPoliceNative.ini` | `79b2517159e3864047f75863c5cec867709a440dcb4688db6ea6984db3d21280` |
| Independent clean-build executable | `1395e0809389cc4524c5f12d1afeac24518e1ed3a843b4e1f526ef6e2707b543` |

The INI hash above identifies the exact tested sign-off configuration. After
sign-off, the user requested AA and AF off. The current live INI is now
`028af1f12a53f8d064986b63e90954a710ea7c3cbd32008559a5051491ecacc8`;
the binary is unchanged. The settings-only change is recorded in
[the graphics settings evidence (reference)](HISTORICAL-REFERENCES.md#ref-e99b38ecb7bb).
The user subsequently chose nearest texture filtering. This later preference
does not change the identities of the Stage3 acceptance run.
The user's later Graphics Options screenshot exposed a separate original-menu
compatibility gap: Filtering, Haze and Lensflare are marked Unavailable under
native OpenGL, whereas the wrapped version only greyed out Anti-Aliasing.
This was not covered by the earlier Stage3 sign-off. Filtering works through the
native INI, but the menu rows have not yet been restored or validated end to end.

Activation changed `Renderer=reference` to `opengl`, refreshed obsolete comments
and made the existing disabled shadow defaults explicit. All other existing
choices were preserved. Campaign save, original preferences, prepared snapshot
and desktop shortcut retain their pre-activation hashes. The ordinary launcher's
check mode passed against the installed paths and config. Previous executable
and INI are backed up in `local/stage3/pre-native-activation/`; identities and
preservation checks are in [the sign-off record (reference)](HISTORICAL-REFERENCES.md#ref-023619e4457d).

## Acceptance boundaries

Campaign objectives, later aircraft, optional missions and extended play remain
user testing. Physical controllers require testing if enabled. Private
compositor evidence does not replace visible desktop pointer/focus assessment
or subjective audio and flight feel. Windows, installers and distribution are
Stage4 work. Same-host clean regeneration does not establish a hermetic build,
fresh-machine setup or identical executable bytes across toolchains.

## Recovery and reporting

The ordinary entry remains **G-Police Recomp** in the application menu. Its
launcher records executable/config hashes and complete logs in `local/play-runs/`.
If a run fails, preserve its `run.log`, `crash.txt`, `crash-summary.txt` and
`result.json` where present; include the mission, weapon/action and save used.
Do not replace a campaign save with a private test copy.

Setting `[Native] Renderer = reference` in
`build/GPoliceNative.ini` selects the retained software comparison backend.
For exact pre-activation recovery, close the game and restore `gpolice-native`
and `GPoliceNative.ini` from `local/stage3/pre-native-activation/` to `build/`.
This changes neither `local/play-saves/` nor the separate historical Wine mod.
The independently accepted Stage2 files remain in `local/stage3/baseline-17233dc/`.
