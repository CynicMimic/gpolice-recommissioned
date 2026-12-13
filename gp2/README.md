# G-Police: Weapons of Justice

**Installed Beta 2 player.** The Games menu shortcut opens the main menu. Run `gpolice-woj --menu-page boot` for the three startup logos and intro, or `gpolice-woj --movie 0` for *The Aftermath*. The game decodes the films and their soundtracks from the installed PAL image on first use. The Debian package includes the remastered menu scenes, five loading portraits and loading emblem. [Installation](tools/beta2/INSTALL.md) · [Startup behavior](tools/beta2/README.md#startup-films)

The native Linux player imports its maps, mission data and audio from your English European PAL disc (SCES-01625). Keep the CUE and its matching BIN together. The completed Havoc cockpit also uses the first game's PC OEM v1.19.2 data. Prepare that data using the [PC disc importer](../gp1/BUILDING.md). GPed can use the same libraries.

## Build the native player

Run these commands from `gp2/` on a Linux development machine. The Debian/Ubuntu package names below cover the x86-64 build. The font step uses a locally installed TrueType face to create the settings atlases and fill missing contributor font files. You can supply the project's prepared faces before running it. The private monitor illustration is optional.

```sh
sudo apt-get install build-essential cmake libsdl2-dev libgl-dev libfreetype-dev zlib1g-dev python3-pil python3-numpy ffmpeg fonts-dejavu-core
python3 ../tools/prepare-contributor-fonts.py /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf
./build.sh --native
```

For an i686 build, install the multilib compiler and 32-bit SDL2, OpenGL, FreeType and zlib development libraries, then use `./build.sh --32` and launch with `./play --32 --menu`.

## Prepare your game libraries

From `gp2/`, substitute the absolute path to your CUE. The following tools generate four cockpit descriptions locally. The first command uses the PC data directory created by the contributor importer.

```sh
export WOJ_CUE="/absolute/path/to/G-Police - Weapons of Justice (Europe).cue"
python3 tools/bundle-first-game-cockpit.py ../gp1/local/oem-disc ../gp1/assets/cockpit/extension.json --cue "$WOJ_CUE"
python3 tools/author-corsair-cockpit.py --cue "$WOJ_CUE"
python3 tools/author-raptor-cockpit.py --cue "$WOJ_CUE"
python3 tools/author-rhino-cockpit.py --cue "$WOJ_CUE"
```

The audio importer expects the complete prepared pack under `assets/audio/`. If you already have the development pack, place it there. To author it locally, use FFmpeg with libsoxr and `arnndn`, NumPy and the conjoined-burgers `cb.rnnn` noise-reduction model. The authoring tool checks the model SHA-256 (`f1357c4e5be9dee8467bead486dfced2d75b640c26ad0b594fa7f102322371d9`) and needs a new output directory.

```sh
python3 tools/build-audio-remaster.py --cue "$WOJ_CUE" --model /absolute/path/to/cb.rnnn --output assets/audio
```

## Play

With `WOJ_CUE` set, run `./play --menu` for the main menu or `./play --native --first-mission` for Back on Patrol. The first import builds private caches under `.local/`. Open **Options** to change graphics and controls. The template selects fullscreen at desktop resolution with automatic OpenGL selection. The launcher reads `~/.config/gpolice-woj/GPoliceWOJ.ini` by default. Pass `--config /absolute/path/to/file.ini` for a separate profile. The [configuration template](config/GPoliceWOJ.ini) lists settings and accepted values.

## Beta 2 package artwork

The Linux release packager includes five remastered menu scenes, five vehicle loading portraits, the blue GP loading emblem and the dispatch-room animation. Both player architectures use the same twelve files. When installing the packaged version, extract the entire ZIP, including the hidden `.local/ui/` directory beside `play`. To verify the artwork, run this from the extracted game directory. Each file should report `OK`.

```sh
sha256sum -c tools/release-ui.sha256
```

If a file fails verification, re-extract the ZIP. The [maintainer packager](tools/package-native-mod.py) checks the [artwork manifest](tools/release-ui.sha256) before replacing its output. Building a distribution ZIP requires the prepared release workspace, including both player builds, approved artwork and audio, and the release documentation and verification files. For a contributor build from this checkout, use the build steps above.

## GPed

Install `python3-gi`, `gir1.2-gtk-3.0` and `python3-cairo` for the desktop editor. Run `./GPed` and select your libraries in the editor, or set `WOJ_CUE` and `GPED_GP1_DATA` (for example, the absolute path to `gp1/local/oem-disc`). Open an example from [examples/gped](examples/gped). To validate the included Gate Watch project from the command line, run `./GPed --check examples/gped/gate-watch.gped`. Use **Play map** to launch the selected game's native player.

**Combined custom maps · 13 December 2026.** One map can now use the first game's PC scenery, the sequel's actors and several player vehicles in a single mission. Editing or playing one needs both games' libraries and a native player built from this revision. From `gp2`, run `./GPed --check-install` to verify the libraries and the player; `./GPed --libraries` sets their locations. The two campaigns keep their own launchers and saves.

**Play.** Run `./play --custom-maps` or `./GPed --maps` from this directory. Choose [Relay shift](examples/gped/relay-shift.gped) for a Havoc-to-Rhino mission or [Outer beacon](examples/gped/outer-beacon.gped) for a Corsair flight. Use **Open…** for a shared file, or save maps to `~/.local/share/gpolice-recommissioned/Custom Maps` so the browser lists them. **Custom map HUD** on Auto gives the Havoc and Venom GP1-style instruments; GP2 can be selected in the browser, and specialist vehicles always use their own HUD. The preferences default to `~/.config/gped/custom-hud.txt` and `~/.config/gped/CustomMaps.ini`.

**Create.** Run `./GPed`. Choose **New** to size a blank city or an orbital sector. Set your vehicle, starting inventory and briefing in **Mission settings…**. Browse both libraries under **Scenery** and **Actor**. Use **Mission script** for objectives and vehicle transfers. Press **Check**, F5 to play, then Ctrl+Esc to return from an embedded test. Share only the saved `.gped` file. [Step-by-step handbook](docs/GPED.md) · [Technical guide](docs/GPED-IMPLEMENTATION.md) · [Command reference](docs/GPED-COMMANDS.md)

**Limits.** Checked with the [custom map check](verification/gped-custom-maps.py) and scripted flights on the 64-bit and 32-bit players; a real desktop session, a controller, long missions and a packaged install were not tested. The GPed window icon is approved artwork that is not in this repository, so a source checkout opens GPed with the desktop's default icon, and `tools/install-app-shortcut.py` needs the icon supplied.
