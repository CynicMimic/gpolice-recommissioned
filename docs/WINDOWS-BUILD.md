# Building the games and GPed on Windows

**31 December 2026 · Built and run on Windows 11 in a virtual machine.** Both games and GPed build from `beta-3` and `gped` with the steps below. Nobody has played them on a real graphics card yet. [Results](../gp2/docs/DEVELOPMENT.md#windows-build)

The source combines [Mario's Windows port](https://github.com/M4Ri0Cz/gpolice-recommissioned) at `cc6011d` with the newer Linux source. Mario built and played the earlier source, which was based on `f9d396e`. The commands below are Mario's, with the paths corrected for this repository.

What to expect:

- 64-bit Windows only. There is no 32-bit build and no Windows installer in the source.
- Controller rumble works through SDL. Joystick forces need Linux, so the games report them as unavailable and use rumble.
- GPed opens maps and starts Play in its own window. It has no live 3D preview or embedded Play on Windows.
- Visual Studio is not needed. The presets build the helper libraries with the same compiler as the games.
- Importing a mission for Weapons of Justice, and F5 on a sequel or custom map, need an FFmpeg program. Set `WOJ_FFMPEG` to the full path of `ffmpeg.exe` before starting the launcher or GPed. Version 9.1 from [gyan.dev](https://www.gyan.dev/ffmpeg/builds/) (`ffmpeg-9.1-essentials_build.zip`, SHA-256 `b9bbbb3acece000cbeec994f856649354e52c773807841e78908374b24d658fd`) was tested. A future Windows installer will include it.
- Compiling G-Police took about 9 minutes on four processor cores, after its libraries. Two of G-Police's files need more than 1.3 GB of memory each to compile.
- The build downloads its compiler and libraries from the pinned addresses below. Check the SHA-256 before unpacking the compiler.

This repository already holds the artwork and typefaces. Mario's fork has a separate step for preparing the source folder, which you don't need here.

## Windows GP1

This is a source build, not a Windows installer. Use ASCII paths for the checkout,
and tools; ASCII spaces are supported. The new runtime separately supports
Unicode installed profiles/destinations; Unicode compiler/checkouts have not
been validated. Allow several GB for private
imported data, generation and builds. Run commands from the repository root in
PowerShell. Environment changes below affect that shell and its children only.

## Tools and pinned dependencies

Use Git for Windows including Git Bash, Python 3.11+, and CMake 3.25+.
The validated compiler is Windows x64 GNU/UCRT Clang 22.1.8 from
[RetroPorting-Toolchains v1.0.14](https://github.com/RetroPortingToolKit/RetroPorting-Toolchains/releases/tag/v1.0.14),
asset `cmake-clang-v1-windows-x64.zip`, SHA-256
`28da9742385e7ff875b3d9311e8ed89dbdc84f27b6ecba2bc0d0acc11f6d2b4d`.
Verify `Get-FileHash` before extracting into `.tools/llvm`; `bin` must contain
`cc.exe`, `windres.exe`, `llvm-readobj.exe` and `ninja.exe`. The toolchain file
checks version/target and UCRT sysroot; CMake verifies the winpthread DLL before
staging it. MSVC is not an equivalent drop-in for the translated guest ABI.

Prepare vcpkg locally, or explicitly select an existing compatible installation:

```powershell
git clone https://github.com/microsoft/vcpkg.git .tools/vcpkg
git -C .tools/vcpkg checkout ec48c11eae9448c8c6e7739d93e06fa2433aa95f
& .tools/vcpkg/bootstrap-vcpkg.bat -disableMetrics
$env:LLVM_MINGW_ROOT = (Resolve-Path .tools/llvm).Path
$env:VCPKG_ROOT = (Resolve-Path .tools/vcpkg).Path
$env:PATH = "$env:LLVM_MINGW_ROOT\bin;$env:PATH"
$env:CMAKE_BUILD_PARALLEL_LEVEL = '2'
$env:VCPKG_MAX_CONCURRENCY = '2'
New-Item -ItemType Directory -Force .tools/vcpkg-binary-cache,.tools/downloads | Out-Null
$env:VCPKG_DEFAULT_BINARY_CACHE = (Resolve-Path .tools/vcpkg-binary-cache).Path
$env:VCPKG_DOWNLOADS = (Resolve-Path .tools/downloads).Path
$env:VCPKG_BINARY_SOURCES = "clear;files,$env:VCPKG_DEFAULT_BINARY_CACHE,readwrite"
New-Item -ItemType Directory -Force .tools/vcpkg-registries,.tools/tool-temp | Out-Null
$env:X_VCPKG_REGISTRIES_CACHE = (Resolve-Path .tools/vcpkg-registries).Path
$env:TEMP = (Resolve-Path .tools/tool-temp).Path
$env:TMP = $env:TEMP
```

`vcpkg.json` pins that baseline, SDL 2.32.10#1 and SDL_ttf 2.24.0, using the
`x64-mingw-ucrt` overlay triplet. Presets use these environment-selected roots
and project-local `build/windows-dependencies`. The first dependency build needs
internet access. No old developer cache or global tool configuration is required.
For a clean-bootstrap check, start with empty download, binary-cache, registry
and `build/windows-dependencies` directories. The `clear` binary-source prefix
prevents inherited cache feeds from supplying packages. The registry/temp
directories must exist before invoking vcpkg. Do not delete a working installation
or somebody else's cache to obtain an empty target; use a new checkout instead.

## Owned data and preparation

The pinned checkout supplies the body, title and subtitle faces and the fire
artwork. Use the supplied files for reproducible builds. The optional
`--font` argument is for contributor checkouts missing the body or title face.

```powershell
python gp1/scripts/bootstrap_windows.py
```

Bootstrap creates `gp1/.venv`, installs pinned requirements plus Pillow 11.3.0,
checks out pcrecomp at `gp1/evidence/pcrecomp-commit.txt`, and applies 37 patches.
Unrecognized edits to patch-touched framework files are refused. Linux users retain the
original [build procedure](../gp1/docs/BUILD-REPRODUCIBILITY.md).

Import your supported PC OEM v1.19.2 disc into `gp1/local/oem-disc` with the
existing `gp1/scripts/import_disc.py`. This needs functioning `isoinfo`; Git Bash
does not supply it. Use a Windows-compatible ISO tool in the process PATH or run
the importer on Linux/already available WSL and copy its output. WSL is optional
and never installed by these scripts. See [the G-Police guide](../gp1/README.md) for the supported edition.

With compatible `isoinfo` available in the invoking environment:

```powershell
& gp1/.venv/Scripts/python.exe gp1/scripts/import_disc.py --bin <owned-disc.bin> --output gp1/local/oem-disc
& gp1/.venv/Scripts/python.exe gp1/scripts/prepare_windows.py --media gp1/local/oem-disc --bash 'C:\Program Files\Git\bin\bash.exe'
```

`--media` can instead name an existing verified import. Required files are copied
once into the ignored local directory; different existing files are refused.
Preparation verifies the OEM EXE and ten CD-audio tracks, regenerates defaults,
fixtures, snapshot, translated C and graphics catalogues, then checks canonical
reference-table digests. It invokes the original `lift.sh` sequence with Windows
Python; Linux defaults remain unchanged. Generated outputs must not be committed
or redistributed. Original inputs remain read-only. Optional remastered audio
packs are not a build prerequisite. Preparation checks that the two
complete HD packs are present and verifies the local surface catalogue. The public
edition ships those packs compressed and expands them at this step.

Preparation reuses an existing snapshot only after comparing it with a fresh
upstream extraction in private scratch space; its metadata must also agree.
Missing snapshot/metadata files are created exclusively, and conflicting or
reparse outputs are refused. Repeating preparation does not overwrite the
retained original snapshot.


## Configure, compile and check

```powershell
cmake --preset windows-release -S gp1
cmake --build build/windows-release --parallel 2
& gp1/.venv/Scripts/python.exe gp1/scripts/play_windows.py --check
```

The build also copies the HD HUD, menus, lettering and monitor room (about
313 MB) into `build/windows-release/assets`, where the game looks first. Keep that
folder beside `gpolice-native-windows.exe` if you move it. Builds made before
1 January 2027 lack it and show the original HUD; build again to get it.
[Details](../gp1/docs/WINDOWS.md#hd-files)

The sequel's builds put their menu pictures and window icon (about 302 MB) one
folder above the program, in `build/.local/ui` and `build/assets`. All sequel and
GPed builds in `build` share that copy.
[Details](../gp2/docs/WINDOWS.md#sequel-artwork)

To reuse an existing compatible vcpkg installation without changing it,
configure with `-DVCPKG_MANIFEST_INSTALL=OFF` and set
`-DVCPKG_INSTALLED_DIR` to that dependency directory. Otherwise let the
preset install dependencies in the new build directory. Never point a
manifest-install build at a dependency directory used by another checkout.

For Debug substitute `windows-debug` / `build/windows-debug`, and pass
`--build build/windows-debug` to the launch helper. Keep staged SDL/compiler DLLs
beside `gpolice-native-windows.exe`, including `libc++.dll`, `libunwind.dll`
and `libwinpthread-1.dll` from the selected compiler. Do not fetch arbitrary
replacement DLLs or rely on compiler PATH when running the application.
`check_windows_dll_closure.py --help` describes the static dependency check.

```powershell
$env:SDL_AUDIODRIVER = 'dummy'
ctest --test-dir build/windows-release --output-on-failure --parallel 1
ctest --test-dir build/windows-debug --output-on-failure --parallel 1
& gp1/.venv/Scripts/python.exe gp1/scripts/verify_patches.py
```

`ctest --test-dir build/windows-release -N` lists all registrations. Optional
HQ-motion, official-font identity and legacy-font checks are explicitly disabled
without their exact optional inputs or when contributor faces are used. Disabled
is not passed. Private benchmark baselines/logs and historical reports are not
build prerequisites. See [current validation](../gp1/docs/WINDOWS.md).

## Windows GP2 and GPed

Use the same pinned Win64 UCRT toolchain. Build the GP2 vcpkg manifest with
its pinned baseline and triplet in a local dependency directory. Keep SDL2,
FreeType, zlib and compiler DLLs beside their players.

The GP2 preset does not install its libraries by itself. Install them first.
CMake also needs a Python with Pillow for the briefing monitor art, so name one
with `Python3_EXECUTABLE`.

~~~powershell
& .tools/vcpkg/vcpkg.exe install --x-manifest-root=gp2 --x-install-root=build/gp2-windows-dependencies --triplet=x64-mingw-ucrt --host-triplet=x64-mingw-ucrt --overlay-triplets=triplets
python -B gp2/tools/check-windows-i3.py --prepare build/gp2-windows-release
cmake --preset gp2-windows-release -S gp2 "-DPython3_EXECUTABLE=<python-with-pillow.exe>"
cmake --build build/gp2-windows-release --parallel 2
cmake --build build/gp2-windows-release --parallel 2 --target `
  woj-save-check woj-campaign-profile-check woj-display-check woj-presentation-check `
  woj-controls-check woj-frame-interpolation-check woj-frame-pacing-check `
  gp2-s0-input-check gp2-s1-files gp2-s1-child gp2-s1-crash gp2-s1-gl `
  gp2-s1-mapping-c gp2-s1-loading gp2-s1-gl-c gp2-i3-subtitles `
  woj-smaa-check woj-msaa-texels-check
ctest --test-dir build/gp2-windows-release --output-on-failure --parallel 1
~~~

Use the equivalent Debug preset and preparation directory for a Debug
build. Set WOJ_CUE to your original European PAL CUE and WOJ_NATIVE_BINARY
to the resulting standalone woj-native-mission.exe. Use locally installed
Python with Pillow and NumPy. Set WOJ_PYTHON and WOJ_FFMPEG to explicit
process-local tools when needed. Put WOJ_MENU_CACHE, WOJ_MISSION_CACHE and
WOJ_VIDEO_CACHE in private writable directories. Start with
python -B gp2/play --native --menu. The importer prepares local caches
from the matching BIN referenced by the CUE.

<a id="sequel-files"></a>
The sequel's artwork is finished and there is nothing to make. This checkout holds
the four cockpits in `gp2/assets/cockpit`, and the pictures and police mark in
`gp2/.local/ui`. Keep that hidden folder when you copy the source. Configuring
stops and names the file if one is missing.

Prepare the graph query in each editor build directory before configuring its
preset. Follow the [E0 DLL build and manual staging procedure](../gp2/docs/GPED-WINDOWS-E0.md#build-and-stage-the-preview-dll)
for basic native Qt preview. The E3 preset builds the Windows Custom Player,
Route Checker and owned worker. Use
compatible x64 PySide6, Shiboken, Pycairo, NumPy and Pillow in a local
Python environment. Consult the Windows [E3 guide](../gp2/docs/GPED-WINDOWS-E3.md)
for individual role paths. For GPed set GPED_GP1_ROOT, GPED_GP1_DATA,
GPED_GP1_BINARY, WOJ_CUE, WOJ_NATIVE_BINARY, GPED_PLAYER and
GPED_PREVIEW_DLL to the local game and tool locations. Use the E3 GP2
campaign player for editor F5. Point XDG config/data/cache/state and TEMP
to private writable locations, then launch python -B gp2/GPed.

**After a source update, rebuild the preview library by name.** The plain build
of `gped-windows-e0` leaves it out, so the editor would keep drawing with the old
one. Run `cmake --build build/gped-windows-e0 --target gped-preview`, then copy
`gped-preview.dll` into your preview folder again (1 January 2027).

The Windows editor advertises stills=1 and preview=0. Basic Qt preview
does not satisfy the upstream advanced-preview check. The Windows GP1
offline film exporter and GPed embedded or live preview are outside this
source update.

<a id="software-opengl"></a>
## Testing without a graphics card

A virtual machine often has no OpenGL 3.2, so the games and their drawing tests
stop with `Required GL function missing`. For tests only, copy PySide6's
`opengl32sw.dll` beside the program as `opengl32.dll`, and delete it afterwards.
It is slow and dates from 2016, so it says nothing about speed, graphics drivers
or the newest effects.

- G-Police needs this library in its normal mode. Forcing version 3.3 with
  `MESA_GL_VERSION_OVERRIDE` makes the game refuse to start.
- GPed's 3D view needs `MESA_GL_VERSION_OVERRIDE=3.3COMPAT` and
  `MESA_GLSL_VERSION_OVERRIDE=330`. Clear both before F5 starts G-Police.
- `windows-flight-shutter-msaa` cannot pass, because the library has no 4x smoothing.
  `windows-msaa-texels` and `gp2-native-msaa-texels` are skipped for the same reason.
  Only a real graphics card can check MSAA on Windows.
- `windows-smaa-pixels`, `windows-smaa-renderer` and `gp2-native-smaa` run the Linux
  suite's SMAA checks and do work with the library (1 January 2027).

<a id="long-checks"></a>
## Longer checks

- `gp2/verification/gped-windows-soak.py` runs one GPed session through every sample map, repeated openings, repeated F5 and 300 saves. Its first lines give the command. `maps`, `reopen`, `stops` and `saves` can run separately.
- `gp2/verification/windows-path-text.py BUILD` asks the compiler for file names that would break in a folder with accented letters. CTest runs it as `gp2-path-text`. It takes about a minute.
- `gp2/verification/text-encoding.py` finds Python that reads or writes text without naming its encoding. CTest runs it as `gp2-text-encoding` on every system.
- `gp2/verification/raptor-stride.py --cue CUE` compares the Raptor's landing speed with the original instructions on your disc. It needs the Python package `unicorn`.
- To compare the two systems, fly the same recordings with `woj-story-pilot IMPORT MISSION OUT.pad --prefix IN.pad --limit 1` on both and compare what it prints. G-Police's recompiled files are built with `-fwrapv`, so arithmetic past 32 bits has the same result everywhere. The sequel's mission code is not, because it ran 7 to 24 % slower. Write such arithmetic there with `product32` and `squares32`, and build with `-fsanitize=signed-integer-overflow` to find any that is missing.
- Without OpenGL 3.2, set the two `MESA_` overrides above for GPed's 3D view. The soak test removes them before each F5.
