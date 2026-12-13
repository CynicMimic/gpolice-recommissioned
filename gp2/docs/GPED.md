# GPed handbook

*Public edition, 14 December 2026: files that are not in this repository (verification evidence, private checks and records, artwork made from the game's models) are named in plain text instead of linked.*

GPed creates combined maps for the two native Linux games. A map can use a PC building, a sequel actor and several player vehicles in one continuous mission. Both games must be installed to edit or play. The original campaigns still launch individually. [Technical guide](GPED-IMPLEMENTATION.md) · [Mission commands](GPED-COMMANDS.md) · [Example city](../examples/gped/relay-shift.gped) · [Example sector](../examples/gped/outer-beacon.gped)

## Play a map

1. Open **G-Police Custom Maps** or run `gpolice-maps` in an installation built with the updated setup. From the source tree run `./play --custom-maps` or `./GPed --maps` in `gp2`. Add a path to a `.gped` file to select it immediately.
2. Choose **Example · relay-shift**. Check the briefing, starting equipment and objectives. Leave **Custom map HUD** on **Auto**. Choose **Play map**. The first launch may spend time preparing the local media.
3. Use forward thrust (W on the default keyboard) to reach the relay. The Havoc hands over to a Rhino. Continue forward to the depot. The second waypoint follows the new vehicle. The results screen shows the debrief. Use the displayed exit control to return to the browser. **Stop** ends the private run early.
4. Choose **Example · outer-beacon** for an orbital flight. Keep the Corsair on its starting heading and move forward to reach the beacon.
5. **Open…** accepts a map anywhere. For a permanent library, put the source file in `$XDG_DATA_HOME/gpolice-recommissioned/Custom Maps` and choose **Refresh**. The default is `~/.local/share/gpolice-recommissioned/Custom Maps`. The browser lists files directly inside that folder. It rereads a changed file on refresh.

The player does not need the authoring window. Custom missions run separately from campaign progress. Your HUD preference lives in `$XDG_CONFIG_HOME/gped/custom-hud.txt`. Browser flights use `$XDG_CONFIG_HOME/gped/CustomMaps.ini`, initially a 1024 × 768 window with CRT disabled. Editor tests use a fresh private configuration. The default configuration directory is `~/.config`.

## First flight

1. Open **GPed** or run `./GPed` in `gp2`. The editor starts in a blank 6 × 6 city. Choose **New** or Ctrl+N for another size. **City** accepts 3–32 blocks on each axis. **Orbital** accepts a sector radius of 16,384–8,388,607 world units, initially 524,288. The first scene has a single player start. There is no tutorial route to delete.
2. Open **Mission settings…** in the inspector. Give the map a title, briefing and success debrief. Both texts allow up to 4,096 Latin-1 characters. A short first sentence works best on the results panel. The browser can display the full debrief. Select a starting vehicle. Changing between air and ground families resets the start altitude to 16,384 or 2,048 respectively. Check clearance after changing terrain or ceiling. The city sky colour applies to the active dome.
3. For a free flight, press **Check**, then **Play map** or F5. An empty `Startup` gives free play. For a short mission, choose **Waypoint**, set the altitude to 16,384 and place a point ahead of the Havoc. In a default city, set its inspector position to X 4,063,232, Y 16,384, Z 4,103,232 and press **Apply properties**.
4. Open **Mission script** and replace the text with the example below. Use the point's actual ID from the scene list if it differs from `point1`. Choose **Apply script**, **Save as**, **Check**, then F5. Hold W. Passing through the goal completes the mission.
5. Click in the game to play. Ctrl+Esc or **Stop and edit** returns from an embedded test. **Restart** recompiles your edits. If integration is unavailable, close the separate game window or use the editor's stop button. **3D view** shows the world without running the mission.

```text
objective 1 "Reach the marker."
Startup
  ObjectiveAvailable 1
  Move player point1
  ActivateEvent arrival

when arrival Proximity player point1 9000 12000 9000
  Objective Done 1
```

## Vehicle and HUD options

| Environment | Starting vehicle | Other choices | Auto instruments |
| --- | --- | --- | --- |
| City | Havoc | Venom, Rhino, Raptor | GP1 style on Havoc and Venom. Rhino and Raptor have dedicated panels. |
| Orbital | Corsair | None | Corsair panel |

**Custom starting loadout** enables quantities from 0 to 99 per displayed slot. Leave it off to use the vehicle defaults. A change of vehicle refreshes the available slots. Crew commands depend on the mission. A later transfer uses the incoming vehicle's normal starting inventory.

Choose **Auto**, **GP1** or **GP2** in the browser or **Mission settings…**. GP1 style uses the PC shield ring, compact radar, green altitude and throttle readings and paired equipment readouts. GP2 selects the sequel instruments for the shared craft. Specialist craft always keep their own instruments. Auto and GP1 therefore look alike for the current five vehicles. The preference belongs to the player and travels across sessions. A shared file cannot override it. All vehicles use the sequel simulation and its controls.

## Build a vehicle handover

Open [Relay shift](../examples/gped/relay-shift.gped) with `./GPed examples/gped/relay-shift.gped`. Save a copy in your maps folder before editing. Find the `land` event. It runs when the Havoc enters a box around `approach`. It completes objective 1, shows objective 2, then runs these actions.

```text
  Transfer Rhino yard
  Move player finish
  ActivateEvent delivery
```

Use **Waypoint** to place the arrival point `yard` above a clear surface. Specify the vehicle exactly as shown in the selector. A city event can transfer once to a Havoc, Venom, Rhino or Raptor. A subsequent `player` reference follows the incoming vehicle. Use separate events at different times for successive changes. Transfers during Startup, simultaneous changes and city-to-orbit transitions are unsupported.

### Objectives, timers and sight

- Declare objectives **1–16** for required tasks and **17–32** for optional tasks. `ObjectiveAvailable` reveals a task. A hidden required task still counts. The last required `Objective Done` starts success. An early `MissionAcomplished` cannot skip required tasks. Failure of a required task ends the mission. A failed optional task can coexist with success.
- A map with zero required tasks stays open until an explicit success action or the player exits. **Check** catches required tasks with no completion action. It cannot prove that every path reaches the action. Use the debugger to check the events that actually fired.
- Use `TimeRelative 5` for a five-second delay and `Every 2` to repeat. `TimeActivated 1 2` requires flag 1 to stay set for two seconds. Use whole seconds. Clear the flag to restart the countdown.
- `Seen player fighter` and `NotSeen player fighter` test a clear line between deployed actors. At least one live pair is required. A view through a wall or across separate regions is blocked. Camera orientation and other moving vehicles do not affect this test. Use `Proximity` as an additional condition for range.
- Use `Destroyed` or `NotExists` as appropriate for the actor's lifecycle. The raw retail conditions `Wrecked` and `QuickTimeRelative` are unavailable on combined maps.

## Earlier examples for individual games

These version 1 projects remain available for development and historical checks. Open them directly in GPed. New always creates a combined project. The two combined examples above are the ones offered by the player browser.

The four introductory sample missions have one objective you can fly to using forward thrust (W). The PC relay uses a sequel model. The sequel relay uses a first-game model. Meridian is a newly designed city and Orbital Survey uses a Corsair mission kit. [First-game patrol](../examples/gped/relay-gp1.gped) · [Sequel patrol](../examples/gped/relay-gp2.gped) · [Two-dome Meridian](../examples/gped/meridian.gped) · [Orbital survey](../examples/gped/orbital.gped).

### Three earlier operations to fly

Open the project, choose **Check**, then **Play map**. Save a separate copy to revise it. Each file contains the source and portable resource references. Recipients need access to the two game libraries for the mixed scenery.

| Operation | Fly it | What to watch |
| --- | --- | --- |
| [Urban clearance](../examples/gped/urban-clearance.gped), first game, Story 1 | Advance through New Mission, briefing and weapon review. Hold W along the starting heading to reach the approach within 20 seconds. Stay in flight for the tug transmission. For failure, wait at the start. | The approach arms a second objective, cancels the deadline and orders the AI tug to its exit. The PC frontend uses the kit’s debrief presentation after the authored outcome. Flight record. |
| [Gate Watch](../examples/gped/gate-watch.gped), sequel, two urban domes | Watch the inspection camera, then hold W straight through the gate. Wait in the starting dome to miss the 12-second clearance window. | A moving launch, the camera's arrival, two objectives and a real transition into the receiver yard. The failed draft was repaired by repainting the blocked corridor, saving and reopening. Flight and repair. |
| [Parallax exchange](../examples/gped/orbital-formation.gped), sequel, Story 25 | Hold W for the near transmitter. Wait 11 seconds before advancing to take the reserve route. Stay still for 30 seconds to miss both. | A Corsair, scripted courier camera, moved compound and three linked PC relay towers. The reserve route can complete the required objective after the optional objective fails. Three routes. |

## Editor scale and selection

Choose **Editor display…** in the inspector. **Auto** uses the GTK desktop font size and effective text DPI. Overrides of 100%, 125%, 150%, 175% and 200% use a logical 14 px base at 100%. GTK separately supplies the framebuffer scale. A 4K desktop using 2× scaling can use Auto. Choose an override to enlarge or shrink text, previews, buttons, map labels and handles together. **Apply** takes effect in the current session. Open panels, previews and the Paint inspector resize immediately, and Auto follows a later desktop font or DPI change. It writes `{"scale":"125%"}`, for example, to `$XDG_CONFIG_HOME/gped/editor.json`, normally `~/.config/gped/editor.json`. A missing, unreadable or unrecognised scale uses Auto. An unset, empty or relative `XDG_CONFIG_HOME` uses `~/.config`. (Before the 2 December robustness audit, Apply with the Paint inspector open stopped with an error and left the dialog open. Panels created earlier could keep their old size. [Audit](#robustness-audit-2-december-2026).) The game's INI and its render resolution are independent.

The main window and dialogs initially fit the active monitor’s logical work area. Scroll the side panels or a narrow tool strip for additional controls. The plan converts GTK coordinates to world X/Z before snapping. The perspective projects markers into logical coordinates and samples a depth-tested colour ID at the underlying framebuffer pixel when picking a visible surface. Transparent texels and foreground terrain affect that pick. Marker centres let you select points and actors with small meshes. Native X11 embedding works in physical child pixels. Ctrl+Esc returns focus to the viewport. Camera framing and visibility are session controls. A project saves the actual object poses. [Scale and work area](../editor/display_style.py) · [Plan](../editor/canvas.py) · [OpenGL picking](../editor/perspective.py) · [Embedding](../editor/playview.py).

Shift-click adds or removes a member in either view. In the plan, drag a rectangle from empty space to select its unlocked visible markers. Shift-drag adds the enclosed objects. The scene list, inspector and both views use the same selection. Use **Move XZ**, **Move X** or **Move Z** to constrain a horizontal drag. Alt-drag in perspective changes altitude. For an exact group transformation, enter signed XYZ offsets in the inspector and choose **Apply offsets**. Undo restores every member in one step.

Select two or more placements and use **Save placement group** to name the set. **Select placement group** recalls it after reopening. Use **Duplicate selection** for another instance on the same map. To reuse the set elsewhere, select an anchor on the receiving map, then **Import placement group…**, open the donor project and choose its set. The first member is placed at the anchor, or at the player start if nothing is selected. All offsets and headings are retained relative to the new anchor. Scenery carries its donor resource ID. Import actors into the same environment and city lamps into a city. Import creates fresh scene IDs and its own group, and automatically deploys imported custom-mode actors. Design their event references in the receiving script. Out-of-bounds scenery or an incompatible member rejects the whole import. Player starts, gates and orbital compounds belong to the kit topology.

## Diagnosing an objective

Select a placement and choose **Find script uses**. In a custom script, use the category and identifier selectors, **Find uses**, and **Go to line** to inspect declarations and typed references, including events referenced before their declaration. **Apply and show in scene** frames a selected spatial reference. The original inspector accepts `uses:event1` to find the exact reference across original records and staged edits. Select a reference slot to replace it or frame its placed object. A source validation error selects the offending line.

Choose **Mission debugger…** during a test or after returning. Select an event and read its armed/fired status, objective states and available counters. **Edit selected event** returns to the matching custom source line or original event record. For Gate Watch, a timeout with the second objective failed and the crossing event unfired points to the condition or the flight path. Check the receiving dome, gate and intervening terrain, then replay. PAL supplies a short list of recent firings, flags, registered counts and two mission variable record numbers. PC reports stable live event slots, objective masks, both 32-bit flag banks and the remaining values of registered Count records. After a Count fires the PC unlinks the record. The debugger preserves its last valid mission sample through debrief. Measured PC debugger. Latches can clear on reactivation. Polling can miss short intermediate transitions. A sampled event firing alone does not measure every action’s visual effect. [Source navigation](../editor/script_tools.py) · [Debugger](../editor/play_debug.py).

After a validated edit, GPed atomically saves a recovery project under `$XDG_STATE_HOME/gped/recovery/window-*/unsaved.gped`, normally beneath `~/.local/state`. An unset, empty or relative `XDG_STATE_HOME` uses `~/.local/state`. Recovery copies and playtest snapshots are readable only by their owner (mode 0600). Open windows hold separate locks. After an interruption, start GPed and choose **Recover…**. Pick the title and time, then **Save as** to choose its destination. Normal saves and intentional closes clear the recovery copy. A clean return by Undo clears it too. Unapplied text inside a modal dialog has not entered the project history. A failed recovery write leaves the editing session available and reports the error. [Storage and locking](../editor/recovery.py).

## Installation, libraries and configuration

The launcher uses the system `/usr/bin/python3`. The authoring UI needs PyGObject, GTK 3, Pycairo and the GObject Cairo bridge, NumPy, libGL and a working OpenGL 3.2 context for perspective. Integrated play uses python-xlib. Wayland play also requires Xvfb. The compiler uses GNU `cp` with reflink negotiation. On Debian/Ubuntu the Python packages include `python3-gi`, `python3-gi-cairo`, `python3-cairo`, `python3-numpy`, `python3-xlib` and `gir1.2-gtk-3.0`. Use the existing native projects' installation guides for the players. Each UI and compiler module ships in this checkout. [Sequel player](../README.md).

Use **Game libraries…** in a source checkout or run `./GPed --libraries`. Set both game folders or files and reopen the application. Blank entries use the defaults. Locations are saved in `$XDG_CONFIG_HOME/gped/libraries.json`. The packaged launchers select the current installation. If an installed game is missing, rerun setup with both discs.

| Input | Environment override | Default |
| --- | --- | --- |
| PC port checkout | `GPED_GP1_ROOT` | Sibling `gp1` folder |
| PC media directory | `GPED_GP1_DATA` | `local/oem-v1.19.2-game-data` under the selected port or `local/oem-disc` after setup |
| PC game player and snapshot | under the port | `build/gpolice-native` and `local/original-v2.gpn` |
| Sequel disc | `WOJ_CUE` | English European CUE under the library configured in [pal_disc.py](../pal_disc.py) |
| Sequel player | `WOJ_NATIVE_BINARY` | `build/woj-native-mission` under this checkout |

An environment override takes precedence over the saved location, then the default. PC media needs RES.RDI, RES.RDA, RES.RDT, DISK1.RDT and DISK2.RDT and the installed game's accompanying data for play. A sequel CUE must resolve its BIN. Supported identities are in the verification record. Other pressings, languages and console releases of the first game have no compatibility qualification here.

### Applications menu

Choose **Games → GPed** or search for **GPed**. The icon shows a Havoc flying in front of a tower that turns into cyan wireframe. The menu and the editor window use the same picture. If you updated while GPed was open, save your work and reopen it to refresh the window icon. A pinned shortcut with a manually selected icon keeps its override. Pin the current Games entry to use the supplied picture.

The updated setup enables **Custom Maps** and **GPed** after both native players and libraries pass verification. Use `--without-editor` for a player-only installation. Use `--editor` to require the editor and reject an incomplete selection. A first-game-only installation can still play its campaign. Existing release packages predate this change.

After extracting a release or moving the checkout to its permanent location, run:

```sh
python3 tools/install-app-shortcut.py
```

In a built checkout the default registers the sequel, Custom Maps and GPed. Use `--app maps`, `--app gped` or `--app game` to register just one. Both library paths must resolve for the first two commands. Set persistent locations with **Game libraries…** before creating shortcuts.

Check the installation without opening a window with `./GPed --check-install`. If the player needs an update, rebuild the native sequel from the same source as the editor. [Build and verification](GPED-IMPLEMENTATION.md#verification).

## Creating and editing a map

**New** creates an independent city or orbital map. See [First flight](#first-flight) for sizes, a complete first mission and controls.

Choose a dome in **Scene**. Search by stable ID or display name. Double-click a list entry or use **Frame selection** to frame its position. Actors appear in play when the script deploys them. Placing a new actor adds an `Appear` instruction to Startup. Move that line to an event to delay deployment.

Use the layer visibility checkboxes for terrain, actors, waypoints, scenery, lamps, gates and links. Lock an object layer to keep its contents out of drag picking and editing. Links trace referenced pairs in custom script statements. The grid and name labels can be switched independently. Snap steps are Free, 512, 2,048, 8,192, 16,384 and 131,072 native units. The visible plan grid coarsens as you zoom out.

| Task | Control |
| --- | --- |
| Pan, zoom and fit plan | Middle or right drag, mouse wheel at pointer, Home |
| Place an object | Select its tool and click in plan, or aim the 3D camera at its placement altitude and click |
| Move a placed object | Drag its plan marker, or select it in perspective and Ctrl+drag to move in its horizontal plane |
| Change altitude | Inspector, or Alt+drag in perspective |
| Move the preview camera | WASD or arrows, Q down, E up, Shift for faster movement, wheel or touchpad scroll forward/back. Horizontal scroll is ignored in both views |
| Look around or pick in 3D | Drag to look, click a visible editable mesh or a projected marker |
| Switch views | View button, or Tab when the map canvas has focus |
| Duplicate, delete, undo, redo | Ctrl+D, Delete, Ctrl+Z, Ctrl+Shift+Z or Ctrl+Y |
| File operations | Ctrl+N, Ctrl+O, Ctrl+S, Ctrl+Shift+S |
| Test and return | F5, then Ctrl+Esc in an embedded test |

The inspector uses native X, altitude Y, Z and heading in degrees. Apply commits the displayed values as one edit. A project stores heading as a 16-bit turn, where 16,384 is 90°. Actor and scenery stamps retain their original model orientation. **Duplicate** copies an editable instance with an offset. **Delete** removes project additions. Undo retains up to 80 project revisions in memory. Saving records the current revision to disk.

## Terrain, districts and orbital scenery

Urban placement uses the original GRD hierarchy. A city block is 131,072 units on each side. Its 4 × 4 sub-blocks each span 32,768 units. Each sub-block contains four 16,384-unit pavement cells. The layer inspector's **Paint** scale selects the level to stamp. Browse the block thumbnails, then set a quarter turn or height. Heights for blocks and sub-blocks are signed steps of 2,048 units. Pavement uses the sub-block floor height. The fine brush's upper-road code, quarter turn and nonnegative rise control its overhead route.

A whole-block stamp replaces its local detail edits. A sub-block stamp replaces the four local pavement overrides below it. Changing one occurrence produces a private tile variant, so another occurrence of the same original block keeps its own layout. The compiler rebuilds native road data and ground collision from those records. The original tile catalogue and the one-byte native template limits apply. Candidate upper-road codes are format values. Use codes authored for the selected kit and check the route in flight.

**Domes and gates** adds a district of 3–32 columns and rows, with an initial terrain block and a ceiling of 8,192–500,000 units. Choose a wall on the current dome. GPed aligns the new district across that wall, edge to edge on combined maps. The older PC fixtures use a one-block passage. The games carry world position through a gate. Both ends share the same tangent coordinate. Projects support 1–32 authored domes and 2,048 total authored coarse cells. Select a source dome, distinct destination, wall and gate altitude to add paired entrance and exit records in both directions. Select a gate in the plan to adjust its endpoints, quarter-turn heading, width code and dome index. Some original layouts have unequal inbound and outbound lists. To author a new connected network in those cases, start with a cleared city. Sequel urban **Mission settings** also exposes per-dome sky RGB.

The **Lamp** tool adds a native block point light. Set its position, altitude, radius (1–65,535) and RGB555 colour (0–32,767, red in the high five bits). The GRD format quantizes the local position to steps of 128 units and permits a limited signed height relative to the coarse cell. The editor previews local lamp falloff. Use **Flight fog range** to inspect city visibility and F5 to see scripted lights and effects in flight.

Orbital maps use GP3DSP sectors. New sectors start empty. Compounds in original fixtures are selectable in the scene and carry a position, yaw, pitch and roll. Use **Frame selection** to inspect a distant compound. **Scenery** adds an instance from either library to a containing sector. The builder emits the compound table, transformed pieces, sky sidecar and orbital collision. Choose **Orbital sectors…** to add or remove sectors, resize them or choose independent background and star kits. [Sector fields, ownership and verification](GPED-QUALIFICATION.md#orbital-sectors). An orbital map does not have urban roads, lamps or gates.

## Asset exchange and sharing

**Scenery → Browse scenery** opens both libraries together. Filter by **GP1** or **GP2**, search by name, number or source path, then use **Previous** and **Next** to page through results. Try `gp1/story/1/7936` for the relay. Inspect its preview, choose **Use selection** and click in either viewport. **Replace model** changes an existing prop. **Transfer material…** selects a destination slot, then a replacement texture from either library. Every use of the slot sees that replacement.

The portable reference is `game/category/mission/resource`, for example `gp1/story/1/7936`. Resource numbers alone are ambiguous. The compiler resolves the referenced model, texture descriptors, bitmap pixels and palettes locally. Transferred geometry uses the destination's native mesh layout, with new resource slots chosen from the appropriate namespace. The first game's resource-name catalogue reserves descriptor slots. GPed allocates concrete unbound names of the required type. The sequel allocates free numeric IDs. Large meshes split at polygon boundaries. Converted PC models have fitted box collision in the sequel. Transferred animated model materials retain their ATX sequence, frame dependencies and native timing. The perspective viewport advances the material on the target clock. The chooser thumbnail displays a representative frame. Converted meshes use one detail level. Some PC flat colours use a neutral fallback. Compact sequel pavement belongs to the terrain brush.

The chooser runs the target linker before placement and shows the source and destination references, dependency counts, animation frame count and period, plus actor or skin use where available. A link failure identifies the resource and relevant Game libraries setting. The animated tower was checked against a frozen reference at 20 PAL fields. The PC player advanced a transferred PAL sequence through all 22 frame entries. A private exterior-view fixture also displayed the full converted donor mesh and its animated band. Its render dispatch requires the animated-material bit on those faces. The stationary range camera did not view all donor faces. A still preview shows the first material frame. Transfer evidence.

**Actor → Browse actors** lists native templates and candidate aircraft from both games. Select a row to check the body and joints against a controller. An incompatible entry displays the reason and disables **Use selection**. A compatible donor supplies the articulated model. The local controller supplies movement, AI, effects and sound. A building or static model never acquires AI merely by being placed as scenery. [Actor compatibility and earlier tests](GPED-QUALIFICATION.md#actors-from-the-other-game).

Share the saved `.gped` file alone. It contains placement data, resource references and script source. Each recipient needs the supported PC and PAL installations. They can open it through Custom Maps. Keep compiled directories under `.local` because they contain privately resolved media.

## Mission scripting

In custom mode, **Mission script** opens the source editor. Choose a command to see its operand hints. **Insert reference** inserts a scene ID at the cursor. **Apply script** validates the whole program and commits it as one undoable edit. **Set navigation target** in the inspector writes the corresponding `Move` action.

```text
objective 1 "Reach the survey marker."
message cleared "Dispatch has cleared your patrol."
Startup
  ObjectiveAvailable 1
  Communicate cleared
  Move player survey
  ActivateEvent arrival

when arrival Proximity player survey 9000 12000 9000
  Objective Done 1
  MissionAcomplished
```

**What comes from the original games.** Both shipped programs contain tables pairing command names with operand-format IDs. The PC snapshot has 25 conditions and 41 actions. The sequel has 41 conditions and 64 actions. Every PC slot agrees with the corresponding PAL name and format. `MissionAcomplished` is the retail spelling. GPed writes the game's compiled event records and resolves references to native offsets. The original event viewer shows all recovered names and their decimal opcode in brackets. Its editable rows and the custom command picker use known operand layouts. A name in a retail table alone does not establish its complete runtime behavior. [Opcode catalogue](../editor/opcodes.py) · Binary-table regression.

Gavin Whitlock credits his work on the sequel's mission editor and compiled mission scripting. The binary tables establish the vocabulary and formats. Psygnosis's editor source grammar, punctuation and original project files have not been verified. The `when NAME` wrapper, named declarations, quotes and comments below are GPed authoring syntax. A stock compiled mission can be opened directly through **New → Edit original mission**. [Developer’s credits](https://zerply.com/gavin-whitlock/converse).

**Writing events.** Use one `Startup` section. Write `when NAME CONDITION operands` for each additional event, followed by its actions in order. Enable it with `ActivateEvent NAME`. The compiler supplies the player's initial deployment and vehicle handoff. One action occupies one line. Indentation is optional. A `#` starts a comment outside quotes. Commands accept mixed case. IDs retain their case. A GPed project can mix old shorthand and retail spellings. In action position the earlier lowercase `identify` means `MakeScanned`. In condition position `Identify` tests whether an object has been identified.

**Declarations.** Write `objective O "text"` or `message ID "text"` with 1–240 printable Latin-1 characters. Objective IDs are 1–32. The PC native objective report has 60-byte rows including the terminator. GPed fits objective labels within that byte limit and a 530-logical-pixel line budget, using the advances of the original PC briefing face. Labels that exceed either limit end with three dots. Both script and original-event edits keep the full label in the `.gped` file. PAL objective labels and radio retain the full authored text. Named identifiers begin with a letter and allow up to 47 further letters, digits, underscores or hyphens. Named events, objectives and messages may be forward referenced. Declare actor groups before use, e.g. `group convoy transport1 transport2`. Members must be distinct actor or player IDs. In the sequel, declare an initially empty runtime team with `team support`, then use `AddObjectToTeam support actor` and `RemoveObjectFromTeam support actor`. Declared groups have fixed membership. The picker also lists original non-spatial groups and teams as `@groupN` and `@teamN` for that kit. PC groups hold at most five members. The PAL format stores an explicit count. GPed allows up to 512 total events including the three startup records, 256 messages and 255 actions per event. Errors identify the source line for unresolved references and invalid operands.

In the tables, **E** is an object or actor group, **T** an event, **M** a message, **O** an objective, **F** a flag (0–63), and **B** a group selector (0 for any member, 1 for all). Distances and times are nonnegative. GPed bounds general numeric operands at 8,000,000 in magnitude.

| Condition | Operands | Earlier shorthand |
| --- | --- | --- |
| `Startup` | Opens the startup section | `start` |
| `TimeRelative` | Seconds, optional second native word (defaults to 0) | `after` |
| `Proximity`, `NotProximity` | E, E, X/Y/Z half-extents in game units | `within`, `outside` |
| `Collided` | E, E | `contact` |
| `Identify`, `Destroyed`, `Exists`, `NotExists` | E, B | `scanned`, `destroyed`, `alive`, `gone` |
| `CheckFlagSet`, `CheckFlagNotSet` | F | `flag-set`, `flag-clear` |
| `IsInDome`, `IsNotInDome` | E, zero-based dome index, B | `inside-dome`, `outside-dome` |
| `And`, `Or` | One to three event IDs. Omitted slots and `-` encode a null reference. At least one named event is required. | |
| `Count` | Watched event or `-`, initial nonnegative count | |
| `TimeActivated` | Flag, continuous duration in seconds | |
| `Seen`, `NotSeen` | Two deployed actors or groups | |
| Sequel `ShieldGreater`, `ShieldLessThan` | E, hull threshold, B | `hull-above`, `hull-below` |
| Sequel `Easy`, `Normal`, `Hard` | No operands | `easy`, `normal`, `hard` |

| Action | Operands | Earlier shorthand |
| --- | --- | --- |
| `ActivateEvent`, `DeactivateEvent` | T | `arm`, `cancel` |
| `Attack`, `Patrol`, `Move`, `OffRoad` | E acting, E target | `attack`, `escort`, `navigate`, `drive` |
| `Appear`, `Disappear`, `Stop` | E | `deploy`, `remove`, `hold` |
| `Communicate` | M | `radio` |
| `ObjectiveAvailable`, `Objective Done`, `Objective Fail` | O | `show`, `complete`, `fail` |
| `MissionAcomplished`, `OpenAll`, `CloseAll` | No operands | `win`, `open-all`, `close-all` |
| `SetFlag`, `UnSetFlag` | F | `set`, `clear` |
| `OpenGate`, `CloseGate` | Source and destination dome indices | `open-gate`, `close-gate` |
| `SetShield` | E, maximum hull | `limit-hull` |
| `SetMood` | Native mood 0–14 | `mood` |
| `IncrementCount`, `DecrementCount`, `SetCount` | T naming a Count event. SetCount takes a second operand, the new nonnegative count. | |
| `MoveAppear`, `DeactivateAll`, `MakeScanned` | E and target E, no operands, or one E respectively | `deploy-at`, `clear-events`, `identify` |
| Sequel `TeamDefend`, `EppAttack` | E acting, E target | `team-defend`, `team-attack` |
| Sequel `GroundTeamAssign` | E | `ground-team` |
| Sequel `AddObjectToTeam`, `RemoveObjectFromTeam` | E team, E affected | `join-team`, `leave-team` |
| Sequel `DollyFromToVel`, `MissionCamera` | E source, E target, speed or view mode (0–10) respectively | `camera-move`, `camera-view` |
| Sequel `SetAmbient`, `SetSun` | Red, green, blue (0–255), fade duration in seconds | `ambient-light`, `directional-light` |

The [command matrix](GPED-COMMANDS.md) includes retail spellings, aliases and original behavior. For combined maps use the [custom rules](#objectives-timers-and-sight) above. The reference picker reads declarations from the current buffer. The reserved references are `@var1`, `@var2`, `@first` and `@second`. Use the actor or group ID shown in the scene for ordinary references.

`ReArm` takes 17 signed inventory bytes on PC and 15 on PAL. Source values must be –128 through 127. GPed aligns the next record and only patches the actual slots in a stock command. PAL offset actions expose signed X, Y and Z in game units. Where the handler ignores a final word, custom source may omit it to write zero. The stock inspector retains that word. The yaw word in `MoveAppearOffsetRot` uses its low 16 bits for one full turn. Consult the matrix before designing around a rare command.

**Combining conditions.** For a patrol that finishes after a timer and an arrival, activate all three events from `Startup`. Define the first two with `when clearance TimeRelative 1` and `when arrival Proximity player survey 9000 12000 9000`. Define the third with `when finish And clearance arrival`, then put `Objective Done 1` and `MissionAcomplished` under it. `Or` accepts any listed event. An armed `Count` counts down when its watched event fires, or through `DecrementCount`. A zero transition fires its actions. A null watched event lets a script drive the counter entirely through actions. [Compiler and validation](../editor/mission.py).

**Version 1 project compatibility.** Existing valid aliases and native names use the same encoder. An old PC script containing `hull-above` or `hull-below` now gets a target error during validation. These had been accepted by GPed before the PC opcode table was checked. Those tests exist in the sequel. To keep a PC map, change the condition to one available in the PC picker, such as `Destroyed` if that matches the mission's objective.

### Editing an original program in a version 1 fixture

For a version 1 project set to **Original mission events**, open **Mission script** and search by event ID, command, radio line or objective. Select the row, edit its typed values and choose **Set selected value** or press Enter. **Apply changes** commits the staged edit list. Object/event/message operands use stable IDs such as `player`, `obj7`, `event3` and `message0`. Objective numbers start at one. English message and objective strings are editable. The original opcode, script placement chain, class data and relocations are preserved. Rows with no operands, special native references or an unsupported signature retain their original data. A fresh custom script can be selected in **Mission settings**. Original-mode changes are retained in the project if you later return to that mode.

## File format and compilation

Combined maps use version 2 UTF-8 JSON, limited to 8 MiB when opening. The [technical guide](GPED-IMPLEMENTATION.md) describes every top-level field, the compiled files and player rules. Earlier projects use a separate version 1 reader. Their source fields and original mission behavior apply only to those fixtures.

Coarse cell keys are `dome/index` in row-major order from the north. Each value is `[block, quarterTurn, heightSteps]`. Detail keys inside a cell use `m/subblock` with the same triple or `f/subblock/pavement` with `[fine, quarterTurn, upperHeight, upperCode, upperTurn]`. Lamp RGB555 is packed as `(red << 10) | (green << 5) | blue` using components 0–31. Portal pairs contain entrance and exit records with XYZ, width code, dome byte and quarter-turn heading. Let the paired-gate UI generate game-specific dome-byte conventions. The [Meridian project](../examples/gped/meridian.gped) is a working schema example.

| Owner | Responsibility |
| --- | --- |
| [GPed](../GPed), [libraries.py](../editor/libraries.py) | CLI, project startup, library lookup and preferences |
| [project.py](../editor/project.py), [media.py](../editor/media.py) | Schema validation, atomic save/load, RDI/RDA library, PAL media and mission-scoped asset identity |
| [assets.py](../editor/assets.py) | Model readers, texture dependencies, typed slot allocation and bidirectional static mesh conversion |
| [terrain.py](../editor/terrain.py), [districts.py](../editor/districts.py), [orbital.py](../editor/orbital.py) | Transform hierarchies, cell-local variants, lamp packing, dome bounds, gate pairs and orbital compound writing |
| [mission.py](../editor/mission.py), [stock_events.py](../editor/stock_events.py) | Custom source, original typed operand/text edits, native MOB and MOT data |
| [window.py](../editor/window.py), [widgets.py](../editor/widgets.py) | Editor commands, inspector, modal tools, project history and child lifecycle |
| [canvas.py](../editor/canvas.py), [perspective.py](../editor/perspective.py) | Plan projection, district tiles, OpenGL geometry/material preview, selection and placement |
| [build.py](../editor/build.py), [playview.py](../editor/playview.py) | Private compilation, native launch parameters and X11 embedding |

**Check** resolves references, validates required objectives and links the geometry and mission in memory. **Play map** uses a temporary snapshot of the applied edits. It builds the world, collision, vehicle data and mission in a private directory, then launches the combined player. For a reusable local inspection build, run these commands from `gp2`.

```sh
./GPed --check examples/gped/relay-shift.gped
./GPed --build .local/relay-test examples/gped/relay-shift.gped
```

Choose a new or empty build destination. Compilation happens in a sibling temporary directory, followed by a same-filesystem rename. A failed compiler leaves the selected destination available for retry. Saving a project writes, flushes and replaces a temporary file beside the destination. A replaced project keeps its existing permissions. A new project gets the ordinary permissions allowed by your umask, normally 0644, so you can share it. Projects are always read and written as UTF-8, even under a C/POSIX locale. Player INIs, HOME, XDG configuration, caches and saves are isolated in the playtest directory. GPed passes the explicit private INI to the selected native player. Clean stops remove the play session. A failed runtime preserves its log at `.local/gped/error-play-*.log`. An abrupt host termination can leave a stale directory under `.local/gped/sessions/`. After the corresponding GPed and game process exit, that directory can be discarded. The shared sequel import cache is under `.local/native-mission/`.

## Diagnosis and evidence

| Symptom | Check or recovery |
| --- | --- |
| Media or native executable missing | Set the matching library location, verify the pressing and restart. Inspect the process's environment overrides. A referenced asset needs the source kit as well as the target kit. |
| 3D view reports a GL error | Check availability of GTK GLArea and an OpenGL 3.2 context. The plan editor can still be used. |
| Scenery will not link | Check the game/category/mission combination, use the terrain brush for compact pavement, and read the specific model/material diagnostic. Destination types and free slots are limited. |
| Script refuses an edit | Use the reported line, object ID, operand count and target game. Remove references or change the script before deleting a referenced point or actor. |
| Game starts in its own window | On X11 check python-xlib. On Wayland the status line names a missing Xvfb or python-xlib. Install it for integrated play, or keep testing in the separate window and use **Stop test**. Use **Stop and edit** to release a child before relaunching. |
| A runtime differs from the 3D preview | Check the map in the native player. Compare fog range, camera origin, scripted lighting, animation phase and the HUD. See the [three operation comparisons](GPED-QUALIFICATION.md#comparing-perspective-with-the-player). |
| A playtest fails or the map reaches a native table limit | Read the status or retained log, reduce distinct tile variants or incompatible resources, choose another kit, then rebuild. |

The regression tools check all 80 kits for byte-identical original script round trips. They also link materials in both directions and exercise original operand/text changes. Native flight checks cover two reciprocal relay missions, a newly constructed urban mission and an orbital edit as detailed in the dated record. The UI harness checks placement, history, disk round trip, perspective, native-window ownership, flight, stop and restart. A successful reference lookup is different evidence from a flown objective. Results and remaining gaps are recorded in the development log and [handoff](HANDOFF.md).

### Robustness audit, 2 December 2026

An independent review of the editor found and fixed these defects. verification/gped-robustness.py checks each fix on a private display.

| Defect before the audit | Behaviour now |
| --- | --- |
| **Editor display… → Apply** raised `UnboundLocalError`, or `TypeError` for Auto. The dialog stayed open whenever a size-requested widget such as the Paint preview was alive. A live font or DPI change failed the same way. A weak registry also lost most logical sizes, so earlier panels kept their old size. | Every live widget keeps its logical size request, and Apply rescales all open windows. The dialog closes. Errors are reported in a message instead of stopping the handler. |
| **Save** changed a shared project to owner-only (0600), the temporary file's mode. | Existing permissions are kept. New files follow the umask. Recovery copies and playtest snapshots stay 0600. |
| Projects, `libraries.json` and `editor.json` used the locale encoding. Under `LANG=C`, a map titled `Café` failed with `UnicodeDecodeError`. The sequel's compiled `mission.txt` title was written the same way. | All of these files are UTF-8. |
| An empty `XDG_CONFIG_HOME` or `XDG_STATE_HOME` put settings and recovery files under the current directory. | Unset, empty or relative values use the XDG defaults. |
| In 3D view, releasing W/A/S/D/Q/E while holding Ctrl was ignored, so the camera kept flying until focus changed. | A release always stops the movement. |
| Smooth (touchpad) and horizontal scroll moved the 3D camera backward. Horizontal scroll zoomed the plan. | Smooth scroll follows its direction. Horizontal scroll does nothing in either view. |
| A key without a keysym name (keyval 0) raised an error in both key handlers when Ctrl was held. | Such keys are ignored. |
| A playtest failing between the play view starting and the worker launching left the session directory, log and X connection open. A worker exiting between poll and stop raised `ProcessLookupError`. | Failed launches release the play view, log and session. Stop tolerates a process that has already gone. |
| A missing first-game settings template produced a bare `KeyError: 'Display'` from the playtest worker. | The error names the template and the Game libraries setting to check. |

Review that found no defect: project validation rejected 16 malformed project variants with `ValueError`. These included wrong collection types, bad cell and detail records, bad gate tuples and non-list group members. The command matrix output was byte-identical before and after the changes. Linting reported no undefined names. Known limitation, not changed: co-located plan labels overlap (for example the Relay patrol player start and relay tower).

### Review of the sector, actor and Wayland changes, 2 December 2026

A second review covered the orbital sector, cross-game actor, perspective and Wayland play changes recorded in the [qualification guide](GPED-QUALIFICATION.md). It fixed these defects. Dated record.

| Defect before the review | Behaviour now |
| --- | --- |
| **Browse actors** listed every actor twice when a kit change clamped the kit number, for example from Other game kit 33 back to the target kit. | The list is rebuilt once per change. |
| On Wayland, F5 replaced the editor with a black play page during the whole build. Build progress and its errors were hidden until the game appeared. | The editor stays visible with its status line until the game window exists, as on X11. The play page then names the map. |
| On Wayland, keys were forwarded by their character. A key whose character did not exist on a US keyboard, such as any key on a Cyrillic layout, did not reach the game. On other layouts the game received the character's US position. | Keys are forwarded by physical position. WASD keeps its place on every layout, and each release matches its press. |
| On Wayland without Xvfb or python-xlib, Play stopped with an error and no playtest was possible. | The game opens in its own window and the status line names the missing component. |
| The status line showed a playtest's progress only if it was in the last 6,000 bytes of the play log at a poll. The first-game player logs its whole configuration at startup. If that came first, the instruction to choose the mission with L for Level Select never appeared. This predates the sector and actor work. | Every new log line is checked, so each progress message appears once, including a line written across two polls. |
| A damaged material clock, an orbital detail chain error, an unavailable donor actor library or an unavailable sector sky kit permanently disabled 3D view for the session. | The affected item is drawn without animation or detail, or skipped. The rest of the scene still draws. |

## Wreck and sight triggers in the retail vocabulary

The following observations describe the original games as tested on 2 December 2026. Combined maps use the separate [sight and timer rules](#objectives-timers-and-sight).

A private PAL Story 1 flight armed `Wrecked obj5 0`, `Seen player obj5` and `NotSeen player obj5`. The same deployed aircraft passed a near-position check, teleported past the far threshold, entered its crash state and was removed. All three watched objectives stayed available through mission success. The PC OEM flight also left `Wrecked` armed after its subject's `Destroyed` and `NotExists` events fired. Earlier PC sight tests did produce positive `Seen` and `NotSeen` firings.

The original PAL game was also run under Beetle PSX from a private Story 14 checkpoint. Across three 320-field trials, the proximity control fired in every trial. Exploding the same deployed aircraft fired its original `Destroyed` watcher. The two `Wrecked` watchers (raw auxiliary 0 and 1) and all four self/target sight watchers stayed armed. The PC activated `Wrecked` watchers also stayed armed during its tested crash and destruction. These tests establish a practical limitation for a designer using these releases. Original PAL flight evidence · Retail dispatcher audit · PC destruction and crash evidence.

For an objective about destruction, use `Destroyed` on PC. In the sequel, `NotIsInGame` detected the tested aircraft's transition out of play, and `NotExists` detected its absence. For a range-based sequel encounter, use `Proximity` and `NotProximity`. Geometry and occlusion can make a sight test differ from a range test. The original spellings and stored operands remain available for opening and editing stock-format projects. PAL flight and inputs.

**Additional actor classes, 2 December.** On PC a class-4 road pair separated removal and destruction from a still-armed wreck watcher (objective mask 0x23). The original PAL Story 14 placed turret entered crash flags 6 and its explosion fired Destroyed. In three 320-field trials the self/target sight watchers and both wreck watchers stayed armed. The retail activation/poll tables and identified destruction senders explain these results for the tested paths. A new sender or game state would need an independent flight control. [New evidence and command table](GPED-COMMANDS.md#class-and-state-in-flight).

## Qualification and remaining designer tasks

The table below records version 1 testing from 2 December 2026. For combined maps use the [current implementation and acceptance record](GPED-IMPLEMENTATION.md#verification).

The command inventory covers 66 PC and 105 PAL entries. All 23,971 instructions found in the 80 campaign kits decoded. The test edited one field of 54 distinct PC and 68 distinct PAL opcodes present with editable operands. The matrix names a fixture when an event was observed in a native player. Command-by-command ledgers also distinguish an observed display or state change from reaching a dispatcher, an inactive retail entry, or an unresolved effect. [Command matrix and evidence](GPED-COMMANDS.md).

| Designer task | Current qualification |
| --- | --- |
| Add, move or resize an orbital sector and choose its sky | Both edited layouts reached their objectives with a moved compound and three new towers in the added sector. [Sector authoring](GPED-QUALIFICATION.md#orbital-sectors). |
| Transfer a working enemy | Compatible class-1 fighters moved, animated, attacked and were destroyed in each game. The chooser explains class and rig refusals. [Actors](GPED-QUALIFICATION.md#actors-from-the-other-game). |
| Trigger a scene from wrecking or sight | Documented negative for the tested PC road/aircraft and PAL aircraft/turret wreck paths, and the PAL sight paths. PC sight is qualified. [Delivery results](#wreck-and-sight-triggers-in-the-retail-vocabulary). |
| Choreograph a dock or class-specific order | The Raptor fixture measures entry, two flashes, hold, saved view, release and the exact-position registry. Retail scanout, native rendering and other vehicle overlays have separate limits. The operand hints list measured live and dormant effects. [Command measurements](GPED-COMMANDS.md#class-and-state-in-flight). |
| Judge appearance before launch | Local lights, ATX clocks, orbital detail, city haze and sector skies are available with software GL. The three captures show differences in viewpoint, lighting and composition. [Preview comparisons](GPED-QUALIFICATION.md#comparing-perspective-with-the-player). |
| Return from an integrated Linux playtest | Both games passed on native GTK Wayland under nested Muffin and on private X11. One connected display prevented a physical handoff or an in-motion fractional transformation. [Display verification](GPED-QUALIFICATION.md#returning-from-a-wayland-playtest). |
| Publish a voiced campaign or master a disc | Campaign progression, donor speech and disc mastering require separate workflows. |

**Earlier assessment on 2 December, before these flights.** The table below records the limits at that time.

| Designer task | Earlier boundary |
| --- | --- |
| Trigger a scene from wrecking or line of sight | Positive `Wrecked` firing remains unverified in both games. PC sight needs two live actors. PAL `Seen` and `NotSeen` remained armed in the retail activation/poll probes. |
| Choreograph a retail-identical dock or class-specific attack | Native tests demonstrate docking pose, hull and inventory grants. Camera fade, hold and release phases and the registry callback remain unqualified. The effects of some special, road and attack actions depend on craft class and initial state. Retained auxiliary fields with unresolved meaning are identified in the ledgers. |
| Transfer an articulated enemy as a functioning unit | The chooser verifies static geometry and material dependencies in both directions. Actor classes, skeletons, skin controllers, weapon behavior and sound banks are target-kit dependencies. Use a target actor for movement and behavior. The editor has a static material preview. Asset measurements. |
| Author a bespoke voiced campaign and publish a disc | The demonstrations are reference-only native missions. Campaign progression, debrief presentation, donor speech, original-tool source projects, mastering a retail disc and importing new voice recordings have separate formats or workflows. |
| Qualify a mixed physical desktop or legacy GPU | Five simulated X11 configurations cover laptop through 4K, GTK 1×/2× and fractional editor scaling. A live font-DPI notification was exercised on a private display. (2 December audit: that run had no size-requested widget still alive. The robustness check now repeats the live change with the Paint inspector open.) A physical monitor handoff, a live fractional compositor transformation, native Wayland embedding and Windows desktop integration remain unmeasured. |

On PC Story 29 and PAL Story 11, the previous compiler failed on a terrain catalogue containing 256 entries. Both now build. In one matched PAL Story 21 run with software rendering, compile took 122 ms (previously 2,742 ms), Play to embed 1.47 s (3.96 s) and Restart to embed 1.86 s (6.06 s). Selection and 3D navigation did not get faster in that run. Full geometry export still applies after a placement or terrain edit. Exact inputs, build identities and timings are retained in the development record.

## Editor design references

Tiled's object property type stores an object reference and lets a designer jump to it. Its connection diagram makes a relationship visible where the designer is working. GPed uses persistent scene IDs, a target picker, plan arrows and line-numbered errors for broken script references. [Tiled object properties](https://doc.mapeditor.org/en/stable/manual/custom-properties/) · [Tiled object connections](https://doc.mapeditor.org/en/stable/manual/objects/#connecting-objects) · [Reference screenshot](https://doc.mapeditor.org/en/stable/_images/object-connection.png).

TrenchBroom's grid, camera and inspector informed GPed's switchable plan/perspective workspace. Visibility and locking let designers concentrate on one kind of object in a dense city. Its build and launch dialogs distinguish compilation from running the actual game. GPed combines those operations behind Play and keeps the last editable state available on return. [TrenchBroom manual](https://trenchbroom.github.io/manual/latest/) · [Grid screenshot](https://trenchbroom.github.io/manual/latest/images/MainWindow.png) · [Layer screenshot](https://trenchbroom.github.io/manual/latest/images/LayerEditor.png) · [Compile screenshot](https://trenchbroom.github.io/manual/latest/images/CompilationDialog.png) · [Engine launch screenshot](https://trenchbroom.github.io/manual/latest/images/LaunchGameEngineDialog.png).
