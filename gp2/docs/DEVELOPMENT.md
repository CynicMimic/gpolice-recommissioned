# Weapons of Justice public development record

<a id="beta2-installer-revision"></a>

## 7 December 2026 · 0.2.0 Beta 2 Debian release

Package revision `0.2.0~beta.2-1` builds the players locally. The revised HUD compiles with FreeType 2.14.2, virtual controller attachment supports SDL 2.0.20, and the packaged tools support Python 3.10 and Pillow 9.0. The final package installed in a fresh Ubuntu 22.04 amd64 profile with both discs and sound packs. The installed launchers reached Mission 1 and Back on Patrol. GPed validated Gate Watch. The final Debian 12 i386 check resolved dependencies. Native i386 gameplay was tested on the earlier candidate. [Package hashes, environments and coverage](../verification/evidence/2026-12-07-0.2.0-beta.2.json)

Package inspection showed that the Games menu entry invokes the wrapper without arguments, which selects the main menu. The installed PAL image contains the films. The mission checks did not exercise startup playback. [Boot commands and first-use cache](../tools/beta2/README.md#startup-films)

## 6 December 2026 · Beta 2 package artwork

Development checkpoint `5efccbb` added checksum verification for the [twelve release artwork files](../tools/release-ui.sha256). A private packaging rehearsal verified all 260 ZIP members, the twelve SHA-256 values after extraction and all 77 resolution levels in the eleven still images. Missing and corrupt input tests both preserved the previous ZIP.

The packaged x86-64 player (SHA-256 `43b3a445ad06499a84c0e8f1981e15b2a3e35f028d7b81b2b1fcb47492dcd334`) and i686 player (`8eeab20cac2a859306e93341f9388272d886969213f03d5aa1c064a4aae1de57`) ran Back on Patrol with the European PAL SCES-01625 disc identified below. Both used private home, configuration and saves, a 960 × 720 Xvfb display, software OpenGL and silent audio. The flight command below used `--native` on x86-64 and `--32` on i686. With `run 10 0`, both finished at field 10 with hull 100 on the workstation.

## 6 December 2026 · Beta 2 source update

The public contributor tree is based on the local development checkpoint `b1d86c7`. It contains the native player, the PAL importers, GPed, and the tools that prepare local data. The contributor font helper uses a supplied TrueType font. CMake builds the monitor pack when the separately supplied illustration is available.

On x86-64 Linux, CMake Release built `woj-native-mission` and `woj-display-check` using DejaVu Sans for the contributor faces. The executable SHA-256 was `2e7f97fa5548d5af1331d40eedb395e8d553e1ac7b51c5edb5eef65b757ff20c` for the player and `274731989a4f48105539ef666ed2e616e97c2002234f331479e99702c5ae9555` for the fixture. The display fixture passed 775 of 775 checks. The [setup commands](../README.md) regenerated all four cockpit files from the PC OEM v1.19.2 resources and the European PAL SCES-01625 disc (BIN SHA-256 `d8ab752890a3f186a97f42758632c072606b6f63703c2c5a4e9ac70938d9b20d`). Each file matched the development copy byte for byte. GPed validated `examples/gped/gate-watch.gped`.

The flight smoke check used that disc, the existing prepared audio pack, a private HOME, XDG configuration, save directory, explicit INI, a 960 × 720 Xvfb display, software OpenGL and SDL dummy audio. From `gp2/`, the command was `./play --native --first-mission --replay "$run/neutral.pad" --config "$WOJ_CONFIG" --capture-dir "$run/captures"`. The pad contained `run 10 0`. It finished at field 10 in the cockpit with hull 100. The i686 build and full campaign were outside this source-export check.
