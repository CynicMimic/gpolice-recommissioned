# G-Police: Recommissioned

**0.2.0 Beta 2 Debian installer.** Run `bash install-beta-2.sh` with the package and your complete PC OEM v1.19.2 image in the same folder. Add `gp1-remastered-sound.zip` for the optional remastered audio. After setup, launch the first game with `gpolice-play`. [Installer, settings and Beta 1 save migration](../gp2/tools/beta2/INSTALL.md)

An unofficial native Linux port of the 1997 PC game. The beta is for players who own the **PC OEM v1.19.2** edition and can test on a 64-bit Intel or AMD Linux desktop. The first installation builds the port from your copy of the game. After setup, playing takes one command.

The Beta 2 source now builds beside the [sequel](../gp2/README.md). The download instructions below apply to the packaged playtest.

## Work on the port

Start with the [contributor build guide](BUILDING.md) for dependencies, disc import, compilation and regression tests. The [documentation index](docs/README.md) covers the renderer, audio, controls, campaign, design and Windows portability. The [development ledger](docs/DEVELOPMENT.md) records feature changes and their validation. See [contribution instructions](../CONTRIBUTING.md) and [third-party notices](NOTICES.md).

## Get the beta

Open **Releases** on this repository. Choose the newest Linux playtest marked **Pre-release** and download the named **Linux installer ZIP** under **Assets**. For the Ubuntu and Linux Mint setup steps, required game edition and launch instructions, follow the [player installation guide](INSTALL.md).

## What to playtest

A short first session is enough to help. Start **New Mission**, check that the briefing and music play, try turning, firing and changing weapons, then pause and resume. Try your preferred bindings in **Options → Control Setup**. If you play further, reports about saving, continuing and transitions between missions are particularly welcome. The full campaign and the range of Linux hardware are still being tested.

## Report a bug

Sign in to GitHub and open **Issues → New issue → Playtest bug report**. Search for the same symptom first. Include the release tag, mission or menu, what you did, what you expected and what happened. For install failures, paste the failing command and its error. For a crash, the launcher prints a log location. Review the newest folder under `local/play-runs/` and remove personal paths before sharing excerpts. Keep original game files, disc images, prepared snapshots and core dumps off the issue tracker.

## Contribute

You can confirm an issue on your hardware, improve the installation guide, or propose a fix for code in the repository. The [contribution guide](../CONTRIBUTING.md) explains how to choose a task, test a change and open a pull request.
