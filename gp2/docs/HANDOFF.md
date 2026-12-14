# Public source handoff

**14 December 2026 · GPed and Beta 3.** Build from the [source guide](../README.md#gped). The editor now owns **File → Custom maps…** and F5 starts embedded play. Update the [handbook](GPED.md) and [technical guide](GPED-IMPLEMENTATION.md) with each editor, installer or map change. Run the [Qt and GTK checks](GPED-IMPLEMENTATION.md#qt-regression) using your own media. The next release still needs a fresh installation and upgrade check, controller coverage and longer play on real displays.

**7 December 2026 · Debian release.** Build the package in the prepared release workspace using the pinned public source revision and approved runtime assets. Keep local disc images in the playtest folder. For the next build, exercise the installed desktop shortcut and first-use movie playback during the fresh-profile mission check. [Build procedure and release checks](../tools/beta2/README.md)

Build from the [contributor guide](../README.md) with your own European PAL disc. The shared settings atlases live in `native/common/`. The GP1 build includes those headers too. Run the repository's font preparation once before configuring either game. Keep the games in their sibling directories so the shared source and GPed library paths resolve.

To check a change to settings, build `woj-display-check` and run it with an absolute scratch directory, a private home and configuration. To check a map, use `./GPed --check` as described in the guide. Use your own prepared media for flight checks. The [development entry](DEVELOPMENT.md) records the scope of the public source verification.

The Beta 2 Linux package rehearsal passed on x86-64 and i686. For the release build, run the packager in the prepared release workspace and verify the extracted [package artwork](../README.md#beta-2-package-artwork).
The [installed-package check](../verification/gped-package.py) validates ZIP integrity, the artwork file list and hashes, GPed projects and the desktop launcher. Run it against the distribution ZIP with an unused absolute directory for `--output`.
