# G-Police Recommissioned

<a id="source-20270101"></a>
**1 January 2027 · Windows, smoother edges and finished artwork.** Update to `beta-3` or `gped`, which are the same, and build again.

- **Windows.** Both games and GPed [build and run on 64-bit Windows](docs/WINDOWS-BUILD.md), thanks to [Mario's port](CREDITS.md). It has been tested in a virtual machine only, so reports from real computers are welcome. There is no Windows installer yet.
- **Smoother edges.** [MSAA](gp1/docs/NATIVE-MSAA.md) now also smooths the borders inside close textures. [SMAA](gp1/docs/NATIVE-SMAA.md), the default, smooths dark edges too, costs less and leaves G-Police's HUD sharp.
- **Artwork.** All of the sequel's artwork is included and finished, with the four completed cockpits and the police mark. You no longer make any of it from your discs. [Included files](shared/PRESENTATION.md)
- **Weapons of Justice** has a new blue icon. Many of its missions and films now follow the original timing, aiming and damage more closely.

The downloads on the Releases page are still Beta 2.

**29 December 2026 · Development builds.** Rebuild from `beta-3` or `gped` for [Weapons of Justice demo seeking and quicksaves](gp2/docs/DEBUG-TOOLS.md), [GPed Test Play changes](gp2/docs/GPED.md) and optional [G-Police flight stick forces](gp1/docs/FORCE-FEEDBACK.md). Both games now keep the desktop resolution when running fullscreen. This source update leaves the downloadable releases unchanged.

<a id="presentation-20261226"></a>
**26 December 2026 · HD artwork.** Both `gped` and `beta-3` include the HUD, lettering, menus, animated CRT rooms and icons. The expansion also includes the loading portraits and emblem. Follow [G-Police setup](gp1/BUILDING.md) and [Weapons of Justice setup](gp2/README.md#build-the-native-player) with your original media. Keep the hidden `.local/ui` and `.local/subtitles` folders when copying games. Remastered sound remains a separate optional download for each game, as in [Beta 2](gp2/tools/beta2/INSTALL.md).

**Updating a working copy.** Close the games and editor first. Back up any custom replacements for previously ignored files, including fonts and artwork, before pulling. If Git reports a conflict, move only the named local copies aside. Prepare the games again, rebuild and restart. Your existing choices still apply. [Included files and verification](shared/PRESENTATION.md)

<a id="source-20261226"></a>
**26 December 2026 · Development source.** The `gped` and `beta-3` branches now share the [City library, floating tools and Custom Player](gp2/docs/GPED.md). If you are updating an existing checkout, [refresh the PC data tables](gp1/BUILDING.md) and [rebuild the expansion and editor helpers](gp2/README.md#gped). Run `./GPed --check-install` from `gp2` before opening a project. The packaged release remains Beta 2.

Both [English subtitle packs](shared/SUBTITLE-PACK.md) ship with this checkout. Keep each game’s hidden `.local/subtitles` folder when copying it. Enable captions under **Options → Game Setup**.

**0.2.0 Beta 2 Debian installer.** The package builds both games for your installed x86 architecture and APT resolves their dependencies. Place your supported discs and any optional remastered sound ZIPs beside the installer. [Installation and launch commands](gp2/tools/beta2/INSTALL.md)

Beta 3 development source for the native Linux and Windows ports of **G-Police** and **G-Police: Weapons of Justice**, with **GPed**, the map editor for both games. Each game has its own launcher, settings and campaign. To play from source, prepare your own supported game media and follow the guide for your game.

| Project | Supported media | Build and launch |
| --- | --- | --- |
| G-Police | PC OEM v1.19.2 | [Contributor build guide](gp1/BUILDING.md). From `gp1/`, run `python3 scripts/play_native.py`. |
| Weapons of Justice | European PAL SCES-01625 BIN/CUE | [Sequel setup](gp2/README.md). From `gp2/`, run `./play --menu`. |
| GPed | Both game libraries | [Editor setup](gp2/README.md#gped). From `gp2/`, run `./GPed`. |

Code and data both games use, such as the SMAA shader, the settings layout and the surface-mark rules, live in the top-level [`shared/`](shared/README.md) folder. G-Police builds from `gp1` and `shared` alone; Weapons of Justice also uses `gp1`.

The `beta-3` and `gped` branches include the four-view Qt 6 editor, campaign editing and custom play inside GPed. [Try a map](gp2/docs/GPED.md#play-a-map) or [build and test the editor](gp2/docs/GPED-IMPLEMENTATION.md#qt-regression). The game libraries and remastered artwork are prepared separately. Contributors can supply a local font for the sequel build.

Both original games retain their x86-64 and i686 targets. Both games and GPed also [build on 64-bit Windows](docs/WINDOWS-BUILD.md). GPed's live 3D preview and embedded Play need Linux. Vulkan experiments are planned separately for G-Police, Weapons of Justice and the GPed preview. The current preview uses OpenGL.

For a packaged playtest, see the downloads and version-specific instructions on the [Releases page](https://github.com/CynicMimic/gpolice-recommissioned/releases). The [installation guide](gp1/INSTALL.md) covers the first game's Beta 1 installer. Report issues with the game name, release tag or source revision, platform, and steps to reproduce. [Contributing](CONTRIBUTING.md) · [Notices](gp1/NOTICES.md)
