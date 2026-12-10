# G-Police: Recommissioned

**Lighter vehicle shadows · 10 December 2026.** With enhanced shadows (`[Shadows] Setting` 2–5), the game spends less processor time on vehicle shadows in busy city views.
- **What you see:** the same pictures, pixel for pixel. On the development workstation, city views with shadows ran about 3–5 % faster on 64-bit builds and 2–4 % faster on 32-bit builds. With shadows off nothing changes. The older laptop has not been measured yet.
- **Which systems:** finding the surfaces that receive shadows is cheaper on every renderer with enhanced shadows, including OpenGL 1.4–3.1. Drawing the shadows is cheaper on the full OpenGL 3.2 renderer.
- **Settings:** none.

[How it works and how it was checked](docs/SHADOW-GPU-20261210.md)

**Faster 32-bit build · 9 December 2026.** On 32-bit (i686) Linux, the game now copies small pieces of the original game's memory directly, instead of calling the system library each time. The native renderer reads that memory about 120,000 times in a city frame.
- **What you see:** the same game and identical pictures, because every read returns exactly the same bytes. On the development workstation the 32-bit build ran 4.6–6.4 % faster in every part of the benchmark flight, for example 98.6 → 103.8 FPS in the city turn. The older laptop has not been measured yet.
- **64-bit builds:** unchanged.
- **Settings:** none.

[How it works and how it was checked](docs/FRAMERATE-REWRITES.md#rewrite-1--inline-owner-copy-on-i686)

**Faster model transform · 9 December 2026.** Before a vehicle, building or other model is drawn, the game turns its corners into camera space. That step now runs as native code instead of the translated original, 1.5–2.5 times faster.
- **What you see:** nothing different. The game ends up in exactly the same state, and the pictures are identical. The step is a small part of each frame, so the frame rate is the same within measurement error; later native steps build on it.
- **Settings:** none to change. Developers can compare with `GP_NATIVE_TRANSFORM=0`.

[How it works and how it was checked](docs/FRAMERATE-REWRITES.md#rewrite-2--native-model-transform)

**Traffic density cost · 9 December 2026.** **Options → Graphics Setup → Traffic Density** (`[Graphics] TrafficDensity` = `low`, `medium` or `high` in `build/GPoliceNative.ini`) sets how many civilian vehicles fill the city. Every preset uses High.
- **Cost:** on the workstation at 1920 × 1080, High traffic makes a city frame 0.9–2.6 ms longer than Low, mostly because the extra vehicles are drawn.
- **What changed:** the game now finds vehicles for shadows faster, and Medium shadows skip civilian traffic before doing work for them.
- **Result:** frames are 1–2 % quicker in the city and up to 8.5 % quicker outside it, at every traffic density, and the pictures are identical. There is no new setting.

[Measurements and changes](docs/TRAFFIC-PERFORMANCE-20261209.md)

**Faster vehicle shadows · 8 December 2026.** With enhanced shadows (`[Shadows] Setting` 2–5) on the full OpenGL 3.2 renderer, the game now prepares all of a frame's vehicle shadows together instead of one vehicle at a time. Shadows look exactly as before, including where two vehicles' shadows overlap. The shadow work takes less time in busy city views; overall frame rate on a fast PC changes little because the original engine's work dominates there. *(Corrected 9 December 2026: the first measurements included the mission loading. Measured again from the same flights after the city had loaded, the busy city turn with soft shadows runs about 9 % faster on 64-bit builds; other settings change by less than the test flights vary. [Correction](docs/SHADOW-BATCHING-20261208.md#correction-9-december-2026))* There is no new setting. OpenGL 3.0/3.1 and the OpenGL 1.4–2.1 renderer, as on the ThinkPad T43, keep their existing shadows. [Shadow guide](docs/SHADOWS.md) · [Measurements](docs/SHADOW-BATCHING-20261208.md)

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

**Attract diagnostic log, 8 December.** A demo that ends in Mission Failed, or
does not return to the menu, can now be recorded. Fresh installs
already have `AttractLog = false` under `[Diagnostics]` in
`build/GPoliceNative.ini`; older files need the line added. Close the game,
change it to `AttractLog = true`, launch
normally and leave the menu idle until it happens again. Each demo writes an
`attract-…-demoN.log` (1–3 MB) beside `run.log` in the newest
`local/play-runs/` directory. Set the key back to `false` afterwards.
[What the log records and how to read it (reference)](docs/HISTORICAL-REFERENCES.md#ref-da981d3e2ca0)

You can confirm an issue on your hardware, improve the installation guide, or propose a fix for code in the repository. The [contribution guide](../CONTRIBUTING.md) explains how to choose a task, test a change and open a pull request.
