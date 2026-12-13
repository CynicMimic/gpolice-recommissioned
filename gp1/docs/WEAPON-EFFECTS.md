# Remastered effects

**13 December 2026 · MIS-HYP, MIS-FIRE and MIS-STAR.** The hypervelocity, Firestreak and Starburst missiles join the Cannon, the Rockets and the IR missile at Low and Medium: a green bolt behind the hypervelocity missile, a violet trail and thrown glowing bits for the Firestreak, blue bolts and blue-grey bursts for the Starburst, each missile's engine flame in its own colour. Original is unchanged. Mission 1 does not carry these three, so they were armed with the [weapons editor](DEBUG-TOOLS.md) for every check. **State:** built for both architectures, checked with tests and scripted flights ([validation](#validation-missiles)) and **installed in both players at 09:08 on 14 December 2026** at the user's request ([record (reference)](HISTORICAL-REFERENCES.md#ref-5b0d5d71788b)); committed on 14 December 2026; nobody has played it yet. The players it replaced, those of 17:56 on 13 December, draw these three missiles' own shapes as the original does; below, "the installed version" and "the installed player" in this work's checks mean those 17:56 players, which were the installed ones when the checks ran. Everything this work added is marked with this date and these weapons' names below; the rest of the guide is as written for the 17:56 players.

**13 December 2026 · Effects: Original, Low and Medium.** The fire of the Cannon, the Rockets and the IR missile is drawn as animated 3D meshes in the original colours, with sparks, embers and a missile trail of the game's own making, and at Medium with a wide glare and light cast on the surroundings. Graphics Setup's row is now **Effects**, with **Original**, **Low** and **Medium**. **State:** built for both architectures, checked with tests and scripted flights ([validation](#validation)) and **installed in both players at 17:56 on 13 December 2026** at the user's request; committed on 14 December 2026; nobody has played it yet.

This guide explains what is replaced, how the game recognises and replaces it, what each level adds, how the meshes are made, what was measured from the original, and what was checked. The file keeps its first name; the setting grew from weapon fire to effects in general on the day it was made ([history](#history)).

## What the player sees

The first request (mimic, 13 December 2026) was to recreate the effects of weapon fire for all weapons used in Mission 1, with 3D animated assets as close as possible to the original style and colours, in higher fidelity, looking great with a minimal effect on the frame rate. The first version matched the original closely in size, colour and brightness. The user's verdict the same day: "they look good, but its a subtle enhancement", with a request to make the effects more impressive without losing the original look. Five measures were proposed and all five were asked for, together with the new setting: "options will be "original" "low" and "medium", high will come later. for now, low effects has everything the legacy renderer is capable of, medium has the rest."

The original draws each effect as one or a few textured polygons: a three-sided needle for a tracer, two crossed quads for an impact, and a square sprite that always faces the camera for every glow, flash and explosion frame. At today's resolutions those textures show their 32 to 64 texel size as blocks, and a sprite is cut along a straight line where it meets a wall.

With **Effects** at **Low** or **Medium**, each of those shapes is drawn as a mesh instead. The engine still decides when an effect appears, where, how large and for how long, so timing, sounds, damage and the simulation are exactly the original's. Only the picture changes.

| Level | What it draws | Where it works |
| --- | --- | --- |
| **Original** | The original effects, untouched. The module draws nothing and holds nothing back, and the pictures are those of the build before this work ([checked](#validation)). | Everywhere |
| **Low** | The meshes of the table below, with their [stronger shapes](#stronger); the [aftermath](#aftermath) of a hit (sparks, embers, a hot spot on the surface, an afterglow); and the [ribbon](#ribbon) that joins a missile's trail. Everything is shaded on the CPU and drawn as plain additive triangles. | Every renderer, down to the legacy renderer at an OpenGL 1.4 ceiling |
| **Medium** | Low, and two things done by the graphics card: the hot heart of each effect drives the bloom into a wide [glare](#glare), and each effect [casts light](#cast-light) on the walls, ground and craft around it. | The full renderer (OpenGL 3.0 or later). Greyed out on the legacy renderer, where a saved Medium runs as Low ([setting](#setting)) |

**High** is planned and does not exist yet.

| Weapon | Moment | Original shape | Replacement mesh | What it looks like at Low and Medium |
| --- | --- | --- | --- | --- |
| Cannon | Shot in flight | `GpTracer` (eight colour variants, used by the player and by other craft) | `tracer` | A round needle with a white-hot head, a soft halo and a shimmer that travels along it |
| Cannon | Firing | `MuzzleFlash` | `muzzle` | Five flame tongues, a forward jet, a hot core, thin streaks thrown forward and a soft glare around the muzzle; one of six shapes per shot, turned at random |
| Cannon | Hit | `GpSpike1`, `GpSpike2` | `spike` | A spike along the surface normal, a starburst on the surface and a pop of light, then nine sparks that fly off, arc and fall, and a spot that glows on the surface for most of a second |
| Cannon | Hit | `GpHazemaa` | `impact_haze` | A soft orange dome of light on the surface |
| Rockets | Launch | `GpHazeexp` | `launch_puff` | A boiling orange cloud with a bright ignition at its heart, shrinking away |
| Rockets | Hit | `GpFlashx` | `flash` | A white ball with a cyan edge, a wider soft burst, thin rays in every direction, a four-armed star flare, and fourteen fast sparks |
| Rockets, vehicles | Explosion | `GpKlm1` to `GpKlm4` (28 frames each), `GpExp2` | `fireball` | A blast flash and star flare in the first moments, then a ball of yellow billows with orange creases and secondary pops that cools unevenly to dark red; twelve embers arc out of it and a faint glow hangs where it was |
| IR missile | Engine | `GpGlowmaa` under the missile model | `missile_flame` | A red-gold glow with a white-hot nozzle and a long flickering plume |
| IR missile | Trail | `GpGlowmaa` standing alone | `trail_glow` and the ribbon | The glows the missile leaves along its path, cooling into lumpy embers, joined by a soft red ribbon from the missile back |
| IR missile | Explosion | `GpFbmbx` (25 frames), `GpExp01` | `firecloud` | A blast flash and star flare, then a ragged orange burst with long pointed tongues, embers and an afterglow |
| IR missile | Shockwave | `GpShockx` (10 frames) | `shock` | A grey ring with a bright leading edge and a fainter inner ring that widens and fades. Seen from its own plane it is a thin faint line, as the original's flat ring is ([since the missiles' work](#shock-edge)) |
| MIS-HYP | Engine | `GpGlowmfs` under the missile model `GpMisHypr` | `missile_flame`, in green | The missile flame in the green of this missile's own glow, with a white-hot nozzle and a flickering plume |
| MIS-HYP | Wake | `GpNewLaserGreen` standing alone: twelve lengths launched behind each missile | `bolt` | A string of round green glows with a white-yellow heart, on a thin bright filament that shimmers, inside a soft sheath that swells over each glow. Each length shrinks away as it flies |
| MIS-FIRE | Engine | `GpGlowmst` under `GpMisIr` | `missile_flame`, in blue | The missile flame in blue-white |
| MIS-FIRE | Trail | `GpGlowwp` standing alone, large | `mote` (its round layer) and the ribbon | White-violet glows dropped along the path, lumpier as they shrink, joined by a soft violet ribbon from the missile back |
| MIS-FIRE | The larger explosion | `GpGlowwp` (small), `GpGlowwyo` and `GpPart2` standing alone; `GpHazeexp` at several times its launch size | `mote` (round layer or star) with a tail; `launch_puff` without its ignition | Small white-violet and amber glows and four-pointed stars thrown outward and falling, each with a short tail while it moves, around a large boiling cloud. The flash, firecloud and shock ring of the same explosion are the IR missile's |
| MIS-STAR | Engines | `GpGlowmst` under each of the eight `GpMisIr` submunitions | `missile_flame`, in blue | Eight small blue flames spreading from the craft |
| MIS-STAR | Bolt | `GpNewLaserBlue` as a part of the submunition | `bolt`, in blue | The same bolt in blue, at one size, with the shimmer running back and forth along it |
| MIS-STAR | Burst | `GpHazebom` | `impact_haze`, in blue-grey | A soft blue-grey dome at each submunition's hit |
| All three | Launch, hit, explosion | `GpHazeexp`, `GpFlashx`, `GpHazemaa`, `GpKlm1` to `GpKlm4` | As for the Rockets | The launch puff, flash, impact dome and fireballs of the rows above |

Effects of the other weapons (the editor's rows after ROCKETS: BOMBLETS to SUPPLIES), smoke, engine glows of craft and scenery animations are not part of this version and draw as the original draws them. So do two things the original engine does itself around a launch, which are the same at every level: it tints the walls and ground near a rocket or missile launch (purple for rockets and for the Firestreak when its engine lights, red for the IR missile, green for a moment as a hypervelocity missile leaves, and a darker, bluer cast while a Starburst's bolts are lit), and it draws large translucent discs around a missile as it leaves the rail. *(Until the missiles were added on 13 December 2026 this paragraph read "weapons that Mission 1 does not use".)*

<a id="setting"></a>
## Setting

| | |
| --- | --- |
| Menu | **Options → Graphics Setup → Effects**, below Animated Textures. Left and Right choose **Original**, **Low** or **Medium**. Help line: “Low draws weapon fire as animated 3D shapes with sparks and trails. Medium adds glare and cast light.” |
| INI | `[Graphics] Effects = original`, `low` or `medium` |
| When it applies | At once when the Graphics Setup page is accepted, also during a mission. No restart and no mission reload. Sparks, embers and glows still in the air are dropped at that moment. |
| Presets | The Original preset sets `original`; the Low preset sets `low`; Medium, High and Extreme set `medium`, or `low` on the legacy renderer. Changing the row alone turns a named preset into Custom, as the other quality rows do. |
| Shipped templates | [GPoliceNative.ini](../config/GPoliceNative.ini) (the Medium preset) has `medium`; [GPoliceLegacy.ini](../config/GPoliceLegacy.ini) (the Original preset) has `original`. |
| The legacy renderer | **Medium is greyed out and skipped** there: Left and Right move between Original and Low only. This covers `Renderer = legacy`, any `OpenGLVersion` ceiling below 3.0, and the automatic fallback to the legacy renderer. A settings file that says `medium` is kept as written, shown in dim ink, and runs as **Low**; the game logs `[effects] Effects = medium needs the full renderer; the legacy renderer runs low` once. |
| Bloom off | Medium's glare is part of the bloom. With **Bloom** off, Medium is Low plus cast light. Nothing is greyed out for this: it is the player's own choice of two settings. |
| A settings file without the key | Written before this work. If it has the earlier key (next row), that is used. Otherwise, if it names `Preset = original` it reads as `original`, so a player on the Original preset keeps the original effects and the preset still shows as Original. Every other file reads as `medium`, or `low` on the legacy renderer. The file is not rewritten until the player next saves the page. |
| The earlier key | For a few hours on 13 December 2026 the setting was `WeaponEffects = original` or `remastered`, and the players installed at 14:08 wrote it. It is still read: `original` stays `original`, and `remastered` becomes `medium` (`low` on the legacy renderer). An `Effects` line in the same file wins. Nothing writes the old key any more, and the startup report lists it as `retired`. |

The setting is read in two places in [main.c](../src/main.c): once at startup beside the shadow settings, and in the live settings function that Graphics Setup calls on OK. Both go through `effects_level()`, which turns the value into the level the module runs at (0, 1 or 2), lowers 2 to 1 on the legacy renderer and logs why, and then call `gp_weapon_fx_configure(level)`. [graphics_settings.c](../src/graphics_settings.c) owns the row, its help line, the preset values and the rule that Medium is unavailable on the legacy renderer (`choice_available()`); [config_schema.inc](../src/config_schema.inc) owns the two keys and their allowed values; [config.c](../src/config.c) holds the rules for a file without the key and for the earlier key. [graphics_menu.c](../src/graphics_menu.c) lists the row under Advanced.

<a id="how-it-works"></a>
## How it works

The module is [weapon_fx.c](../src/render/weapon_fx.c), about 1,040 lines. Replacing a shape needs no effect state beyond a small timing table; the [aftermath](#aftermath) is the one part that lives on its own for a second or two. For every frame the flow is:

1. The engine starts to draw a shape. The lifted engine code already reports every shape draw to [native_shadow_live.c](../src/render/shadows/native_shadow_live.c) through `gp_native_shadow_live_draw_begin(record)` and `gp_native_shadow_live_draw_end()`, which the shadow and bloom systems use. Those two functions now also call `gp_weapon_fx_shape_begin(record)` and `gp_weapon_fx_shape_end()`. Shapes nest (a craft draws its guns, which draw their muzzle flash), so the module counts the depth.
2. `identify()` asks whether the shape is one of the catalogued effect shapes ([catalogue](#catalogue)).
3. `replace()` reads the shape's transform, works out which mesh and which moment of its animation to show ([timing](#timing)), places the mesh at the original's own position, orientation and scale ([placement](#placement)), shades it for the current viewer ([shading](#shading)) and submits it to the renderer as additive triangles.
4. Only if that succeeded, the module asks the renderer to hold back the packets the engine is about to submit for this shape (`gp_render_suppress_draws(1)`), and releases them when the same shape's draw ends. The original effect therefore disappears on exactly the frames, and only the frames, on which its replacement is in the picture.

5. For some kinds `replace()` also starts or feeds something beyond the mesh: a hit starts its [aftermath](#aftermath), a missile glow is noted for the [ribbon](#ribbon), and at Medium the effect names a [light](#cast-light).

`gp_weapon_fx_frame_begin()` and `gp_weapon_fx_world_complete()` bound the work to the world pass of a game frame: nothing is replaced in menus, in the HUD or after the world has been drawn. `gp_weapon_fx_world_complete()` is also where the aftermath and the ribbon are drawn, after everything the engine drew in the world.

Because the replacement is submitted at the moment the engine would have drawn the original, it sits in the same place in the draw order, in front of and behind the same things.

<a id="catalogue"></a>
### Catalogue

The game's resources are loaded from archives, and one shape exists in many archives (each mission's file has its own copy). A loaded shape carries the archive location it came from in a small header in front of its data. [catalog_weapon_fx.py](../scripts/catalog_weapon_fx.py) reads the original archives, finds every copy of the effect shapes by name and writes [weapon_fx_catalog.h (reference)](HISTORICAL-REFERENCES.md#ref-2656f52f7b4d): 1,299 entries (891 before the three missiles were added) of location, byte size, kind, variant, frame number and frame count, sorted by location. The header holds locations, sizes and names only, no original geometry or artwork. `gp_weapon_fx_match()` is a binary search over it; a shape must match in both location and size.

| Kind | Entries | Shapes |
| --- | --- | --- |
| `TRACER` | 408 | Eight colour variants |
| `SPIKE` | 102 | `GpSpike1` (pink-white), `GpSpike2` (gold) |
| `MUZZLE` | 52 | `MuzzleFlash` |
| `IMPACT_HAZE`, `EXHAUST_HAZE` | 51 each | `GpHazemaa`, `GpHazeexp` |
| `MISSILE_GLOW` | 153 | Variant 0 `GpGlowmaa` (IR missile), 1 `GpGlowmfs` (hypervelocity), 2 `GpGlowmst` (Firestreak and Starburst). *51 entries, variant 0 only, until the missiles' work* |
| `FIREBALL` | 165 | Variants 0 to 3 `GpKlm1` to `GpKlm4`, 4 `GpFbmbx`, 5 `GpExp2`, 6 `GpExp01` |
| `SHOCK` | 10 | `GpShockx` frames |
| `FLASH` | 1 | `GpFlashx` |
| `BOLT` | 102 | Variant 0 `GpNewLaserGreen`, 1 `GpNewLaserBlue` |
| `GLOW` | 102 | Variant 0 `GpGlowwp` (white-violet), 1 `GpGlowwyo` (amber) |
| `PARTICLE` | 51 | `GpPart2` |
| `BURST_HAZE` | 51 | `GpHazebom` |

The last four kinds and the two further glow variants were added for MIS-HYP, MIS-FIRE and MIS-STAR on 13 December 2026. Their shapes were found with trace level 4 ([diagnostics](#diagnostics)), which names every shape the engine draws that the catalogue does not hold; levels 2 and 3 only report catalogued shapes.

`python3 -B scripts/catalog_weapon_fx.py` rewrites the header from the prepared game data under `local/`; with `--check` it only compares.

The glow shape `GpGlowmaa` needs one more rule, because the game uses the same shape for three things. Drawn on its own (depth 1) it is a glow left behind by a missile and becomes `trail_glow`. Drawn as a part of the IR missile model (its parent model is resource 7214, `GpMisIr`) it is the missile's engine and becomes `missile_flame`. Drawn as a part of anything else it is a craft's engine glow, which is not weapon fire, and is left alone.

The shapes of the three later missiles follow the same kind of rule (`replace()`):

| Shape | Standing alone (depth 1) | As a part of another shape |
| --- | --- | --- |
| `GpGlowmfs`, `GpGlowmst` | A trail glow in that colour (not seen in the flights: these missiles drop other glows) | The engine of a missile whose model is resource 7214 (`GpMisIr`: IR missile, Firestreak, Starburst submunition) or 7211 (`GpMisHypr`); under anything else, left alone |
| `GpNewLaserGreen`, `GpNewLaserBlue` | A length of the hypervelocity missile's wake: animated by its shrinking scale | Carried by a Starburst submunition at one size: animated on the game clock |
| `GpGlowwp`, `GpGlowwyo` | A Firestreak's trail glow when it is white-violet and its first scale is 100 or more (`TRAIL_GLOW_SCALE`; the trail starts at 164, the thrown bits at 20 and 32); otherwise a thrown bit | Left alone |
| `GpPart2` | A thrown bit | Left alone |
| `GpHazebom` | The burst dome | The burst dome |
| `GpHazeexp` | The launch puff. When its first scale is above 300 (`EXPLOSION_HAZE_SCALE`; a launch starts at 124, the explosion's two at 1,100 and 764) it is the explosion's cloud and the puff's ignition layer is left out | The same |

`GpMisHypr` is also the Rockets' projectile. There it carries a pink glow, `GpGlowmhy`, which is not in the catalogue and still draws as the original's sprite at every level ([limits](#limits)).

<a id="timing"></a>
### Timing

The engine animates its effects in three ways, and the module follows each without keeping a clock of its own:

- **By scale.** Impacts, the launch puff, the flash, trail glows, the lengths of a hypervelocity wake and the thrown bits are one shape that the engine shrinks each frame. The module remembers the first scale it saw for that effect and uses `1 − scale / first scale` as the progress through the mesh's animation.
- **By frame.** Explosions and the shockwave are a sequence of shapes, one per frame of a flipbook. The progress is the frame number plus the part of the frame's duration that has passed, so the mesh moves smoothly between the original's steps. The duration starts at an estimate (32 ms for explosions, 110 ms for the shockwave) and is replaced by the measured time between the first two frames.
- **By the game clock.** The tracer shimmer and the missile plume loop on the game's millisecond clock, with a different phase per effect. So does the bolt a Starburst submunition carries, whose scale never changes: its animation runs forward and back between 0.25 and 0.85 of the mesh's, once every 600 ms.

The timing table has 160 entries keyed by the engine's model address and the kind. The engine reuses models, so an entry starts again when its animation runs backwards (a larger scale, an earlier frame) or after 400 ms without a draw. If the table is full the oldest entry is reused. A random seed per entry turns each explosion and flash differently; the muzzle flash picks its shape and roll from the shot's own tick.

<a id="placement"></a>
### Placement

A shape record points to a transform: a 3 × 3 rotation of 16-bit fractions, a position in world units and a scale where 256 is 1. Every mesh is authored in the units of the shape it replaces, with the same long axis, so the module uses that transform unchanged, multiplied by the per-effect random turn where one applies.

The camera is read from the engine's own values each time: the eye position, the world-to-camera matrix, the focal lengths and the screen centre. Two facts matter here and both were found by measurement:

- The engine's camera matrix carries the field of view: its X and Y columns are shorter than unit length (about 0.5625). It is therefore not a rotation and cannot be inverted by its transpose. The viewer's position in mesh coordinates, which the shading needs, is computed in world space from the eye position and the shape's transform instead.
- Depth is written to the renderer's 0 to 1 range from the view's near and far distances, exactly as the engine's own packets are, so the meshes are hidden by walls and craft like any other world geometry.

An effect entirely behind the camera, beyond the far distance or off the screen is skipped before any vertex is shaded. Triangles that cross the near plane are cut there, with their colours. The same placement gives the effect's size on screen, which chooses how finely its round parts are divided ([detail](#detail)).

<a id="shading"></a>
### Shading

The meshes have no textures. Each vertex carries a **heat** from 0 to 1 per animation frame, and each layer of a mesh names one of 22 **palettes** (16 before the missiles' work), 256 colours from black to the hottest colour, sampled from the original effect textures. The CPU turns heat into a colour per vertex and the GPU only interpolates and adds. A layer has one of four shading modes:

| Mode | Brightness of a vertex | Used for |
| --- | --- | --- |
| `flat` | Its heat alone | Cores, sparks, rays, tongues |
| `orb` | Heat times how directly the surface faces the viewer, measured from the layer's centre | Glows, hazes, flashes, the cores of explosions |
| `axis` | The same, measured from the layer's long axis | Tracer, jet and plume |
| `normal` | The same, with each vertex's own stored direction | The billows of an explosion, each its own small ball |

With the `radial` flag the facing value is reshaped to `1 − sqrt(1 − facing²)`, which is 1 at the centre of the visible disc and 0 at its edge and falls linearly with the on-screen distance from the centre. The glow palettes are the original textures' own brightness from edge to centre, so a radial orb of the sprite's size repeats the original sprite's falloff, pixel for pixel in the middle of the screen ([measured](#sizes)). The `fade` flag multiplies the colour instead of moving along the palette, for effects that dim without changing hue. Vertices that face away are black, and triangles whose three corners are black are not submitted.

Three further rules:

- **An orb turns its pole to the viewer.** An orb mesh has one vertex at its +Z pole and rings around it at chosen fractions of the radius, closer together near the pole. At draw time the layer is rotated so the pole points at the viewer. The brightest point of a glow is then always a vertex, with rings of equal brightness around it, and the picture is a smooth round gradient rather than a faceted one.
- **Inside a glow, both sides light.** When the camera is inside a layer's radius the far wall is lit as well, so flying through a glow washes the view with its colour as the original sprite did. A layer made of several closed pieces, or a long thin one, opts out with the `outside` flag (`inside=False` in the model, `GP_FX_LAYER_OUTSIDE` in the header): its radius spans the whole mesh, and a camera beside it would otherwise light every piece from both sides. The bolt's sheath is the one such layer (13 December 2026).
- **One mesh in several colours.** `replace()` can exchange one palette of a mesh for another of the same kind at draw time. The tracer and the spike already did this for their colour variants; the missile flame, the bolt, the mote and the burst dome now do it for each missile's colour.
- **Gamma Correction.** The original effect textures are brightened or darkened by the game's Gamma Correction setting through their palettes, each colour raised to `1 / (level × 0.1 + 0.01)`, where level 10 is Normal. The module reads the same level and applies the same curve to its palettes, so the replacements follow the setting as the originals do.

All layers are drawn additive, depth-tested, without writing depth, exactly like the original effect packets (blend `ONE, ONE`, [measured](#sizes)). Each layer has a bloom gain, taken from the gain the [selective bloom](SELECTIVE-BLOOM.md) catalogue gives the original texture: 1.0 for tracers, flashes, fire and sparks, 0.25 for the soft glows and hazes. Where bloom is off or unavailable the gain has no effect. At Medium a few layers are given a higher gain, which is what makes the [glare](#glare).

A layer can also carry the `billboard` flag: its +Z is turned to the viewer about its centre, as every orb is, so a flat shape authored in the XY plane always faces the screen. The star flares use it.

A sphere is not a sprite in one respect. Away from the centre of the screen a perspective camera draws a sphere slightly elongated towards the screen edge, by at most 1 / cos of its angle from the view axis; a camera-facing sprite stays square. The meshes are true 3D shapes, so glows near the edge of a wide view are a little wider than the original's. This is the same stretch every other object in the world has there.

<a id="detail"></a>
### Detail by size

A glow that covers a dozen pixels does not need the 410 vertices that keep it smooth when it fills a third of the screen, and the CPU shades every vertex ([cost](#cost)). Every round (`orb`) layer therefore exists in up to three versions of the same shape, and the game picks one per layer for each draw from that layer's radius on screen, in pixels of the resolution being rendered:

| Version | Used when the layer's radius on screen is | Rings × segments | A full orb, vertices / triangles |
| --- | --- | --- | --- |
| near | 96 pixels or more, or the effect reaches the camera's near plane | 15 × 24 | 410 / 816 |
| middle | 20 to 96 pixels | 9 × 16 | 178 / 352 |
| far | under 20 pixels | 6 × 12 | 98 / 192 |

The small orbs that are coarse to begin with (the tracer's head, the muzzle flash's core and the launch puff's heart, 110 to 146 vertices) have only a far version. The thresholds are `NEAR_PIXELS` and `MIDDLE_PIXELS` in [weapon_fx.c](../src/render/weapon_fx.c). The size is judged per layer, so a small round part of a long mesh is judged by its own size, and it follows the real resolution: at 3840 × 2160 the same glow has twice the radius in pixels and is drawn from a finer version than at 1920 × 1080.

Three things keep the versions looking the same:

- Every version has the same vertex at its pole, which is turned to the viewer, so the brightest point has the same colour and place.
- The rings of the middle version sit on the stops of the glow palettes (a ring's radius is one minus a stop's position). Between two rings the GPU blends two colours in a straight line, and between two stops the palette is a straight line too, so the middle version draws the same gradient with fewer rings wherever the heat is full.
- Only the round layers change. Needles, tongues, sparks, rays, rings and the billows of explosions are the same at every size. *Since 13 December 2026 the bolt's ten discs and its sheath, which are rounds seen along the bolt, have versions too ([below](#bolt-detail)).*

The billows have one version on purpose. A coarser billow (12 vertices instead of 42) has no vertex facing the viewer, and at the switch size it measured as a different picture: a mean difference of 27 of 255 over the lit pixels. That was tried on 13 December 2026 and dropped.

`python3 -B scripts/preview_weapon_fx.py --details` measures how close the versions are. It draws each layer that has a coarser version alone, at the size where the game changes over, with both versions, and prints the difference in 8-bit steps (add a file name to save the pairs side by side). On 13 December 2026:

| Change | At radius | Largest difference on any pixel | Mean over the lit pixels |
| --- | --- | --- | --- |
| near to middle | 96 pixels | 1 to 17 steps of 255, by layer | 0.11 to 1.19 |
| middle to far | 20 pixels | 1 to 19 | 0.07 to 2.67 |

The largest values are the launch puff (17 and 19, on a few pixels where its lumpy surface is sampled by fewer vertices) and the muzzle flash's core (16, mean 2.67, on a flash that is then under 20 pixels across and shown for one frame). The glows of missiles differ by at most 12, with a mean near 1. The differences in real frames are under [validation](#validation).

<a id="bolt-detail"></a>
**The bolt's versions (13 December 2026).** A disc of the bolt is 41 vertices near (five rings of eight), 25 in the middle distance (four rings of six) and 17 far off (four rings of four); the sheath is six-sided near, five-sided in the middle distance, and far off its swelling has two rings in place of three. Ten discs lie over one another from behind, so anything a coarser disc does differently shows ten times over, and the first coarse versions failed on exactly that: with rings left out, the colour between the remaining ones runs in a straight line where the palette bends, and a disc of two rings gave 1.7 times the red light of the near one (a mean difference of 12 of 255 at the switch size, 93 % of the lit pixels more than 4 apart). Three rules replaced them:

- The coarser discs keep every ring that carries the gradient. Only the innermost ring, whose colour is all but on the line between its neighbours, is left out.
- A disc with fewer sides covers less. Each coarser disc is widened (by 3.5 % and 13.9 %) until its colour summed over its area equals the near disc's; [weapon_fx_model.py](../scripts/weapon_fx_model.py) computes the factor from the palette.
- Every other disc is turned half a side, so a stack of hexagons or squares seen from behind is as round as the near stack of octagons.

The game judges these layers by the layer's radius, which for the bolt is its length and not a disc's radius, so the bolt changes to the middle version when its discs are about 17 pixels across and to the far one at about 3.5 pixels ([limits](#limits)). Measured with `--details` on the final asset: discs near to middle, largest difference 14, mean 1.48; middle to far, largest 19, mean 3.70; sheath 26 and 1.14, then 25 and 2.64. The middle-to-far figures are taken where a disc is under four pixels across, with one sample a pixel, and are mostly sampling: drawn with sixteen samples a pixel from behind, in the tool's view and from the side, the middle discs against the far ones differ by at most 6 with means of 0.3 to 0.8, and the sheaths by at most 7 with means up to 1.3. The mote's orb measures 10 and 0.95, then 16 and 3.04; its lumps are larger than the trail glow's, and it is under 40 pixels across at that point. These six rows are above the ranges of the table, which is the 17:56 players' and is kept as measured.

The versions live in the `.blend` as further collections, `NAME.mid` and `NAME.far`, and in the header as `gp_fx_assets[detail][asset]`. A layer that is the same at a coarser detail is stored once. `GP_WEAPON_FX_DETAIL=0`, `1` or `2` in the environment draws every layer from one version whatever its size, for comparisons ([diagnostics](#diagnostics)).

Detail follows size on screen and nothing else. There is no quality setting behind it and no different rule for older hardware, as [the optimisation rule](#optimisation-rule) requires.

<a id="cost"></a>
### Cost

The meshes are shaded on the CPU, one vertex at a time, because that is what lets one code path serve every renderer down to fixed-function OpenGL 1.4. The time therefore follows the number of vertices that are shaded and of triangles that are sent, and the module keeps both to what reaches the screen:

- An effect behind the camera, beyond the far distance or outside the screen is dropped before any vertex is touched.
- Round layers are drawn from the version that suits their size ([detail](#detail)).
- A vertex without heat is black wherever palette entry 0 is black (every palette but the tracers'), and a vertex that faces away is black. Both are recognised before the square root, the power and the palette lookup.
- A triangle with three black corners is dropped. About half of a closed shape faces away at any time.
- Only the vertices of the triangles that are kept are moved into camera space, projected (one division each) and sent. A packet holds no vertex that no triangle uses; the [unit test](../tests/weapon_fx.c) counts them.
- A layer is one untextured additive packet through the renderer's ordinary path. There is no texture, no shader of its own and no extra pass.

What this costs in a flight is under [performance](#performance).

<a id="stronger"></a>
### Stronger shapes

The first version reproduced each original effect's size, colours and brightness, and read as a cleaner original. Low and Medium keep those fitted layers exactly as they were and add further layers around them, in the same palettes, so an effect has the original's body and colours and a stronger first moment. The added layers are marked `extra` in [the model](../scripts/weapon_fx_model.py); the [fit](#fit) to the original frames leaves them out.

| Mesh | Added layers | What they do |
| --- | --- | --- |
| `muzzle` | `streaks`, `glare` | Thin streaks thrown forward of the barrel, and a soft glow 430 units wide around the muzzle |
| `spike` | `pop`; more `sparks` | A ball of light on the surface, 2,100 units at its widest, that fades over the first five keyframes. The spark layer has ten more sparks |
| `launch_puff` | `ignition` | A small white-hot heart in the first frames of the cloud |
| `missile_flame` | `nozzle`; longer `plume` | A white-hot point at the engine, and a plume twice as finely divided and longer |
| `flash` | `burst`, `star`; longer `rays` | A soft ball 1.3 sprite-widths wide that shrinks back, a four-armed star flare 2.3 sprite-widths long that faces the screen, and rays 1.25 times as long, every fourth one 1.75 times |
| `fireball` | `blast`, `star`, `pops` | A white-yellow blast in the first keyframes, a star flare, and small secondary bursts on the shell later in the explosion |
| `firecloud` | `blast`, `star`, `tongues` | The same blast and star, and long pointed tongues of flame |
| `shock` | `edge`, `inner` | A bright leading edge on the ring and a fainter ring inside it |
| `bolt` | `core`, `sheath` | A thin filament along the axis, 30 units in radius, that surges at the head and shimmers; and a soft outline around the discs with a waist between them, so the bolt reads as one object from the side, where the original's discs are slivers |

The `mote` has no added layer: its tail is drawn by the [aftermath](#tails).
Two limits were found by trying more and are kept on purpose. Rays 1.5 and 2.3 times as long made the rocket flash a white star that hid the orange explosion under it, so they were shortened. And a large white layer washes an effect's own colours out, which is why the added layers are small or soft and why only a few layers drive the glare.

<a id="shock-edge"></a>
### The shock ring seen from its own plane (13 December 2026)

This changes an effect of the 17:56 players, and was found while checking the Firestreak. The original `GpShockx` is a flat ring. From above it is a ring; from its own plane it is a thin, faint line. The `shock` mesh has depth (a tube 130 units either side of the plane) and three layers, and seen edge-on the near and far walls of all three lay over one another: a bright white bar across the explosion, where the original shows a line. At scale 1,360, level with the camera, the original's packets covered 644, 391 to 871, 398, seven pixels high; the mesh covered 387.0 to 401.8, fifteen, at full brightness. The larger explosion of a Firestreak happens level with the craft in the view from behind, which is how it showed. The IR missile's ring is the same shape, so the installed players draw that bar for it too.

`replace()` now measures how far the viewer is out of the ring's plane: the sine of the angle between the line of sight and the plane, divided by `SHOCK_GRAZE` (0.5). From 30 degrees above or below the plane and steeper this is 1 or more and nothing changes. Below that the mesh is flattened along its axis, down to `SHOCK_EDGE_DEPTH` (0.12) of its depth exactly edge-on, and its light is scaled down to `SHOCK_EDGE_LEVEL` (0.12), both in proportion. `emit()` takes that level as a factor on the layer's gain; it is 1 for every other effect. In the same frame as above the ring then covers 648.4, 390.6 to 862.5, 397.4 and reads as the original's line does. The [unit test](../tests/weapon_fx.c) holds both ends: facing the viewer the ring is drawn in full, and from its own plane it is under a fiftieth as high and under a fifth as bright.

<a id="aftermath"></a>
### Aftermath: sparks, embers, hot spots and afterglow

The original's effects end when their sprite does. At Low and Medium a hit leaves something behind for a second or two. These are the module's own: they start from an engine effect, move on the game's millisecond clock, and touch nothing in the game (no damage, no sound, no collision).

| Started by | What appears | Life |
| --- | --- | --- |
| A cannon hit (`spike`) | Nine sparks thrown off the surface in a cone around its normal, in the hit's own colour (pink-white or gold); they slow, arc and fall. One hot spot: an orange disc lying on the surface | Sparks 260 to 480 ms; hot spot 900 ms |
| A rocket's flash (`flash`) | Fourteen fast blue-white sparks in every direction | 300 to 600 ms |
| An explosion (`fireball`, `firecloud`) | Twelve embers thrown out of the shell, a little more up than down, flickering as they cool from yellow to red. One afterglow: a faint orange glow where the explosion was, which swells and fades | Embers 700 to 1,500 ms; afterglow 1,900 ms |

How it works, in [weapon_fx.c](../src/render/weapon_fx.c):

- **One aftermath per hit.** The engine draws several shapes for one impact (two crossed spikes, or four explosion sprites). `track()` marks the first draw of each effect, and `event_new()` then asks whether an aftermath of that kind already started near that place within the last moments (120 ms for a cannon hit, 300 ms for a flash, 400 ms for an explosion). Only the first one spawns. The last 24 events are remembered.
- **A fixed pool.** 384 particles. If the pool is full, a new hit spawns nothing; nothing grows.
- **Motion.** Each frame a spark or ember is moved by the game time that passed since the last frame (at most 100 ms a step): its speed is reduced by drag, gravity is added downward, and its position advances. Down is towards smaller Y: in the game's world +Y is up. That was measured, not assumed: hovering over Mission 1's pad and firing down at it, the trace (`GP_WEAPON_FX_TRACE=2`) puts the craft's muzzle flash at Y 35,475 and the hits on the pad at Y 24,465, and the hits' surface normal is +Y. The first build of the aftermath had it the other way (sparks rose); the [unit test](../tests/weapon_fx.c) now holds the direction with a hit on a floor. Sizes and speeds scale with the size of the effect that started it. Because the clock is the game's, the aftermath stops when the game is paused and runs at the game's speed.
- **Drawing.** A spark or ember is a thin quad stretched along its direction of travel and turned to the camera, hot at the head and cooler at the tail. A hot spot is a disc of ten segments lying on the surface the hit struck, lifted off it by 16 units plus a two-thousandth of its distance so that it does not flicker against the wall, and seen only from in front of that surface. An afterglow is a disc of fourteen segments that faces the camera. Everything alive is collected into a few additive, depth-tested draws for the frame, submitted through the same untextured path as the meshes; a new draw starts only when the bloom gain changes (1.0 for sparks and embers, 0.25 for the soft discs and the ribbon) or 6,144 vertices are full.
- **Ending.** A particle ends at the end of its life. Everything is dropped when the setting is applied, and when the game clock goes backwards or jumps by more than 1.5 seconds (a new mission, a loaded game).

Sparks and embers do not collide with anything: one that is thrown at a wall passes into it and is hidden by the wall's depth.

<a id="tails"></a>
**Tails behind thrown bits (13 December 2026, with MIS-FIRE).** The larger explosion a Firestreak can end in throws about sixteen small sprites outward, which the engine itself moves and shrinks for up to a second and a half: white-violet and amber glows and star-shaped bits. Their place, flight and life stay the engine's. The module replaces each with the `mote` mesh and gives it a tail:

- `drift()` keeps, per tracked effect, where the engine drew it last and at which game tick, and takes the difference as its velocity in world units per millisecond. A step longer than 100 ms, or a clock that went back, gives no velocity. While the clock stands still (a paused game) the last velocity is kept, so the tail stays.
- Each frame every thrown bit is noted with its place, velocity, size, how far it has shrunk and its colour (up to 48). After the world is drawn, `aftermath()` draws one streak behind each bit that moves at 0.5 units a millisecond or more: against its direction of travel, as long as the distance it covers in 90 ms but at most eight times its size, 0.4 of its size wide, in the bit's own palette from bright at the head to dim at the end, through the same streak drawing the sparks use, at full bloom gain. The trace counts each tail under `ribbons`, with the ribbon's links.
- A bit has no tail on the first frame it is seen and none while it stands still. Nothing is remembered between frames beyond the last place and tick, and nothing is spawned: when the engine stops drawing a bit, its tail is gone with it.

<a id="ribbon"></a>
### Missile ribbon

The original marks a missile's path with separate glows, dropped about 9,375 units apart, each shrinking on its own. At Low and Medium a soft red ribbon joins them, from the missile's engine back through its glows, so the path reads as one trail.

The ribbon keeps no state. Each frame the module notes every trail glow and every missile flame that the engine draws (up to 96 and 12), with its place, size, how far it has cooled and the order in which it first appeared. After the world is drawn, `ribbon()` links each glow to the nearest older glow that is not linked yet and lies within 22,000 units, and each flame to the nearest glow that has no newer neighbour. A glow takes at most one older and one newer neighbour, so a trail never branches. Each link is drawn as a strip that faces the camera: glow colour along its centre line, black at its edges, a fifth of the glow's size wide, with a bloom gain of 0.25. When a glow ends, its links end with it.

**Since the missiles were added (13 December 2026)** each noted glow and flame also carries its own palette and a line number, and only glows and flames of one line are joined. Line 0 is the IR missile's trail, line 1 the hypervelocity missile's glow, line 2 the Firestreak's: its blue engine flame and the white-violet glows it drops, which are 5,469 units apart, shrink from scale 164 to 33 in about 540 ms and are replaced by the `mote`. A link takes the colour of the glow at each end, so the Firestreak's ribbon is violet. Two different missiles' trails side by side are no longer joined to each other; two missiles of the same kind still can be, and a Starburst submunition's flame is on the Firestreak's line because the two share the blue engine glow ([limits](#limits)). The hypervelocity missile has no ribbon: the lengths of its wake overlap.

<a id="glare"></a>
### Glare (Medium)

At Low an effect's bloom is what the [selective bloom](SELECTIVE-BLOOM.md) gives any bright emitter: a halo a few pixels wide. At Medium the hottest part of an effect also throws a much wider, softer light around itself, in the effect's own colour.

- **Which layers.** Eight layers carry the `glare` flag (`GP_FX_LAYER_GLARE`): the tracer's core, the muzzle flash's jet core and core, the spike's core, the launch puff's ignition, the missile's nozzle, the flash's rays, and the core of each explosion. They are small on purpose ([stronger shapes](#stronger)). Two more since 13 December 2026: the bolt's filament and the mote's star.
- **How a layer asks for it.** At level 2 `emit()` submits those layers with an emission gain of 3 (`GP_RENDER_FX_GLARE_GAIN`) in place of their ordinary bloom gain. The renderer's limit on a material's emission gain was raised from 1 to 8 (`GP_RENDER_EMISSION_MAX`) for this. Every other emitter still writes at most 1.
- **What the renderer does**, in [bloom_pass.inc](../src/render/bloom_pass.inc). While the world is drawn, `bloom_note()` records that a layer with a gain above 1 was drawn and where on screen. After the ordinary bloom has been composited exactly as before, `bloom_glare()` runs once: it takes only the emission above 1.25, keeping its hue; blurs it three times with growing reach (the bloom radius, 2.4 times and 6 times that), at the bloom's half resolution, inside the hot layers' own rectangle plus a margin that holds the whole reach; and adds the result to the picture, scaled by 0.4 times the Bloom Strength and capped at 0.32 per pixel with the hue kept.
- **When nothing is hot.** With Effects at Original or Low, or in a Medium frame without a hot layer on screen, none of this runs and the bloom is what it was.
- **Bloom off.** Glare is part of the bloom pass. With Bloom off there is no glare.

<a id="cast-light"></a>
### Cast light (Medium)

At Medium an effect lights what is around it: a cannon hit brightens the wall it strikes, the muzzle flash catches the craft, an explosion lights the ground and the buildings beside it.

**Which effects cast light.** `light_add()` in [weapon_fx.c](../src/render/weapon_fx.c) is called from `replace()` with a place, a reach in world units and a colour from the effect's own palette:

| Effect | Reach | Strength |
| --- | --- | --- |
| Tracer, at its head | 3,600 × scale | 0.3 |
| Muzzle flash | 4,200 × scale | 0.9 |
| Cannon hit, 1,400 units off the surface | 6,500 × first scale | 0.9, fading with the hit |
| Rocket flash | 2 sprite-widths | 1.6, fading |
| Explosion | 3 sprite-widths, growing with it up to twice its first size | 1.5, fading and reddening |

The launch puff and the missile's flame cast none. **The original engine already lights the surroundings of a launch itself**: the walls and ground near the craft turn purple when a rocket leaves and red when a missile does, at every level including Original. A second light on top of that was tried and looked wrong.

The three later missiles add no light of their own for the same reason (13 December 2026). The Original captures of the far route show the engine doing it, measured on the floor beside the craft against the capture before the launch, in steps of 255 for red, green and blue: +10, −5, +7 (purple) for about 0.45 s from 0.9 s after a Firestreak is launched, which is when its engine lights; −1, +11, −1 (green) in one capture, 0.75 s after the trigger, as a hypervelocity missile leaves; and −16, −16, −7 (darker and bluer) from 1.5 to 1.95 s after a Starburst is launched, while its submunitions' bolts are lit. A light for the bolt was written and removed after those captures were seen. The glows, thrown bits and burst dome cast none either. The hits and explosions of these missiles are flashes and fireballs, which cast their light as before.

Lights of one hit that stand in the same place are merged. Up to 48 are gathered in a frame; the 16 that are brightest and largest on screen are used.

**How the light is drawn**, in [fx_light_pass.inc](../src/render/fx_light_pass.inc). The original engine lights its world by brightening vertex colours, with no lamps and no shadows from them. The pass extends that look: it multiplies the colour already in the picture, `result = colour × (1 + light)`, so textures, haze and black stay what they are and nothing can be lit into a colour it does not have.

1. It runs once per frame, after the opaque world and its haze are complete and before any blended effect is drawn, so effects, smoke and glass are not lit twice. [native_shadow_live.c](../src/render/shadows/native_shadow_live.c) calls `gp_weapon_fx_lights_apply()` at that point, and holds the frame's blended draws back until then in the same way the shadow system already does.
2. It draws one triangle over the lights' rectangle on screen. For each pixel it reads the depth buffer, rebuilds where that surface is in front of the camera, and for each light takes `(1 − d²/r²)²` of the light's colour, where `d` is the distance to the light and `r` its reach.
3. The surface's slope is estimated from the neighbouring pixels' depth (on each axis the neighbour that is closer in depth, so an edge does not borrow the slope of what stands behind it), and a surface facing away from the light gets half or less: the factor is `0.5 + 0.5 × cos` of the angle, between 0 and 1.
4. The sum is capped at 1.0, so a pixel can at most double. The sky (depth at the far limit) is skipped.

The depth it reads is the world's own. Without multisampling the world's depth is a texture (the renderer now asks for one when Effects is Medium, as it already did for Remastered blur). With multisampling the lit rectangle's depth is first copied into a texture of the pass's own. The pass writes through a framebuffer that holds only the world's colour, so the depth being read is never bound for writing.

**No shadows.** A light passes through walls: a surface behind a building is lit if it is within reach. The reaches are short and the lights brief, and G-Police has no light sources or cast shadows of its own to be consistent with.

**If it cannot run.** If the shader does not build or a framebuffer is incomplete, the renderer logs `[effects] Cast light is off: REASON` once, releases what it made and draws no cast light for the rest of the session. Glare and everything at Low carry on.

<a id="assets"></a>
## The assets

| File | Role |
| --- | --- |
| [weapon_fx_model.py](../scripts/weapon_fx_model.py) | The definition of every mesh, layer, palette and animation, in numpy. Sizes are measurements of the original shapes; colour stops are samples of the original textures. No original geometry or pixels are copied. |
| [weapon_fx_blender.py](../scripts/weapon_fx_blender.py) | Run inside Blender: builds one collection per mesh (and one more per coarser [detail](#detail) version), one object per layer with a shape key per animation frame and heat in point attributes, saves [weapon-fx.blend](../assets/effects/weapon-fx.blend), then reopens that file and bakes the game's header from what was saved. |
| [weapon-fx.blend](../assets/effects/weapon-fx.blend) | The authored asset. It can be opened and edited in Blender; a bake with `--export-only` writes the header from the file as it stands. |
| [weapon_fx_assets.h](../src/render/weapon_fx_assets.h) | Generated: palettes, and per layer and detail version the positions (16-bit, per frame), heat (8-bit, per frame), optional directions, triangle indices and flags (`GP_FX_LAYER_RADIAL`, `FADE`, `BILLBOARD`, `GLARE`, and since the missiles' work `OUTSIDE`). 3.05 MB of source text (2.7 MB before the missiles). |
| [preview_weapon_fx.py](../scripts/preview_weapon_fx.py) | Draws the meshes offline with the game's shading rules, for looking at a change without a flight: `python3 -B scripts/preview_weapon_fx.py OUTPUT.png [mesh …]`. With `--details` it measures the [detail versions](#detail) against each other. |
| [fit_weapon_fx.py](../scripts/fit_weapon_fx.py) | Fits the growth and cooling of the two explosion meshes to the original frames ([below](#fit)). |

To rebuild everything from the definitions, from `gp1`, with Blender 5.2 (5.2.3 LTS was used) on the path and a private home directory for Blender:

```bash
HOME="$TMPDIR/blender-home" XDG_CONFIG_HOME="$TMPDIR/blender-home/.config" blender --background --python scripts/weapon_fx_blender.py
```

Add `-- --export-only` to bake from an edited `.blend` without rebuilding the scene, or `-- --check` to bake in memory and compare with the header. The bake refuses a layer larger than the runtime's limits (2048 vertices, 6144 indices; `GP_WEAPON_FX_MAX_VERTICES` and `GP_WEAPON_FX_MAX_INDICES` in [weapon_fx.h](../src/render/weapon_fx.h)).

| Mesh | Animation frames | Layers of the near version (vertices / triangles); *italic* layers are the [stronger shapes](#stronger) |
| --- | --- | --- |
| `tracer` | 8, looping | core 86 / 168, halo 114 / 224, head 110 / 216 |
| `muzzle` | 6 shapes, one per shot | petals 50 / 80, jet 34 / 64, jet core 12 / 20, core 110 / 216, *streaks 25 / 30*, *glare 110 / 216* |
| `spike` | 12 | cone 26 / 48, core 12 / 20, sparks 100 / 120, base 49 / 80, *pop 110 / 216* |
| `impact_haze` | 1 | dome 410 / 816 |
| `launch_puff` | 6 | puff 410 / 816, heart 146 / 288, *ignition 146 / 288* |
| `missile_flame` | 8, looping | orb 410 / 816, plume 66 / 128, *nozzle 110 / 216* |
| `trail_glow` | 6 | orb 410 / 816 |
| `flash` | 8 | orb 410 / 816, rays 180 / 288, *burst 410 / 816*, *star 25 / 16* |
| `fireball` | 10 | billows 1050 / 2000, core 274 / 544, fringe 274 / 544, *blast 274 / 544*, *star 25 / 16*, *pops 294 / 560* |
| `firecloud` | 10 | billows 588 / 1120, core 274 / 544, fringe 274 / 544, *blast 274 / 544*, *star 25 / 16*, *tongues 400 / 768* |
| `shock` | 10 | ring 240 / 480, *edge 160 / 320*, *inner 160 / 320* |
| `bolt` (13 December 2026) | 6 | discs 410 / 720 (middle 250 / 420, far 170 / 280), *core 42 / 80*, *sheath 248 / 492* (middle 207 / 410, far 157 / 310) |
| `mote` (13 December 2026) | 6 | orb 410 / 816 (middle 178 / 352, far 98 / 192), star 13 / 12. A draw uses one of the two layers, never both |

With the bolt and the mote the near versions total 9,790 vertices and 18,822 triangles, and the header holds 14,848 and 28,658. Before them: the near versions total 8,667 vertices and 16,702 triangles; with the middle and far versions of the round layers the header holds 12,665 and 24,574. (The first version of 13 December 2026 had 6,057 and 11,716 near, 8,835 and 17,188 in all.) The game interpolates between animation frames, so ten keyframes give a smooth explosion. The sparks, embers, discs and ribbon of the [aftermath](#aftermath) are not assets: the module builds them each frame.

**The bolt** follows the original shape's own construction. `GpNewLaserGreen` and `GpNewLaserBlue` are ten flat quads standing across the flight axis, each showing a round glow texture and added to the picture at full strength, so from behind ten glows lie over one another and from the side each is a sliver. The `discs` layer is ten flat discs in those places and of that size, flat-shaded, with rings on the stops of the glow's palette, so the stack adds up as the original's does: the width of the beam and of its white heart matched the original's in rows of pixels taken from behind. A first design with ten balls in place of the discs read thinner and greener from behind and was dropped. The filament and the sheath are the added layers; the first filament (95 units in radius, near the top of the palette) made the side view a white laser beam rather than the original's string of green glows, and was thinned to 30 units and dimmed.

**The mote** is two shapes in one asset. Its `orb` is the standard radial orb, with lumps that grow as it shrinks, in the white-violet palette of `GpGlowwp` or the amber one of `GpGlowwyo`. Its `star` is the four-pointed star of the `GpPart2` texture, 13 vertices, in that texture's red-to-cream palette, turned to the screen and kept upright as the sprite is.

**Six palettes** were sampled for these missiles from the original textures: `glow_green` (`glo05`), `glow_blue` (`glo04`), `glow_violet` (`ngl16`), `glow_amber` (`ngl10`), `mote` (`part2`) and `haze_blue` (`hazbgy`). Bloom gains follow the [selective bloom](SELECTIVE-BLOOM.md) catalogue as before: 0.25 for the `glo` and `haz` halos (the bolt's discs and sheath, the burst dome), 1.0 for the `ngl` and `part` effects (the mote).

<a id="colour-key"></a>
**A difference that was left on purpose: the blue fringe.** The original glow textures are colour-keyed: their corners are a pure blue (4, 4, 252) that the engine treats as transparent. The port filters those textures bilinearly, and where a glow fades into the key the filter mixes a little of that blue into the rim. In the Original picture the hypervelocity bolt therefore has a blue-cyan fringe and a whiter, mintier body than its texture's own green. The meshes use the texture's own colours without the key, so the Remastered bolt is green with a white-yellow heart and no blue fringe. The fringe is an artefact of filtering a keyed texture, not a colour of the effect, so it was not reproduced; the difference is visible side by side and is listed under [limits](#limits).

<a id="fit"></a>
### Fitting the explosions

An explosion mesh is a cluster of small balls (billows) on a shell, with a core and a faint fringe. Three numbers per keyframe decide how it reads: the shell radius (`spread`), the billows' palette position (`heat`) and the share of that heat kept by the billows inside the shell and by the core (`centre`). [fit_weapon_fx.py](../scripts/fit_weapon_fx.py) finds them. For each keyframe it reads the original frames the game would be showing (the four `GpKlm` variants, or `GpFbmbx`), and measures three things in them: how much of the sprite is lit (brightest channel above 48), how much is hot (green above 140, that is yellow or whiter), and how bright the middle is (mean green and blue within a fifth of the half-width of the centre). It then searches, one number at a time for three rounds, for the values that give the mesh the same three measures when drawn with the game's shading from two directions. The values are pasted into `FIREBALL` and `FIRECLOUD` in the model script.

The fit covers the layers that reproduce the original (billows, core, fringe). The [stronger shapes](#stronger) added later are left out of it, so the fitted values still describe the original's growth and cooling.

`python3 -B scripts/fit_weapon_fx.py` takes about four and a half minutes. `--check` compares the current values and fails when a lit or hot area differs by more than 0.08 of the half-width, or the middle by more than 0.12 of full brightness. On 13 December 2026 the largest differences were 0.02 (lit), 0.07 (hot) and 0.10 (middle). The 0.10 is the middle of the firecloud's first three keyframes, which stays brighter than the original's: its billows overlap there, and the fit cannot take away more than all of their heat. The original archives are only read, and nothing from them is written out.

<a id="sizes"></a>
## Measurements of the original

These were taken in game with the measurement trace ([diagnostics](#diagnostics)), which reports the packets the engine submits for a shape while its replacement is shown. Disc: English PC OEM v1.19.2, Mission 1.

- **Sprite size.** A shape whose header flag word has bit `0x20` set is a camera-facing sprite: `GpHazeexp`, `GpGlowmaa`, `GpFlashx` and every explosion frame. Each is a quad of raw ±3323 units, and the engine draws it at that raw size times the transform's scale / 256. It does not apply the shape's own header scale, which it does apply to ordinary shapes (the tracer, the muzzle flash, the spikes, `GpHazemaa`, the shock ring). Measured half-sizes: sprites 3303 to 3330; muzzle flash 196; spike 3846 at its largest; impact haze 3012; shock ring 2014. `SPRITE = 3323` in the model script is this value.
- **Blend and colour.** Every effect packet is additive (source one, destination one) with vertex colour 255, 255, 255 and alpha 127.
- **Fog.** Every effect packet has visibility 1.000: the original does not fog its weapon effects, so the replacements are not fogged either.
- **Scales over an effect's life.** Tracer 364 (constant). Spike 128 → 0. Impact haze 164 → 0. Launch puff 124 → 4. Flash 768 → 10. `GpKlm` 28 frames, scale 356 → 555. `GpFbmbx` 25 frames, 256 → 983. Missile engine glow 8 → 132. Trail glows 144 → 33, dropped about 9,375 units apart. Shock ring 10 frames, 20 → 1361.
- **A like-for-like row of pixels**, trail glow, original against replacement, centre outward: (217, 91, 45), (255, 192, 93), (161, 12, 7) against (219, 100, 50), (255, 191, 93), (159, 20, 10).

<a id="sizes-missiles"></a>
**The three later missiles (13 December 2026).** Same disc, Mission 1, each missile armed with the weapons editor; trace levels 2, 3 and 4.

- **MIS-HYP.** One launch puff. The missile is `GpMisHypr` with the green glow `GpGlowmfs` as a part, at scale 96 throughout. Behind it the engine launches twelve `GpNewLaserGreen` shapes standing alone, one every 21 ms, each at scale 220 and shrinking to nothing over up to about 1,150 ms while flying at the missile's speed, about 528 units a millisecond, so they follow one another about 11,070 units apart. The shape is ten quads of raw half-width 465 at raw z −3,722 to +4,653, with a header scale of 450 / 256: half-width 817, 1,635 apart, 14,722 long. Packets: ten per shape, additive, colour 255, 255, 255, alpha 127. At the end a flash, an impact dome (to scale 1,300) and fireballs.
- **MIS-FIRE.** One launch puff. The missile is `GpMisIr` with the blue glow `GpGlowmst`, at scale 8 for about 980 ms and 132 once the engine lights. From then on it drops a `GpGlowwp` about every 100 ms, 5,469 units apart, each shrinking from 164 to 33 in about 540 ms. Flown into a wall or the pad it ends as a hit: flash to 768, impact dome to 1,100, fireballs. In one route it ended 2.03 s after launch in a larger explosion: flash to 1,024, `GpFbmbx` and `GpKlm` frames, the shock ring (20 to 1,495), `GpHazeexp` twice (1,100 shrinking to 7 over 1,300 ms, and 764 to 13 in 300 ms), and 200 ms later six `GpPart2` (scale 20 to 5 over 1,500 ms), five `GpGlowwyo` (32 to 5 over 1,400 ms) and five small `GpGlowwp` (20 to 5 over 890 ms), thrown outward and falling at about 15 units a millisecond, with flat untextured debris that is not in the catalogue. **What decides between the two endings was not established.** A lead, not tested: the larger explosion may belong to something the missile struck rather than to the missile. In these flights the thrown glows and stars were drawn by the Firestreak's explosion only ([limits](#limits)).
- **MIS-STAR.** Eight `GpMisIr` submunitions, each with `GpGlowmst` at scale 32 and its own launch puff. From about 1.5 s after launch each draws `GpNewLaserBlue` as a part of itself at scale 550, unchanging. Each ends in `GpHazebom` (1,200 shrinking to 7), a flash and `GpKlm` fireballs.
- **Sizes against the meshes**, screen boxes from trace level 3, original then replacement:

  | Shape | Scale | Original's packets | Replacement |
  | --- | --- | --- | --- |
  | `GpNewLaserGreen` | 220 | 857, 454 to 941, 583 | 857.8, 453.7 to 940.8, 583.1 |
  | `GpNewLaserBlue`, carried | 550 | 663, 470 to 930, 863 | 672.1, 469.9 to 929.4, 861.7 |
  | `GpGlowwp`, trail | 164 | 810, 413 to 993, 596 | 809.6, 412.2 to 992.5, 594.8 |
  | `GpGlowwyo` | 32 | 878, 377 to 887, 386 | 878.1, 376.5 to 886.8, 385.4 |
  | `GpPart2` | 20 | 896, 385 to 902, 390 | 896.4, 384.7 to 901.4, 389.9 |
  | `GpHazebom` | 1,200 | 857, 350 to 1007, 499 | 858.8, 350.0 to 1006.8, 499.3 |

  `GpHazebom` is a quad of half-width 2,001 where the impact dome stands for one of 3,012, so the dome is drawn at 0.664 of its size for it (`BURST_HAZE_SIZE`). `GpGlowwp`, `GpGlowwyo` and `GpPart2` are camera-facing sprites of the standard ±3,323. All of these packets are additive with colour 255, 255, 255 and alpha 127, unfogged.

<a id="muzzle-flash"></a>
## Muzzle flash

While this was built the question came up whether the player's craft is meant to have a muzzle flash at all, since none is seen from the cockpit. It is: the original draws `MuzzleFlash` as a part of the gun, inside the craft's own draw, for one frame per shot, on the player's craft as on others. In the cockpit view the craft model is not drawn, so its parts are not either; in the external views the flash is there. Nothing was missing or broken in the original, so there is no separate fix.

What the module guarantees instead is that it never removes the original flash without showing its own. The original's packets are held back only after the replacement's triangles have been accepted by the renderer for that same draw. With the setting on Original, with a renderer failure, or if the mesh could not be placed, the original flash draws exactly as before. The [unit test](../tests/weapon_fx.c) checks each of those cases, and the [captures](#validation) show the flash frame with the setting both ways.

<a id="diagnostics"></a>
## Diagnostics

`GP_WEAPON_FX_TRACE` in the environment, read when the setting is applied:

| Value | Output on standard error |
| --- | --- |
| unset or 0 | Only a renderer failure: `[weapon-fx] NAME: reason`, `[weapon-fx] aftermath: reason` or `[weapon-fx] cast light: reason` |
| 1 | Also a running total every 2,000 effects: `[weapon-fx] replaced=… triangles=… cpu=… us each by-kind … layers-by-detail … particles=… ribbons=… lights=… level=…`. `cpu` is the mean time spent per replaced effect, shading and submitting included (the clock is read only while tracing); the kinds are in catalogue order; the three numbers after `layers-by-detail` are the layers drawn from the near, middle and far versions; `particles` counts the sparks, embers and discs started, `ribbons` the ribbon links drawn, `lights` the lights handed to the renderer, and `level` is 1 for Low and 2 for Medium. Also a line when the palettes follow a Gamma Correction level |
| 2 | Also one `[weapon-fx-draw]` line per catalogued shape draw: tick, kind, variant, frame, depth, model, scale, position and rotation. This works with the setting on Original too, for studying the original's timing. |
| 3 | Also one `[weapon-fx-seen]` line per replaced shape: the screen box, texture coordinates, colour, blend, visibility and fog of the packets the engine submitted for it, beside the replacement's own box. This is how the sizes above were measured. |

| 4 | Also `[weapon-fx-shape]` lines for shapes that are **not** in the catalogue: one the first time such a shape is drawn (`new`) and one when it is drawn again after a pause (`again`), with the game tick, the shape's archive location and byte size, the depth, flags, scale, the resource number of the model it is a part of, how often it has been drawn, and its position. Added on 13 December 2026 to find the shapes of weapons that have no replacement yet; it is how the three later missiles' shapes were found. The location and size are what [catalog_weapon_fx.py](../scripts/catalog_weapon_fx.py) lists by name, so a line leads to a shape name |

Level 3 uses a small hook added to the renderer for this purpose, `gp_render_observe_suppressed()` in [native_render.h](../src/render/native_render.h): it shows each packet that is being held back to one observer. It draws nothing and is not installed below level 3.

`GP_WEAPON_FX_DETAIL=0`, `1` or `2`, read at the same moment, draws every layer from the near, middle or far [version](#detail) whatever its size. Any other value, or none, chooses by size. It exists to compare the versions in real frames.

Three lines are written without any switch, each once:

| Line | Meaning |
| --- | --- |
| `[effects] Effects = medium needs the full renderer; the legacy renderer runs low` | A saved Medium on the legacy renderer ([setting](#setting)) |
| `[effects] Cast light WIDTHxHEIGHT samples=N, up to 16 lights a frame` | The cast-light pass was set up, the first time an effect cast light at Medium |
| `[effects] Cast light is off: REASON` | The pass could not be set up and stays off for the session ([cast light](#cast-light)) |

<a id="video-missiles"></a>
### Comparison video: MIS-HYP, MIS-FIRE and MIS-STAR (13 December 2026)

A third private video shows the three later missiles, made the same way as the [one below](#video) and with the same labels: **ORIGINAL** on the left, and the Medium level on the right under the name **RECOMMISSIONED**. It is made from the disc's pictures, so it stays in the ignored kit and is not published: `gp1/.local/weapon-fx-20261213/video/effects-comparison-missiles.mp4` (1920 × 1080, 30 frames a second, 110.8 seconds, 3,324 frames, 101 MB, H.264, no sound). The kit is under a hidden folder, which file managers do not show by default; on 14 December 2026 the user asked for a copy where it is easy to find, and one is kept outside the repository.

- **What it shows.** Ten chapters, each played twice: first as the game draws it, then the effects alone on black.

  | From | Chapter | Speed |
  | --- | --- | --- |
  | 0:00 | MIS-HYP, from behind | 0.2× |
  | 0:13 | MIS-HYP, seen from ahead (wide view at half size) | 0.2× |
  | 0:21 | MIS-HYP, hit close in front | 0.2× |
  | 0:34 | MIS-FIRE, launch and trail | 0.5× |
  | 0:47 | MIS-FIRE, seen from ahead (wide view at half size) | 0.5× |
  | 0:54 | MIS-FIRE, the larger explosion | 0.4× |
  | 1:07 | MIS-FIRE, hit close in front | 0.5× |
  | 1:18 | MIS-STAR, from behind | 0.5× |
  | 1:31 | MIS-STAR, seen from ahead (wide view at half size) | 0.5× |
  | 1:38 | MIS-STAR, hits close in front (wide view at half size) | 0.5× |

- **Where the pictures come from.** Frames of the final x86-64 player `27e821f7…` at 3840 × 2160 with every option at maximum, in the same three views as before (from the side, from behind, and "near" with the nose pitched down for 230 ms). Each side is a 960 × 1080 window of the frame at its own pixels, or twice that window with every four pixels averaged into one where the table says half size. The captures are 7 game milliseconds apart for MIS-HYP, 16 for MIS-FIRE and MIS-STAR and 14 for the larger explosion.
- **How it is made**, with the kit's `video/` scripts for these weapons, which reuse `video.py`:
  1. `python3 -B video/mkroutes_mis.py` writes one route per view, weapon and pass under `routes/video-mis-…`: Mission 1's start, the view, the [weapons editor](DEBUG-TOOLS.md) on key B arming three rounds of the missile, two taps of Weapon Select, Fire held for 150 ms (one launch), and 200 captures. The route for the larger explosion is `fire-burst.txt` with its captures taken from 1.9 s after Fire went down.
  2. `video/fly_video_mis.sh VIEW WEAPON idle|original|medium [keep]` flies one pass with `[DebugKey] Weapons = 48` in its private settings file and keeps only the chapter's window; `video/fly_all_mis.sh` flies all thirty. `VIEW` is `chase`, `side` or `near`; `WEAPON` is `hyp`, `fire`, `star` or `fire-burst` (`chase` only).
  3. `python3 -B video/video_mis.py build OUT.mp4` labels and encodes; `video_mis.py sheet OUT.png CHAPTER FRAME…` writes stills; `python3 -B video/light_mis.py` prints the measurements below.
- **Flights.** Thirty: a no-fire, an Original and a Medium pass of ten routes, each with a private home, settings file and saves and silent audio. All ended normally with their 200 captures.
- **Measured in these frames** (the light each level adds over the no-fire pass, summed over the chapter's window and frames, Medium divided by Original):

  | Chapter | Medium ÷ Original |
  | --- | --- |
  | MIS-HYP from behind · from ahead · close in front | 1.18 · 1.19 · 2.66 |
  | MIS-FIRE launch and trail · from ahead · larger explosion · close in front | 1.16 · 1.06 · 1.15 · 2.24 |
  | MIS-STAR from behind · from ahead · close in front | 1.27 · 1.12 · 1.85 |

  At a distance and from the side the new effects add about a fifth more light than the original's. **Close in front they add about twice as much**, as the Rockets and the IR missile do in the earlier video (their hit and explosion shapes are the same ones). The measure counts light on top of the no-fire picture, and where the picture is already at full white nothing more can be counted, so these ratios understate the brightest frames.
- **Seen in the stills.**
  - **A Starburst bolt passing the camera** (from ahead, two or three frames at a time): the original floods the view with a wide blue haze; Recommissioned shows the same haze with a sharp white line through it, the bolt's filament at close range. It is the most different single picture in the video.
  - **A Starburst bursting close in front** is a white ball with blue streaks where the original is a wispier haze ([validation](#validation-missiles)).
  - After a hit on the far wall an orange afterglow stays on the wall at Medium, as it does for the Rockets.
- Stills from the finished file were checked at six times, and stills of every chapter's windows before the build; nobody has watched it through. The windows (18 GB under `video/windows-mis/`) are kept this time, so that the video can be built again with other wording or other chapters without flying again; delete that folder when it is no longer wanted.

<a id="video"></a>
### Comparison video

A private video puts the levels side by side. It was made on 13 December 2026 when the user asked, while this version was being built, to "recreate the video showing new effects vs original". It is made from the disc's pictures, so it stays in the ignored kit and is not published: `gp1/.local/weapon-fx-20261213/video/effects-comparison-recommissioned.mp4` (1920 × 1080, 30 frames a second, 111.4 seconds, 3,342 frames, 86 MB, H.264, no sound). The [first video](#video-first) is beside it.

**In the video the Medium level is called "Recommissioned".** After seeing the first build of it the user asked to "just edit the video so instead of medium it says "recommissioned"". The labels read ORIGINAL and RECOMMISSIONED, and LOW and RECOMMISSIONED in the closing chapters, whose captions read "Low against Recommissioned". Only the video's wording changed: the setting's value is still **Medium**, and below "Medium" means what the video labels Recommissioned. The build as first made, labelled MEDIUM, is kept beside it as `effects-comparison-medium.mp4` (93 MB).

- **What it shows.** Twelve chapters.
  - Nine with **Original on the left and Medium on the right**, each played twice: first as the game draws it, then the effects alone on black. The Cannon seen from ahead, its tracers passing the camera, its hits on the far wall, and its hits close in front; the Rockets at the far wall and close in front; the IR missile's launch, its burst, and the missile close in front.
  - Three with **Low on the left and Medium on the right**, as the game draws it: the Cannon, the Rockets and the IR missile close in front. The last two are a wide view at half size, so that the pad and the walls that Medium lights are in the picture.
- **Where the pictures come from.** Frames of the final x86-64 player `13ff99f0…` at 3840 × 2160 with every option at maximum. Three views: from the side, from behind, and "near", which is the view from behind with the nose pitched down for 230 ms so that shots strike the pad a short way in front. Each side of the picture is a 960 × 1080 window of the frame at its own pixels; where the caption says so it is half that window with every pixel doubled, or twice that window with every four pixels averaged into one. The captures are 7 game milliseconds apart for the Cannon and 14 for the other two weapons, so the video runs at 0.2 and 0.4 of the game's speed.
- **How it is made**, with three scripts in the kit's `video/`:
  1. `python3 -B video/mkroutes.py` writes one route per view, weapon and pass under `routes/video-…`: Mission 1's start, the view and the weapon chosen with key taps, Fire held for about half a second, and 240 captures. A route holds at most 512 steps, which is why there are 240.
  2. `video/fly_video.sh VIEW WEAPON idle|original|low|medium` flies one pass with `fly.py`, then keeps only the windows the chapters show (`video.py crop`, as arrays under `video/windows/`) and deletes the pass's 240 frames, which are 6 GB. `idle` is the same route without Fire. `VIEW` is `side`, `chase` or `near`; `WEAPON` is `cannon`, `rockets`, `missiles` or `missiles-burst`. A last argument `keep` leaves the frames in place, for choosing a window.
  3. `python3 -B video/video.py build OUT.mp4` labels the windows and encodes with `ffmpeg`. `video.py sheet OUT.png CHAPTER FRAME…` writes still frames instead. The name a level is shown under is in the script's `SHOWN` table, which now maps `medium` to Recommissioned.
  4. The delivered file was not built again for the new wording, because the windows had been deleted. `python3 -B video/relabel.py IN.mp4 OUT.mp4` decodes the finished video, draws every label and caption again as a solid black box over the old translucent one, in the same place and type, and encodes with the same settings. Compared with its source on ten frames, the picture outside the labels differs by a mean of at most 1.1 of 255 (the second encoding), and the label strips at the chapter boundaries were read: no "Medium" remains.
- **Flights.** Twenty-seven, each with a private home, settings file and saves: a no-fire, an Original and a Medium pass of five far routes, and a no-fire, an Original, a Low and a Medium pass of the three near routes. All ended normally with their 240 captures.
- **"The effects alone"** is each frame minus the frame of the same route flown without firing. Weapon light is added to the picture, so the difference is the light the fire adds; at Medium that includes the glare and the light cast on the surroundings, as it should. It is close, not exact, for the reasons given for the [first video](#video-first): it also holds the light the original engine itself puts on the world at a launch or an explosion, which is the same at every level; where the picture is at full brightness the added light cannot be measured; and the passes of one route start the mission up to a second of game clock apart, so traffic leaves faint traces and the two sides are not at exactly the same moment of an effect. The Low against Medium chapters have no such pass.
- **Measured in these frames** (the light each level adds over the no-fire pass, summed over the chapter's window and frames, Medium divided by Original):

  | Chapter | Medium ÷ Original |
  | --- | --- |
  | Cannon from ahead, tracers passing, hits on the far wall | 2.31, 2.23, 2.17 |
  | Cannon, hits close in front | 1.44 |
  | Rockets, far wall; close in front | 1.26; 2.38 |
  | IR missile launch; burst; close in front | 0.96; 1.39; 1.71 |

  The first version measured 1.55 to 1.62 and 1.28 for the Cannon, 1.02 for the Rockets and 0.94 to 0.95 for the missile, so this version adds clearly more light everywhere but at the missile's launch. **The Cannon's tracer at Medium adds more than twice the original's light**; whether that is still the original look is for a play test to say ([limits](#limits)). Medium against Low, measured against each pixel's darkest frame for want of a no-fire comparison at the same window, adds 1.07 times Low's light for the Cannon, 1.01 for the Rockets and 1.04 for the missile: glare and cast light are local, and small in the sum.
- Stills from the finished file were checked in six chapters; nobody has watched it through. The windows (20 GB) were deleted after the build. Steps 1 to 3 recreate them, and a video built that way carries the new wording with translucent label boxes, as before.

<a id="video-first"></a>
### The first comparison video (13 December 2026, the first version)

Kept as written; the script and routes have since changed as described [above](#video), so the commands in this passage are the first version's. A private video puts Original and Remastered side by side, made on 13 December 2026 when the user asked for "a simple comparison video of the effects isolated that clearly shows the differences". It is made from the disc's pictures, so it stays in the ignored kit and is not published: `gp1/.local/weapon-fx-20261213/video/weapon-effects-comparison.mp4` (1920 × 1080, 30 frames a second, 49.8 seconds, 32 MB, no sound).

- **What it shows.** Six chapters: the Cannon seen from ahead, its tracers passing the camera, and its hits on the wall; the Rockets; the IR missile's launch, and its burst. Each chapter plays twice with Original on the left and Remastered on the right: first as the game draws it, then the effects alone on black.
- **Where the pictures come from.** Frames of the x86-64 player `aa71814d…` at 3840 × 2160 with every option at maximum, from the side view for the first two chapters and the view from behind for the others. Each side shows a 960 × 1080 window of the frame at its own pixels; the hits chapter shows half that window with every pixel doubled. The captures are 7 game milliseconds apart for the Cannon and 14 for the other two weapons, so the video runs at 0.2 and 0.4 of the game's speed.
- **How it is made**, with three scripts in the kit's `video/`:
  1. `python3 -B video/mkroutes.py` writes one route per view, weapon and pass under `routes/video-…`: Mission 1's start, the view and the weapon chosen with key taps, Fire held for about half a second, and 240 captures. A route holds at most 512 steps, which is why there are 240.
  2. `video/fly_video.sh VIEW WEAPON idle|original|remastered` flies one pass with `fly.py` and writes its frames to `captures/v-VIEW-WEAPON-PASS/`. `idle` is the same route without Fire. `VIEW` is `side` or `chase`; `WEAPON` is `cannon`, `rockets`, `missiles` or `missiles-burst`.
  3. `python3 -B video/video.py build OUT.mp4` cuts the windows, labels them and encodes with `ffmpeg` (H.264). `video.py sheet OUT.png CHAPTER FRAME…` writes still frames instead.
- **"The effects alone"** is each frame minus the frame of the same route flown without firing. Weapon light is added to the picture, so the difference is the light the fire adds. It is close, not exact:
  - It also holds the light that the game's own explosions cast on the buildings and the ground, which is the same with both settings.
  - Where the picture reaches full brightness the added light cannot be measured. The white core of an explosion is shown white, and a bright sign or lit window behind a glow takes the light measured around it (`isolate()` in `video.py`), so a faint trace of the background's shape can remain.
  - The three passes do not start the mission at the same game clock (up to 2.2 s apart here), so moving traffic leaves faint traces.

  An exact view would need a diagnostic that draws only the effect shapes. There is none.
- **The flight tool marks six of these fifteen flights as failed.** Writing a 25 MB frame makes some frames longer than its timing check allows. The flights themselves completed: each wrote its 240 captures and the game exited normally.
- **Measured in these frames** (the light each setting adds over the no-fire pass, summed over the chapter's window and frames, Remastered divided by Original): Rockets 1.02, the missile's launch 0.94 and its burst 0.95, but the Cannon 1.55 to 1.62 in the side view and 1.28 from behind. The Remastered tracer is wider and brighter than the original, most of all in its red tail. That is a difference to tune, recorded under [limits](#limits). Seen in the stills and not measured: the missile burst's shock ring is a thin bright shell in the original and a thicker, dimmer ring in Remastered.
- The 4K captures (84 GB from the fifteen flights) were deleted after the build. The three steps above recreate them.

## Failure behaviour

- A shape that is not in the catalogue, or whose transform cannot be read, is not touched.
- If the engine's camera values are unreadable or not finite, the effect is not replaced and the original draws.
- If the renderer refuses a layer, the reason is logged. If nothing of the mesh was accepted the original draws; if part was, the original is held back so the two are not drawn over each other.
- A layer larger than the runtime's limits is skipped. The bake and the unit test both prevent one from being shipped.
- Any vertex that is not finite stops that layer before submission.
- The aftermath and the ribbon are drawn only while the engine's camera values are readable; a full particle pool starts nothing new; if the renderer refuses one of their draws the reason is logged once (`[weapon-fx] aftermath: reason`). None of this holds any original effect back: the aftermath replaces nothing.
- Cast light that cannot be set up is turned off for the session with one log line, and only it ([cast light](#cast-light)). A frame in which Medium was just chosen without multisampling has no readable depth yet and is not lit; the next one is.
- On the legacy renderer Medium runs as Low and says so ([setting](#setting)).

<a id="performance"></a>
## Performance

<a id="performance-missiles"></a>
### MIS-HYP, MIS-FIRE and MIS-STAR (13 December 2026; installed on 14 December at 09:08)

**In short** (1920 × 1080, every option at maximum, the development desktop): Original still costs nothing. While the three missiles fire in turn, Low adds **0.25 ms to a 7.46 ms frame (3.4 %)** and Medium 0.22 ms (3.0 %): 134 frames a second become 130. The version installed at 17:56 on 13 December, flown on the same route, already costs 0.23 ms and 0.19 ms there, because these missiles' launch puffs, hits and explosions were replaced before this work. **So the further cost of this work is within the noise for the Firestreak and the Starburst, and about 0.1 to 0.2 ms for the hypervelocity missile**, whose wake is the one new shape drawn in large numbers.

**How it was measured.** As [below](#performance-levels): the same machine, 1920 × 1080 offscreen, every option at its maximum, a fixed 7 ms game step, no frame limit, no captures and no trace, nothing else running. The final x86-64 player `27e821f7…`. The route (`mis-time.txt`, written by the kit's `mkall.py`) starts Mission 1, takes the chase view, arms eight rounds of each missile with the [weapons editor](DEBUG-TOOLS.md) and hovers: two seconds idle, 1.2 s of fire with the Cannon and with the Rockets, then Fire held for three seconds with MIS-STAR, MIS-FIRE and MIS-HYP in turn at the far wall, each followed by 2.5 s for its effects to finish. In three seconds the craft launches two Starbursts (sixteen submunitions), four Firestreaks and four hypervelocity missiles. Four flights with each level, in the orders O L M M L O and M L O O L M (`time_mis.sh`, `timing_mis.py`). The installed player `13ff99f0…` was then flown the same way, four flights with each level, for the last two columns.

| Part of the route | Frames | Original | Low | Medium | Installed version: Low | Installed version: Medium |
| --- | --- | --- | --- | --- | --- | --- |
| Idle | 286 | 7.28 ms | 7.24 ms (−0.04) | 7.21 ms (−0.07) | +0.03 ms | +0.02 ms |
| MIS-STAR | 874 | 7.58 ms | 7.88 ms (+0.30 ms, 3.9 %) | 7.90 ms (+0.32 ms, 4.2 %) | +0.33 ms (4.4 %) | +0.32 ms (4.4 %) |
| MIS-FIRE | 874 | 7.49 ms | 7.64 ms (+0.15 ms, 2.0 %) | 7.64 ms (+0.15 ms, 2.0 %) | +0.26 ms (3.5 %) | +0.14 ms (2.0 %) |
| MIS-HYP | 874 | 7.32 ms | 7.64 ms (+0.32 ms, 4.3 %) | 7.52 ms (+0.20 ms, 2.7 %) | +0.10 ms (1.4 %) | +0.11 ms (1.5 %) |
| All three | 2,622 | 7.46 ms (134 frames per second) | 7.72 ms (130), +0.25 ms, 3.4 % | 7.69 ms (130), +0.22 ms, 3.0 % | +0.23 ms (3.1 %) | +0.19 ms (2.6 %) |

The installed version's columns are differences from its own Original flights (7.28 ms over the three missile parts). The Cannon's and the Rockets' short bursts on this route gave +0.08 and +0.25 ms at Low and +0.03 and +0.00 ms at Medium; their own measurements are [below](#performance-levels).

**How far to trust it.** Single flights of one level differ by 0.2 to 0.4 ms in a part, and the idle part, where nothing is replaced, differs by up to 0.07 ms between levels. Differences under about 0.15 ms mean nothing: Low and Medium cannot be told apart, and neither can this version and the installed one for MIS-STAR and MIS-FIRE. Only MIS-HYP's increase, from 0.1 ms to 0.2 or 0.3 ms, is larger than that.

**Where it goes.** The module's own time on this route, from its trace in a separate flight at Low: 26,131 effects replaced at a mean of 34.8 µs each, of which about 23,000 fall in the three missile parts; that is about 0.3 ms a frame there. By kind over the route: 5,691 bolts (nearly all of them the hypervelocity wake's; about 550 are the Starburst's), 5,028 Firestreak glows, 5,034 missile flames (3,440 of them the Starburst submunitions') and 1,840 burst domes. The other 8,500 or so are the Cannon's and Rockets' shots and the launch puffs, flashes, impact domes and fireballs that the installed version already drew. The new shapes are small on screen and most are drawn from their coarser versions, which is why they add little; the hypervelocity wake costs the most because each missile drops ten or so bolts of ten discs, a filament and a sheath, and every one is redrawn each frame while it shrinks.

**Fired at something close** (`mis-time-close.txt`, the same route with the nose pitched down for 230 ms so that the missiles strike the pad a short way in front; two flights per level):

| Part | Original | Low | Medium |
| --- | --- | --- | --- |
| MIS-STAR | 6.65 ms | 7.23 ms (+0.58 ms, 8.7 %) | 7.20 ms (+0.54 ms, 8.1 %) |
| MIS-FIRE | 6.64 ms | 6.80 ms (+0.16 ms, 2.4 %) | 6.74 ms (+0.10 ms, 1.5 %) |
| MIS-HYP | 6.58 ms | 6.96 ms (+0.38 ms, 5.8 %) | 6.88 ms (+0.30 ms, 4.6 %) |
| All three | 6.62 ms (151 frames per second) | 7.00 ms (143), +0.37 ms, 5.7 % | 6.94 ms (144), +0.32 ms, 4.8 % |

With two flights per level these are good to about ±0.3 ms. The Starburst is the dearest there: eight bursts at once, close and large, each a flash, a dome and fireballs from their finest versions. The installed version was not flown on this route.

**Not measured.** The same things as below: no old hardware, nothing at 3840 × 2160, no separate GPU time, no frame-time flight of the i686 player or the legacy renderer. The module's time per effect on the capture routes, with captures and trace on and other work on the machine, was 23 to 41 µs on x86-64 and 44 to 52 µs on i686.

<a id="performance-levels"></a>
### The Effects levels' measurements (13 December 2026, the players installed at 17:56)

Kept as written.

The first request asked for a minimal effect on the frame rate, and when this version was asked for the user added: "note if these have any further impacts on framerate". They do, a little, and only while weapons fire.

**In short** (1920 × 1080, every option at maximum, the development desktop): Original costs nothing. Firing all three weapons in turn, Low and Medium both add about **0.5 ms to a 7.4 ms frame (7 %)**, where the first version added 0.4 ms (5.4 %). The stronger shapes, aftermath and ribbon are therefore about 0.1 ms of further cost. **Medium costs the same as Low here**: glare and cast light did not show in the frame time.

**How it was measured.** The development desktop (AMD Ryzen 5 3600, NVIDIA GeForce GTX 1660 SUPER with the proprietary driver), the final x86-64 player `13ff99f0…`, 1920 × 1080 offscreen, every option at its maximum (MSAA 4×, anisotropic 4×, bloom, atmospheric haze, Extreme shadows, Remastered blur, unlocked draw distance, full detail). The game clock advanced a fixed 7 ms per frame and nothing limited the frame rate, so the interval between frames is the full cost of a frame. No captures and no trace. The route (`fx-time.txt`, the first version's) starts Mission 1, takes the chase view and hovers: two seconds idle, then three seconds of continuous fire with the Cannon, the Rockets and the IR missiles in turn at the far wall, each followed by the time for its effects to finish. Four flights with each level, in the orders O L M M L O and M L O O L M, with nothing else running.

| Part of the route | Frames | Original | Low | Medium | First version, for comparison |
| --- | --- | --- | --- | --- | --- |
| Idle | 286 | 7.37 ms | 7.22 ms (−0.14) | 7.47 ms (+0.10) | +0.10 ms. Nothing is replaced here: this is the noise between flights |
| Cannon | 572 | 7.41 ms | 7.59 ms (+0.18 ms, 2.4 %) | 7.58 ms (+0.17 ms, 2.3 %) | +0.23 ms (3.2 %) |
| Rockets | 731 | 7.45 ms | 7.83 ms (+0.37 ms, 5.0 %) | 7.80 ms (+0.35 ms, 4.6 %) | +0.27 ms (3.7 %) |
| IR missiles | 874 | 7.40 ms | 8.25 ms (+0.86 ms, 11.6 %) | 8.27 ms (+0.87 ms, 11.8 %) | +0.62 ms (8.4 %) |
| All three | 2,177 | 7.42 ms (135 frames per second) | 7.94 ms (126), +0.52 ms, 7.0 % | 7.93 ms (126), +0.51 ms, 6.9 % | +0.40 ms (5.4 %) |

Single flights differ from one another by ±0.1 to ±0.2 ms in every part, so differences below about 0.15 ms mean nothing: the cannon figures are at that limit, and Low and Medium cannot be told apart. The same route on the build of an hour earlier, which differs only in the direction of gravity, gave +0.55 ms at Low and +0.53 ms at Medium.

**Where the further cost goes.** The module's own time, from its trace on the same route (flown with the build of an hour earlier): 20,114 effects were replaced in those 2,177 frames at a mean of 37.1 µs each at Low and 37.3 µs at Medium, which is 0.34 ms per frame. The first version, measured again the same day, takes 28.7 µs each, 0.27 ms per frame. That time includes the aftermath and the ribbon (386 particles started and 5,850 ribbon links drawn on the route). So about 0.08 ms of the further 0.12 ms is the module shading more layers and drawing sparks and ribbon; the rest is the renderer taking the additional triangles. The missile salvo carries most of it because its explosions gained the most layers (blast, star and tongues) and are the most numerous effect.

**Why Medium costs no more than Low here.** Glare is three blurs at half resolution inside the hot layers' rectangle, and cast light is one triangle over the lights' rectangle with at most sixteen lights; both run only in frames that have a hot layer or a light (3,190 lights were handed over on the route). On this graphics card the frame is limited by the CPU, and both passes fit in time the card had to spare. A slower graphics card, or 3840 × 2160, could show a difference; neither was measured.

**Fired at something close.** A second route (`fx-time-close.txt`) pitches the nose down so that every shot hits the pad a short way in front, where effects are large on screen and drawn from their finest versions. Two flights per level:

| Part | Original | Low | Medium |
| --- | --- | --- | --- |
| IR missiles | 6.69 ms | 7.71 ms (+1.02 ms, 15.2 %) | 7.55 ms (+0.86 ms, 12.8 %) |
| All three | 6.59 ms (152 frames per second) | 7.21 ms (139), +0.62 ms, 9.5 % | 7.18 ms (139), +0.59 ms, 9.0 % |

With two flights per level the idle part of this route differs by up to 0.4 ms between levels, so these figures are good to about ±0.3 ms. They say that close-up fire costs somewhat more than fire at a distance, about a millisecond in a continuous missile salvo, and again that Medium does not cost more than Low.

**The worst case is still a salvo of explosions**, as in the first version: holding the trigger with missiles selected sends a stream of them into a wall, the engine draws several explosion sprites per impact, and each becomes a cluster of billows. Ordinary play, with bursts of fire and explosions at a distance, sits well below the tables.

**Other builds.** On the close capture route, with captures and trace on (so only the module's own time is comparable): the x86-64 player takes 61 to 67 µs per effect and the i686 player 85 µs; the legacy renderer under software OpenGL at 640 × 480 takes 78 to 82 µs. These are higher than the timing route's 37 µs because nearly every effect on that route is close and large, and they are rough: those flights ran while other checks used the machine. The shading does not depend on the renderer.

**Not measured.** No run on the ThinkPad T43 or other old hardware (that testing is deferred to release preparation), none at 3840 × 2160, no separate GPU time, and no frame-time flight of the i686 player or the legacy renderer. The cheapest further gain is still a far version of the explosion billows that faces the viewer ([next work](#limits)).

<a id="performance-first"></a>
### The first version's measurements (13 December 2026, the players installed at 14:08)

Kept as written. "Remastered" is the first version: the eleven fitted meshes without the stronger layers, aftermath, ribbon, glare or cast light.

**How it was measured.** The development desktop (AMD Ryzen 5 3600, NVIDIA GPU with its proprietary driver), the x86-64 player of the [validation](#validation) section, 1920 × 1080 offscreen, every option at its maximum (MSAA 4×, anisotropic 4×, bloom, atmospheric haze, Extreme shadows, Remastered blur, unlocked draw distance, full detail). The game clock advanced a fixed 7 ms per frame and nothing limited the frame rate, so the interval between frames is the full cost of a frame. The route starts Mission 1, takes the chase view and hovers: two seconds idle, then three seconds of continuous fire with the Cannon, the Rockets and the IR missiles in turn, each followed by the time for its effects to finish. Four flights with each setting, in the orders A B B A and B A A B.

| Part of the route | Frames | Original, mean frame | Remastered, mean frame | Difference |
| --- | --- | --- | --- | --- |
| Idle | 286 | 7.27 ms | 7.37 ms | +0.10 ms. Nothing is replaced here, so this is the noise between flights |
| Cannon | 572 | 7.34 ms | 7.57 ms | +0.23 ms (3.2 %) |
| Rockets | 731 | 7.51 ms | 7.78 ms | +0.27 ms (3.7 %) |
| IR missiles | 874 | 7.43 ms | 8.05 ms | +0.62 ms (8.4 %) |
| All three | 2,177 | 7.43 ms (135 frames per second) | 7.84 ms (128) | +0.40 ms (5.4 %) |

Single flights differ from one another by about ±0.2 ms in every part, so the cannon and rocket figures are near the limit of what this method resolves. The module's own time is known exactly from its trace: 20,114 effects were replaced in those 2,177 frames at a mean of 29.5 µs each, 0.27 ms per frame. Most of the measured difference is therefore the shading itself, not the GPU.

**The worst case is a salvo of explosions.** Holding the trigger with missiles selected sends a stream of them into a wall a short way ahead. The engine draws several explosion sprites for every impact, and each becomes a cluster of 25 billows: in the 916 frames that had explosions there were 6.8 at once on average and 19 at most. Explosions were 5,729 of the 20,114 effects but about four fifths of the time, roughly 85 µs each, against 3 to 10 µs for a glow at its middle or far detail. Ordinary play, with bursts of fire and explosions at a distance, sits well below the table.

**Before and after the two cost measures.** The first complete version drew every round layer from its finest mesh and transformed every vertex. On the same route it took 49.4 µs per effect, and the missile part cost +1.09 ms over two flights of each setting. [Detail by size](#detail) and the leaner shading brought that to 29.5 µs and +0.62 ms. On the capture route the same player takes 37.4 µs per effect with the finest detail forced and 24.1 µs choosing by size.

**Other builds.** The i686 player takes 31.3 µs per effect on the capture route where the x86-64 player takes 24.1. The legacy renderer under software OpenGL, at 640 × 480, takes 29.3 µs: the shading does not depend on the renderer.

**Not measured.** No run on the ThinkPad T43 or other old hardware (that testing is deferred to release preparation), none at 3840 × 2160 (more layers use the near version there; the forced-finest figure above is the upper bound for the shading), and no separate GPU time. The cheapest further gain would be a far version of the explosion billows that faces the viewer ([next work](#limits)).

<a id="optimisation-rule"></a>
## How the change meets the optimisation and graphics-feature rule

The [rule of 6 December 2026](DEVELOPMENT.md#optimisation-rule) asks that pictures stay the same, that one path serves every system, and that an effect a system cannot draw is greyed out there rather than substituted.

- **Existing pictures are unchanged.** This is a new, optional effect. With **Original** the player's frames equal those of the player from before this work: 32 differing pixels in 22 captures against the installed player, largest step 1, with identical draw, triangle, packet and shadow counts on every compared frame. Two flights of one player differ by as much (31 pixels of step 1), so nothing beyond the noise between flights was found ([validation](#validation)). The bloom pass and the world's draw order were touched for Medium; with Original or Low none of the new code runs in them, which that comparison covers.
- **Low is one path for every system.** The meshes, the aftermath and the ribbon are shaded on the CPU and sent as untextured additive triangles through the same packet path the original effects use. There is no shader, extension or framebuffer feature to miss, so the full renderer and the legacy renderer down to an OpenGL 1.4 ceiling draw the same thing. That was checked on each ([validation](#validation)).
- **Medium is greyed out where it cannot be drawn.** Glare is part of the selective bloom and cast light is a shader pass over the depth buffer; both need the full renderer. On the legacy renderer the Medium choice is greyed out and skipped in Graphics Setup, a saved Medium falls back at run time to Low, which is the setting the player would get there, and the game logs why. Nothing is substituted: Low on the legacy renderer is the same Low as on the full renderer. The legacy renderer never compiles or runs the cast-light program.
- **A failure in the full renderer turns the affected part off, with a log line**, and never shows something different in its place ([cast light](#cast-light)).
- **No reduced path for older hardware.** [Detail by size](#detail) is one rule for every system: it depends only on how large a layer is on screen. The Legacy template ships `original` because it is the Original preset, not because of the hardware; a player there can choose Low and gets the same meshes.
- **The two rewrites made for the first version were compared by pixels.** The leaner shading against the shading before it, finest detail forced: 414 pixels in 22 captures, largest step 2 of 255 (rounding in the projection). Detail by size against the finest detail: largest step 19, on a few pixels; the cause is the coarser rings, the mean is about one step where a glow is lit, and zoomed crops side by side show no difference ([detail](#detail), [validation](#validation)). That is more than the rule's one-step bound for a rewrite, and it is accepted here because it replaces nothing a player had before and is far below what the eye separates in a glow.
- **Low and Medium are meant to look different from the first version.** The stronger shapes, aftermath, ribbon, glare and cast light are new features asked for by the user, not rewrites of an existing picture, so there is no pixel bound for them against the first version.

**The three later missiles (13 December 2026)** follow the same reasoning, with nothing new in kind:

- **Original is unchanged.** With Original the final player's frames equal the installed player's on four routes that fire these missiles: 30 to 306 differing pixels a route, largest step 1, and identical frame counts ([validation](#validation-missiles)). The module still draws nothing at Original; the new rules run only at Low and Medium.
- **One path for every system.** The new meshes, the tails and the ribbon lines go through the same CPU-shaded additive path as before: flown on the full renderer, at an OpenGL 3.0 ceiling, and on the legacy renderer at its default and at a 1.4 ceiling, with the same effects replaced on each. No shader, texture or extension was added.
- **Levels and settings are untouched.** Nothing was added to Graphics Setup, no key was added, and what is greyed out on the legacy renderer is as it was.
- **The detail versions of the bolt** are one rule for every system, like the others. Their measured difference at the switch size is within the range the first version's versions were accepted at, apart from two figures taken where the discs are under four pixels across ([figures](#bolt-detail)).
- **One picture of the installed version changed on purpose:** the shock ring seen from its own plane, at Low and Medium only ([what and why](#shock-edge)). It is a correction towards the original's picture, not an optimisation, and it does not touch Original.

<a id="validation"></a>
## Validation

<a id="validation-missiles"></a>
### MIS-HYP, MIS-FIRE and MIS-STAR (13 December 2026; installed on 14 December at 09:08)

Run on 13 December 2026 from the uncommitted working tree on `beta-3` (last commit `e4cc9ac`), on top of the installed version's source. **Nothing had been installed or committed when these checks ran, and nobody has played it:** every check is a build, a test or a scripted flight with captured frames. The two players below were installed at 09:08 on 14 December 2026, when the user answered the report of these checks with "yes install"; each then flew the far route at Medium from its installed place with the same counts as in the table ([record (reference)](HISTORICAL-REFERENCES.md#ref-5b0d5d71788b)).

**Builds**, in the project's offline build environment, with no error and no warning on either architecture:

| Player | SHA-256 | In the kit |
| --- | --- | --- |
| x86-64 | `27e821f7476e0fb22d033fdfea88ab2df830e15057bf2d59787c8833b7e70dbe` | `players/wip-64` |
| i686 | `4ffb31274de3512f0d87ef75d5a800bd2e34e82bdeb545d8344c68af289b79f4` | `players/wip-32` |

Each weapon was first checked on earlier builds of this work; the last of those were `750084a4…` (x86-64) and `1e6edd92…` (i686). The coarser versions of the bolt were then redone ([why](#bolt-detail)), both players rebuilt, and every flight in the table below was flown again on the players above.

**CTest**, 141 tests: 133 pass on x86-64 and on i686, and the same eight fail on both as before this work, for want of optional packs or a display (`optional-resource-overrides`, `native-mouse-menu-integration`, `native-mouse-original-hit-testing`, `verified-oem-callback-integration`, `menu-fonts-pack`, `hud-phosphor-art`, `native-haze-pixels`, `native-graphics-capabilities-original`). `weapon-fx` passes on both; what it gained is listed in the [testing guide](TESTING.md).

**Generated files**, run from `gp1` on the final tree, each ending with return code 0:

| Check | Result |
| --- | --- |
| `python3 -B scripts/catalog_weapon_fx.py --check` | 1,299 entries: `BOLT` 102, `BURST_HAZE` 51, `EXHAUST_HAZE` 51, `FIREBALL` 165, `FLASH` 1, `GLOW` 102, `IMPACT_HAZE` 51, `MISSILE_GLOW` 153, `MUZZLE` 52, `PARTICLE` 51, `SHOCK` 10, `SPIKE` 102, `TRACER` 408 |
| The Blender 5.2.3 bake with `-- --check` | “weapon_fx_assets.h matches the .blend”; 3,050,127 bytes, 14,848 vertices, 28,658 triangles |
| `python3 -B scripts/fit_weapon_fx.py --check` | Passes, with the same largest differences as before (0.02, 0.07, 0.10): the fitted explosions did not change |
| `python3 -B scripts/preview_weapon_fx.py --details` | Largest difference between neighbouring detail versions 26 of 255 (the bolt's sheath, on a few pixels), where it was 19 before these meshes ([figures](#bolt-detail)) |

**Flights.** Same disc, Mission 1, same flight tool and settings as [below](#validation-levels): a fixed 7 ms game step, a private home, settings file and saves, silent audio, an offscreen 1920 × 1080 surface, every option at maximum. Each settings file also holds `[DebugKey] Weapons = 48`, and each route opens the [weapons editor](DEBUG-TOOLS.md) and arms the missiles before it fires. The routes, written by the kit's `mkall.py` and `mkmis.py`:

- **The combined routes** `mis-all-far.txt`, `mis-all-close.txt` and `mis-all-side.txt` arm eight rounds of each missile, fire the Cannon and the Rockets briefly, then hold Fire for 1.2 s with MIS-STAR, MIS-FIRE and MIS-HYP in turn (the order Weapon Select gives them), with a capture every 150 ms: 94 captures. Far is the view from behind, firing at the wall ahead; close is that view with the nose pitched down for 230 ms, so the missiles strike the pad a short way in front; side is the outside view from ahead of the craft.
- **The burst route** `fire-burst.txt` fires Firestreaks from behind until one ends in the [larger explosion](#sizes-missiles): 36 captures.
- **One route per weapon and view** (`hyp-`, `fire-`, `star-` with `far`, `side`, `close`), used while each weapon was built.

| Question | Flights | Result |
| --- | --- | --- |
| Are the missiles armed, selected and fired? | Every route | The first capture shows the editor with the rounds set. In the following captures the HUD names MIS-STAR, MIS-FIRE and MIS-HYP in turn and each count falls from 8 as the weapon fires |
| Does **Original** still equal the installed player's? | The four routes at Original: the installed x86-64 player `13ff99f0…` against the final one | Far: 147 differing pixels in 94 captures. Close: 30. Side: 306. Burst: 44 in 36 captures. Largest step 1 everywhere, which is the noise between two flights. Draws, triangles, packets and shadow counts are identical on every compared frame (5,027, 5,120, 5,040 and 2,263) |
| The same on **i686** | Far route: the final i686 player against the installed x86-64 player. Burst route: against the installed i686 player `c993d788…`, and the final player a second time | Far: 169 pixels, largest step 1. Burst: 37 pixels of step 1 in the captures before the explosion. In the twelve captures of the explosion the flat debris lies differently in any two i686 flights (2,749 pixels between two flights of the same build), so those cannot be compared by pixels; the frame counts are identical on all 2,276 frames |
| Low and Medium, fired at a distance | Far route: Low, Medium | No error line. 14,053 effects replaced, 377 particles, 2,381 ribbon links and tails; Medium handed over 1,806 lights |
| Close in front | Close route: Low, Medium | No error line. 12,029 effects, 377 particles, 403 links; 1,753 lights at Medium |
| From the side | Side route: Low, Medium | No error line. 4,004 effects, 633 links; 120 lights at Medium |
| The Firestreak's larger explosion | Burst route: Low, Medium | No error line. 8,039 effects, among them 85 draws of the shock ring, 594 of thrown stars and 2,478 of glows; 214 particles; 2,979 links and tails; 1,206 lights at Medium |
| **i686** | Far and burst routes at Original, Low and Medium | No error line. The same counts as x86-64 (14,053 and 8,039 effects, 1,806 and 1,206 lights). Crops of Low and Medium look the same as x86-64's |
| **Medium at `OpenGLVersion = 3.0`**, with 4× multisampling and with `AntiAliasing = off` | Far and burst routes | Cast light set up with `samples=4` and `samples=0`; the same counts and lights; no error line; every capture written; pictures as at the full version. The flight tool prints FAILED for these, because it expects the GPU shadow backend and at this ceiling the shadows run on the CPU, as in the earlier version's flights |
| **Legacy renderer** (640 × 480, Mesa software OpenGL, on a private virtual display) | Far route: Original, Low and Medium at the default (support tier 2.1), Low and Medium at `OpenGLVersion = 1.4`. Burst route: Low at both | All seven ended with return code 0, every capture and no error line. Low replaced 14,050 effects with 377 particles and 2,381 links at both ceilings. Medium logged `[effects] Effects = medium needs the full renderer; the legacy renderer runs low` and ran at level 1 with the same totals. In the burst route's legacy flights no Firestreak ended in the larger explosion (no ring, no thrown bits; 6,015 effects) |
| Is the IR missile's burst the same explosion? | The earlier capture route `fx-all-chase.txt` at Low with the draw trace | It draws the firecloud and the shock ring, and none of the thrown glows or stars or the large cloud in the 987 ms the route records after it |

**What the captures show**, Original beside Low and Medium:

- **MIS-HYP.** From behind, the beam has the original's width and length with a white-yellow heart; it is greener than the original, which has a blue fringe ([why](#colour-key)). From the side it is a string of round green glows on a thin bright line, where the original is the string of glows alone. The hit is the Rockets' flash and fireballs. No change of detail version is visible along the beam.
- **MIS-FIRE.** The launch puff, the engine's own purple tint and the blue flame are as the original's. The violet glows match in size and colour and are joined by a soft violet ribbon. In the larger explosion the thrown bits are dots and stars with short tails, the big cloud boils, and the shock ring is a thin line seen from the craft's height.
- **MIS-STAR.** Eight blue flames spread and each grows a blue bolt of the original's length; from the side each bolt has the thin bright line through its glows. On the far wall the bursts look like the original's: a white ball with blue streaks, then fireballs.
- **The weakest picture is a Starburst bursting on the pad close in front.** Eight flashes, eight domes and their fireballs lie over one another, and at Low and Medium they add up to a solid white ball several hundred pixels across, where the original, whose flat sprites are cut off by the pad, shows a wispy blue-white haze. Summed over the eight captures of the bursts on that route, Low adds about 1.7 times the light the original adds (a low figure, because full white hides the rest), and three to five times as many pixels reach full white. The same holds for any effect close in front, as the first three weapons showed, but eight at once make it plain.
- **The legacy renderer** at Low draws all three missiles' effects in full colour. At Original it draws the original glows very dimly, as it does for the IR missile: the known [legacy glow item (reference)](HISTORICAL-REFERENCES.md#ref-8d754bd6628b).

**Not checked.** No play test, and nothing watched in motion. These missiles were only fired in Mission 1, at its walls and pad, from the player's craft; not at the targets of the missions that issue them and not by other craft. Not the cockpit view. Sizes were compared with the original's packets on the earlier builds of this work ([table](#sizes-missiles)) and by eye on the final ones. Medium was run at an OpenGL 3.0 ceiling on a driver that offers more, not on a driver that stops there; the legacy pictures are from software OpenGL; no real old hardware. What decides a Firestreak's larger explosion was not established. Whether another weapon draws the bolt shapes was not checked.

<a id="validation-levels"></a>
### The Effects levels' checks (13 December 2026, the players installed at 17:56)

Kept as written.

All of this was run on 13 December 2026 from the uncommitted working tree on `beta-3` (last commit `e4cc9ac`). **Nobody has played it yet:** every check below is a build, a test or a scripted flight with captured frames, and build success is not visual acceptance. These players were installed at 17:56 the same day, when the user answered the report of these checks with "install" ([record (reference)](HISTORICAL-REFERENCES.md#ref-70b55974cae9)).

**Builds.** Both players were built in the project's offline build environment, with no error and no warning on either architecture.

| Player | SHA-256 |
| --- | --- |
| x86-64, final (in the kit as `players/fx2-64`) | `13ff99f0bff8d141317875535952b4206ed3bb6ac7ce8be0173e2e24f145b16d` |
| i686, final (`players/fx2-32`) | `c993d78851cfc6fa389ec3a12ae9e8a0d2ad40ff7ee2e6b2989d4d39570d67f9` |
| x86-64, an hour earlier: the same source with gravity the wrong way ([aftermath](#aftermath)) | `c8caf300298e87027592fb9f2e9920fb485dfeb959d7d66c9decb39177a29224` |
| x86-64, the first version, installed at 14:08 (`players/fx-64`) | `aa71814d7147949d772bb006706c1f14c0f40675cba35153da2d10adcb002181` |
| i686, the first version, installed at 14:08 | `27eb81e90e4fa9df7e58268ebdee85ec85ad06dd1c8e8d19683886dbdadb2a25` |

A rebuild of unchanged source reproduced both final players byte for byte.

**Tests.** CTest on the final source, both architectures: 133 of 141 pass. The eight that do not are the same eight as without this work; they need optional packs or a display (`optional-resource-overrides`, `native-mouse-menu-integration`, `native-mouse-original-hit-testing`, `verified-oem-callback-integration`, `menu-fonts-pack`, `hud-phosphor-art`, `native-haze-pixels`, `native-graphics-capabilities-original`). Four tests cover this work:

- `weapon-fx` ([tests/weapon_fx.c](../tests/weapon_fx.c)), with a stand-in renderer, engine view and guest memory. Beyond the first version's cases ([below](#validation-first)) it now checks:
  - **Levels.** Low draws with the ordinary bloom gains, asks the renderer for nothing and hands it no light; Medium draws a hot layer with the raised gain and switches the renderer's glare and cast light on; a level above 2 is Medium; Original switches both off and draws nothing of any of it, also with an aftermath still alive.
  - **Cast light.** An effect's light stands where the effect does, in a warm colour, and is handed over once per frame after the world; effects in one place share a light; more lights than the renderer takes are cut to its sixteen; a renderer whose pass failed is handed nothing.
  - **Aftermath.** A cannon hit starts ten particles once however often the engine draws the hit, and again when the same place is hit later; an explosion's shapes start one set of thirteen; a rocket's flash fourteen. Sparks fly outward, end, and leave the hot spot; a paused clock holds everything still; a clock that jumps or goes back clears everything; the frontend draws none; a refused draw is skipped.
  - **Gravity.** A hit on a floor, with the transform Mission 1's pad gives it, throws its sparks up, and after a quarter of a second some have fallen past the floor. Built with the sign reversed, this case fails.
  - **Ribbon.** One glow is no trail; four glows one drop apart make three links with a bloom gain below 1; a glow too far away is not joined.
- `native-graphics-settings` ([tests/graphics_settings.c](../tests/graphics_settings.c)): the Effects row and its three values, the preset values, a file without the key, the earlier key and its mapping, an explicit `Effects` beside the earlier key, a value that does not exist, and the legacy renderer: defaults and presets give Low there, Medium cannot be stepped to, and a saved Medium is kept, shown as unavailable and steps down to Low.
- `native-configuration` ([tests/config.c](../tests/config.c)): the startup report lists `Effects` as active and the earlier key as retired, once each.
- `native-shadow-live` ([tests/native_shadow_live.c](../tests/native_shadow_live.c)) links the world-complete step that now also applies the cast light.

**Generated files**, run from `gp1`:

| Check | Result |
| --- | --- |
| `python3 -B scripts/catalog_weapon_fx.py --check` | 891 entries, unchanged |
| The Blender bake with `-- --check` | “weapon_fx_assets.h matches the .blend” |
| `python3 -B scripts/fit_weapon_fx.py --check` | Passes. Largest differences from the original frames: lit area 0.02 and hot area 0.07 of the half-width (limit 0.08), middle 0.10 of full brightness (limit 0.12). The added layers are left out of the fit ([stronger shapes](#stronger)) |
| `python3 -B scripts/preview_weapon_fx.py --details` | Largest difference between neighbouring detail versions 19 of 255, as in the first version |

**Flights.** Disc: English PC OEM v1.19.2 prepared image `26102bf8…`, Mission 1. Each flight is `scripts/bench_shadows.py run … --step-ms 7` with a private home, settings file and saves, silent audio and an offscreen 1920 × 1080 surface, driven by a key route, with every option at its maximum unless a row says otherwise. The wrappers, routes, captures and comparison scripts are in the ignored `gp1/.local/weapon-fx-20261213/`. All flights are of the final players except where a row names another.

The **close route** (`fx-close2-chase.txt`) was written for this version: Mission 1's start, the view from behind, the nose pitched down for 230 ms so that the pad lies a short way in front, then each weapon fired at it with ten captures apiece. The **capture route** is the first version's, firing at the far wall.

| Question | Flights | Result |
| --- | --- | --- |
| Does **Original** still equal the player before? | Capture route, 22 captures: the installed 14:08 player with `WeaponEffects = original` against the final player with `Effects = original`, and the final player against itself | 32 differing pixels in all, largest step 1; draws, triangles, packets and shadow counts identical on all 1,939 compared frames. Two flights of the final player differ by 31 pixels of step 1, so that is the noise between flights. The 14:08 player's Original was compared with the player before all of this work in the same way ([below](#validation-first)) |
| Do Low and Medium look right close up? | Close route: Original, Low, Medium | No error line. Medium replaced 4,012 effects and started 130 particles, 158 ribbon links and 667 lights. In the crops: a cannon hit is a pink-white pop with sparks flying off it where the original shows a white starburst; the rocket's flash has rays and a star flare over an orange fireball; explosions have billows, embers around them and a shock ring; at Medium the pad around a hit or an explosion is lit in the effect's colour. Colours are the original's |
| Is the missile's trail one trail? | Side-view route, Low and Medium | The glows are joined by a red ribbon from the missile back. The ribbon was softened after the first pictures of it, where it read as a solid bar |
| Views | Capture route in the chase view at Low and Medium, and in the cockpit view at Medium | 6,014 effects replaced in the chase view (177 particles, 1,414 ribbon links, 1,155 lights at Medium and none at Low), 6,008 in the cockpit view; no failure |
| Medium at an **OpenGL 3.0 ceiling** | Close route with `OpenGLVersion = 3.0`, with 4× multisampling and with anti-aliasing off | `feature_level=3.0`; `[effects] Cast light 1920x1080 samples=4` and `samples=0`; 667 lights; no error line; the pad is lit as in the unrestricted flight. The flight tool prints FAILED for both, for a reason that has nothing to do with effects: at that ceiling the shadows run on the CPU, and the tool expects the GPU shadows at these settings |
| Medium with **Bloom off** | Close route, an earlier build of this version (before the last tuning of the cannon hit) | The meshes, the aftermath and the cast light draw; there is no glare |
| **Legacy renderer** | Close route in a 640 × 480 window on a private virtual display with Mesa's software OpenGL: Original, Low and Medium at the default (`support_tier=2.1`), Low and Medium at `OpenGLVersion = 1.4` (`support_tier=1.4`) | Every flight ended normally with its 31 captures and no error line. Low replaced 4,015 effects with 130 particles and 165 ribbon links. With Medium the game logged `[effects] Effects = medium needs the full renderer; the legacy renderer runs low` once and the run has the same totals at level 1, with no light; its pictures equal Low's. Pop, sparks, rays, embers and shock ring draw as on the full renderer |
| **i686** player | Close route at Medium | 4,012 effects replaced, 130 particles, 158 links, 667 lights, no error line; the pictures match the x86-64 player's by eye |
| Which way is down? | Close route at Low with `GP_WEAPON_FX_TRACE=2` | Muzzle flash at Y 35,475 to 35,797; hits on the pad at Y 24,465 to 24,575 with the normal +Y. So +Y is up ([aftermath](#aftermath)) |
| What does it cost? | Timing routes, four flights per level | [Performance](#performance) |
| Do the installed players run it? | After the install: the capture route at Medium with each installed player, started from its installed place (`inst2-64`, `inst2-32`) | 6,014 effects replaced on each, 177 particles, 1,414 ribbon links, 1,155 lights, no error line, the same layers by detail as the kit's flight (1,982 near, 8,533 middle, 7,569 far) |

**Limits of these checks.**

- No play test in a real window and no judgement by a person in motion. The look was judged from still captures; how the sparks and embers move was not watched, only where they are in stills and what the unit test says of their direction.
- Medium was run at an OpenGL 3.0 ceiling on a driver that offers 4.6. No driver that stops at 3.0 or 3.1 was used, and no AMD or Intel driver.
- No real old hardware. The legacy pictures come from software OpenGL, which is slow but exact.
- Two flights of the same route do not always start the mission at the same game clock (here up to 3.4 s apart), and moving things then sit in different places. Sparks and embers are also seeded from the game clock. Pixel comparisons were therefore made only for Original, on a still scene; Low and Medium were compared by eye.
- The legacy pictures are taken from the virtual display's framebuffer, not from the game ([first version](#validation-first)), so they are not frame-exact.

<a id="validation-first"></a>
### The first version's checks (13 December 2026, the players installed at 14:08)

Kept as written for the first version, **Weapon Effects: Original or Remastered**. "Remastered" there is the eleven fitted meshes without the stronger layers, aftermath, ribbon, glare or cast light; "the installed player" is the one from before all of this work, `a31b28f0…`; "the final player" is the first version's, `aa71814d…`.

**Builds.** Both players were built in the project's offline build environment.

| Player | SHA-256 |
| --- | --- |
| x86-64, final | `aa71814d7147949d772bb006706c1f14c0f40675cba35153da2d10adcb002181` |
| i686, final | `27eb81e90e4fa9df7e58268ebdee85ec85ad06dd1c8e8d19683886dbdadb2a25` |
| x86-64, earlier the same day (finest detail only, before the leaner shading) | `8a6795475d30d4f57268b6fbd61953bec0a0e5993cdc21a65e868c6c76001276` |
| x86-64, the installed player from before this change | `a31b28f06897f518aa0a0e60656f53247d2080d0f19b21da0aabacc1d4e5ab7d` |

No warning comes from the new or changed files on either architecture.

**Tests.** CTest on both architectures: 133 of 141 pass. The eight that do not are the same eight as without this change; they need optional packs or a display (`optional-resource-overrides`, `native-mouse-menu-integration`, `native-mouse-original-hit-testing`, `verified-oem-callback-integration`, `menu-fonts-pack`, `hud-phosphor-art`, `native-haze-pixels`, `native-graphics-capabilities-original`). Two tests cover this change:

- `weapon-fx` ([tests/weapon_fx.c](../tests/weapon_fx.c)) is new. With a stand-in renderer, engine view and guest memory it checks the generated tables (catalogue sorted and matchable, palettes, every detail version the same effect within the runtime's limits) and the rules: Original draws nothing and holds nothing; Remastered draws additive, depth-tested triangles without depth writes and then holds the original; an unknown shape, a menu frame and a draw after the world are left alone; a renderer failure leaves the original to draw; nested parts stay held; the three uses of the glow shape; size and place on and off the view axis; behind the camera; the near-plane cut; Gamma Correction; detail by size and `GP_WEAPON_FX_DETAIL`; no unused vertices; and switching back to Original.
- `native-graphics-settings` ([tests/graphics_settings.c](../tests/graphics_settings.c)) now also checks the preset values, the rule for a file without the key, that an explicit value wins, that stepping the row makes the preset Custom, and that the row is never disabled.

**Generated files.** `python3 -B scripts/catalog_weapon_fx.py --check` (891 entries), the Blender bake with `-- --check` (“weapon_fx_assets.h matches the .blend”) and `python3 -B scripts/fit_weapon_fx.py --check` all pass.

**Flights.** Disc: English PC OEM v1.19.2 prepared image `26102bf8…`, Mission 1. Each flight is `scripts/bench_shadows.py run … --step-ms 7` with a private home, settings file and saves, silent audio and an offscreen 1920 × 1080 surface, driven by a key route; the wrapper, routes, captures and comparison scripts are in the ignored `gp1/.local/weapon-fx-20261213/`. The settings are those of the [performance](#performance) section unless a row says otherwise. Captures are compared outside the frame-rate counter.

| Question | Flights | Result |
| --- | --- | --- |
| Does **Original** equal the player before the change? | Capture route in the chase view (22 captures of all three weapons), installed player against the final player with `WeaponEffects = original` | 34 differing pixels, largest step 1. Draws, triangles, packets and shadow counts identical on all 1,943 compared frames. With the earlier build on the side-view route: 62 pixels of step 1 in 24 captures, 101 frames identical |
| Is the muzzle flash kept either way? | Side-view route, one capture per frame around a shot | The capture on the flash frame shows the original flash in the installed player and with Original, and the 3D flash with Remastered; the frames before and after show none |
| Do the meshes look right? | Chase, side, cockpit and missile side-view routes, earlier build | Crops reviewed against the installed player's: tracers, flash, impacts, launch puff, rocket flash, fireballs, missile flame, trail, firecloud and shock ring match the original's size, place and colour, with smooth shapes where the original shows texels. Fireball centres measure (255, 255, 154) and (255, 255, 105) where the original's are (255, 244, 218) and (255, 255, 200): slightly yellower |
| Does flying through a glow work? | Cockpit-view route, final player | 6,008 effects replaced, no failure. The missile's launch glow washes over the view and is cut at the near plane without stray triangles |
| Do the installed players run it? | Chase route with each installed player, started from its installed place (`inst-64`, `inst-32`) | 6,014 effects replaced on each, no failure, the same layers by detail as the kit's flight |
| Is the leaner shading the same picture? | Capture route, earlier build against the final player with `GP_WEAPON_FX_DETAIL=0` | 414 differing pixels in 22 captures, largest step 2 |
| What does detail by size change? | Final player, `GP_WEAPON_FX_DETAIL=0` against detail by size, capture route and side-view route | Chase: 106,083 of 45.6 million pixels differ, largest step 19; in the most affected capture 20,726 differ, 2,921 by more than 4 steps and 19 by more than 8. Side view: 8,908 pixels, largest step 16. Zoomed crops side by side show no visible difference. 1,231 layers were drawn near, 5,223 middle and 6,377 far |
| Lower Animated Textures tier | `AnimatedTextures = low` | 6,014 effects replaced, no failure. That tier draws no flash or shock-ring shapes and more explosion shapes; all were replaced |
| Gamma Correction | `GammaCorrection = +4` | No failure; the palettes follow the level |
| Original preset values (no bloom, no anti-aliasing, nearest filtering) | Original against Remastered, earlier build | The glows match closely without bloom as well |
| i686 player | Capture route | 6,014 effects replaced, no failure; the pictures match the x86-64 player's by eye (the two flights' clocks differ, see below) |
| Legacy renderer, OpenGL 1.4 ceiling | Final player in a 640 × 480 window on a private X display with Mesa's software OpenGL (`feature_level=1.4`) | 6,008 effects replaced, no failure. Tracer, explosions and glows draw additive, depth-tested and smooth. With the earlier build the measurement trace showed the original's packets held back and the same screen box for both (281,187 to 324,231 against 281.0,186.6 to 324.3,231.1) |
| Legacy renderer on the NVIDIA driver | Earlier build, offscreen | 6,008 effects replaced without error. No pictures: the capture step cannot read a legacy frame offscreen |

**Limits of these checks.**

- No play test in a real window and no judgement by a person in motion; the look was judged from still captures.
- No real old hardware. The legacy pictures come from software OpenGL, which is slow but exact.
- Two flights of the same route do not always start the mission at the same game clock (the loading phase differs by up to a few hundred milliseconds of game time), and moving things then sit in different places. Pixel comparisons were made only between flights whose clocks coincide or on still scenes; where they did not coincide (the i686 flight, and the side-view route across the two builds) the comparison is by eye.
- The capture step of the flight tool cannot read frames from the legacy renderer offscreen (`gp_render_read_rgb` fails with OpenGL error 0x502). The legacy pictures were taken from the virtual display's framebuffer instead, which is not frame-exact. The tool now logs the reason when a capture fails ([bench_input.c](../src/bench_input.c)).

<a id="limits"></a>
## Limits and next work

- **Six weapons so far** (13 December 2026: Cannon, MIS-IR, MIS-HYP, MIS-FIRE, MIS-STAR, Rockets; *until that day this item read "Mission 1's weapons only"*). The editor's remaining rows (BOMBLETS, FOAM, BMB-1000, BMB-500, BEACON, PLASMA, LASER, EPP, WINGMEN, DROPBOMB, SUPPLIES), smoke trails, the engine glows of craft and scenery animations still draw as the original draws them. Where those are used the two styles will be seen together until their effects are added to the catalogue and given meshes. The setting is named Effects because it is meant to grow to all of them.
- **The three later missiles were only ever fired in Mission 1**, armed with the weapons editor, at its walls and its pad. They were not seen in the missions that issue them, against the targets they are meant for, or fired by other craft.
- **The hypervelocity bolt has no blue fringe.** Original shows one, from the glow texture's blue colour key being filtered into its rim; the mesh uses the texture's own green ([why](#colour-key)). Side by side the Original bolt is mintier with a blue edge and the Remastered one greener with a white-yellow heart. The same holds, less visibly, for the blue bolt and the violet glows.
- **Close in front, a Starburst's eight bursts add up to a white ball.** Each burst is a flash, a dome and fireballs; eight of them a short way ahead overlap into a solid white ball several hundred pixels across at Low and Medium, where the original's flat sprites, cut off by the ground, show a wispier blue-white haze ([validation](#validation-missiles), [video](#video-missiles)). At a distance the bursts match the original closely. Dimming the flash where several lie together would be the cure; it waits for a play test.
- **A bolt passing right by the camera shows its filament.** When a Starburst submunition flies past the outside camera, the original floods the view with blue haze for two or three frames; Low and Medium show the same haze with a sharp white line across it. It is in the original's colours and the engine's place and time, and it is the single picture that differs most from the original ([video](#video-missiles)).
- **The bolt shapes may be used by another weapon.** `GpNewLaserGreen` and `GpNewLaserBlue` are named after a laser. If the LASER weapon, or a craft's weapon, draws them, it is drawn as the bolt mesh too, by the same two rules (standing alone: shrinking; as a part: on the game clock). Not checked.
- **The Firestreak's larger explosion is understood only as far as it was seen**: in one route, and not in the others ([measurements](#sizes-missiles)). If the thrown glows and stars belong to the explosion of whatever is hit, other weapons will throw them too, and they get the same motes and tails. That would be right, but it was not looked at.
- **The Rockets' own engine glow is still the original sprite**: `GpGlowmhy`, pink, under `GpMisHypr`. Found with trace level 4 while cataloguing the hypervelocity missile, which uses the same model; the Rockets' work of the first version did not include it. It is the next shape to add.
- **The bolt changes detail late.** Its discs and sheath are judged by the bolt's length, not a disc's radius, so a bolt whose discs are 30 pixels across is still drawn from the finest version. This costs time, not looks ([performance](#performance-missiles)). A per-layer size for the detail choice would fix it.
- **The coarser bolt and mote differ more from the finer ones than the earlier meshes do** in the `--details` measure (means up to 3.7 of 255 where the earlier ones stay under 2.7; [the figures](#bolt-detail)). At those sizes the bolt's discs are under four pixels across. No change of version was visible in the flights' captures; nobody has looked for it in motion.
- **A thrown bit has no tail on its first frame**, and the tail follows the engine's motion one frame behind.
- **No High level yet.** The user plans one; nothing is reserved for it in the code beyond the level number.
- **Two things around a launch are the original's at every level:** the purple or red tint the engine puts on nearby walls, and the large translucent discs around a missile leaving the rail. The discs have hard, blocky edges next to the new meshes. They are a shape the catalogue does not hold yet.
- **Sparks, embers and cast light ignore walls.** A spark thrown at a wall disappears into it; a light reaches a surface behind a building if it is within its reach ([aftermath](#aftermath), [cast light](#cast-light)).
- **The ribbon joins neighbours by distance.** Glows of two missiles that fly closer together than their glows are spaced (about 9,375 units) can be joined across the two trails. Not seen in the flights, which fire one missile or two well apart; not tested further. *Since 13 December 2026 this can only happen between missiles of one kind: each kind's trail is its own line ([ribbon](#ribbon)).*
- **No muzzle flash from the cockpit**, as in the original: the craft model is not drawn there ([muzzle flash](#muzzle-flash)).
- **Spheres stretch towards the screen edge** by at most 1 / cos of the angle from the view axis, where the original sprites stay square ([shading](#shading)).
- **The cannon tracer is wider and much brighter than the original.** Measured in the [first comparison video](#video-first)'s 4K frames on 13 December 2026, the first version's tracer added 1.55 to 1.62 times the original's light in the side view and 1.28 times from behind, most visibly in the red tail. The tracer's size was matched by its screen box ([measurements](#sizes)), not by its light. Its mesh was left as it is when the effects were made stronger; with Medium's glare on its core it now adds 2.2 to 2.3 times the original's light ([second video](#video)). It is the effect furthest from the original's look and the first candidate for tuning after a play test.
- **The firecloud's first frames are brighter in the middle** than the original's ([fit](#fit)), and fireball centres are slightly yellower.
- **Explosions carry most of the cost** ([performance](#performance)). Their billows have one detail version. A far version in which each billow is a small fan turned to the viewer, as the orbs are, would cut distant explosions to about a quarter; it needs per-billow centres in the baked data and in `emit()`.
- **Seen on the way, not part of this change and not investigated:** on the legacy renderer the original glow sprite `GpGlowmaa` draws much dimmer than on the full renderer (Original-setting captures at an OpenGL 1.4 ceiling under software OpenGL). The new glows there have the full renderer's brightness. Since 13 December 2026 this is a [roadmap item (reference)](HISTORICAL-REFERENCES.md#ref-8d754bd6628b).
- **Next, by gain:** a play test by the user of Low and Medium in motion; tuning from that; the remaining weapons in the editor's order, BOMBLETS next (find the shapes with `GP_WEAPON_FX_TRACE=4`, add them to the catalogue, measure them with level 3, author the meshes), the Rockets' engine glow and the launch discs; a High level; the far billows; smoke. *(Before the missiles' work this read: the remaining weapons mission by mission, catalogued with level 2.)*

<a id="history"></a>
## History

- **5 November 2026.** A first replacement of the weapon effects was built and withdrawn the same day at the user's request; the [rollback record](WEAPON-EFFECTS-REVERT-20261105.md) and the [source study of the original effects](EFFECTS-STUDY-20261105.md) from that day remain as they were written. That attempt added replacement emitters with their own renderer and engine hooks, a shortcut key and settings. The present work shares nothing with it: it replaces the picture of each original shape at the moment the engine draws it and leaves the engine's own effect logic alone.
- **13 December 2026, first version.** **Weapon Effects: Original or Remastered** (`[Graphics] WeaponEffects`): eleven meshes fitted to the original's size, colour and brightness, on every renderer. Installed in both players at 14:08. A [comparison video](#video-first) was made from it.
- **13 December 2026, this version.** The user found the first version "a subtle enhancement" and asked how it could be more impressive without losing the original look. Five measures were proposed in order of gain (stronger shapes, glare, light on the surroundings, aftermath, missile ribbon) and all five were asked for, with the setting renamed **Effects** and given the levels Original, Low and Medium. Low holds everything the legacy renderer can draw; Medium holds the rest. Built for both architectures and checked with tests and scripted flights the same day, with a [second comparison video](#video) and new [frame-time figures](#performance); not installed and not committed when this was written. Installed in both players at 17:56 the same day at the user's request.
- **13 December 2026, MIS-HYP, MIS-FIRE and MIS-STAR.** The user asked for the effects of the next three weapons in the weapons editor's order, in the pattern of the first three, each finished and checked before the next. Added: four catalogue kinds and two glow variants (1,299 entries), the `bolt` and `mote` meshes and six palettes, each missile's flame in its own colour, tails behind thrown bits, a ribbon per kind of trail, the burst dome, trace level 4, and the `outside` layer flag. No new setting and no change to the levels. One effect of the earlier work changed: the [shock ring seen edge-on](#shock-edge). Built for both architectures and checked with tests and scripted flights, with [frame-time figures](#performance-missiles) and a [third comparison video](#video-missiles); not installed and not committed when this was written. Installed in both players at 09:08 on 14 December 2026 at the user's request ([record (reference)](HISTORICAL-REFERENCES.md#ref-5b0d5d71788b)).
