# G-Police on Windows

64-bit Windows only. [Build it from source](../../docs/WINDOWS-BUILD.md), then run `gp1/scripts/play_windows.py`. There is no Windows installer yet. The port is [Mario's](https://github.com/M4Ri0Cz/gpolice-recommissioned), combined here with the newer source.

<a id="hd-files"></a>
## HD HUD and menus on Windows · 1 January 2027

The HD HUD, the recommissioned menus and their lettering come from five files that must be near the program. Until 1 January 2027 nothing put them there, so **every Windows build showed the original HUD and menus** whatever the settings said. Now the build copies them, and you have nothing to set: `[HUD] Style = hd` and `[Frontend] Style = recommissioned` are the defaults.

| Question | Answer |
| --- | --- |
| Where are they? | In `assets` beside `gpolice-native-windows.exe`. The game looks there first, then in `assets` one folder up, which is where Linux keeps it |
| I still see the original HUD | Build again. Then look for a `[presentation]` line in the log. "HUD pack missing" means the `assets` folder was left behind when the program was moved. "needs 2304-pixel textures" means the [graphics card is too limited](GRAPHICS-MENU.md#hud-texture-limit) |
| I want the original HUD | Choose **HUD → Original** in the graphics menu. The files do no harm |
| How big? | About 313 MB for each build folder |

**How it works.** `CMakeLists.txt` has a target, `windows-hd-files`, that copies each file from `gp1/assets` when it is missing or older than its source. Configuring stops with a message if a source file is absent. `src/main.c` chooses the folder for each file separately. `src/app_icon.c` does the same for the window icon, which was also missing. Linux looks where it always did.

**Check.** `windows-hd-files-loaded` compares the copies with their sources, then starts the real program and reads from its log that the HUD and lettering loaded. It needs no disc, window or sound: `ctest --test-dir build/windows-release -R windows-hd-files-loaded`.

**Added later that day:** `GPoliceMonitor.motion`, the movement in the monitor room. The first build with HD files left it out, so its monitor room was a still picture. Build once more to get it.

**Not included.** The optional remastered sound files are not copied. `play_windows.py` starts new profiles with that option off.

<a id="stops"></a>
**31 December 2026 · If G-Police stops by itself.** The campaign launcher shows a message with a code and the path of `runtime.log`. The reason is near the end of that log. If it mentions a missing GL function or OpenGL, install the current driver from the maker of your graphics card. `play_windows.py` shows no message, so read the text in its console.

**If your sound volumes went back to the defaults,** look for `GPOLICE.CFG.damaged` in the saves folder. The game found its original settings file cut short or unreadable, kept it under that name and made a new one. Set the volumes again under **Options → Sound Setup**. Controls and graphics live in the INI and are not affected. If the log says the file could not be renamed, delete `GPOLICE.CFG` yourself.

**Backup and antivirus programs** may hold a settings or save file for a moment. The game waits up to two seconds for them. [Tests](DEVELOPMENT.md#windows-stability)

**One copy per saves folder.** The launchers refuse to start a second game on the same profile. If you start the program itself twice on one saves folder, one copy can crash.

## How it runs

Windows hosts translated 32-bit guest code with the 64-bit GNU/UCRT ABI. The OEM
EXE is a generation input, not a loaded native PE. The snapshot binder checks
metadata and all 144 handlers before changing guest IATs. Framework patches retain
ABI, last-error, invalid-pointer and root-relative file checks. Guest environment
and saves stay separate from the host and original media. INI updates are atomic
and flushed. Windows owner reads keep the checked VM fallback; no Windows pin-read
optimization is claimed.

The render thread owns OpenGL while consuming copied commands. Settings/readbacks
synchronize exclusive ownership; receiver jobs copy inputs before publication.
Normal guest exit drains and joins workers before GL deletion. Fatal secondary
thread teardown is not a successful save. See [queue ownership](RENDER-THREAD.md)
and [native geometry](GPU-RESIDENT-GEOMETRY.md).

`play_windows.py` locks a profile before initializing missing INI/CFG files and
throughout the child lifetime. It preserves existing files, strips diagnostic
overrides and has no gameplay timeout. New profiles use original sound and disable
optional recording. Direct native invocation does not participate in this lock.
Quit before backing up a whole profile.

## What was tested

Windows 11 in a virtual machine, software OpenGL, private settings and saves, no sound. [Record](DEVELOPMENT.md#source-20270101)

| Check | Result |
| --- | --- |
| All 35 missions opened from the menu and flown for a short route with SMAA | All exit normally, using 251 to 448 MB |
| 10 starts in a row with the HD HUD and menus | All exit normally |
| 497 window actions and 960 resizes during flights | The window always answered, and memory stayed level |
| Damaged settings, saves and disc files, odd folder names, forced ends | Recovered, or refused with a reason |
| CTest | 73 of 75 pass. The other two need MSAA, which that software library lacks |

**Not tested.** A real graphics card, MSAA, speed, sound, controllers and whole missions played by hand. Please [report](../../CONTRIBUTING.md) what you find.
