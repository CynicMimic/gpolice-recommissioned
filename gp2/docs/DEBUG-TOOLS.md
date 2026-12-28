# Flight saves and demo playback

<a id="quick-flight"></a>
## 27 December 2026 · Debug quicksave and quickload

In `./play` press **F6** in flight to save the current moment. **F9** resumes from that moment, including after a restart. A time appears at the top left for each successful operation. Saving immediately replaces the previous quicksave for that mission. To load after closing the game, start the same story or bonus mission at the same difficulty and press F9 during the opening, at a tutorial or in flight. For example use `./play --native --mission 6` for *Live Export*. F9 at a briefing still opens campaign slots.

**Pause** with Esc or Start. Use the clickable **Quicksave** and **Quickload** items or press the existing Save game and Load game controls (F6 / LB and F9 / RB). Saving leaves the pause panel open. Loading returns you to flight. The load shortcut also works on the direct failure panel and at a failed story debrief. Bonus missions played from the menu can return directly to the menu. In that case re-enter the mission first. Success, movie playback, demos, debug lists and the GPed Custom Player have no quick actions.

**Bindings.** In **Options → Controls → Mouse and keyboard**, scroll to the end of Debug controls. The [template](../config/GPoliceWOJ.ini) leaves the two keyboard overrides commented so existing profiles inherit their matching campaign keys when available. A keyboard shortcut that would take over a flight input is left empty. Assign a free key if needed. `--config FILE` overrides `WOJ_CONFIG`, then `$XDG_CONFIG_HOME/gpolice-woj/GPoliceWOJ.ini` or `~/.config/gpolice-woj/GPoliceWOJ.ini`. For separate flight shortcuts, add these lines to the existing section.

```ini
[DebugKey]
QuickSave = KEY_F7
QuickLoad = KEY_F10
```

Use a supported key name or `KEY_NONE`. F11 remains reserved. Mouse and pad bindings accept the usual codes in `[DebugMouse]` and `[PadMap]`. Defaults are 0. The separate pause actions still use the campaign keys.

**Storage and recovery.** The folder is `$XDG_DATA_HOME/gpolice-woj/quicksaves/` when the variable is absolute, otherwise `~/.local/share/gpolice-woj/quicksaves/`. Without either home it is `quicksaves/` in the working directory. Files are named `story-6.wojquick`, `bonus-1.wojquick` and so on. Keep a copy elsewhere before overwriting a point you want to retain. There is no automatic backup. No campaign slot, profile, card, demo or INI is used as the checkpoint. Continue saving earned progress through the campaign menu. Quickloading finishes a running demo recording first so it cannot mix two histories.

* A missing, damaged, incompatible or unreadable file leaves play where it was. Check mission, difficulty, data directory and the installed build. If the mission import or simulation changed, use the matching build and assets or save a new point. The four-hour and 32 MiB limits apply to each quicksave, whichever comes first. On a failed save, check space and folder permissions. The existing file survives a failed write.
* In the same session, loading a verified file restores an in-memory copy. The first load in a new session rebuilds the mission and shows progress. Longer flights take longer to rebuild. Cockpit and external vehicle views, flight state, ammunition, events and objectives resume. Free camera and time-stop are released. Audio playback restarts without seeking into a spoken line. Release and press held controls again after loading.
* Saved traffic, civilian range and contacts, gameplay view and entry sequence apply to the restored run. Restart returns to the launch rules. The saved FOV returns on load. Display settings and campaign difficulty stay in the player's file.

### How the game restores a flight

[DebugTools](../native/mission/debug_tools.cpp) handles press edges before the next simulated field. [The live loop](../native/mission/main.cpp) supplies pause actions and failure routing, suppresses rewards and debrief during reconstruction and drops interpolation across the jump. [Session::capture_flight](../native/mission/session.cpp) copies mutable simulation members including collision, script, vehicle, traffic, messages and panel data. Copying back into those same members preserves the live world's references and callbacks. A second temporary copy protects the previous flight during load. Neither copy is written to disk.

[save_game.cpp](../native/mission/save_game.cpp) writes `woj-quick 1`, one line of checkpoint values, a version 1 journal and a 64-bit FNV-1a checksum of the preceding bytes. A private temporary file in the same directory is flushed, closed and renamed over the destination. The [journal](../native/mission/debug_tools.hpp) has clip start zero and clip end equal to the number of simulated fields. One extra entry at that index holds the previous pad mask, extent, FOV and unsimulated ammunition edits. The reader checks size, checksum, canonical encoding, counts and input bounds before replacing any live state.

The loader verifies asset key, title, simulation settings syntax and difficulty even for a cached point. Only a matching file checksum can use the in-memory copy. Otherwise it replays the recorded 50 Hz inputs in roughly 25 ms batches with sound paused, dismissing training panels. It verifies elapsed fields, mission clock, random state, player and vehicle, position, heading, pitch, hull, view, selected weapon, ammunition, objectives and fired events. A mismatch restores the previous simulation. On success the saved journal becomes the live history and the controls rearm. This is a consistency check over selected state, with no guarantee of compatibility across future versions.

[Live keyboard and virtual pad test](../verification/native-quicksave.py) · [Binding checks](../native/mission/tests/controls.cpp) · [File tests](../native/mission/tests/saves.cpp)

<a id="demo-seek"></a>
## 26 December 2026 · Watching a demo with different settings

Pause in the recorded mission, press **Demo browser**, select a clip and press Enter. The recording now supplies its own traffic, gameplay view and difficulty. The renderer keeps your display settings. Press Esc to restore the paused flight. During playback **Seek forward** moves five seconds and **Seek to end** goes to the last frame. The bar and wheel use the same seek operation. Choose bindings under **Options → Controls → Mouse and keyboard**. The [template](../config/GPoliceWOJ.ini) leaves these actions unbound. The normal file is `~/.config/gpolice-woj/GPoliceWOJ.ini`. An absolute `--config` takes precedence over `WOJ_CONFIG`, then the normal file. For example, set `DemoBrowser = KEY_P`, `DemoPause = KEY_K`, `DemoForward = KEY_RIGHT`, `DemoBack = KEY_LEFT` and `DemoEnd = KEY_END` in `[DebugKey]`.

[DebugTools::seek](../native/mission/debug_tools.cpp) now starts a forward seek at the next unplayed input. Previously it used the position of the last rebuild and replayed intervening inputs twice. Backward seeks still restart, and Esc rebuilds the paused live flight. Version 1 files need no conversion. An older player may say “Recorded with other traffic or view settings”. Quit the game completely and launch the updated player. A grey entry still requires the matching mission key and title and a recognised settings line. If an older recording diverges even from the start, record it again on the current simulation.

[Session](../native/mission/session.cpp) reads the existing version 1 identity before restarting. It checks the mission title, traffic density (0–2), civilian suppression and retirement distances, grid radius, gameplay view (`auto` or `4:3`), optional difficulty (0 or 2, omitted for Normal), civilian contacts and entry sequence. Distances must fall between the original and maximum unlocked limits, with suppression inside retirement. The search radius must cover retirement in 16,384-unit tiles, capped at 127. Unknown suffixes or invalid values leave the flight untouched. The [browser](../native/mission/debug_tools.cpp) also checks the asset key. It saves the live identity, applies the clip's rules before rebuilding traffic and restores the saved rules before replaying the live journal. The clip's individual fields still select the gameplay extent and FOV. No INI or campaign difficulty is written. [The main loop](../native/mission/main.cpp) skips mission rewards and automatic debrief while watching.

**Recording.** Press Record demo during flight or on the pause panel to start a clip at that moment, and again to save it. Restarting the mission, leaving the game, starting another mission or opening the browser saves a running clip. A clip with no flown field is not saved. Files go to `$XDG_DATA_HOME/gpolice-woj/demos/` (normally `~/.local/share/gpolice-woj/demos/`), one `.wojdemo` text file per clip, named after the mission's asset folder and the time.

<a id="mission-2-seek"></a>
### 29 December 2026 · Mission 2 forward seek

The bar counts fields from the start of the clip. [Playback](../native/mission/debug_tools.hpp) counts from the start of the mission. For a clip starting at field 41, pausing at 115 leaves the next input at 156. **Seek forward** adds 250 fields. The bar reaches 365 and the mission reaches 406. The aircraft should be where it was after flying those 406 fields in order.

[DebugTools::playback_field](../native/mission/debug_tools.cpp) advances `pb.position` during ordinary playback. On a forward jump, `seek` copies that index into `catch_done_` **before** setting `pb.position` to the target. For this jump, `frame` feeds entries 156 through 405. The earlier player began at 41 and duplicated 115 fields. Backward seeks restart from zero, including the lead-in before the clip. Wait for **SEEKING** to clear before comparing state or making another jump. The bar can display the target while the simulation is still catching up.

The [regression](../verification/native-demo-seek.cpp) records a private Mission 2 flight through the native tools and compares the bar, pause state, elapsed fields, mission clock, random state, aircraft position and yaw against the original flight. It checks paused and running skips, free camera, both ends and return to the live flight. This optional target needs imported **Gang Warfare** assets and an offscreen OpenGL context. It runs separately from the disc-free checks.

From `gp2`, set the shell variable `build` to an existing Release build directory and `assets` to the Mission 2 cache directory containing `world.bin` and `mission.txt`. Run with at least 25 GB free. The check requires a new absolute data directory and binds its own keys in memory. The example creates fresh directories for each run.

```sh
(
  set -eu
  test "$(df -B1 --output=avail . | tail -1)" -ge 25000000000
  work=$(mktemp -d "$PWD/.local/seek.XXXXXX")
  export HOME="$work/home" XDG_CONFIG_HOME="$work/config" WOJ_CONFIG="$work/test.ini"
  export XDG_CACHE_HOME="$work/cache" XDG_RUNTIME_DIR="$work/run" WOJ_SAVE_DIR="$work/cards"
  mkdir -m 700 "$HOME" "$XDG_CONFIG_HOME" "$XDG_CACHE_HOME" "$XDG_RUNTIME_DIR" "$WOJ_SAVE_DIR"
  cp config/GPoliceWOJ.ini "$WOJ_CONFIG"
  unset DISPLAY WAYLAND_DISPLAY
  export SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy LIBGL_ALWAYS_SOFTWARE=1
  cmake --build "$build" --target woj-demo-seek-check --parallel 3
  test "$(df -B1 --output=avail . | tail -1)" -ge 25000000000
  timeout 30 "$build/woj-demo-seek-check" "$assets" "$work/data"
)
```

Expect eight passes and exit status zero. A mismatch returns 1. Setup, recording or restoration errors return 2. [Builds, inputs and results](DEVELOPMENT.md#mission-2-seek).
