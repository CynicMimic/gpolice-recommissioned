# G-Police: Recommissioned — project naming

The native Linux port is named **G-Police: Recommissioned**, as requested on
2026-11-07. This replaces the development label **G-Police Recomp** in the host
game window, application-menu shortcut, launcher help, launch messages and
startup/crash notifications. Restart the game to use the rebuilt window title.
The installed shortcut keeps the existing icon and launch options.

## Where the name is applied

[src/main.c](../src/main.c) supplies the complete name to `hle_screen_open`;
the existing SDL host creates the window with that title. This applies to both
the native OpenGL renderer and the retained reference renderer through their
shared window creation. [scripts/play_native.py](../scripts/play_native.py)
uses the name in its help text, launch status, failure summary and desktop
notification titles. The native executable was rebuilt after changing the title.
[CMakeLists.txt](../CMakeLists.txt) records the name in the project description.

The installed `~/.local/share/applications/gpolice-recomp.desktop` now has
`Name=G-Police: Recommissioned`, a matching description and an added
`Recommissioned` search keyword. Its `Exec`, `TryExec`, working directory, icon,
X11 selection and desktop-entry filename are unchanged. Retaining that filename
preserves references from pinned launchers instead of creating a second entry.
The desktop application database was refreshed after installation.

Both [the INI template](../config/GPoliceNative.ini) and the live
`build/GPoliceNative.ini` identify the port in their first comment. No option
value changed. The README, documentation index, baseline and current launch
instructions use the new name. Dated sign-offs carry a naming notice while
keeping their original observations and hashes. Future conversation exports
use the new name by default; existing conversation archives remain historical.

## Stable paths and original-game identity

The display name does not require a file or save-format migration:

| Purpose | Retained name or path |
| --- | --- |
| Repository directory | `native-recomp/` |
| Build target and executable | `gpolice-native`, `build/gpolice-native` |
| Native settings | `config/GPoliceNative.ini`, `build/GPoliceNative.ini` |
| Launcher | `scripts/play_native.py` |
| Desktop ID and icon | `gpolice-recomp.desktop`, `gpolice-recomp` |
| Player progress, controls and demos | `local/play-saves/` |
| Original runtime data | `local/oem-v1.19.2-game-data/`, through `local/data-view-v2/` |

These names are compatibility identifiers used by the launcher, tests and local
assets. Original `GPOLICE.CFG`/save names, registry emulation keys, resource pack
names and diagnostic markers retain their existing formats. Original title/logo
artwork, in-world G-Police references and preserved OEM source data are unchanged;
this change introduces the port's name without replacing authored graphics.

## Validation — 2026-11-07

The [dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-57fa63899490) records the
rebuilt executable identity, installed shortcut, preservation checks and logs.
The native build succeeded. The five existing focused tests passed:
`private-path-overlay`, `original-file-preservation`, `crash-reporting`,
`native-configuration` and `native-settings-persistence`. The ordinary launcher's
`--video x11 --check` validated its input paths and current configuration.
The staged and installed desktop entries passed `desktop-file-validate`.

A private X11 launch used copied saves, a copied live INI and the verified
hardware-free `silent-test` audio sink. The actual window tree reported the
exact title `G-Police: Recommissioned`; a window-close request after five seconds
exited with status 0, with no crash report or X11 errors. Owned audio services
were cleaned up. This is a title/startup/exit check, not a new gameplay, campaign,
Windows or subjective visual-acceptance result. The reference renderer was not
launched separately. All 102 recorded save, original-data and artwork files
remain byte-identical. Both INIs differ only in their first comment.

## Recovery

`local/recommissioned-20261107/before/` contains the exact pre-change source,
documentation, executable, INIs and desktop entry. `before.json` records their
SHA-256 hashes and the preserved save/data/artwork inventory. Restore only the
naming edits from this snapshot if reverting later, retaining subsequent work.
For an immediate runtime rollback, restore its `build/gpolice-native` and the
saved desktop entry; the settings and save paths do not need migration. Revert
only the first INI comment if later settings edits have occurred. Do not reset
the repository or replace user saves to undo a name change.
