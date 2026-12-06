# Map-anchored haze implementation and difficulty

Date: 2026-11-06. This report preserves the pre-implementation investigation
and proposal. The subsequent [world-atmosphere implementation](WORLD-HAZE-20261106.md)
is now installed: a single active-dome profile uses original RGB and density
increasing with altitude. The study itself changed no renderer or saved settings;
its proposal language and estimates below are historical.

G-Police can support haze anchored to map locations without a full map editor.
The recommended first implementation is a height-dependent atmosphere applied
to world surfaces, with a matching background. The user clarified that domes load on entry and are not visible through gates.
Separate per-dome atmospheres therefore need only the active dome, substantially
reducing the regional implementation scope.
The main work is renderer integration and defining atmospheric boundaries, rather
than modifying the shipped level geometry.

## Current behaviour and the colour question

The existing Haze effect is a projected coloured gradient. Original routine
`451430` calculates its screen coverage and attenuation, selects a region record,
and passes the colour to the gradient submission. This is not a density field
occupying a volume of air. The [current guide](HAZE-LENSFLARE.md) describes the
restored capability and original drawing path.

The drawing routine selects the **player's region**, through player `531314`,
its `+38` object and that object's `+28` index. It then reads the selected GRD
region's bytes `+16`, `+17` and `+18`. A detached camera therefore does not
independently select the atmosphere of the location it is viewing. This is a
source-supported explanation for an apparent mismatch; it is not a reproduction
of every colour change the user has observed.

A fresh read-only extraction of the original, mission-selected GRD resources
found these stored RGB values in **each of Missions 1, 2 and 4**:

| Region index | Stored RGB | Base colour |
| --- | --- | --- |
| 0 | 0, 0, 0 | Black |
| 1 | 64, 0, 0 | Dark red |
| 2 | 51, 51, 0 | Olive/yellow |
| 3 | 64, 0, 0 | Dark red |
| 4 | 0, 51, 51 | Cyan/teal |
| 5 | 64, 0, 0 | Dark red |
| 6 | 64, 0, 0 | Dark red |

These are zero-based internal region indices, not mission numbers. They are raw
source bytes, not measured screenshot colours. The drawing path scales them
before display. The variation therefore has a demonstrated authored-data source;
there is no random colour selection in the inspected haze drawing routine.
This corrects the earlier uncertainty about whether any base colour exists in
the shipped maps. It does not establish that no other code can ever modify the
records: a complete runtime write watch was not performed. A claim that the
colour is randomly regenerated on every load is unsupported by this evidence.

The extraction uses the existing bounded campaign resource reader. Record
locations, payload hashes, region offsets and RGB values are preserved in
[evidence/haze-map-study-20261106.json (reference)](HISTORICAL-REFERENCES.md#ref-8d6a0c0d943f).
The earlier map atlas labels the packed word at `+16` as `flags_10`; that generic
label must not obscure the now-established RGB meaning of its first three bytes.
The fourth byte is not classified here. Historical atlas evidence is unchanged.

## What detaching haze means

All graphics ultimately pass through a camera. The desired change is to make
atmosphere parameters depend on world coordinates and actual viewing paths,
rather than the upper part of the display or the player's region alone.
A fixed-height layer should stay at that height as the camera banks or pitches.
Near objects should remain relatively clear; distant objects viewed through
more haze should lose contrast and approach the atmospheric colour.

| Option | What it achieves | Difficulty | Authoring requirement |
| --- | --- | --- | --- |
| World-oriented horizon | Background follows world elevation instead of screen height; surfaces remain unchanged | Low to moderate | None |
| Height/distance atmosphere | Geometry fades according to distance through a world-height density profile | Moderate | A small settings table |
| Active-dome atmosphere / optional bounded volume | Each loaded dome owns its haze; optional finite limits or local pockets | Moderate; complex local exclusions add work | Per-dome settings; inspector if needed |
| Detailed moving volumetric clouds and light shafts | Local density variation and lighting within the air | Very high relative to this request | Additional assets/tools and performance work |

A world-oriented background can fix orientation without providing map atmosphere.
A constant distance fade can establish the rendering path, but remains a uniform
medium around the observer. Height dependence and, eventually, bounded regions
supply the stronger spatial anchoring requested.

## Expanded comparison: appearance, implementation and cost

These approaches are composable. Height/distance describes a density model;
bounded volumes describe where that model exists; detailed volumetrics describe
spatial variation and how lights illuminate it. A bounded dome can contain simple
height fog, moving clouds, or both. Light shafts can illuminate smooth fog without
clouds, and moving clouds can exist without light shafts. The third option bundles
two substantial features, not one mandatory next step.

### Height/distance atmosphere

**Visible result.** Think of a smooth layer of coloured smog across the city.
Nearby buildings remain crisp, while distant streets and aircraft gradually lose
contrast. A height profile can concentrate haze near the ground or in an elevated
band. Flying out of that band produces clearer local visibility; looking down
through it still obscures the streets below. Banking rotates the view of the
layer instead of keeping the coloured band attached to the top of the screen.
There are no individually recognisable clouds, rolling wisps or shadowed beams.

**Implementation.** Define density as a function of world height. Integrate it
along the camera-to-surface segment and use the resulting transmittance to blend
surface and atmospheric colour. For a uniform layer or exponential height profile,
this can be analytic. The implementation needs stable handling of near-horizontal
rays, near-zero density, world-unit scaling and long distances. A view-ray distance
is preferable to simply using forward depth: rotating toward an object should not
change its attenuation merely because it moved towards the edge of the screen.

A few uniforms and shader arithmetic can suffice for the basic density model.
Camera/world reconstruction, valid draw classification and the existing fog input
still need integration. A compatible background fills rays without a surface.
Global height fog also exists in interiors at matching heights unless explicitly
excluded: depth hides material behind walls, but does not remove fog between the
camera and a nearby wall. It cannot automatically recognise a sealed tunnel.

**Authoring and cost.** Colour, density, base height and falloff are enough to
start. This is the least expensive model in expected implementation and GPU cost,
although draw coverage and transparency still affect actual timing. A uniform
world-wide profile does not require spatial volume lookup or 3D density textures.
With one dome visible at a time, changing the atmosphere profile at scene
activation is sufficient for distinct dome colours. Explicit bounds add local
spatial control, rather than being required solely to distinguish domes.

### Bounded regional volumes — revised for dome loading

**Scope correction.** The user confirms that domes are unloaded until entered
and are not visible through gates. The previous comparison assumed simultaneous
views into neighbouring domes. That assumption does not describe current gameplay.
This revision uses the user's stated loading behaviour; no new runtime loading
trace was performed. Multi-dome ray integration is a future requirement only if
cross-gate rendering is introduced.

**Visible result.** Each loaded dome gets its own stable colour, density and
world-height profile. An olive dome can have low smog while a red dome has a
higher or thinner layer. Changing the view does not move that layer or choose a
new colour. Entering another dome activates its atmosphere with its scene; no
unloaded destination needs to be rendered or hazed. Compared with height/distance
atmosphere, the immediate difference is per-dome parameter ownership and lifecycle,
not a more elaborate visual effect. Identical parameters produce the same image
when the viewing segment remains inside the atmosphere's bounds.

**Recommended minimum.** Implement one active dome atmosphere using the same
analytic height/distance shader. Select the profile from the scene that is loaded
and being drawn, and switch it at the confirmed scene-activation boundary. Do not
blindly use the player's region index if that changes before the new scene is
ready. Resolve raw region data into owned parameters rather than retain pointers
to unloaded resource memory. Invalidate old parameters and any atmosphere history
on unload/reload, restart and scene changes. Freeze the selected atmosphere state
for the frame and account for queued draws so old geometry cannot receive the
next dome's colour.

**When actual bounds matter.** Selecting a profile per dome is not itself a
geometrically bounded volume. If all relevant surfaces are inside the active
dome, that simpler profile may be sufficient. Explicit ray-volume intersection
is useful for a finite top, local haze banks, clear tunnels, or a detached camera
outside the enclosure looking inward. A single simple volume can clip the path
before height-fog integration. Exact dome meshes are not automatically needed;
first determine whether simpler bounds produce a visible error in supported views.
Depth stops fog at opaque surfaces but does not by itself keep an interior clear.

**Transitions and free camera.** Match atmosphere changes to actual scene loading;
verify whether the transition is hidden or visible rather than assuming a fade
or loading screen. A visible transition may need a short presentation blend,
which is an artistic choice rather than mixing physical air in two loaded domes.
A detached camera should use its actual position for density calculations while
only drawing atmosphere belonging to available scene data. Moving it into an
unloaded dome must not pretend that dome exists or trigger loading solely for haze.

**Authoring and cost.** A per-dome settings table is enough for the minimum.
Add a volume outline inspector only when explicit bounds or local exclusions
are needed. There is no need for sorting many dome intersections, blending
neighbouring dome colours, or a spatial index for unloaded domes. Expected
per-pixel cost is close to the height-fog foundation, plus a simple intersection
if enabled; actual timing remains unmeasured. This revises the current-target
difficulty from high to moderate. Precisely fitted local pockets, overlapping
volumes and detailed interior exclusions remain optional extra work.

### Detailed moving volumetric clouds and light shafts

**Visible result.** Fog gains identifiable structure: wisps drift between
buildings, cloud banks have holes and denser cores, and an aircraft can fly into
a local patch that obscures its surroundings. With lighting added, a searchlight
can illuminate a cone in the mist, or a bright source can cast beams through
openings. Objects blocking the light can create dark lanes within the air.
The colour and brightness depend on density, illumination and viewing direction,
not just a fixed colour mixed over surfaces.

**Implementation.** Evaluate density throughout a three-dimensional field, using
noise textures, authored fields or a combination. Advect the field in world space
with a wind offset so it moves through the city rather than following camera
motion. Procedural advection can make convincing motion without a fluid solver;
rolling turbulence and believable interaction with buildings are further work.
Constrain the density to the same region volumes to avoid clouds passing through
sealed structures or appearing outside intended domes.

A common rendering approach takes several samples along each ray, accumulating
attenuation and light contribution. Another uses a coarse camera-aligned 3D grid,
sharing lighting work between pixels. Both need quality controls for sample
spacing, small features, long ranges and early termination in opaque fog. A
lower-resolution volume buffer can reduce cost, but needs depth-aware upsampling
to avoid haze halos on building edges. Temporal reuse can reduce noise, but
introduces ghosting risks during fast flight, camera cuts and moving clouds.
These are proposed techniques, not capabilities already implemented in this port.

Light shafts additionally require world-space light positions/directions,
ranges, intensities and visibility from each light to the scattering sample.
Existing bright texture selection and bloom are not a complete light model:
a glowing window does not by itself define a spotlight or its shadow casters.
The current vehicle-shadow system is also not a ready-made all-scene light
occlusion solution. Selecting a small number of explicit lights, and supplying
appropriate light-space blockers or shadow maps, would be separate work.
A single-scattering approximation is a reasonable first target; multiple
scattering and physically realistic clouds are beyond the original haze request.

**Authoring and cost.** Procedural noise reduces the need for hand-modelled
clouds, but artists still need to control placement, density, motion and light
sources. A volume/light inspector becomes much more valuable. Work scales with
pixels or grid cells, density samples and relevant lights/shadow queries. Several
volumes with multiple lights can be expensive at the game's high resolution.
No frame-time budget or acceptable quality setting has been validated here.
Screen-space shafts or translucent beam meshes are cheaper alternatives for
selected shots, but have different occlusion/viewing limitations and should not
be presented as equivalent to properly lit volumetric air.

### The same flight with each approach

Imagine hovering over a street, climbing, then entering the next dome. This is
an illustrative comparison under the user's loading constraint, not a new test.

| Moment | Height/distance | Active-dome profile with optional bounds | Moving clouds and shafts |
| --- | --- | --- | --- |
| Hover over the street | Smooth fading with distance and height | Same foundation, with dome-specific settings and optional local limits | Distinct patches drift across streets; lights can reveal their shape |
| Approach a gate | Current scene atmosphere | Current dome only; no destination-volume evaluation | Current dome's clouds and lights only |
| Climb above a layer | Local view clears; streets below remain veiled | Same behaviour, with optional finite volume limits | Can emerge through cloud tops or gaps |
| Enter the next dome | Profile can change with scene activation | Destination's owned profile becomes active with its geometry | Destination density/light data activate; temporal history must reset |
| Stop and rotate | Layer remains at world height | Same, with stable per-dome identity | Motion continues independently; beam brightness may vary with view angle |

The recommended current target is **per-dome height/distance atmosphere**, with
explicit bounded volumes added only for a demonstrated visual requirement.
These are closely related stages rather than two fundamentally different renderers.
Detailed moving density and lit shafts remain optional upgrades, and still need
separate performance and quality decisions.

## Recommended implementation

First introduce a native atmosphere description containing a source colour,
density, base height, vertical falloff and optional bounds. Use the original
region colours as initial references. Their low values were designed for the
old gradient and may need artistic tuning for surface scattering. Keep overrides
in separate versioned native data keyed by mission and region, leaving original
archives untouched. Use raw world units until a reliable conversion to metres
is established.

Next provide camera position, orientation and projection to the atmosphere path.
The renderer consumes projected vertices, but retains reciprocal depth. The
shadow system's `unproject` in `src/render/shadows/native_shadow_surfaces.c`
already reconstructs world coordinates from those inputs. Reuse the established
coordinate conventions, after checking each participating primitive family's
scale and depth interpretation. Do not make atmosphere depend on shadows being
enabled or assume every screen-space sprite has meaningful world depth.

For a surface point, calculate optical depth along the ray from camera to that
point. In a simple model, transmittance is `T = exp(-integrated_density)` and
surface RGB becomes `T * surface + (1 - T) * atmosphere_colour`. A uniform or
simple vertical density profile can use an analytic calculation; a first version
does not need repeated volumetric samples per pixel. Density belongs to world
height, while ray length determines how much of it the camera sees through.

The main shader in `src/render/native_render.c` already blends a fog colour with
surface colour, using a supplied per-draw visibility. Extend the world path to
spatial evaluation per pixel, while preserving the meaning of existing fog and
material inputs. Audit current fog use before deciding whether the new attenuation
replaces or combines with it; blindly applying both can double-fog geometry.

Provide a background compatible with the atmosphere for pixels without surfaces.
Choose an explicit background distance or enclosure intersection; clear depth
alone does not identify a distant wall. Disable only the identified original
haze submission in the new mode. Its general polygon callback serves other
objects and must remain available. Preserve the original mode for comparison
and recovery, and keep Lensflare independently controlled.

## Integration work that determines difficulty

Opaque world surfaces are the easiest part. Alpha-tested faces must retain their
cutouts. Transparent smoke and explosions need their own depth-based treatment;
additive light sprites generally need attenuation rather than an added solid fog
colour on every overlapping sprite. Cockpit, HUD, menu previews and movies require
explicit phase/ownership exclusions, not guesses based on screen position.

Shadows and deferred world effects already have ordered composition. Atmosphere
must preserve that ordering and avoid darkening scattered light as if it were a
surface shadow. Selective bloom should use appropriately attenuated emission so
distant lights do not keep full-strength halos through dense haze. These are
integration decisions requiring pixel tests, not automatic consequences of
adding a shader uniform.

A final depth-buffer post-process is possible, but is not automatically easier.
It sees only the stored depth, often omitting transparent particles, and needs
correct placement before cockpit/HUD composition. MSAA depth discontinuities can
produce edge artefacts. The recommended starting point is atmosphere in the
world draw paths, with any later composite stage justified by coverage and timing.

## Regional boundaries and map tools

The existing map investigation establishes region X/Z bounds and gate connections.
This is enough to prototype atmosphere volumes and an overview, but it does not
prove those rectangles exactly describe dome interiors or tunnel boundaries.
See [map authoring and inspection](MAP-AUTHORING-AND-AI-VISUALISATION-20261106.md).

Under current dome loading, profile selection belongs to the active rendered
scene; camera position determines path length and world-height density within it.
There is no present need to integrate several dome colours along a gate view.
If cross-gate rendering is introduced later, ordered multi-volume integration
and destination-scene availability would become a separate expansion.

A full map editor is unnecessary. Start with a sidecar table and a small debug
inspector showing mission, region, camera coordinates, stored RGB, density and
volume outlines. Live adjustment and reload can make tuning practical. Existing
map-atlas work can later supply region selection. Complex local pockets could
use separately authored boxes or other simple volumes without rewriting GRD
resources. Accurate enclosure fitting remains additional data work.

## Delivery stages and effort

These are provisional focused engineering estimates, not measured completion
times. They assume the current projected-depth conventions remain usable.

| Stage | Work | Planning estimate |
| --- | --- | --- |
| Orientation proof | World-oriented background, pitch/bank/FOV checks | 1–3 days |
| Usable atmosphere prototype | One Mission 4 region, height/distance density, opaque geometry and baseline tests | 4–8 days |
| Rendering integration | Effects, shadows, bloom, phase exclusions and representative mission checks | Another 1–2 weeks |
| Active-dome ownership | Profile selection, unload/reload handling, transition and free-camera checks | Provisionally 1–3 additional days after the height-fog foundation |
| Optional local bounds | Simple volume intersection, outlines and selected exclusions | Several additional days for a simple prototype; exact fitting needs its own estimate |

The earlier several-week regional estimate assumed cross-gate visibility and is
superseded for the current target. The revised incremental estimates exclude
changes to dome streaming and complex local overlaps. The background-only proof
is optional, not a prerequisite. Neither full campaign
acceptance nor advanced volumetric lighting is included in those estimates.
A simple analytic shader is expected to be cheaper than ray marching, but no
performance improvement or acceptable frame cost has been measured. Transparent
overdraw, added draw-state changes and any extra buffers can dominate cost.

## Validation and acceptance

Freeze a scene and rotate the camera through pitch, yaw and bank: the haze layer
must remain anchored to world height. Move above and through it; compare near and
far buildings and aircraft; inspect view edges under different FOVs. Detach the
camera across a region boundary while the player remains stationary. The new
mode must evaluate the camera's actual rays against the active scene atmosphere;
an unloaded destination is not a valid scene merely because the camera enters it.

Test red, olive and cyan regions, including approach, activation, exit and re-entry
at gates. Check that the first destination frame has its own atmosphere, the last
source frame retains its own, and no old parameters or temporal history persist.
Check cutout textures, smoke, cannon impacts, explosions, additive lights, shadows
and bloom. HUD/cockpit pixels should remain unaffected. Compare original, off and
new modes with identical scene state. Measure complete frame cost at the current
normal resolution/MSAA profile and stress transparency, not just a small shader
fixture. Keep runtime tests private, silent and based on copied saves/settings.

This report validates source pointers and static archive colour extraction only.
No new effect, screenshot comparison, GPU benchmark or gameplay test was run.
The recommendation is a single-region Mission 4 prototype first, followed by
rendering integration and active-dome lifecycle handling before optional local
volume authoring.
