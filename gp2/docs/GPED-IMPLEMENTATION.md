# GPed implementation guide

*Public edition, 14 December 2026: files that are not in this repository (verification evidence, private checks and records, artwork made from the game's models) are named in plain text instead of linked.*

13 December 2026 · Combined custom maps, format 2

[User handbook](GPED.md) · [Command reference](GPED-COMMANDS.md) · Project documentation rule · [Test record](DEVELOPMENT.md#gped-combined-20261213)

## System boundaries

GPed edits a portable mission. The installed games supply resources under their original names and IDs. One instance of the Weapons of Justice native player runs the finished custom mission. This keeps a single clock, collision world, objective state and active vehicle throughout a handover. The two stock campaigns retain their original startup paths and save locations. The GP1 installation supplies PC resources and the GP1-style shield states. Its executable does not run alongside the sequel during combined play.

| Step | Source and responsibility |
| --- | --- |
| Start | [GPed](../GPed) handles the editor, browser, installation checks, command-line builds and private session workers. [play](../play) forwards an initial `--custom-maps` argument. |
| Locate data | [libraries.py](../editor/libraries.py) and [media.py](../editor/media.py) resolve paths, open the PC index and containers and read the PAL catalogue. |
| Choose rules | [custom_maps.py](../editor/custom_maps.py) checks availability, constructs the blank environment, selects vehicle resources, validates objectives and writes custom sidecars. |
| Edit | [window.py](../editor/window.py) owns the project, history, selection, inspector, validation and playtest. [custom_ui.py](../editor/custom_ui.py) owns the New and Mission settings dialogs and shared HUD selector. |
| Preview and place | [canvas.py](../editor/canvas.py) draws the plan. [perspective.py](../editor/perspective.py) selects the actual player model. [catalogue.py](../editor/catalogue.py) collects resources and [widgets.py](../editor/widgets.py) filters, pages and preflights them. |
| Compile | [project.py](../editor/project.py) validates the schema and saves atomically. [build.py](../editor/build.py) links assets and creates the private runtime. [mission.py](../editor/mission.py) emits the script and objective records. |
| Play | [custom_browser.py](../editor/custom_browser.py) lists portable files, previews objectives and starts a worker. [session.cpp](../native/mission/session.cpp) ties the compiled data to the simulation, instruments and replay reports. |

## Installation and path precedence

### Editor application icon

[GPed](../GPed) loads assets/icons/gped.png as the GTK window default. The archive builder includes the icons directory. The Debian builder copies it over the pinned source export. A new version of the artwork therefore requires no change to native code. Preserve the alpha channel and square aspect ratio. See the artwork record.

When GPed is selected, setup checks for the PNG before activating the new generation. After activation, `install_editor_icon` copies it from `current/gp2/assets/icons` to `$XDG_DATA_HOME/icons/hicolor/256x256/apps/gped.png` using an atomic replacement. The default data directory is `~/.local/share`. The setup-managed `applications/gpolice-editor.desktop` points to that file and sets `StartupWMClass=gped`. The standalone shortcut tool uses `applications/gped.desktop` and the same icon location. Keep manually managed entries intact. Compare the installed PNG with the project file using `sha256sum` and check the active entry with `desktop-file-validate`. Verification record.

### Setup choices

The [setup program](../tools/beta2/setup.py) requires the supported PC disc. Its sequel track must match SCES-01625. A setup generation is prepared before the active `current` link is replaced. The existing release builder takes a pinned public base. [build.py](../tools/beta2/build.py) overlays the matching custom map sources, native dependencies, guides and examples before applying the Python 3.10 patch.

| Available input | Default | Explicit `--editor` | `--without-editor` |
| --- | --- | --- | --- |
| PC only | First game only | Reject before creating the new generation | First game only |
| PC and supported PAL | Both games, Custom Maps, GPed | Both games, Custom Maps, GPed | Both games and Custom Maps |
| Missing PC or invalid required input | Setup error | Setup error | Setup error |

The per-user generation stores `gp1`, `gp2` and `editor` booleans in `installed.json`. The PC-only path removes the map entry point and editor package from the staging directory. Player-only setup retains the loader, compiler, browser and shared GTK code, omitting the authoring window and related modules. Setup invokes `GPed --check-install` with the staged paths before activation. It manages only its own marked desktop entries in the XDG applications folder. [launcher](../tools/beta2/launcher) supplies `gpolice-maps` and `gpolice-editor`. [install-app-shortcut.py](../tools/install-app-shortcut.py) supports independent source checkouts.

In a source checkout, process overrides take precedence over `gped/libraries.json` and then the defaults in the [handbook](GPED.md#installation-libraries-and-configuration). In a setup generation the defaults refer to its sibling PC folder, local OEM data, PAL CUE and native build. Saved checkout paths are ignored. Explicit process overrides still apply. The directory of a shared map is never used to find executables.

`require_games` reads the PC catalogue and checks all five containers/index files, follows the PAL CUE, reads the disc directory, checks the PAL boot identity and enumerates routes. It checks both executable paths and requires the sequel's `--custom-map-version` probe to return 2. Setup also verifies the disc during import. The launch check does not rehash the entire installation. Repair or reselect missing media and rebuild an outdated player. An older executable would otherwise ignore the custom success and HUD rules.

## Portable source

A `.gped` file is UTF-8 JSON, limited to 8 MiB on load. The exact examples are [Relay shift](../examples/gped/relay-shift.gped) and [Outer beacon](../examples/gped/outer-beacon.gped). A version 2 file contains no game target, campaign mission number, host paths, installed preferences or extracted media. Source-qualified resource references remain necessary because numeric IDs overlap.

| Field | Meaning and checks |
| --- | --- |
| `format`, `version`, `logic` | `GPed`, integer 2, `custom`. A stock event patch cannot be mixed with an authored program. |
| `environment`, `vehicle` | City with Havoc, Venom, Rhino or Raptor. Orbital with Corsair. |
| `title`, `briefing`, `debrief` | Single nonblank title up to 100 characters. Briefing and success text each allow up to 4,096 Latin-1 characters. |
| `loadout` | Empty object for defaults. Otherwise slot numbers as decimal string keys and integer quantities 0–99. A missing quantity in a custom row becomes zero. Runtime crew availability remains dynamic. |
| `script` | Up to 131,072 characters. One Startup section, named events, groups, messages and numbered objectives. Names and references are checked before compilation. |
| `objects` | A mandatory player pose and authored actors or points. Positions use signed world units and a 16-bit turn. Named objects carry stable script IDs. Actors reference a local template and optionally a qualified donor. |
| `props`, `textures` | Static placements and material replacements. The target slot is local. The donor is resolved by game, category, mission and resource number. |
| `fill`, `cells`, `skies`, `gates` | Required terrain override fields. A new map uses null fill and empty dictionaries. Cell keys are zero-based dome/index pairs. |
| `districts` or `sectors` | Exactly the layout for the selected environment. A city district owns bounds, ceiling, base block, sky and portals. The internal kit index selects a district record for shared metadata. An empty orbital sector uses null source, centre, radius, star and background references. |
| Optional `details`, `lamps`, `orbitals`, `placement_groups` | Fine tile edits, light placements, existing compound edits and named placement sets where supported. |

The original version 1 reader remains for the supplied individual-game fixtures and verification tools. The browser accepts version 2. There is no automatic conversion or overwrite of an earlier project. Neither a linked library change nor a HUD preference is written back into the portable map.

## Environment and asset resolution

The creation dialog starts at 6 × 6 blocks or radius 524,288. A city block spans 131,072 world units. New districts use a 196,608 ceiling. The centred spawn starts at altitude 16,384 for aircraft and 2,048 for ground vehicles. The city library uses Story 1 metadata. Its private block zero consists of sixteen flat sub-blocks numbered 70. The retail grid stays untouched. The orbital library uses Story 25 metadata with one new empty sector. A change of vehicle never changes the grid or renumbers the objects.

The catalogue covers the 35 PC story libraries and 30 PAL story and 15 bonus libraries. It distinguishes resources by game, numeric ID and archive binding. Selecting Both games queries the combined index, with 300 visible rows per page. The row stores its original qualified reference. The [asset linker](../editor/assets.py) checks geometry, palettes, texture dependencies, animation records and destination slots. Local resources are reused. Foreign meshes are converted to native geometry and split at face boundaries where needed. A model placed as scenery has no actor controller.

[actors.py](../editor/actors.py) compares the joint tree and skin slot signature of a class-1 aircraft to available controllers. Unsupported roles and incompatible signatures cannot be transferred as working units. The donor supplies the compatible model and pose, the runtime supplies behavior and sounds. [terrain.py](../editor/terrain.py) and [orbital.py](../editor/orbital.py) build the authored world before the native renderer and collision exports. A valid point inside a dome still needs room above the actual terrain. Test clearance and travel routes in play.

## Script, handover and results

The compiler retains four internal helper records and creates a new player record, placements, teams and authored event tables. It keeps original program actors out of combined scenes. Vehicle data comes from Story 1, 7, 14, 21 and 25 for Havoc, Venom, Raptor, Rhino and Corsair respectively. Required auxiliary models and materials are added to the private disc overlay. [steering_assets.py](../native/mission/steering_assets.py) exports per-vehicle mounts and Raptor movement data. The compiler exports collision, hierarchy, cockpit, world and traffic data for the rebuilt scene. A supplied starting loadout occupies one Startup action in the 255-action event budget.

`Transfer` creates a separate deployment record at the named waypoint. The engine processes it through the native appearance path. [scenario.cpp](../native/mission/scenario.cpp) redirects later references to the pending or current player, retires the previous record, updates group membership and retargets active orders. The session resets the vehicle state at the new pose, loads the incoming instruments and inventory labels and preserves flight statistics. Multiple transfers in one event are rejected. Avoid two simultaneous events requesting different vehicles.

Use whole seconds in the combined script. TimeActivated doubles the written duration before the PAL countdown applies its two polls per unit at 250-clock intervals. Seen requires at least one clear live pair. NotSeen requires a live pair and no clear pair. A static collision sweep is restricted to the same region, with no camera cone or moving-actor occlusion. No promise of exact PC AI or perception timing is implied.

[mission_files.cpp](../native/mission/mission_files.cpp) reads these files only for a compiled custom mission.

| File | Purpose |
| --- | --- |
| `custom-map.txt` | Integer 0–65,535. Bit zero is required objective 1 and bit fifteen is objective 16. Absence selects original campaign rules. |
| `custom-hud.txt` | Auto, GP1 or GP2. The launcher refreshes this from the player's preference. Unknown values in a compiled package fail validation. |
| `weapons.txt`, `weapons-MODEL.txt` | Initial and per-vehicle labels from the local PAL resources. |
| `briefing.txt`, `debrief.txt` | Authored text. Stock briefing, debrief and indexed radio clips are removed from the private copy to prevent unrelated dialogue. |
| `hud.bin` | The private city atlas includes eleven PC shield states under separate IDs. [hud.cpp](../native/mission/hud.cpp) and [urban_hud.cpp](../native/mission/urban_hud.cpp) adapt the display to the active vehicle. |

Required tasks with no completion action fail Check and Play. A draft may still be saved while writing the script. Success cannot precede the last required completion. A failed optional objective does not end the mission. With a zero mask, an explicit success command is needed to end free play successfully. The result panel displays a short debrief and the browser can show the complete text. Custom flights do not offer campaign continuation or saving.

## Isolation, diagnosis and verification

Each run saves an owner-only snapshot under `gp2/.local/gped/sessions`. The worker resolves both libraries again, copies a private mission from the local import cache and compiles in a sibling temporary directory. Only a successful build is renamed into place. Editor sessions use temporary configuration and saves. Browser runs share only dedicated custom settings. Files in `gp2/.local` may include disc-derived content. Distribute the source file alone.

| Symptom | Check |
| --- | --- |
| Editor disabled | Look at the current setup selection. Use both discs and enable GPed. |
| Old player or missing game | Check `--check-install`, the four library locations and the matching native build. |
| Missing or incompatible asset | Locate the exact source reference in the chooser. Check the preview's linker error. A static prop can still be useful when a rig lacks a matching controller. |
| Mission never finishes | Check each required declaration, event activation and ID. Use the debugger's armed and fired events, then test both the success and failure routes. |
| Transfer has no route | Place an in-bounds waypoint on clear ground and issue `Move player` after Transfer. |
| A browser file is missing | Check the XDG data directory, extension and Refresh. Open an external file directly or save a copy in the library. |

## Verification

From the repository root, build the native players using the project checkpoint. For the following checks set absolute `GPED_GP1_ROOT`, `GPED_GP1_DATA`, `WOJ_CUE` and `WOJ_NATIVE_BINARY` paths to private test inputs if the source defaults do not resolve. The test ignores saved editor settings, uses a private home, XDG directories, absolute private INIs, offscreen SDL, dummy audio and software OpenGL. The test's transient packages and captures stay under the ignored local directory.

```sh
/usr/bin/python3 -B gp2/GPed --check-install
/usr/bin/python3 -B gp2/GPed --check gp2/examples/gped/relay-shift.gped
/usr/bin/python3 -B gp2/verification/gped-custom-maps.py --flight
```

Omit `--flight` for the dependency, negative input, schema, asset, script and save checks. The [replay test](../verification/gped-custom-maps.py) also runs the mixed relay, orbital beacon, Raptor handover, timer with failed optional task and Venom free flight. Repeat with the shared file in a second installation, an empty map cache and the other HUD preference. For release acceptance, build the actual installer, exercise all setup choices including failed media and removal, and test real desktop, controller, multi-dome, occlusion and long-session behavior on each supported architecture.
