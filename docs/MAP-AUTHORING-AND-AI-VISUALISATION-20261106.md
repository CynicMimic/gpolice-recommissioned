# G-Police map authoring and AI visualisation

Investigation dated 6 November 2026. Scope: the preserved PC OEM v1.19.2 resources and original routines used by the active native port.

The subsequent [Mission 4 traffic distribution study](TRAFFIC-DISTRIBUTION-20261106.md)
decodes the three-candidate road selectors, direct-spawn whitelist and persistent
steering targets. The atlas below remains a static resource view; those later
findings do not turn its gate connections into recorded vehicle tracks.

G-Police's shipped maps expose enough structure to build a useful development inspector: city regions, reusable spatial tiles, connections between domes, placed mission objects, groups, conditions and commands. Traffic obtains road information from the spatial tiles and applies movement rules. A visualiser should therefore connect the map's road structure to each vehicle's current decision, rather than treating every civilian as following an authored waypoint list.

Developer tools survive in the executable, including ammunition editing, a performance display and movement cheats. This investigation has not established a usable hidden map editor. A new read-only inspector is the practical next step; editing and exporting levels would be a separate project requiring more format work.

The resource layout below is directly supported by the loaders and extracted data. The reconstruction of the original authoring workflow is an inference from those outputs. The exact studio editor, modelling software, source formats and export tools remain unidentified. A bounded public search did not supply primary documentation naming them, so no particular commercial modelling package is attributed to this game.

## How a map becomes a playable mission

A mission is assembled from several resources, rather than stored as a single self-contained scene. The resource directory names entries, resource tables select the versions needed by a mission, and container records hold payloads with reference-fixup information. Two operations must be distinguished: resolving resource identifiers and converting a resource's internal offsets to pointers. In the inspected GRD records, the archive fixup list includes resource-reference fields but excludes internal table offsets. Treating every listed entry as an internal pointer would corrupt a reconstruction.

| Layer | What the shipped data establishes | What a development tool can expose |
| --- | --- | --- |
| RDI catalogue | Resource names and types | Names, identifiers and cross-references |
| RDA tables and RDR container list | Which resource records are bound for a selected mission and where they live | Mission dependency browser and comparisons |
| GRD world data | Regions, spatial cells and nested tile data, plus gate descriptors | Region boundaries, tile layout, road information and dome connections |
| Shape resources and placed instances | Reusable geometry is referenced by world and mission data | Object/model identity, position and eventual geometry preview |
| MOB mission data | Object records, groups, event conditions and command lists | Object inspector and event relationships |
| MOT objective data | Objective text tables and additional opaque per-objective values | Objective labels linked to mission logic |
| STB bundles | Lists of uint16 resource identifiers | Resource membership and dependencies |

The existing [campaign parser](../scripts/audit_campaign.py) provides bounded container and mission-table decoding. The prior [Mission 1 structure record (reference)](HISTORICAL-REFERENCES.md#ref-5615d5aaa90a) identifies its GRD resource 7058, MOB resource 7048 and MOT resource 12454. Those identifiers describe this asset set; they should not become universal constants for another release. MOT contains objective text, not a demonstrated motion-path format. The extraction preserves its third table as opaque values rather than interpreting it as more text.

The most plausible authoring workflow was to build a library of reusable geometry and spatial pieces, arrange them into regions with road and height information, connect those regions through gates, then place mission entities and author groups and event logic. A packing/export stage produced the runtime tables, references and relocations. The shipped hierarchy supports that division of work; it does not reveal whether one editor or several separate utilities performed it, or whether objects were placed in a commercial modelling package.

## City cells, roads and gates

The region decoder uses signed X/Z origins and dimensions measured in cells of 131072 raw world units. Raw units are retained throughout this investigation; a conversion to metres has not been established. The grid has multiple levels of subdivision. The original lookup follows top-level cell entries into smaller tile tables and applies rotation and height information.

This matters because a road is more than a line drawn across the top of a city. Original routine `47894C` returns lower and upper road information; traffic helper `40F640` selects and normalises those results, and `40F5EC` obtains the corresponding 52-byte rule record from the table at `4FF9F4`. A correct road view must retain elevation, tile rotation and valid transitions. Two lines crossing in a top-down view do not necessarily meet. The next decoder milestone is a validated directed road graph derived from those spatial rules, with unknown or unsupported transitions visibly marked.

GRD gate loader `460F90` reads region connections and source/destination descriptors. Each descriptor contains three signed coordinates, width, a region number and heading. The earlier Mission 1 decode gives a concrete example: the route from region 2 to region 3 has source centre `[622592, 10240, 1818624]` and destination centre `[1081344, 10240, 1818624]`. That is a structural connection, not proof that the gate is currently open. Mission logic controls availability.

An overview can draw region bounds and gate connections immediately. A street-level view should subsequently add decoded road pieces and height slices. Rendering an invented street graph between object positions would hide the actual system and mislead future traffic work.

## Extracted atlas and original lookup probe

The [Mission 1 and 2 extraction (reference)](HISTORICAL-REFERENCES.md#ref-e49345429378) contains seven regions in each mission, 11 and 12 directed gate records respectively, and 29 and 22 authored spatial object records. It also retains 30 and 23 explicit script-point records. Mission 2 adds the region 2 to region 1 gate descriptor; the other directed region pairs match. This describes archive structure, not currently open gates or vehicle occupancy.

Authored positions require particular care. Constructors copy the position at object-record offset `+1C` and heading at `+28`, but the `CreateAt` handler temporarily substitutes a target position before constructing an object and then restores the record. An object can therefore appear somewhere other than its stored placement. The atlas marks authored spatial candidates, not a guaranteed initial population.

The [static tile probe (reference)](HISTORICAL-REFERENCES.md#ref-c472f7033f7f) executes original x86 routine `47894C` in isolated scratch memory against the actual GRD payloads. It makes 13,888 calls per mission, 27,776 total, at centres of 16384-unit cells. Each mission yields 5,184 nonzero samples; their sampled tile layers are identical. The dynamic removed-overlay list is empty. Boundary queries can be rejected, zero entries are omitted, and no upper overlays were returned at these sampled centres. This is a lookup probe, not a running traffic simulation or a complete geometry decode.

Among the sampled normalised tile types, 18, 19, 22, 23, 25, 26, 27, 28, 29 and 33 have nonzero records in the traffic rule table. The preview can filter those tiles to reveal the spatial pattern associated with traffic rules. This does not establish the lane geometry, allowed turns or connectivity of each type. The preview's gate lines are structural connections and must not be read as vehicle tracks.

The interactive preview offers mission, region, object and tile-layer selection. It embeds the extracted data locally and has no connection to the running game. Offline script execution checks its selections and finite geometry at widths of 320, 360 and 736 pixels. Browser rendering remains unverified: the available headless browser executable was missing, and the in-app browser blocked local preview access. Those checks therefore do not constitute visual acceptance.

## Mission objects and behaviour are a separate layer

MOB records link object definitions, groups and events. Conditions such as startup, proximity, time-relative and object absence determine when command lists run. Commands then issue orders such as Attack, Patrol, Move and Flee, or change mission state. The [NPC study](NPC-AI-STUDY-20261106.md) maps that flow into the controllers.

Mission 1 illustrates why the map and script should be inspectable together. Its startup event orders fighter object 8 to patrol a point. Entering a later region starts a timed encounter, and the fighter's absence enables a gate progression step. A disconnected waypoint diagram would omit the condition that makes movement meaningful. An event graph should link the condition, affected object or group, command and gate/objective effect, with the map highlighting any referenced location.

SetMood is particularly useful as a warning against invented semantics. The [traffic and SetMood report](TRAFFIC-AND-SETMOOD-REPORT-20261106.md) finds authored values 0, 1 and 2, but the supported original command path does not read that scalar or modify NPC mood. Display it as an authored `SetMood(value)` event marker. Do not colour NPCs as passive, aggressive or fleeing on that basis. A future alternative interpretation would need its own evidence and explicit optional behaviour.

## What remains of development and editor code

The original image was searched for ASCII and UTF-16LE strings, and selected references were traced into the generated original instruction paths. The search covers the declared 4,476,928-byte mapped image, excluding the import trailer. Detailed results are in the [editor evidence (reference)](HISTORICAL-REFERENCES.md#ref-10709fcc94cf).

| Finding | Concrete evidence | Meaning |
| --- | --- | --- |
| Ammunition editor | `465EA8`, with counter writes at `466014..466089` to `531274` | Real editing machinery for inventory quantities, not map construction |
| In-game information | Flag `509638`; HUD branch `44C8CF` | Executable performance display for frame rate, triangles, resolution and memory |
| Benny Hill cars | Flag `5319F4`; movement branch `40D437` | Actual speed-changing cheat, not a route display |
| Mission condition/action names | Tables `50A4D0` and `50A598`; relocation `460838` | Runtime parameter metadata that can seed a new script inspector |
| Name, Type, dimensions, Civilian, Building, Waypoint | Map labels through `50A074..50A094` | Normal map/objective interface, not a recovered authoring property panel |
| GridInitialise and other renderer names | Name-pointer table around `52A334` | Library/debug naming residue; no authoring UI established |

The map UI interpretation is supported by the same code drawing “UP/DOWN - Zoom”, “FIRE - Select” and “SCAN - Mission Objectives” at `45E52D..45E54B`. The region around `45A000..45E600` is useful reference material for original map presentation and labels. It is not enough to conclude that level editing can be enabled by reconnecting a menu.

The scan found no matches for editor, export, brush, wireframe, save map, new map, load map, 3ds, dxf or bsp. Missing strings cannot exclude stripped or unlabeled code. Every file writer, indirect call and resource dialog has not been classified. The supported conclusion is **no usable map-authoring editor found in this bounded pass**, rather than proof that all editor code was removed.

The [current debug guide](DEBUG-TOOLS.md) distinguishes original machinery from the native interfaces now exposing it. Demo recording and level selection are useful testing tools, but neither supplies a level authoring/export pipeline.

## A development view that explains traffic

The first useful traffic display should answer “why is this vehicle doing that?” Selecting a vehicle would highlight its current road piece, next route endpoint, leader candidate, intersection and most recent decision. Small labels should show commanded speed, movement speed, next decision time and time spent waiting. Unknown state values remain numeric until their meaning is established.

| View | Required data | Development question |
| --- | --- | --- |
| Road connectivity | Tile identity, rotation, road layer, entry/exit direction and height | Is the chosen movement legal, and where does the route stop connecting? |
| Recorded tracks | Timestamped positions with lifetime identity | Where does traffic actually circulate, disappear or queue? |
| Following | Leader identity, distance proxy, heading/height/lateral tests and resulting speed | Why was a vehicle detected or ignored? |
| Intersections | Direction, phase, participant and priority counts, claims and wait reason | Is the vehicle waiting for its phase, an occupied crossing, or another restriction? |
| Activation and recycling | Creation/removal reason, region, family and population/range checks | Is apparent emptiness caused by routes, population policy or activation range? |
| Decision timing | Scheduled timestamp, processed timestamp, interval and state transition | Is a reaction delayed by route timing or by execution lag? |

Separate ground and airborne civilians. The traced airborne path bypasses the ground following and intersection-claim branches; drawing the same traffic-light explanation for both would be wrong. Keep mission vehicles distinguishable from ambient civilians because the original logic can recycle an ambient blocker to protect mission movement.

Tracks alone are insufficient. A bright heatmap can mean frequent passage, a stationary queue, or a camera spending longer in one area. Store elapsed occupancy time separately from crossing counts. Normalise comparisons by observation duration, mission, population setting and activation coverage. Report speed in raw game units unless its physical conversion has been verified.

For intersection debugging, draw approach arrows with demand counts, the selected phase and the currently claimed direction. A timeline for the selected vehicle should distinguish the 120 ms occupied-intersection retry from waiting until a ten-second phase boundary. Those timings come from the original routines and earlier isolated probes; a long wait is not automatically a deadlock. An invariant failure should identify the exact claim/count inconsistency before a recovery policy is considered.

## Visualising other NPC decisions

Combat needs target and firing explanations. Draw a selected-target line, distinguish explicit mission targets from group/side selection, and record the selected member and selection reason. For firing, record the existing range, facing, visibility and cooldown outcomes. A line-of-sight ray should use the result already computed by the game. Re-running a collision query simply to draw the overlay risks cost and side effects, and may disagree with the historical decision.

Patrol and movement need the commanded destination, current segment and arrival/transition events. Flee needs its active order and chosen direction or destination once traced; the visualiser should not invent a tactical threat map. Group views can show membership and order propagation, including an order that is replaced before the controller consumes it.

Mission debugging benefits from an event timeline alongside the spatial view. Record condition evaluation changes, activation/deactivation, command dispatch and objective transitions. Link every entry to its mission event and command index. This explains sequences such as “the object never received its order because the event was disabled” without misdiagnosing the movement controller.

The most effective arrangement is one map with selectable layers, a compact selected-object inspector and a shared simulation-time cursor. A 3D overlay becomes useful for flight, stacked roads and line-of-sight; it need not be the first implementation. A separate X/Z overview remains valuable when the in-game camera cannot reveal the whole encounter.

## Capture without changing the behaviour being studied

The existing [read-only observer](NATIVE-OBSERVATION.md) is a useful prototype foundation. It reads an owned process without invoking guest routines or writing guest memory. Its samples are explicitly non-atomic, and cached positions can be stale. Extending it can establish coarse tracks and identities quickly, but it cannot reliably reconstruct every short-lived decision between samples.

For precise explanations, add optional trace hooks at the actual decision boundaries. Copy small records into a bounded buffer on the simulation thread and let the presentation/export side consume completed records. Do not perform file I/O, allocate unbounded memory or wait for the viewer inside traffic or combat callbacks. Record dropped-event counts and retain timestamps so gaps remain visible.

Use stable identities: mission and object identifier for authored entities, plus allocation generation for reusable runtime slots. Pointer values alone can accidentally join two different vehicles into one track. Include executable/resource identity, settings relevant to the run, simulation timestamp, scheduled callback timestamp and a monotonic sequence number. Snapshot records should have a consistency marker; failed reads should be gaps, not plausible-looking zero coordinates.

Critically, observation must not change visibility or animation eligibility. The earlier traffic investigation found that sensing a stopped leader can depend on its animated heading. A debug camera or overlay that changes which vehicles animate can therefore alter the behaviour being investigated. Render diagnostic geometry from copied state, preserve the normal simulation visibility decisions, and capture both cached orientation and its update time where available. Never call the position/transform updater merely to make the display fresher.

For reproducible comparisons, hold mission, input recording, random state, settings and camera/animation conditions constant. The original demo stream is not a complete state replay, and existing render-dependent behaviour limits determinism. Record actual state/decision traces alongside inputs. A difference should be investigated before calling either run authoritative.

## Suggested implementation sequence

1. **Static mission atlas.** Finish bounded decoders for region cells, road layers, gates, object placement and event references. Start with Missions 1 and 2, then test all distinct GRD layouts. Every rendered item should retain its source resource and record offset. This supports inspection without game changes.
2. **Recorded traffic and order viewer.** Extend read-only observation for positions and lifetimes, then add optional decision records where sampling loses causes. Support replay, selection and time alignment. First acceptance case: follow one vehicle through activation, a junction wait and departure with an explanation for each transition.
3. **In-game overlays.** Add the selected vehicle's route, leader and intersection indicators, then combat target/firing indicators. Demonstrate unchanged decisions with tracing disabled/enabled and with the overlay hidden/visible under controlled conditions. Measure capture cost and dropped records.
4. **Validation and eventual authoring.** Validate connectivity, missing references, inaccessible destinations and script dependencies. Only then consider edits in separate override resources with preservation of unknown fields, relocation lists and archive identity. Round-trip load tests, mission progression and recovery must precede treating this as a map editor.

The immediate recommendation is the static atlas plus recorded decision inspection. It would help evaluate the previously proposed changes to heading ownership, following and sensing intervals while also laying the groundwork for future map authoring. A complete geometry editor is a much larger commitment than exposing existing debug controls.

## Evidence and limits

The executable identity is OEM SHA-256 `7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`; the prepared snapshot is `26102bf8b21a4cea8b9a8bbe197543568d135b45aa051d421e01116b2903eb64`. Original addresses are the durable references; generated C line numbers can move when unrelated integrations run.

The study uses existing generated instruction traces, direct snapshot inspection and bounded resource extraction. The REA/Ghidra provider remained unavailable, so these findings are not a fresh decompilation result from that service. No game was launched or playable build changed. Live traffic, full road connectivity, complete editor-code absence, original studio tool identity and Windows behaviour remain outside the demonstrated scope.

The [study evidence (reference)](HISTORICAL-REFERENCES.md#ref-1fde1f5d7445) records the extracted coverage, artifact checks and preservation results. Working scripts and detailed notes are under `local/map-authoring-study-20261106/`. Earlier traffic arithmetic and SetMood execution results are linked as prior evidence, not presented as new gameplay tests.
