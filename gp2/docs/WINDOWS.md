# Weapons of Justice on Windows

64-bit Windows only. [Build it from source](../../docs/WINDOWS-BUILD.md#windows-gp2-and-gped), then run `python -B gp2/play --native --menu`. The port is [Mario's](https://github.com/M4Ri0Cz/gpolice-recommissioned), combined here with the newer source. [GPed on Windows](GPED.md#windows-merge)

<a id="sequel-artwork"></a>
## Menu pictures, police mark and icon on Windows · 1 January 2027

Started directly, or from GPed with F5, the sequel used to show the original menus, no police mark in the HUD and the default window icon. The Windows build now copies these files to where the game looks. There is nothing to set.

| Question | Answer |
| --- | --- |
| Where are they? | One folder above the program: `build\.local\ui` and `build\assets\icons` for a program in `build\gp2-windows-release` or `build\gped-windows-e3`. Both share one copy, about 302 MB |
| How do I get them? | [Build again](../../docs/WINDOWS-BUILD.md#sequel-files) |
| I moved the program | Move the two folders too, and keep them one folder above it. Or start the game with `gp2/play`, which finds the pictures in the source folder |
| How do I know? | Look for "Menu art missing" or "Application icon unavailable" in the game's log. Neither should be there |

**How it works.** The program has always looked one folder above itself, on every system ([ui_art_pack.hpp](../native/mission/ui_art_pack.hpp), [display.cpp](../native/mission/display.cpp)). On Linux that is `gp2`, which holds the files. On Windows it is `build`, which held only the subtitles. The target `gp2-windows-artwork` in [CMakeLists.txt](../CMakeLists.txt) copies the 13 files of `tools/release-ui.sha256`, the police mark among them, and the icon. Configuring stops if one is missing. No game code changed.

**Check.** `ctest --test-dir build/gp2-windows-release -R gp2-native-artwork` compares every copy with its source, then has the game's own code find the pictures, the monitor room, the police mark and the icon.

<a id="folders"></a>
**31 December 2026 · Folders and saving.** The game, its settings and imported missions may be in folders with accented, Japanese or other letters. Builds before this date could import a mission there but not open it. If another program holds a settings or save file for a moment, the game waits up to two seconds before reporting an error. [Tests](DEVELOPMENT.md#windows-stability)

**Recorded missions** made on Linux before 31 December 2026 may fly differently in Raptor missions. [Why](DEVELOPMENT.md#raptor-stride)

## What was tested

Windows 11 in a virtual machine, software OpenGL, private settings and saves, no sound. The native suite passes 25 of 26 tests, and the MSAA test is skipped because that library has no 4x smoothing. GPed's check passes with F5 for a custom map, the sequel and G-Police. A real graphics card, speed, sound and controllers are still untested. [Record](DEVELOPMENT.md#source-20270101)
