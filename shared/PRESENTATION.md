# Artwork in the development builds

**1 January 2027.** The sequel's four completed cockpits, its HD police mark and its blue icon are now in the source, so no artwork is made on your computer. The Havoc cockpit contains four parts and 11 small textures from G-Police for PC, and the police mark is the outline of that game's logo. They remain the property of the original game's owners.

**26 December 2026 · `gped` and `beta-3`.** The source includes the same presentation files used by the development installation. The games still need their supported PC and PAL media. The [Beta 2 installer](../gp2/tools/beta2/INSTALL.md) still accepts separate sound ZIPs. No remastered banks ship in this source tree. The original recordings, music, disc images, saved games and user settings are separate.

For a new checkout, follow [the first game build guide](../gp1/BUILDING.md) and [the expansion guide](../gp2/README.md#build-the-native-player). For an upgrade, back up custom artwork under previously ignored paths before pulling. Restore the tracked versions if you had generated stand-in fonts. Repeat the preparation steps and reconfigure each build you use. The desktop shortcuts and player profiles are independent of these source files.

## What to expect

| Area | G-Police | Weapons of Justice |
| --- | --- | --- |
| HUD and lettering | 49 HD textures, menu lettering, settings headings | Seven project typefaces plus the PAL layouts, assembled on first use |
| Main menu | Six menu pictures and the animated headquarters CRT | Five menu scenes and the animated dispatch console |
| Loading | Included in the menu pack | Five vehicle portraits and the blue emblem |
| Cockpits | Completed in the program | [Four completed cockpits](../gp2/assets/cockpit), one for each craft |
| HUD mark | In the HUD pack | HD police mark |
| Icons | Window and desktop sizes | Game and [GPed](../gp2/assets/icons/gped.png) icons |
| English tracks | [682 recordings](SUBTITLE-PACK.md) | [723 recordings](SUBTITLE-PACK.md) |

**Options → Graphics Setup** selects **HUD → HD** and **Menus → Recommissioned** by default. The CRT needs OpenGL 3.0 or newer. **Options → Sound Setup → Remastered Sound** is on by default. Captions remain optional. Compare with the same settings, renderer, display size, audio device and disc revision. A saved profile can override every option above. GP1 normally uses `gp1/build/GPoliceNative.ini`. GP2 normally uses `~/.config/gpolice-woj/GPoliceWOJ.ini`, with `WOJ_CONFIG` taking precedence. Both launchers accept `--config` for a separate profile.

## How the files reach the games

- The [settings build](settings_font.cmake) embeds [the shared typeface](SettingsFont.bin). G-Police adds its own title atlas. The normal build needs no substitute system font.
- G-Police stores the two largest HD atlases as gzip files. [Preparation](../gp1/scripts/prepare_hd_packs.py) checks the byte count and SHA-256 before publishing a complete file under `assets/`. It keeps a matching output and stops on a conflicting one. Both architectures share these files and the supplied menu, monitor and motion packs. The [audio loader](../gp1/src/audio_remaster.c) validates the complete set of banks.
- The expansion's [CMake target](../gp2/CMakeLists.txt) calls [the monitor builder](../gp2/tools/build-monitor-pack.py) on the approved [console image](../gp2/docs/images/dispatch-console-deck-final.png). Keep the resulting `WOJMonitor.bin` beside each player. The [UI loader](../gp2/native/mission/ui_art_pack.hpp) locates the shared files in `gp2/.local/ui`. Keep this hidden directory, both games’ subtitle folders and the appropriate assets directories when moving an installation.
- The expansion prepares its [font pages](../gp2/native/mission/font_assets.py) from the supplied faces and the matching disc. Font changes invalidate the generated atlas. The [audio importer](../gp2/native/mission/remaster_assets.py) uses the original PAL samples when the audio index has an empty archive list. The police mark and the four cockpit descriptions are supplied finished since 1 January 2027, and no step makes them.

## Verification and recovery

Run each check in the indicated game directory after preparation. The [first list](../gp1/presentation.sha256) covers the expanded artwork, icons, fonts and subtitles. The [second list](../gp2/presentation.sha256) also covers the four cockpit descriptions and the police mark. Binary files are identical across the two architectures, apart from the executables and libraries themselves.

```sh
(cd gp1 && sha256sum -c presentation.sha256)
(cd gp2 && sha256sum -c presentation.sha256)
(cd gp2 && sha256sum -c tools/release-ui.sha256)
```

The SHA-256 of `WOJMonitor.bin` in either expansion build directory is `e9ad02326c3629e408f13a40d8744d58ac5094d55bf73ac1a904b7290d905290`.

If a file differs, save your version first. For a tracked file use `git restore -- path/to/file` from the repository root, with the specific path from the check. For an expanded HUD or font file, move it aside and run `bash scripts/prepare-presentation.sh` in `gp1`. For disc-derived data repeat the relevant import. For the console pack, move the damaged build output aside and run the expansion build again. Missing graphics packs can disable an option and log a reason. G-Police falls back to original sound if its set is incomplete. Keep saves, settings and the rest of `.local` intact.

[First game verification](../gp1/docs/DEVELOPMENT.md#presentation-20261226) · [Expansion verification](../gp2/docs/DEVELOPMENT.md#presentation-20261226)
