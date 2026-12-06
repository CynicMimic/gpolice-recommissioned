# Build the Linux player installer

This is the historical Beta 1 installer recipe. For the Beta 2 contributor checkout, follow the [build guide](../BUILDING.md).

The player download contains a Bash script, a checksummed data file and a player readme. The installer checks the Linux dependencies, imports the player’s disc, offers `/Games/G-Police` or a custom destination, compiles the game and creates a menu entry. Updates preserve the player’s configuration and saves. The [player guide](../INSTALL.md) covers the prompts and uninstall behaviour.

Build from a Git checkout with the project files committed. The packager selects tracked project source only. Set up the framework and virtual environment using [BUILDING.md](../BUILDING.md), then run these commands at the repository root. Keep the output and Python wheels inside ignored directories.

```sh
.venv/bin/python -m pip download --only-binary=:all: -r requirements.txt -d local/wheels
python3 packaging/package.py . local/wheels dist/linux --zip dist/gpolice-linux-installer.zip
python3 -m unittest discover -s packaging -p test_installer.py
```

The default package uses original disc artwork. To rebuild the remastered variant, the maintainer supplies the approved external art directory with `--remastered-assets "/path/to/assets"`. Its subfolders must match the paths in the packager. Original game files and the locally generated test headers, configuration and renderer tables stay outside the package. Setup produces them on the player’s computer.

The template verifies the data file’s SHA-256 before extraction. The private work directory contains the framework sources, its notices, Linux x86-64 wheels, and approved port files. Installation checks all six regenerated graphics tables before compiling, preflights the runtime and switches it into place. The target contains the native binary, runtime assets, player configuration and save directory. Its setup log is `.gpolice/setup.log`.

Release downloads go under GitHub Releases. Commit the source, project documents, notices and issue template to the repository itself. Review the archive membership and checksum, and test an extracted copy with a supported disc before publishing a new tag.
