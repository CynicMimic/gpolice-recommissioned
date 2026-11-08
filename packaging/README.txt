G-POLICE: RECOMMISSIONED
Linux playtest beta 1

------------
INSTALL
------------
Keep install-linux.sh and GPoliceRecommissioned.data together. Use your own
G-Police (1997) PC OEM v1.19.2 disc. Open a terminal in this folder and run:

    bash install-linux.sh

Place the original disc image beside the script for automatic detection, or
insert the CD in a drive. The installer also accepts a complete extracted CD
folder. For BIN/CUE, keep the CUE and its single raw BIN together. A data-only
ISO or extracted folder needs all ten original CD audio tracks as named WAV
files alongside it or in an audio subfolder. Other editions are unsupported.

When setup finds your disc, press Enter to install to /Games/G-Police, C to
choose a custom folder, or Q to cancel. A writable folder such as
~/Games/G-Police needs no administrator access once dependencies are installed.
At the default path sudo may be needed to create the game directory.
Run the installer under your usual account.

The native executable is built on your PC from the original disc. Allow time
for the initial build and several GB of free space in the temporary directory.
If /tmp is small, set TMPDIR to a writable folder on a disk with more space.
Follow progress in .gpolice/setup.log in your chosen installation folder.

To check your machine without installing packages, run:

    bash install-linux.sh --check

For a physical CD, add --source /dev/sr0 to that check. Setup needs Python
3.11 or later and CMake 3.20 or later. It checks the native compiler, SDL2,
SDL2_ttf, OpenGL library and command-line tools before importing your disc.
Normal setup shows missing packages and asks before installing them.

Use --no-deps to skip package installation or provide both paths directly:

    bash install-linux.sh --source "/media/discs/G-Police.cue" --target "$HOME/Games/G-Police"

------------
PLAY
------------
Start G-Police: Recommissioned from the Games menu or run Play-G-Police.sh
inside the installation folder. Keep GPoliceNative.ini and local/play-saves/
when moving your progress. Session logs are in local/play-runs/.

------------
UNINSTALL
------------
Open a terminal inside the installed game folder and run:

    bash uninstall-gpolice.sh

The uninstaller asks whether to delete saves and settings. Press Enter at
that question to keep them. The system packages are left installed.
