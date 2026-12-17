# GPed handbook

*Public edition, 14 December 2026: files that are not in this repository (verification evidence, private checks and records, artwork made from the game's models) are named in plain text instead of linked.*

GPed creates combined maps for the two native Linux games. A map can use a PC building, a sequel actor and several player vehicles in one continuous mission. Both games must be installed to edit or play. The original campaigns still launch individually. [Technical guide](GPED-IMPLEMENTATION.md) · [Mission commands](GPED-COMMANDS.md) · [Example city](../examples/gped/relay-shift.gped) · [Example sector](../examples/gped/outer-beacon.gped)

## Qt workspace

### Start GPed

Choose **Games → GPed** or run `gpolice-editor` in an installation that includes the editor. For source builds follow the steps below. Open **File → Custom maps… → Example · relay-shift** and choose **Open and play**. Press Ctrl+Esc to return to the editor. F5 plays the current draft in the 3D pane.

Both workspaces share projects. The original games keep their x86-64 and i686 targets. New editor and custom map development targets 64-bit Linux first. Windows and macOS releases depend on both games being ported there. The preview uses OpenGL. Vulkan experiments for the editor and both games are planned.

### Starting the development editor

Build or install both games with their [libraries](#installation-libraries-and-configuration), matching player and preview library. On a Debian-family system with split PySide6 packages, install `python3-pyside6.qtwidgets`, `python3-pyside6.qtopengl`, `python3-pyside6.qtopenglwidgets`, `python3-cairo`, `python3-numpy` and `python3-xlib` for the system Python. Use the Qt platform plugin for your desktop, an OpenGL 3.2 driver and, for integrated Wayland play, `xvfb`. From the checkout root run

```sh
gp2/GPed --check-install
gp2/GPed --ui qt gp2/examples/gped/relay-shift.gped
```

Use `gp2/GPed --ui qt --libraries` to set missing paths in a source checkout, then reopen it. `--check-install` checks the games. Launching the editor also checks the toolkit. `--ui auto` prefers Qt and tries GTK 3 if the Qt imports are missing. Use `--ui gtk` for the earlier editor. The command line takes priority over `GPED_UI`, which accepts `qt`, `gtk` or `auto`. If Qt reports a platform plugin or GL context failure, repair the plugin or driver or select GTK explicitly.

### Arrange the workspace

The six tools stay at the left. A new profile opens Four with 3D and Plan above Side and Front, Plan active, snapping at 2,048 units, Grid and Labels on. Properties opens by default at a window width of at least 1,150 logical pixels. The [viewport guide](#vandora-style-workspace) describes the shared tools and axes. The following instructions cover the Qt menus where they differ from GTK.

| Task | Qt control |
| --- | --- |
| Navigate | Click a pane or press Ctrl+Tab to cycle. Use Single, Pair or Four on the left. Press Space or click □ to maximise and restore. Home fits the active pane. F frames the selection. |
| Move | Scroll to zoom and middle- or right-drag to pan in the orthographic panes. Shift-click adds or removes a marker. Drag in Front or Side to change altitude. Escape cancels that drag. Choose a depth range in the pane header. |
| Fly in 3D | Drag to look, use WASD and Q/E to move. Ctrl-drag translates a selection and Alt-drag adjusts its height. |
| Manage panels | In **Window**, open Scene, Layers, Properties, Mission script, Debugger or Problems. Drag a panel title to another edge, over another panel to tab them, or outside to float. F6 hides and restores those panels. [Asset browsers](#browse-scenery-and-actors) have their own Dock button. |
| Save a layout | Arrange Scene and Properties for object placement. Choose **Window → Save workspace…**, enter `Placement` and press OK. Open **Restore workspace…** to recall it. **Reset workspace** returns to Four with centred dividers. |
| Appearance and keys | Choose **Settings → Editor display…** for Graphite (default) or System, and Auto or 100, 125, 150, 175 or 200 percent. **Keyboard shortcuts…** changes menu keys. Duplicate assignments go to Problems. Ctrl+Shift+P searches available commands. |

Qt saves the last layout, window geometry, named layouts, shortcuts and appearance in `$XDG_CONFIG_HOME/gped/qt-workspace.ini`, usually `~/.config/gped/qt-workspace.ini`. On first use it reads compatible layout choices from GTK’s `workspace.json`. Use **Reset workspace** to recover a missing panel. Reopen maps after restarting. Only local interface preferences persist in that file.

### Browse scenery and actors

**Open two independent windows.** In Qt use **Window → Assets → Scenery browser** and **Window → Assets → Actor browser**. In GTK the two commands are directly under **Window**. You can also choose **Scenery → Browse scenery…** or **Actor → Browse actors…** in Properties. Each window opens separately by default. Leave both open and click the map to keep editing. Drag a title bar to move a window anywhere, including over the editor. Dragging never docks it.

**Dock deliberately.** Click **Dock** inside one browser to attach it on the right. Its list moves above its preview. Dock the other browser to use tabs. Click **Pop out** in either one to detach it. Each keeps its own filters, exact source and preview. The divider adjusts the space between the two views. The docking choice lasts for this editing session. Changing map tabs or starting play closes the browsers so the next selection uses the correct map. Reopen them with the same commands. Old layouts that contained an Assets panel cannot pull a floating browser back in.

**Find a source.** Start with **Both games**, **All missions**, **All** and **Catalogue** order. Search a name, ID or full path. Narrow the game and story or bonus mission together, or use one of these collections.

| Collection | What it shows |
| --- | --- |
| Current kit | Sources from the active map’s resource library. |
| Used in map | Placed scenery references, authored actor templates or donors, or material replacements. Stock scenery embedded in terrain is outside this list. |
| Favourites / Recent | Click the star to add or remove the exact source. Recent keeps the last 24 distinct choices per type, newest first by default. |
| Actor bodies / Skin parts / Terrain parts | Scenery referenced by actors or skins, or compact pavement and terrain detail. These uses can overlap. Use **Paint → Browse blocks…** to place pavement. |
| Matching rig | Local actor templates and donors with a matching joint and skin layout. Selecting a candidate runs the full transfer check. |

**Compare variants.** Click a heading to sort the full result, then click again to reverse it. You can also use the order selector and arrow. **Previous** and **Next** move by 300 groups or individual actor rows. Expand a scenery or replacement material row to see its sources. Selecting a heading shows the first matching source, preferring the current kit in catalogue order. The selector above the preview always identifies the source that **Use selection** will take. **Thumbnails** switches to a visual grid. Click it again to return to the list. The small images sample colours from the model. Use the interactive viewer to check the full texture. Actors keep separate template rows even when their bodies look alike. GTK’s original campaign projects also offer **Browse by kit…** for the earlier target and donor picker.

**Example.** In [Relay shift](../examples/gped/relay-shift.gped), search Scenery for `GpctCltower`. Expand the GP1 row to compare its 22 sources. Choose Story 6 and click the star. Try **Favourites**, clear the search and check the exact source above the viewer. Choose **Use selection**, click in Plan and select the new prop. Its reference should be `gp1/story/6/7936`. The original relay still uses Story 1. To find that source directly, switch back to **All** and search `gp1/story/1/7936`. In the Actor browser, **Used in map** finds the patrol template in this example.

**Installation and recovery.** Reopen the updated editor with [both game libraries configured](#starting-the-development-editor). No extra package or map conversion is needed. Qt and GTK share `$XDG_CONFIG_HOME/gped/asset-browser.json`, normally `~/.config/gped/asset-browser.json`. Favourites and recent choices are local. For an empty list clear the search and reset all three filters. Hover over an unavailable count to see which saved references are absent from the current catalogue. Check the map and library paths. A visible model can still fail a controller or material check. Read the message beside **Use selection**. Select the original prop and unlock Scenery before applying a replacement.

### Inspect a model in 3D

Open **Window → Assets → Scenery browser** in Qt or choose **Scenery → Browse scenery…** in Properties. GTK opens a separate library window. Pick a model to see its textures from any side. The combined **Actors** browser also shows the source body. **Terrain blocks** and **Materials** keep their plan and image previews.

| In the model view | Action |
| --- | --- |
| Hold the left button and drag | Turn the model horizontally and look above or below it. Click the model view to focus it, then use the arrow keys for 15° steps. |
| Scroll up or down, or press + or − | Zoom from ¼× to 8×. Each new selection starts at 1×, fitted to the view. |
| Hold the right button and drag | Move the picture to inspect a detail when zoomed in. |
| Double-click, press R or choose **Reset** | Restore the centred three-quarter view. The map camera and object heading stay put. |
| Choose **View in 3D…** | Open a resizable viewer with its own camera. In Qt the button sits below the preview. In both interfaces it is also available in Properties for chosen scenery or a selected prop. Close it to resume editing. |

**Try the relay tower.** Open [Relay shift](../examples/gped/relay-shift.gped), search for `gp1/story/1/7936` in Scenery and turn the tower to inspect its yellow band. Choose **Use selection** and click in Plan to add a copy. Select that prop and choose **View in 3D…** to inspect it again, or **Replace model…** to browse alternatives. Turning a preview never rotates the placement. Set **Heading °** in Properties and apply the change to turn the placed object. Undo the copy with Ctrl+Z if you were only trying it out.

**What the preview shows.** The source mesh uses brighter inspection lighting and the first frame of each animated material. Check the map’s 3D pane for material replacements and animation, and use F5 for articulated vehicles in motion. The viewer has no saved settings and needs the same OpenGL 3.2 setup as the [editor](#starting-the-development-editor). No map conversion or additional download is needed.

**If something is missing.** Click **Pop out** in a docked browser to resize it independently. If a row is missing, clear the filter and choose **Both games**. A model can be visible while **Use selection** is disabled. Read the compatibility reason below the button. A pavement record needs **Paint → Browse blocks…**. For missing media check **Settings → Game libraries…** and restart. If all models fail, check the OpenGL driver. [Implementation and browser assessment](GPED-IMPLEMENTATION.md#model-viewer).

### Edit, check and fly

1. Open **File → Custom maps… → Example · relay-shift → Open**. Save a copy with Ctrl+Shift+S. Ctrl+N opens a new city or orbital tab. Ctrl+O opens a file. Dropping local `.gped` files also opens tabs. Each tab keeps its own selection, cameras, script draft and undo history. A dot marks unsaved edits. Ctrl+S saves, Ctrl+W closes and **File → Recover…** lists interrupted, committed edits. Apply free-form script changes to include them in recovery.
2. In the city choose **Paint → Browse blocks…** in Properties. Pick a tile, choose **Use selection** and stamp it in Plan. Ctrl+Z and Ctrl+Shift+Z undo and redo. **Window → Assets** also [previews scenery and actors in 3D](#inspect-a-model-in-3d) and displays material images. Filter by text or source game and page through 300 headings or templates at a time. For material transfer select the existing texture first, then the replacement. An incompatible asset explains why **Use selection** is disabled. Paint and Lamp require city terrain.
3. Return to Relay shift. Search for `approach` in **Scene**, select it and choose **Find script uses** in Properties. Click a row in **Problems** to inspect its line. **Mission → Mission script** opens the source panel for custom logic or a searchable record editor for original logic. Use **Insert** for a command, **Insert ID** for a reference, **Apply script** to validate it or **Revert** to discard the draft. F7 checks the project and linked resources. Try an invalid command on a new line, press F7, click the error, remove that line and check again. For original events filter by record or operand, choose a record, edit its operands or text and accept. Unknown signatures stay read-only.
4. Press F5. The native player runs the current draft **inside the 3D pane** by default. The other visible panes stay in place and editing pauses. If 3D was hidden, it opens temporarily. Click inside to play. **Mission → Mission debugger** shows available state and events. Activate an event row to stop and inspect its source. **Restart test** rebuilds the snapshot. Ctrl+Esc or **Mission → Stop and edit** returns to the same map, selection and layout. F5 also stops with editor focus. Use **Open and play** for the same route directly from the library.
5. If Play fails, read **Problems**, run F7 and check both games with `--check-install`. For embedded play check python-xlib and the display. On Wayland check Xvfb as well. Qt reports a missing bridge. Select **Settings → Graphics… → Display → Windowed** or **Fullscreen** explicitly if desired. Switch back to **Embedded** for in-pane tests. The live game, unlike the editing camera, runs the full simulation and instruments.

[Qt source and reproducible checks](GPED-IMPLEMENTATION.md#qt-workspace) · [Dated results and limits](DEVELOPMENT.md#gped-qt-20261214)

## Play a map

1. Start **GPed** (`gpolice-editor` or `./GPed` from `gp2`). Choose **File → Custom maps…**. The library now lives inside the editor. Remove any old Custom Maps pin from your desktop.
2. Choose **Example · relay-shift**. Read the briefing, loadout and objectives. Choose **Open and play**. Use **Open** instead to inspect the map, then **Play map** (F5) to test your changes. The first run may take time to prepare local media.
3. Use forward thrust (W on the default keyboard) to reach the relay. The Havoc hands over to a Rhino. Continue forward to the depot. The second waypoint follows the new vehicle. The results screen shows the debrief. Use the displayed exit control to return to GPed. Use **Stop and edit** or **Stop test** to end a run early. Stop before switching maps.
4. Choose **Example · outer-beacon** for an orbital flight. Keep the Corsair on its starting heading and move forward to reach the beacon.
5. Use **File → Open…** (Ctrl+O) for a file anywhere, then F5. For a permanent library, put the source file directly in `$XDG_DATA_HOME/gpolice-recommissioned/Custom Maps`, normally `~/.local/share/gpolice-recommissioned/Custom Maps`. **Refresh** rereads the list and briefing.

## Graphics

Choose **Settings → Graphics…**. Try **Medium** on the **Relay shift** example, turn **Use flight range in 3D view** on under **World**, then choose **Apply**. Inspect a street in the 3D pane and press F5. To compare, return to the editor, change **Haze** to **Atmospheric**, set strength to 150% and apply. Start Play again. A running flight keeps its original settings.

**Original**, **Low**, **Medium**, **High** and **Extreme** adjust groups of effects while keeping your display, field of view and intensity sliders. **Custom** indicates a combination outside those presets. **Defaults** restores the full draft. **Cancel** discards it. **Apply** saves your choices for later sessions without changing the project, either campaign’s INI or its saves.

| Tab | Controls and starting values |
| --- | --- |
| Picture | SMAA, trilinear filtering, normal texture gamma, Remastered flight blur at 100%, selective bloom at 35%, lens flare on, Medium GP1 effects and Extreme animated textures. Choose Off, SMAA or supported 2×/4× MSAA. Original blur uses the sequel feedback effect and turns blur off in GP1. |
| World | Long editor view, Further depth at 1% for GP1 and combined maps, original GP1 depth Very far, unlocked range off (8,388,608 units), Original haze, 213% atmospheric strength, full model detail and Sharp GP1 ground. High distance and traffic can slow a large city. |
| Vehicles | 80° horizontal field of view at 4∶3, automatic framing and gameplay view, completed cockpit, Extreme shadows at 70% opacity and 100% range, high traffic and extended civilian range. Original shadows are specific to GP1 and disabled in sequel play. |
| Interface | Auto combined instruments, HUD visible, HD instruments and lettering, scaled lines, 75% phosphor, scaled GP1 labels, vector text at 150%, frame counter, remastered menus, CRT and movie height scaling on. Screen adjustments start at zero. Menu and movie controls only affect screens that actually appear. |
| Display | Embedded play, fixed 1024 × 768, monitor 0, VSync off, uncapped frame rate, 60 fps when fixed, queue 1, nearest GP1 scaling, automatic OpenGL version. Choose Windowed or Fullscreen to use desktop size or set a resolution and monitor. All play modes start in GPed. |

**Effects · GP1** controls the first game’s flight effects. Original and Low presets choose the matching effects level. Medium and above choose Medium, which adds glow and local lighting. Below OpenGL 3.0 Medium falls back to Low. This row is disabled for older GP1 installations. Combined and GP2 maps use the sequel’s effects.

The 3D pane previews framing, field of view, material filtering, anti-aliasing, palette gamma, bloom, atmospheric effects, combined lens flare and texture animation, and orbital detail. Flight range controls the city fade. Leave it off for distant edits. **Play** shows moving traffic, vehicle shadows, blur, cockpit, HUD and final screen presentation. Plan, Side and Front stay clear for editing. GP1 uses its own renderer for original missions. The combined player uses the sequel renderer with a new flare based on visible bright materials, the GP1 distance scale and animation tiers. A game name on a control indicates its scope. GP1’s original Near through Very far options take effect in flight. The pane uses Very far for that group.

Settings live under `$XDG_CONFIG_HOME/gped` (usually `~/.config/gped`). `graphics.json` stores the profile and `custom-hud.txt` stores instrument layout. The old `CustomMaps.ini` is left in place and ignored. To recover from an invalid profile, open **Graphics… → Defaults → Apply**. If a choice is grey, check its parent option, driver support and the OpenGL ceiling. For missing preview effects rebuild the matching native player and preview library, then reopen GPed. [Build and tests](GPED-IMPLEMENTATION.md#shared-graphics)

## First flight

1. Open **GPed** or run `./GPed` in `gp2`. The editor starts in a blank 6 × 6 city. Choose **File → New** or Ctrl+N for another size. **City** accepts 3–32 blocks on each axis. **Orbital** accepts a sector radius of 16,384–8,388,607 world units, initially 524,288. The first scene has a single player start. There is no tutorial route to delete.
2. Choose **Mission → Mission settings…**. Give the map a title, briefing and success debrief. Both texts allow up to 4,096 Latin-1 characters. A short first sentence works best on the results panel. Select a starting vehicle. Changing between air and ground families resets the start altitude to 16,384 or 2,048 respectively. Check clearance after changing terrain or ceiling. The city sky colour applies to the active dome.
3. For a free flight, press **Check**, then **Mission → Play / stop test** or F5. An empty `Startup` gives free play. For a short mission, choose **Waypoint**, set the altitude to 16,384 and place a point ahead of the Havoc. In a default city, set its inspector position to X 4,063,232, Y 16,384, Z 4,103,232 and press **Apply properties**.
4. Open **Mission → Mission script…** and replace the text with the example below. Use the point's actual ID from the scene list if it differs from `point1`. Choose **Apply script**, **Save as**, **Check**, then F5. Hold W. Passing through the goal completes the mission.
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

Choose **Auto**, **GP1** or **GP2** in **Settings → Graphics… → Interface** or **Mission settings…**. GP1 style uses the PC shield ring, compact radar, green altitude and throttle readings and paired equipment readouts. GP2 selects the sequel instruments for the shared craft. Specialist craft always keep their own instruments. Auto and GP1 therefore look alike for the current five vehicles. The preference belongs to the player and travels across sessions. A shared file cannot override it. All vehicles use the sequel simulation and its controls.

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

## Saving and finding your maps

Use **File → Save** (Ctrl+S). A new combined map starts in **Custom Maps**, normally `~/.local/share/gpolice-recommissioned/Custom Maps`. Enter a name such as `Night patrol.gped`. In **File → Custom maps…**, choose **Refresh** and select **Night patrol**. The list uses the file name. The briefing shows the title from **Mission → Mission settings…**. To edit it again, press Ctrl+O in GPed.

**Save as…** (Ctrl+Shift+S) makes a separate copy. A bundled example always asks for a destination. For a file outside the library, the chooser remembers its containing folder while it is open. The library lists `*.gped` files directly inside **Custom Maps**. For a file in a subfolder or elsewhere, choose **File → Open…**. If a map fails to load, read the message below its name and run **Mission → Check** in GPed.

Combined maps use format 2. **File → New** never changes a campaign slot. Older campaign projects and their copies stay in format 1. They open in GPed and retain their original game and mission. Saving one in **Custom Maps** does not convert it. Use a fresh combined project to list the map in **File → Custom maps…**.

## Opening an original game map

Choose **File → Open…** (Ctrl+O). From a combined project, select **Campaign Maps** in the file chooser sidebar. From a version 1 project the chooser starts there. Choose **gp1** for the first game's 35 numbered campaign missions or **gp2** for the sequel's 30 story and 15 bonus missions. The game folders also expose these same files at `gp1/maps` and `gp2/maps` inside the installation. For example, open `gp1/maps/Mission 1.gped` or `gp2/maps/Story 01 - Back on Patrol.gped`. Each stable filename identifies a campaign slot, even if you change the mission title. The sequel's bonus missions use their retail Database names.

**Save** or **Ctrl+S** on an installed mission publishes it to that slot. Launch the normal game and select the mission through the campaign. If the game is open, relaunch it to pick up the edit. For a campaign mission **File → Save as…** suggests **Campaign Maps/Custom** and switches the editor to that file. Further saves there update only the custom project. **File → Restore retail mission…** reloads the selected original from the configured media after confirmation. Other edited missions and custom files keep their changes. New projects and bundled examples also suggest **Custom**. **Play map** still runs the editor's current work in a private session.

The installed library lives in `$XDG_DATA_HOME/gpolice-recommissioned/Campaign Maps`, normally under `~/.local/share`. Setup links each game's `maps` directory to its persistent library. Mission projects contain editable instructions and refer to the installed game resources. Save compiles those instructions into the archive records or mission package the game loads. The OEM files and the PAL disc supply retail restoration. A failed build leaves the previous installed mission available. If another GPed window saved the same slot, reopen it to use its current contents or use Save As to keep your own edits.

PC training, secret and recorded-demo routes and the sequel's scripted Database movie routes still require their own bindings and playback checks. [Campaign storage and checks](GPED-IMPLEMENTATION.md#four-view-workspace-and-campaign-compatibility).

## Earlier examples for individual games

These version 1 projects remain available for development and historical checks. Open them directly in GPed. New always creates a combined project. The two combined examples above are the ones offered by **File → Custom maps…**.

The four introductory sample missions have one objective you can fly to using forward thrust (W). The PC relay uses a sequel model. The sequel relay uses a first-game model. Meridian is a newly designed city and Orbital Survey uses a Corsair mission kit. [First-game patrol](../examples/gped/relay-gp1.gped) · [Sequel patrol](../examples/gped/relay-gp2.gped) · [Two-dome Meridian](../examples/gped/meridian.gped) · [Orbital survey](../examples/gped/orbital.gped).

### Three earlier operations to fly

Open the project, choose **Check**, then **Play map**. Save a separate copy to revise it. Each file contains the source and portable resource references. Recipients need access to the two game libraries for the mixed scenery.

| Operation | Fly it | What to watch |
| --- | --- | --- |
| [Urban clearance](../examples/gped/urban-clearance.gped), first game, Story 1 | Advance through New Mission, briefing and weapon review. Hold W along the starting heading to reach the approach within 20 seconds. Stay in flight for the tug transmission. For failure, wait at the start. | The approach arms a second objective, cancels the deadline and orders the AI tug to its exit. The PC frontend uses the kit’s debrief presentation after the authored outcome. Flight record. |
| [Gate Watch](../examples/gped/gate-watch.gped), sequel, two urban domes | Watch the inspection camera, then hold W straight through the gate. Wait in the starting dome to miss the 12-second clearance window. | A moving launch, the camera's arrival, two objectives and a real transition into the receiver yard. The failed draft was repaired by repainting the blocked corridor, saving and reopening. Flight and repair. |
| [Parallax exchange](../examples/gped/orbital-formation.gped), sequel, Story 25 | Hold W for the near transmitter. Wait 11 seconds before advancing to take the reserve route. Stay still for 30 seconds to miss both. | A Corsair, scripted courier camera, moved compound and three linked PC relay towers. The reserve route can complete the required objective after the optional objective fails. Three routes. |

## Vandora-style workspace

A fresh profile opens in **Four**, with Plan active. The workspace shows 3D above Side on the left and Plan above Front on the right. **Pair** shows 3D and Plan when either is active, or Side and Front when an elevation is active. The View menu and lower view selector also open an individual view. The signal-blue outline marks the active pane. **□** maximises that pane and restores the previous split. Drag a divider to adjust it. Each view keeps its camera while the layout changes. **Home** fits the active elevation or Plan to the district or orbital scene. In 3D it frames the selection. **Frame** centres the selected placement across all four panes.

The graphite-grey menu bar carries map, mission, view and window commands. The left rail contains GPed's six authoring tools. Early UnrealEd informs the grey panels and light elevation grids. The six blue tool symbols are a pointer for Select, a flat brush for Paint, a cube for Scenery, a patrol craft for Actor, a location pin for Waypoint and a bulb for Lamp. G-Police blue marks the active pane, selected tool, layout and Paint preview. Plan keeps its terrain shading and 3D retains G-Police materials and lighting. **Scene** exposes the district, searchable names and stable IDs, and saved placement groups. **Layers** controls visibility and locks. **Properties** follows the selection or current placement tool. It can be pinned beside a wide map and returns to a separate utility window on a compact screen. **F6** hides and restores panels. **Settings** contains interface scale and game libraries. Mission validation, the script editor, the debugger and native play remain available from **Mission**.

| View | Horizontal | Vertical | A marker drag preserves |
| --- | --- | --- | --- |
| Plan | X | Z | Y altitude |
| Front | X | Y altitude | Z depth |
| Side | Z | Y altitude | X depth |

In Plan, nearby labels move to free space around their markers. The primary selection gets priority. Zoom in or select an object in Scene to see a label omitted at low zoom.

In Front and Side, scroll at the pointer to zoom. Middle- or right-drag to pan. Click a marker to select it and drag to translate. Choose the axis in the lower strip for a horizontal-only or altitude-only move. Snapping aligns the primary object's moving coordinates. Every selected object receives the same displacement. Releasing commits one validated edit. Escape during a drag discards its preview. New placements and terrain stamps use Plan or 3D. Each elevation can show all depths or restrict objects to ±8,192, ±32,768 or ±131,072 native units around the selected object's hidden coordinate. With no selection the filter uses the player. For overlapping markers, search **Scene** by ID and use **Frame**. Layer locks also apply to a group containing a locked member.

Front and Side draw the model edges at every zoom, including when **Fit** shows the whole district. The **Terrain** layer covers the current district’s stock buildings, streets, pavement, ceiling and floor levels. Roads viewed edge-on appear as lines at road height. **Scenery** and **Actors** control the separately placed models, including imported shapes and orbital compounds. The grid, markers and labels stay legible over the wireframe. With **All depths** a building behind the selected object can overlap it. Choose **±8,192** beside the pane title to see the part of the street crossing a narrow band around the selection. A mesh crossing either end of the band appears up to the cut, even when its marker is outside. Orbital sectors keep their bounds. The textured 3D view includes materials, lighting and camera-relative sky scenery.

The textured and elevation views share the block placement list and cell centres in [perspective.py](../editor/perspective.py). Coarse, medium and fine stamps come from the edited GRD tables. [elevation.py](../editor/elevation.py) transforms the resource edges into native world coordinates, including block height, heading and compound part offsets. It clips edges along Z for Front and along X for Side. A point or lamp with no mesh keeps its marker. The elevation renderer uses Cairo and the game libraries configured in **Settings**.

Each elevation remembers recent zoom positions and depth bands. Panning back over the same ground, returning to a recent zoom, or editing a briefing can reuse the city wireframe. Painting a cell or changing its level rebuilds the affected district view. The first visit to a new zoom takes longer, especially at high display scales. [Elevation performance check](../verification/gped-elevation-performance.py).

**Try Gate Watch.** Open the example, select **Receiver yard** in Scene and search for `beacon`. Select **Receiver lamp**, choose **Four**, then **Frame**. The mast and lamp share X and Z, so their Plan markers coincide. Both elevations show the lamp 13,000 units above the mast origin. In Front, choose **Move Y** and drag the lamp up. Inspect Y in Properties and Undo. Click Side to check its independent axis setting.

**GTK layout.** Layout, active pane, divider proportions, previous split when maximised, utility-window sizes and the Properties pin preference are saved on a normal close in `$XDG_CONFIG_HOME/gped/workspace.json`, normally `~/.config/gped/workspace.json`. A missing or unreadable file opens Four with Plan active. An existing Single, Pair or Four choice takes precedence. Missing or invalid divider fractions start at one half. Camera positions, selections and depth slices last for the session. View changes keep a saved map clean. [GTK workspace](../editor/workspace.py) · [Orthographic projection and input](../editor/elevation.py) · [Workspace regression check](../verification/gped-workspace.py).

## Editor scale and selection

**GTK display settings.** Choose **Settings → Editor display…**. **Auto** uses the GTK desktop font size and effective text DPI. Overrides of 100%, 125%, 150%, 175% and 200% use a logical 14 px base at 100%. GTK separately supplies the framebuffer scale. A 4K desktop using 2× scaling can use Auto. Choose an override to enlarge or shrink text, previews, buttons, map labels and handles together. **Apply** takes effect in the current session. Open panels, previews and the Paint inspector resize immediately, and Auto follows a later desktop font or DPI change. It writes `{"scale":"125%"}`, for example, to `$XDG_CONFIG_HOME/gped/editor.json`, normally `~/.config/gped/editor.json`. A missing, unreadable or unrecognised scale uses Auto. An unset, empty or relative `XDG_CONFIG_HOME` uses `~/.config`. (Before the 2 December robustness audit, Apply with the Paint inspector open stopped with an error and left the dialog open. Panels created earlier could keep their old size. [Audit](#robustness-audit-2-december-2026).) The game's INI and its render resolution are independent.

The main window and dialogs initially fit the active monitor’s logical work area. Scroll the side panels or a narrow tool strip for additional controls. The plan converts GTK coordinates to world X/Z before snapping. The perspective projects markers into logical coordinates and samples a depth-tested colour ID at the underlying framebuffer pixel when picking a visible surface. Transparent texels and foreground terrain affect that pick. Marker centres let you select points and actors with small meshes. Native X11 embedding works in physical child pixels. Ctrl+Esc returns focus to the viewport. Camera framing and visibility are session controls. A project saves the actual object poses. [Scale and work area](../editor/display_style.py) · [Plan](../editor/canvas.py) · [OpenGL picking](../editor/perspective.py) · [Embedding](../editor/playview.py).

Shift-click a marker to add or remove a member. In the plan, drag a rectangle from empty space to select its unlocked visible markers. Shift-drag adds the enclosed objects. Scene, Properties and all four viewports use the same selection. Use **Move XZ**, **Move X** or **Move Z** to constrain a horizontal drag. Alt-drag in perspective changes altitude. For an exact group transformation, enter signed XYZ offsets in the inspector and choose **Apply offsets**. Undo restores every member in one step.

Select two or more placements and use **Save placement group** to name the set. **Scene → Select placement group** recalls it after reopening. Use **Duplicate selection** for another instance on the same map. To reuse the set elsewhere, select an anchor on the receiving map, then **Map → Import placement group…**, open the donor project and choose its set. The first member is placed at the anchor, or at the player start if nothing is selected. All offsets and headings are retained relative to the new anchor. Scenery carries its donor resource ID. Import actors into the same game and kit, and city lamps into an urban kit. Import creates fresh scene IDs and its own group, and automatically deploys imported custom-mode actors. Design their event references in the receiving script. Out-of-bounds scenery or an incompatible member rejects the whole import. Player starts, gates and orbital compounds belong to the kit topology.

## Diagnosing an objective

For Qt use [Edit, check and fly](#edit-check-and-fly). The following steps describe GTK. Select a placement and choose **Find script uses**. In a custom script, use the category and identifier selectors, **Find uses**, and **Go to line** to inspect declarations and typed references, including events referenced before their declaration. **Apply and show in scene** frames a selected spatial reference. The original inspector accepts `uses:event1` to find the exact reference across original records and staged edits. Select a reference slot to replace it or frame its placed object. A source validation error selects the offending line.

Choose **Mission debugger…** during a test or after returning. Select an event and read its armed/fired status, objective states and available counters. **Edit selected event** returns to the matching custom source line or original event record. For Gate Watch, a timeout with the second objective failed and the crossing event unfired points to the condition or the flight path. Check the receiving dome, gate and intervening terrain, then replay. PAL supplies a short list of recent firings, flags, registered counts and two mission variable record numbers. PC reports stable live event slots, objective masks, both 32-bit flag banks and the remaining values of registered Count records. After a Count fires the PC unlinks the record. The debugger preserves its last valid mission sample through debrief. Measured PC debugger. Latches can clear on reactivation. Polling can miss short intermediate transitions. A sampled event firing alone does not measure every action’s visual effect. [Source navigation](../editor/script_tools.py) · [Debugger](../editor/play_debug.py).

After a validated edit, GPed atomically saves a recovery project under `$XDG_STATE_HOME/gped/recovery/window-*/unsaved.gped`, normally beneath `~/.local/state`. An unset, empty or relative `XDG_STATE_HOME` uses `~/.local/state`. Recovery copies and playtest snapshots are readable only by their owner (mode 0600). Open windows hold separate locks. After an interruption, start GPed and choose **Recover…**. Pick the title and time, then **Save as** to choose its destination. Normal saves and intentional closes clear the recovery copy. A clean return by Undo clears it too. Unapplied text inside a modal dialog has not entered the project history. A failed recovery write leaves the editing session available and reports the error. [Storage and locking](../editor/recovery.py).

## Installation, libraries and configuration

The launcher uses the system `/usr/bin/python3`. For Qt use the [Qt dependencies](#starting-the-development-editor). The GTK interface needs PyGObject, GTK 3, Pycairo and the GObject Cairo bridge, NumPy, libGL and a working OpenGL 3.2 context for perspective. Integrated play uses python-xlib. Wayland play also requires Xvfb. The compiler tries a Linux file clone when supported and otherwise copies the file. On Debian/Ubuntu the Python packages include `python3-gi`, `python3-gi-cairo`, `python3-cairo`, `python3-numpy`, `python3-xlib` and `gir1.2-gtk-3.0`. Use the existing native projects' installation guides for the players. Each UI and compiler module ships in this checkout. [Sequel player](../README.md).

Use **Settings → Game libraries…** in a source checkout or run `./GPed --libraries`. Set both game folders or files and reopen the application. Blank entries use the defaults. Locations are saved in `$XDG_CONFIG_HOME/gped/libraries.json`. The packaged launchers select the current installation. If an installed game is missing, rerun setup with both discs.

| Input | Environment override | Default |
| --- | --- | --- |
| PC port checkout | `GPED_GP1_ROOT` | Sibling `gp1` folder |
| PC media directory | `GPED_GP1_DATA` | `local/oem-v1.19.2-game-data` under the selected port or `local/oem-disc` after setup |
| PC game player and snapshot | under the port | `build/gpolice-native` and `local/original-v2.gpn` |
| Sequel disc | `WOJ_CUE` | English European CUE under the library configured in [pal_disc.py](../pal_disc.py) |
| Sequel player | `WOJ_NATIVE_BINARY` | `build/woj-native-mission` under this checkout |

An environment override takes precedence over the saved location, then the default. PC media needs RES.RDI, RES.RDA, RES.RDT, DISK1.RDT and DISK2.RDT and the installed game's accompanying data for play. A sequel CUE must resolve its BIN. Supported identities are in the verification record. Other pressings, languages and console releases of the first game have no compatibility qualification here.

### Applications menu

For a source build run `python3 tools/install-app-shortcut.py --app gped` from `gp2/`. Open **Games → GPed**. If you move the checkout, repeat the command. Without optional icon artwork the entry uses the desktop games icon. For an installation managed by setup, enable the editor with both games present and use `gpolice-editor`.

<a id="shared-folder"></a>

**17 December 2026 · The shared folder.** The sequel's player and GPed's preview library, `libgped-preview.so`, now compile code that both games share from the top-level `shared/` folder of the checkout: the SMAA shader, the OpenGL version tiers and the settings layout among them ([what is there](../../shared/README.md)). Nothing changes in GPed itself: the same controls, settings, libraries and defaults. A source checkout needs `shared/` beside `gp1/` and `gp2/` to build. For example, `./build.sh --native` in `gp2/` builds the player and the preview library together. Installed packages carry the folder and setup copies it with the games.

- **Troubleshooting.** If CMake stops with `include could not find requested file: .../gp2/../shared/shared.cmake`, or a compiler error names a missing `../../../shared/...` header, the checkout or copy is missing `shared/`. Copy the whole project, not only `gp2/`, or restore the folder with `git checkout -- shared`, then build again. An installed GPed is not affected: it uses the player and preview library already built, and `./GPed --check-install` checks them as before.
- **Limitation.** The preview library and the player still have to come from the same build, as before.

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
| Switch views | View menu, lower view selector, or Tab with the canvas focused. Click a pane title to activate it |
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

**Scenery → Browse scenery** opens both libraries in the [grouped browser](#browse-scenery-and-actors). Filter by **GP1** or **GP2**, search by name, number or source path, then use **Previous** and **Next** to page through results. Try `gp1/story/1/7936` for the relay. Inspect its preview, choose **Use selection** and click in either viewport. **Replace model** changes an existing prop. **Transfer material…** selects a destination slot, then a replacement texture from either library. Every use of the slot sees that replacement.

The portable reference is `game/category/mission/resource`, for example `gp1/story/1/7936`. Resource numbers alone are ambiguous. The compiler resolves the referenced model, texture descriptors, bitmap pixels and palettes locally. Transferred geometry uses the destination's native mesh layout, with new resource slots chosen from the appropriate namespace. The first game's resource-name catalogue reserves descriptor slots. GPed allocates concrete unbound names of the required type. The sequel allocates free numeric IDs. Large meshes split at polygon boundaries. Converted PC models have fitted box collision in the sequel. Transferred animated model materials retain their ATX sequence, frame dependencies and native timing. The perspective viewport advances the material on the target clock. The [3D model viewer](#inspect-a-model-in-3d) displays the first material frame. Converted meshes use one detail level. Some PC flat colours use a neutral fallback. Compact sequel pavement belongs to the terrain brush.

The chooser runs the target linker before placement and shows the source and destination references, dependency counts, animation frame count and period, plus actor or skin use where available. A link failure identifies the resource and relevant Game libraries setting. The animated tower was checked against a frozen reference at 20 PAL fields. The PC player advanced a transferred PAL sequence through all 22 frame entries. A private exterior-view fixture also displayed the full converted donor mesh and its animated band. Its render dispatch requires the animated-material bit on those faces. The stationary range camera did not view all donor faces. Transfer evidence.

**Actor → Browse actors** lists native templates and candidate aircraft from both games. Select a row to check the body and joints against a controller. An incompatible entry displays the reason and disables **Use selection**. A compatible donor supplies the articulated model. The local controller supplies movement, AI, effects and sound. A building or static model never acquires AI merely by being placed as scenery. [Actor compatibility and earlier tests](GPED-QUALIFICATION.md#actors-from-the-other-game).

Share the saved `.gped` file alone. It contains placement data, resource references and script source. Each recipient needs the supported PC and PAL installations. They can open it in GPed with Ctrl+O and play with F5. Keep compiled directories under `.local` because they contain privately resolved media.

## Mission scripting

In custom mode, **Mission script** opens the source editor. Choose a command to see its operand hints. **Insert ID** (GTK **Insert reference**) inserts a scene ID at the cursor. **Apply script** validates the whole program and commits it as one undoable edit. **Set navigation target** in the inspector writes the corresponding `Move` action.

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
| 3D view reports a GL error | Check the Qt OpenGL Widgets or GTK GLArea installation and an OpenGL 3.2 context. Plan, Front and Side remain available. |
| Scenery will not link | Check the game/category/mission combination, use the terrain brush for compact pavement, and read the specific model/material diagnostic. Destination types and free slots are limited. |
| Script refuses an edit | Use the reported line, object ID, operand count and target game. Remove references or change the script before deleting a referenced point or actor. |
| Game starts in its own window | Select **Settings → Graphics… → Display → Embedded**. On X11 check python-xlib. On Wayland the status line names a missing Xvfb or python-xlib. Install it for integrated play, or keep testing in the separate window and use **Stop test**. Use **Stop and edit** to release a child before relaunching. |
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
| Transfer an articulated enemy as a functioning unit | The chooser verifies static geometry and material dependencies in both directions. Actor classes, skeletons, skin controllers, weapon behavior and sound banks are target-kit dependencies. Use a target actor for movement and behavior. The model viewer keeps the first material frame while you orbit. Asset measurements. |
| Author a bespoke voiced campaign and publish a disc | The demonstrations are reference-only native missions. Campaign progression, debrief presentation, donor speech, original-tool source projects, mastering a retail disc and importing new voice recordings have separate formats or workflows. |
| Qualify a mixed physical desktop or legacy GPU | Five simulated X11 configurations cover laptop through 4K, GTK 1×/2× and fractional editor scaling. A live font-DPI notification was exercised on a private display. (2 December audit: that run had no size-requested widget still alive. The robustness check now repeats the live change with the Paint inspector open.) A physical monitor handoff, a live fractional compositor transformation, native Wayland embedding and Windows desktop integration remain unmeasured. |

On PC Story 29 and PAL Story 11, the previous compiler failed on a terrain catalogue containing 256 entries. Both now build. In one matched PAL Story 21 run with software rendering, compile took 122 ms (previously 2,742 ms), Play to embed 1.47 s (3.96 s) and Restart to embed 1.86 s (6.06 s). Selection and 3D navigation did not get faster in that run. Full geometry export still applies after a placement or terrain edit. Exact inputs, build identities and timings are retained in the development record.

## Editor design references

The supplied Vandora build devotes its centre to four viewports. Its menu and command strips sit above the map, tools occupy a narrow rail, and a border identifies the pane receiving input. The GPed implementation uses that arrangement for 3D, Plan and two native-coordinate elevations. The six labelled tools cover GPed placement and terrain authoring. Scene, Layers and Properties can be opened when a task needs them. The native mission script, validation and playtest actions remain within reach. Unreal brush construction, BSP rebuilds and package management have no counterpart in GPed's mission data.

The original fixed columns left 843 × 593 pixels for Plan in a 1,366 × 768 window and 501 × 525 at 1,024 × 700. In the revised Single layout those measurements were 1,224 × 629 and 882 × 584 respectively at 100%. Four trades some space and rendering time for a simultaneous top, front, side and textured view. Gate Watch illustrates the benefit: the lamp and mast share a plan position while the elevations reveal their 13,000-unit vertical separation.

The GTK palette uses `#4B4F53` for panel faces, `#414549` for headers and `#373B3F` for inset areas. Selection uses `#245887` with `#68B9FF` for the active pane outline and primary action. The Cairo tool symbols use a navy outline and let the button face show through around them. The stylesheet sets their normal fill to `#98CEFF`, the selected fill to `#D0EAFF` and the unavailable fill to `#93A2AF`. They follow the editor scale and GTK monitor scale. [Palette](../editor/style.css) · [Workspace controls](#vandora-style-workspace).

Tiled's object property type stores an object reference and lets a designer jump to it. Its connection diagram makes a relationship visible where the designer is working. GPed uses persistent scene IDs, a target picker, plan arrows and line-numbered errors for broken script references. [Tiled object properties](https://doc.mapeditor.org/en/stable/manual/custom-properties/) · [Tiled object connections](https://doc.mapeditor.org/en/stable/manual/objects/#connecting-objects) · [Reference screenshot](https://doc.mapeditor.org/en/stable/_images/object-connection.png).

TrenchBroom's grid, camera and inspector informed GPed's switchable plan/perspective workspace. Visibility and locking let designers concentrate on one kind of object in a dense city. Its build and launch dialogs distinguish compilation from running the actual game. GPed combines those operations behind Play and keeps the last editable state available on return. [TrenchBroom manual](https://trenchbroom.github.io/manual/latest/) · [Grid screenshot](https://trenchbroom.github.io/manual/latest/images/MainWindow.png) · [Layer screenshot](https://trenchbroom.github.io/manual/latest/images/LayerEditor.png) · [Compile screenshot](https://trenchbroom.github.io/manual/latest/images/CompilationDialog.png) · [Engine launch screenshot](https://trenchbroom.github.io/manual/latest/images/LaunchGameEngineDialog.png).
