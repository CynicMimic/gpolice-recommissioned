# GPed implementation guide

14 December 2026 · Qt and GTK workspaces, shared graphics, integrated map library and four-view workspace

[User handbook](GPED.md) · [Command reference](GPED-COMMANDS.md) · [Installation checks](DEVELOPMENT.md#gped-install-20261214) · [Earlier flight tests](DEVELOPMENT.md#gped-combined-20261213)

## Qt workspace

Development phases 1–5 run together on Linux. [Install and use the editor](GPED.md#qt-workspace) · [Dated results](DEVELOPMENT.md#gped-qt-20261214). Use `--ui qt` to require PySide6, `--ui gtk` to require GTK 3 or `--ui auto` to prefer the available Qt widgets. [GPed](../GPed) parses these before loading a front end. CLI overrides `GPED_UI` and the default is auto. Checks, builds, campaign preparation and session workers bypass UI selection. A failed Qt import permits the automatic GTK fallback. A failed launch or invalid project is reported directly. Both libraries and both native players are mandatory. [custom_maps.py](../editor/custom_maps.py) checks the installed flags and media, then requires combined format 2 and graphics protocol 1 from the sequel.

1. **Shared editing.** [authoring.py](../editor/authoring.py) provides layer visibility, object selection, snapping, tile and model placement, grouping, validation, 80 undo revisions and [recovery](../editor/recovery.py). Changes operate on a copy. Only a valid revision replaces the map. [desktop_io.py](../editor/desktop_io.py) centralises platform names for players and preview libraries, configuration paths, locks and isolated file copies. Linux can clone a file with FICLONE. An ordinary copy also keeps the source independent. Absolute XDG locations win, followed by the system directory defaults. [GTK views](../editor/gtk_views.py) keep the original event bindings separate from the shared projections. [Drawing units](../editor/view_units.py) and [tool icons](../editor/tool_icons.py) avoid importing either toolkit.
2. **Window and documents.** [qt_studio.py](../editor/qt_studio.py) combines QMainWindow, QAction menus, a fixed left tool rail, map tabs and per-document path, baseline, recovery lock, undo/redo, selection, draft, cameras and last debugger state. The validated map and its script draft are separate until Apply, Check, a new edit, Save or Play. File-backed entries deduplicate by resolved path. A Save As cannot replace an open sibling or a campaign slot. A normal campaign Save checks the previous baseline in [map_library.py](../editor/map_library.py). [Qt forms](../editor/qt_common.py) and [dialogs](../editor/qt_dialogs.py) edit the existing version 1 and 2 schemas. No UI state is added to a `.gped` file.
3. **Four views.** [qt_views.py](../editor/qt_views.py) translates logical input and wheel deltas for the shared [Plan](../editor/canvas.py) and [elevations](../editor/elevation.py). Cairo draws directly into premultiplied QImage storage at the rounded-up device scale. Plan draws markers first, places the selected label first and skips lower-priority labels when all six positions overlap. QPainter presents the images and draws the 3D marker overlay. QOpenGLWidget requests a 3.2 core context, resolves GL entry points and supplies the current Qt framebuffer after resize. [Perspective](../editor/perspective.py) keeps the native effects target and independent colour/depth pick pass. Picking converts logical coordinates using the device pixel ratio. No native shader, game renderer or graphics fallback was replaced.
4. **Workspace and browsers.** [qt_workspace.py](../editor/qt_workspace.py) retains all four views in three splitters. QSettings stores `geometry` and version 1 Qt dock state under `last/docks` or `layouts/<name>/docks` in `qt-workspace.ini`. The corresponding `panes` JSON stores mode, previous split, active view and three positive size pairs. Hidden panes retain the previous positive sizes. Floating panels outside all screens redock on restore. Missing state starts from Four and reads valid GTK divider fractions if present. Reset restores the default layout. Appearance, scale and menu shortcuts have separate keys. [qt_panels.py](../editor/qt_panels.py) links Scene, Layers, Properties and Assets to one selection. Its resource preview checks models, controller mappings, block availability and textures before placement. The disabled action and detail message expose failed checks. Resource lists are filtered before paging. [Model inspection and alternatives for grouping resources](#model-viewer).
5. **Missions and play.** The script dock uses [script_tools.py](../editor/script_tools.py) and the existing [mission compiler](../editor/mission.py). The original-event form uses [stock_events.py](../editor/stock_events.py). Problems links recognised lines and scene IDs. F7 also links assets. F5 and Open and play call [qt_play.py](../editor/qt_play.py). A QProcess starts `GPed --session` with a private `snapshot.gped`, `graphics.json` and expected `GPED_PLAYTEST_STATE` path. [build.py](../editor/build.py) compiles into `run`, supplies absolute INI paths and private saves/cards, then the worker replaces itself with the native player. [play_debug.py](../editor/play_debug.py) reads the sequel’s `mission-state.json` or uses the Linux observer for an original PC session. Available event states map back to source. The temporary session owns the log, and failures expose its tail in Problems.

Embedded is the default. On X11 the 3D stack adopts only a viewable client whose PID matches the worker. Ctrl+Esc returns control. The Wayland path uses [private_display.py](../editor/private_display.py) for an authenticated Xvfb display, presents its 1024 × 768 image with preserved aspect ratio and forwards input. Missing bridge dependencies surface in Problems. Windowed and Fullscreen remain explicit user choices. Stop targets only the owned process, waits briefly and escalates to a forced stop if needed. Completion detaches the surface, drops private files and restores the saved view configuration. Restart repeats compilation. Editing and tab changes are disabled during play.

The [Debian overlay](../tools/beta2/build.py) includes the shared modules, both UIs and the Qt check. PySide6 remains optional for installations using GTK. Only x86-64 Linux has been exercised for this workspace. Windows and macOS need native game and player integrations, campaign storage and embedding checks. The Windows campaign writer deliberately reports unsupported storage. Native GP1 observation is Linux-specific. Keep i686 compatibility for the original games. GPed and custom maps receive i686 work only where trivial. The Vulkan experiments remain future work.

### Qt regression

Use the native inputs under [Verification](#verification), a matching preview library and the [Qt dependencies](GPED.md#starting-the-development-editor) plus `xvfb` and `xauth`. Set absolute paths to the two game installations and personal media before substituting the test home. Run from the checkout root in a subshell.

```sh
(
    set -eu
    : "${GPED_GP1_ROOT:?}" "${GPED_GP1_DATA:?}" "${WOJ_CUE:?}" "${WOJ_NATIVE_BINARY:?}"
    mkdir -p gp2/.local
    scratch=$(mktemp -d "$PWD/gp2/.local/qt-check.XXXXXX")
    export HOME="$scratch" XDG_CONFIG_HOME="$scratch/config" XDG_DATA_HOME="$scratch/data"
    export XDG_RUNTIME_DIR="$scratch" XDG_CACHE_HOME="$scratch/cache" XDG_STATE_HOME="$scratch/state"
    export GPED_MAP_LIBRARY="$scratch/library" GP1_CAMPAIGN_MAPS="$scratch/maps1" GP2_CAMPAIGN_MAPS="$scratch/maps2"
    export QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 SDL_AUDIODRIVER=dummy ALSOFT_DRIVERS=null
    export PULSE_SERVER="unix:$scratch/no-pulse" GSETTINGS_BACKEND=memory PYTHONDONTWRITEBYTECODE=1
    unset DISPLAY WAYLAND_DISPLAY DBUS_SESSION_BUS_ADDRESS SESSION_MANAGER XAUTHORITY
    gp2/GPed --check-install
    for map in gp2/examples/gped/*.gped; do gp2/GPed --check "$map"; done
    xvfb-run -a -s "-screen 0 1440x900x24 -nolisten tcp" python3 -B gp2/verification/gped-qt.py --play
    QT_SCALE_FACTOR=1.5 xvfb-run -a -s "-screen 0 1440x900x24 -nolisten tcp" python3 -B gp2/verification/gped-qt.py
)
```

[The regression](../verification/gped-qt.py) also creates a private home and private campaign roots before importing the editor. Omit `--play` for editing only. Optional `--output gp2/.local/qt-check` writes a private workspace image. Repeat in a fresh private environment using the same Xvfb prefix with `gp2/verification/gped-workspace.py --output "$scratch/gtk"`, `gp2/verification/gped-map-library.py` and `gp2/verification/gped-graphics.py --gui --play --output "$scratch/graphics"` for GTK and shared regressions. Inspect physical input, Wayland, real displays, GPU drivers and package upgrades separately.

## System boundaries

GPed edits a portable mission. The installed games supply resources under their original names and IDs. One instance of the Weapons of Justice native player runs the finished custom mission. This keeps a single clock, collision world, objective state and active vehicle throughout a handover. The two stock campaigns retain their original startup paths and save locations. The GP1 installation supplies PC resources and the GP1-style shield states. Its executable does not run alongside the sequel during combined play.

| Step | Source and responsibility |
| --- | --- |
| Start | [GPed](../GPed) opens Studio and handles project checks, compilation and private session workers. [play](../play) launches the regular sequel. |
| Locate data | [libraries.py](../editor/libraries.py) and [media.py](../editor/media.py) resolve paths, open the PC index and containers and read the PAL catalogue. |
| Choose rules | [custom_maps.py](../editor/custom_maps.py) checks availability, constructs the blank environment, selects vehicle resources, validates objectives and writes custom sidecars. |
| Edit | [Qt Studio](../editor/qt_studio.py) and [GTK Studio](../editor/window.py) share [authoring operations](../editor/authoring.py). GTK uses the following dialog module. [custom_ui.py](../editor/custom_ui.py) owns the New and Mission settings dialogs and shared HUD selector. |
| Preview and place | [canvas.py](../editor/canvas.py) draws the plan. [perspective.py](../editor/perspective.py) selects the actual player model. [catalogue.py](../editor/catalogue.py) collects resources and [Qt](../editor/qt_assets.py) and [GTK](../editor/gtk_assets.py) browsers filter, group, page and preflight them. |
| Compile | [project.py](../editor/project.py) validates the schema and saves atomically. [build.py](../editor/build.py) links assets and creates the private runtime. [mission.py](../editor/mission.py) emits the script and objective records. |
| Play | Qt uses its library dialog. On GTK [custom_browser.py](../editor/custom_browser.py) returns a project, path and play choice to Studio. Both Open and play and F5 call `Studio.play`. [session.cpp](../native/mission/session.cpp) handles the simulation, instruments and replay results. |

## Shared graphics

[GraphicsDialog](../editor/graphics_ui.py) builds five Settings pages from [graphics.py](../editor/graphics.py). Each key has a default and either an enum or an inclusive integer range. Switches use the native strings `true` and `false`. `graphics.json` is a UTF-8 JSON object keyed by `Section.Name`. Missing keys take defaults. Unknown keys are ignored. Invalid values cause a logged fallback to defaults. Apply flushes a temporary file before replacement. The existing `custom-hud.txt` preference stays authoritative for both dialogs. [Controls and defaults](GPED.md#graphics).

[Studio](../editor/window.py) snapshots the current draft after Apply alongside `snapshot.gped` in a private session. The worker checks its state path and validates the profile again. [launch_spec](../editor/build.py) writes a private INI and passes it explicitly. Version 1 PC projects start from `gp1/config/GPoliceNative.ini` schema 2 and map framing to HorPlus, HD instruments to HUD style and CRT to frontend style. The PC template advertises `Graphics.Effects` on newer builds. Only these builds receive `original`, `low` or `medium`. GPed disables Medium below a 3.0 ceiling and omits the key for earlier templates. The installer builder checks the exported PC schema before carrying the new key into an older package. PAL and combined projects use `GPoliceWOJ.ini` schema 1. Embedded play fixes the game surface at 1024 × 768. Windowed and fullscreen use the selected mode and resolution. Only the session gets runtime menu changes. No change to either portable project format or script vocabulary.

For combined maps only, `mission/custom-graphics.txt` contains three space-separated integers. The first is the fade endpoint in native units (0 uses the native range, otherwise 50,000–8,388,608). Further scales the PC black distance by 110000/195000. Unlocked distance takes precedence. The second is an animation step of 0, 4, 2 or 1 for Low, Normal, High or Extreme. Zero freezes the frame. Other choices preserve cycle duration. The last is 0 or 1 for flare. [main.cpp](../native/mission/main.cpp) requires the combined marker before reading this file and rejects invalid values. Missing sidecars retain ordinary native behavior. [render.cpp](../native/mission/render.cpp) applies the frame step. [graphics.cpp](../native/mission/graphics.cpp) uses the visible emission buffer for the combined flare even with bloom strength zero. This is a new effect. PC missions keep the original PC implementation. [gamma_assets.py](../native/mission/gamma_assets.py) rebuilds gamma data for changed materials.

[Preview](../editor/preview_graphics.py) loads [libgped-preview.so](../native/mission/gped_preview.cpp) from `gp2/build` or beside the selected player. QOpenGLWidget or GTK GLArea owns the context. The library shares native scene targets, SMAA, exact MSAA counts, selective bloom and palette code. [Perspective](../editor/perspective.py) draws to the editor framebuffer after processing, with a separate ID pass for picking. Apply refreshes materials and targets. The editor checks sample counts and anisotropy, greys unavailable choices and reports fallbacks. Missing library symbols or a mismatched architecture leave the basic pane available and print a diagnostic. Use a library matching the editor process architecture. Play remains authoritative for motion, traffic, vehicle shadows, HUD and cockpit. The playtest GL ceiling does not change the editor’s context.

**Shared folder, 17 December 2026.** The preview library compiles [graphics.cpp](../native/mission/graphics.cpp), which now reaches the code both games share in the top-level [`shared/`](../../shared/README.md) folder by relative includes: `opengl_version.h`, the SMAA lookup tables in `shared/smaa/`, and `shared/smaa_shader.inc`, the shader text as one string literal. `gp2/CMakeLists.txt` includes `../shared/shared.cmake` before [gped_preview.cmake](../native/mission/gped_preview.cmake) is read, and the preview target needs no new include directory or definition. Its exports, `GPED_CORE` code and link options are unchanged. Before this date the same headers came from `native/common/` and `third_party/smaa/`, and the shader from `native/mission/smaa_shader.inc`. Built before and after in the same scratch tree, `libgped-preview.so` is byte-identical on x86-64 and i686, as are the players ([record](DEVELOPMENT.md#shared-folder-20261217)). The [Debian builder](../tools/beta2/build.py) now carries `shared/` in the package source: from the public commit when it has the folder, otherwise from the checkout, because the overlaid `graphics.cpp` and the other sequel sources include it ([builder notes](../tools/beta2/README.md)). Setup copies the whole source, so `GPed --check-install` and the editor see the same installed player and library as before. A source copy without `shared/` fails at configure time with the missing `shared.cmake`; restore the folder ([handbook](GPED.md#shared-folder)). To repeat the byte comparison, build `woj-native-mission` from a revision before and after into the same build folder and compare `libgped-preview.so` with `cmp`.

Follow the [native build guide](../README.md#build-the-native-player) and run `./build.sh --native` in `gp2/`. The `woj-native-mission` CMake target builds the [preview dependency](../native/mission/gped_preview.cmake). Use `./build.sh --32` for the original i686 player. Run the [profile regression](../verification/gped-graphics.py) with the private paths in [Verification](#verification). The first command checks 15 profiles and retired launch arguments. The second also exercises Apply, Cancel, 4∶3 picking, library play, native settings and cleanup on a private display. Add `--output gp2/.local/graphics-ui` for private captures with ImageMagick.

```sh
/usr/bin/python3 -B gp2/verification/gped-graphics.py
xvfb-run -a -s '-screen 0 1366x768x24 -nolisten tcp' /usr/bin/python3 -B gp2/verification/gped-graphics.py --gui --play
```

## Installation and path precedence

### Editor application icon

[The shortcut installer](../tools/install-app-shortcut.py) uses `applications-games` when `assets/icons/gped.png` is absent. [Setup](../tools/beta2/setup.py) uses the same fallback. The Qt and GTK launchers accept a missing icon. The public repository omits game-derived artwork.

### Setup choices

The [setup program](../tools/beta2/setup.py) requires the supported PC disc. Its sequel track must match SCES-01625. A setup generation is prepared before the active `current` link is replaced. The existing release builder takes a pinned public base. [build.py](../tools/beta2/build.py) overlays the matching custom map sources, native dependencies, guides and examples before applying the Python 3.10 patch. Since 17 December 2026 it also carries the top-level `shared/` folder, which both games build from ([shared folder](#shared-graphics)).

| Available input | Default | Explicit `--editor` | `--without-editor` |
| --- | --- | --- | --- |
| PC only | First game only | Reject before creating the new generation | First game only |
| PC and supported PAL | Both games and GPed | Both games and GPed | Both games, campaigns only |
| Missing PC or invalid required input | Setup error | Setup error | Setup error |

The per-user generation stores `gp1`, `gp2` and `editor` booleans in `installed.json`. With PAL media setup checks `GPed --check-install` before activation. The [launcher](../tools/beta2/launcher) exposes `gpolice-editor` for opening projects. No map launcher is packaged. The editor owns the only interactive library and Play route. Earlier standalone arguments are rejected. Project checks and offline compilation remain available.

In a source checkout, process overrides take precedence over `gped/libraries.json` and then the defaults in the [handbook](GPED.md#installation-libraries-and-configuration). In a setup generation the defaults refer to its sibling PC folder, local OEM data, PAL CUE and native build. Saved checkout paths are ignored. Explicit process overrides still apply. The directory of a shared map is never used to find executables.

`require_games` reads the PC catalogue and checks all five containers/index files, follows the PAL CUE, reads the disc directory, checks the PAL boot identity and enumerates routes. It checks both executable paths and requires the sequel's `--custom-map-version` probe to return 2 and `--gped-graphics-version` to return 1. Setup also verifies the disc during import. The launch check does not rehash the entire installation. Repair or reselect missing media and rebuild an outdated player. An older executable would otherwise ignore the custom success and HUD rules.

## Four-view workspace and campaign compatibility

For [Qt](#qt-workspace), New opens a tab. The next two paragraphs describe GTK and shared save rules. Under GTK [GPed](../GPed) starts [Studio](../editor/window.py) with `new_map()` when no path is supplied. The [workspace](../editor/workspace.py) keeps the saved layout or opens Four with Plan active. File → New calls [create_dialog](../editor/custom_ui.py). The new map is installed only after the user accepts it and resolves unsaved changes. Version 2 hides the original actor list. [Elevation](../editor/elevation.py) and [perspective](../editor/perspective.py) use the selected vehicle's model even when its city resource library comes from another mission.

For an untitled project or an example, `Studio.choose_file` suggests `custom_folder()` for format 2 and `Campaign Maps/Custom` for format 1. Open offers the other library as a sidebar shortcut. The [browser](../editor/custom_browser.py) reads only combined maps. [map_library.slot](../editor/map_library.py) recognises campaign paths, including revision paths. A normal Save on an installed mission calls `publish` with the last saved version as the expected input. An edit by a different window fails the comparison. Reopen or save a separate copy. Save As cannot replace a campaign slot. A normal portable save uses [project.save](../editor/project.py).

Setup runs `GPed --prepare-campaigns` in the new generation with `gp1` and, when present, `gp2`. That maintenance command only prepares campaign slots. When the editor is disabled, setup removes the editor, examples and entry point before activation. The [Debian builder](../tools/beta2/build.py) overlays the editor, style sheet, campaign loaders and both game launchers on the pinned export. The [standalone archive](../tools/package-native-mod.py) includes both guides and the combined examples.

The [first-game launcher](../../gp1/scripts/play_native.py) and [sequel loader](../native/mission/campaign_storage.py) pin the active campaign revision for each running game. Restart a game to observe a published edit. The library and F5 share one temporary compilation path. The [campaign regression](../verification/gped-map-library.py) sets `GPED_MAP_LIBRARY`, `GP1_CAMPAIGN_MAPS` and `GP2_CAMPAIGN_MAPS` inside its temporary home. With private game paths set as in [Verification](#verification), run `/usr/bin/python3 -B gp2/verification/gped-map-library.py` on a private GTK display. It checks the default format 2 save folder, browser discovery, campaign switching, stale saves and restore.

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

## Independent asset browsers

[Controls and examples](GPED.md#browse-scenery-and-actors) · [Dated verification](DEVELOPMENT.md#gped-browsers-20261214) · [Original assessment](#asset-browser-assessment)

**Window ownership.** [Qt Studio](../editor/qt_studio.py) exposes the Assets submenu. [Panels](../editor/qt_panels.py) retains one [AssetBrowser](../editor/qt_assets.py) per family. Scenery and Replace share one window. Actors, blocks and the two-step material picker have separate windows. Each starts as a modeless top-level window. Only Dock reparents the content to a right-hand QDockWidget. The dock allows no drag destinations and exposes only Close in its title bar. Pop out returns the same controls to the window and removes the dock. The [workspace](../editor/qt_workspace.py) no longer creates the old Assets dock. There is no saved preference that turns new windows into docks. Switching documents, starting play, resetting the workspace or closing Studio disposes of the browsers.

[GTK Studio](../editor/window.py) uses [GTK browsers](../editor/gtk_assets.py) with a transient modeless window and a [workspace notebook](../editor/workspace.py) for explicit docking. Each page moves back to its own window on Pop out. GTK keeps the original campaign kit picker as a secondary actor command and the [material destination dialog](../editor/widgets.py) before browsing replacements. The map and test transitions clear the previous browser state. Neither interface needs a new native library or map conversion. The [Debian overlay](../tools/beta2/build.py) carries the four new modules.

**Grouping and identity.** [BrowserIndex](../editor/asset_browser.py) reads [catalogue.entries](../editor/catalogue.py) in target-first order. A choice keeps the placement key, qualified source, display name, library, numeric ID and searchable text. Full paths match exactly. Game, mission, text and collection filters run on sources before grouping. SHP and donor TEX use game plus ID. Each group retains all its original bindings. The order selector sorts the full result before paging. A surviving selected reference follows the sort or filter onto its new page. Expanded rows are built on demand. A heading selects a concrete source shown above the preview. Local actors keep the original template integer on placement and use a qualified `game/category/mission/objN` in the browser. Foreign actors retain the donor path. Controller and material checks run against the active kit. The destination texture ID and the selected donor stay distinct. A changed selection or locked scenery prevents a stale replacement.

**Local data.** The shared UTF-8 JSON object in `$XDG_CONFIG_HOME/gped/asset-browser.json` uses keys such as `SHP/Favourites` and `actor/Recent` for arrays of qualified strings. Recent keeps up to 24 per type. Writes use a temporary file and atomic replacement. Absent or unreadable lists start empty. A failed write gives a diagnostic without undoing the selected asset. `GPED_NO_SETTINGS=1` keeps these lists in memory. Unavailable references stay in the file and are counted separately. The [thumbnail cache](../editor/asset_thumbnails.py) holds up to 192 RGB swatches of 112 × 84 pixels in memory. The grid requests only visible cells. Shapes use depth-sorted coloured triangles, textures use resampled pixels and blocks use the existing plan tile. A failed thumbnail displays a question mark. No images, filters or window positions enter a project, player package or preferences. Project versions 1 and 2 and all mission commands remain unchanged.

**Reproduction.** Run the [viewer commands](#model-viewer) with the private paths from [Qt regression](#qt-regression). The catalogue check reconstructs every source from every page, checks collisions, exact source favourites, sorting and the map filters. The Qt and GTK routes exercise thumbnails and the two docking buttons. For the retained GTK campaign picker use `python3 -B gp2/verification/gped-preview.py --output "$scratch/preview"` in the private environment with ImageMagick, Pillow and Xvfb. The output directory must be new and under an ignored `.local` directory.

## Model viewer

[Controls and tower example](GPED.md#inspect-a-model-in-3d) · [Checks and build](DEVELOPMENT.md#gped-viewer-20261214) · [Browser assessment](#asset-browser-assessment)

[Qt browsers](../editor/qt_assets.py) pass the selected catalogue row’s library and shape ID to [ModelPreview](../editor/qt_views.py). [GTK browsers](../editor/gtk_assets.py) do the same with the [GTK surface](../editor/gtk_views.py). The source is the row’s donor, even when its actor key names a mission object. For an existing prop, Properties resolves its saved `game/category/mission/resource` through [media.py](../editor/media.py). Qt and GTK open independent browsers by default. [Tab changes](../editor/qt_studio.py) clear the previous selection. [GTK Properties](../editor/window.py) uses the same viewer in a separate dialog.

[ModelView](../editor/model_view.py) reuses [PerspectiveView](../editor/perspective.py) for OpenGL 3.2 context setup, the vertex shader, PC and PAL triangle batches, texture upload and depth-tested drawing. It centres the bounds of drawable vertices, normalises their radius and fits the projected silhouette to 88% of the limiting dimension on each turn. The camera starts at yaw −0.64 and pitch −0.42 radians. Zoom multiplies by 1.2 per step and pan is in logical pixels. The viewport uses the physical scale. Each surface owns its buffers. The next draw releases the previous shape’s buffers and textures when the subject changes. Context teardown also releases the program. There is no continuous redraw timer.

Inspection uses source UVs and the first ATX frame, neutral gamma, trilinear mip filtering and a separate fragment shader. It discards alpha below 0.45 and takes the square root of the clamped, tinted RGB to expose dark surfaces. The world shader, game renderers, graphics profile and playtest protocol are unchanged. No scene fog, overrides, controller simulation or animation clock runs in the viewer. The camera is transient. Versions 1 and 2 keep their existing project, asset and runtime formats.

A missing mesh, compact pavement, empty geometry or texture error clears the picture and identifies the issue. An empty search clears the old selection. The existing placement and actor preflight still decides whether the row is usable. A valid local reference can remain usable without a preview. A controller mismatch may leave a viewable body. The Debian [overlay](../tools/beta2/build.py) includes the module and [test](../verification/gped-model-view.py). In the [private regression environment](#qt-regression), from the checkout root, run

```sh
python3 -B gp2/verification/gped-model-view.py catalogue
for ui in qt gtk; do
    xvfb-run -a -s "-screen 0 1440x900x24 -nolisten tcp" python3 -B gp2/verification/gped-model-view.py "$ui"
done
QT_SCALE_FACTOR=1.5 xvfb-run -a -s "-screen 0 1440x900x24 -nolisten tcp" python3 -B gp2/verification/gped-model-view.py qt
```

## Asset browser assessment

**Historical proposal, 14 December 2026.** The [implementation above](#independent-asset-browsers) supersedes this assessment. The original recommendation follows. Show one expandable row per game and scenery ID, with a source count and the exact mission bindings beneath it. Keep the game filter and add **Current kit** and **Used in map** shortcuts. The viewer update initially preserved the list and page order.

The 14 December 2026 survey ran [catalogue.entries](../editor/catalogue.py) for the combined city in [Relay shift](../examples/gped/relay-shift.gped). It counted all 80 libraries after the current archive-binding and actor signature checks. Actor availability depends on the destination kit.

| Browser | GP1 rows | GP2 rows | Current kit | Total |
| --- | ---: | ---: | ---: | ---: |
| Scenery | 12,033 | 15,293 | 376 | 27,326 |
| Actors | 318 | 316 | 26 | 634 |
| Replacement materials | 30,831 | 31,107 | 815 | 61,938 |

**Scenery.** The rows contain 998 GP1 IDs and 968 GP2 IDs. Grouping by game and ID would yield 1,966 headings, about 93% fewer rows when collapsed. At 300 headings per page that means 7 pages instead of 92. Seventeen numeric IDs occur in both games. The PC tower alone appears in 22 mission bindings. SHA-256 of the raw SHP record matched within every repeated game/ID pair in this sample. That check excludes texture dependencies, animation, palettes, controller data and future library changes. Keep every binding and preflight the selected child. For example, expanding **GpctCltower · GP1 · 7936 (22 sources)** should reveal **Story 1 · gp1/story/1/7936**. A full reference search should go directly to that child. Return the original reference on placement, even if another source looks identical.

| Approach | Good for | Cost or limitation |
| --- | --- | --- |
| Expandable source rows with sortable Name, Game, ID and Sources columns | Comparing models without paging past repeats. Show the current kit first within a group. | Filter children before grouping, count headings separately from matches and retain selection by full reference. Require a concrete source before placement. |
| Game → Story or Bonus → mission tree | Reusing a particular mission’s art direction or finding a known source. | Repeats the same shapes across branches. Offer this as a source filter alongside global search. |
| Usage filters and a thumbnail grid | Finding unnamed GP2 shapes visually. Mark actor or skin references, placed props and terrain parts using evidence from the kit. | GP2 shape names are numeric. Actor and skin uses overlap. Avoid guesses about buildings or vehicles. Generate thumbnails only for visible items and keep disc-derived pixels private. |
| Favourites and recent choices | Returning to commonly placed props across projects. | Keep full references in local preferences and revalidate after library changes. A stale favourite should explain what is missing. |

**Different asset types need different rules.** The 916 compact GP2 pavement and detail rows belong under terrain with a route to Paint. The city’s 77 blocks already fit on one page. Keep actor templates separate by controller and joint compatibility, since several behaviours can share one body. For materials keep the two-step destination and donor picker. Group donors by game and texture ID only as a visual aid. Compare dimensions, palette and animation dependencies before reuse. Compute expensive compatibility details on selection.

**Original acceptance checks.** Recover all 27,326 source rows by expanding the scenery groups, find the tower by name and full reference, switch between colliding game IDs, page through filtered results, and reopen a saved prop with the exact donor intact. Check that changing maps invalidates stale controller results, unavailable sources explain their status and a compact window keeps the viewer and placement action accessible.

## Environment and asset resolution

The creation dialog starts at 6 × 6 blocks or radius 524,288. A city block spans 131,072 world units. New districts use a 196,608 ceiling. The centred spawn starts at altitude 16,384 for aircraft and 2,048 for ground vehicles. The city library uses Story 1 metadata. Its private block zero consists of sixteen flat sub-blocks numbered 70. The retail grid stays untouched. The orbital library uses Story 25 metadata with one new empty sector. A change of vehicle never changes the grid or renumbers the objects.

The catalogue covers the 35 PC story libraries and 30 PAL story and 15 bonus libraries. It distinguishes resources by game, numeric ID and archive binding. Selecting Both games queries the combined index, with 300 headings or actor templates per page. The row stores its original qualified reference. The [asset linker](../editor/assets.py) checks geometry, palettes, texture dependencies, animation records and destination slots. Local resources are reused. Foreign meshes are converted to native geometry and split at face boundaries where needed. A model placed as scenery has no actor controller.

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

Required tasks with no completion action fail Check and Play. A draft may still be saved while writing the script. Success cannot precede the last required completion. A failed optional objective does not end the mission. With a zero mask, an explicit success command is needed to end free play successfully. The result panel displays a short debrief. Custom flights do not offer campaign continuation or saving.

## Isolation, diagnosis and verification

Each run saves an owner-only snapshot under `gp2/.local/gped/sessions`. The worker resolves both libraries again, copies a private mission from the local import cache and compiles in a sibling temporary directory. Only a successful build is renamed into place. All play sessions use temporary configurations and saves. Files in `gp2/.local` may include disc-derived content. Distribute the source file alone.

| Symptom | Check |
| --- | --- |
| Editor disabled | Look at the current setup selection. Use both discs and enable GPed. |
| Old player or missing game | Check `--check-install`, the four library locations and the matching native build. |
| Missing or incompatible asset | Locate the exact source reference in the chooser. Check the preview's linker error. A static prop can still be useful when a rig lacks a matching controller. |
| Mission never finishes | Check each required declaration, event activation and ID. Use the debugger's armed and fired events, then test both the success and failure routes. |
| Transfer has no route | Place an in-bounds waypoint on clear ground and issue `Move player` after Transfer. |
| A library file is missing | Check the XDG data directory, .gped extension and Refresh. Use File → Open for another folder. |

## Verification

From the repository root, build the native players using the [first game](../../gp1/BUILDING.md) and [sequel](../README.md) build guides. For the following checks set absolute `GPED_GP1_ROOT`, `GPED_GP1_DATA`, `WOJ_CUE` and `WOJ_NATIVE_BINARY` paths to private test inputs if the source defaults do not resolve. The test ignores saved editor settings, uses a private home, XDG directories, absolute private INIs, offscreen SDL, dummy audio and software OpenGL. The test's transient packages and captures stay under the ignored local directory.

```sh
/usr/bin/python3 -B gp2/GPed --check-install
/usr/bin/python3 -B gp2/GPed --check gp2/examples/gped/relay-shift.gped
/usr/bin/python3 -B gp2/verification/gped-custom-maps.py --flight
```

Omit `--flight` for the dependency, negative input, schema, asset, script and save checks. The [replay test](../verification/gped-custom-maps.py) also runs the mixed relay, orbital beacon, Raptor handover, timer with failed optional task and Venom free flight. Repeat with the shared file in a second installation, an empty map cache and the other HUD preference. For release acceptance, build the actual installer, exercise all setup choices including failed media and removal, and test real desktop, controller, multi-dome, occlusion and long-session behavior on each supported architecture.

**Public tree, 14 December 2026.** A copy of exactly the published files built the 64-bit player, and the check above without `--flight` passed against it with a private home, once the contributor-prepared `assets/cockpit`, `assets/monitor` and `assets/audio` were in place. Without them the check stops at the missing `assets/cockpit/havoc-completion.json`. Flights, the 32-bit build and packaging were not repeated from the public tree.
