# Weapons of Justice public development record

## 6 December 2026 · Beta 2 source update

The public contributor tree is based on the local development checkpoint `b1d86c7`. It contains the native player, the PAL importers, GPed, and the tools that prepare local data. The contributor font helper uses a supplied TrueType font. CMake builds the monitor pack when the separately supplied illustration is available.

On x86-64 Linux, CMake Release built `woj-native-mission` and `woj-display-check` using DejaVu Sans for the contributor faces. The executable SHA-256 was `2e7f97fa5548d5af1331d40eedb395e8d553e1ac7b51c5edb5eef65b757ff20c` for the player and `274731989a4f48105539ef666ed2e616e97c2002234f331479e99702c5ae9555` for the fixture. The display fixture passed 775 of 775 checks. The [setup commands](../README.md) regenerated all four cockpit files from the PC OEM v1.19.2 resources and the European PAL SCES-01625 disc (BIN SHA-256 `d8ab752890a3f186a97f42758632c072606b6f63703c2c5a4e9ac70938d9b20d`). Each file matched the development copy byte for byte. GPed validated `examples/gped/gate-watch.gped`.

The flight smoke check used that disc, the existing prepared audio pack, a private HOME, XDG configuration, save directory, explicit INI, a 960 × 720 Xvfb display, software OpenGL and SDL dummy audio. From `gp2/`, the command was `./play --native --first-mission --replay "$run/neutral.pad" --config "$WOJ_CONFIG" --capture-dir "$run/captures"`. The pad contained `run 10 0`. It finished at field 10 in the cockpit with hull 100. The i686 build and full campaign were outside this source-export check.
