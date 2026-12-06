# G-Police Recommissioned

**0.2.0 Beta 2 Debian installer.** The package builds both games for your installed x86 architecture and APT resolves their dependencies. Place your supported discs and any optional remastered sound ZIPs beside the installer. [Installation and launch commands](gp2/tools/beta2/INSTALL.md)

Beta 2 development source for the native Linux ports of **G-Police** and **G-Police: Weapons of Justice**, with **GPed**, the map editor for both games. Each game has its own launcher, settings and campaign. To play from source, prepare your own supported game media and follow the guide for your game.

| Project | Supported media | Build and launch |
| --- | --- | --- |
| G-Police | PC OEM v1.19.2 | [Contributor build guide](gp1/BUILDING.md). From `gp1/`, run `python3 scripts/play_native.py`. |
| Weapons of Justice | European PAL SCES-01625 BIN/CUE and PC data for the completed Havoc cockpit | [Sequel setup](gp2/README.md). From `gp2/`, run `./play --menu`. |
| GPed | The game libraries for the map you want to edit | [Editor setup](gp2/README.md#gped). From `gp2/`, run `./GPed`. |

The public source uses the private development checkpoint of 6 December 2026. The first game includes the legacy OpenGL renderer, i686 support and controller updates. The sequel includes the campaign flight and scenery changes for Back on Patrol. The public source build can use a locally supplied font. Remastered artwork and game media are prepared separately.

For a packaged playtest, see the downloads and version-specific instructions on the [Releases page](https://github.com/CynicMimic/gpolice-recommissioned/releases). The [installation guide](gp1/INSTALL.md) covers the first game's Beta 1 installer. Report issues with the game name, release tag or source revision, platform, and steps to reproduce. [Contributing](CONTRIBUTING.md) · [Notices](gp1/NOTICES.md)
