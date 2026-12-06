# Public source handoff

**7 December 2026 · Debian release.** Build the package in the prepared release workspace using the pinned public source revision and approved runtime assets. Keep local disc images in the playtest folder. For the next build, exercise the installed desktop shortcut and first-use movie playback during the fresh-profile mission check. [Build procedure and release checks](../tools/beta2/README.md)

Build from the [contributor guide](../README.md) with your own European PAL disc. The shared settings atlases live in `native/common/`. The GP1 build includes those headers too. Run the repository's font preparation once before configuring either game. Keep the games in their sibling directories so the shared source and GPed library paths resolve.

To check a change to settings, build `woj-display-check` and run it with an absolute scratch directory, a private home and configuration. To check a map, use `./GPed --check` as described in the guide. Use your own prepared media for flight checks. The [development entry](DEVELOPMENT.md) records the scope of the public source verification.

The Beta 2 Linux package rehearsal passed on x86-64 and i686. For the release build, run the packager in the prepared release workspace and verify the extracted [package artwork](../README.md#beta-2-package-artwork).
The [installed-package check](../verification/gped-package.py) validates ZIP integrity, the artwork file list and hashes, GPed projects and the desktop launcher. Run it against the distribution ZIP with an unused absolute directory for `--output`.
