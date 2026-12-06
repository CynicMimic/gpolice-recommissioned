# What directs traffic density in Mission 4

Investigation dated 6 November 2026, prompted by the user's observation of heavier traffic near the first gate and nearby roads.

The original traffic system contains several concrete sources of uneven distribution: a persistent steering target, directional preferences in road rules, restrictions on where vehicles can spawn, and different population allowances between domes. Around Mission 4's first progression gate, the strongest newly identified mechanism is a preference toward decreasing world Z. That points toward the lower side of the starting district, where the gate approach lies. Road connectivity and queues determine how that preference becomes actual traffic.

The inspected activation and route selectors do not read a separate “make this gate busy” value or a per-street popularity scalar. They do contain authored road-family preferences and region population controls. This is a source-backed explanation of what directs traffic, not a measurement assigning a percentage of the user's observed congestion to each cause. No game was launched or gameplay behaviour changed.

## Which gate and roads were inspected

The first progression gate is interpreted as region 2 to region 3. Mission 4's authored player start is `[214016, 26981, 2014891]` in region 2. Its startup sequence orders movement toward Tachikawa in region 3, supporting that interpretation. The gate's source centre is `[622592, 10240, 1818624]`, and its other endpoint is `[1081344, 10240, 1818624]`. Coordinates are raw X/Y/Z world units; decreasing Z means downward in the earlier atlas, not a confirmed geographic south.

Fresh extraction of Mission 4 covers seven regions, twelve directed gate records, nineteen authored spatial objects and 82 events. Another 13,888 isolated calls to the original map lookup reproduce the same sampled tile types and layout as Missions 1 and 2. This is a shared city layout with mission-specific objects and scripting, rather than a newly generated traffic map for Mission 4.

## Vehicles steer toward a persistent absolute target

The ambient initializer at `414800..4148A2` generates X and Z separately using the original random-number routine. For each axis it takes a remainder modulo 80, subtracts 40, pushes the result away from zero by another 40, then multiplies by 16384. The possible coordinates are:

- Negative: −1,310,720 through −655,360, in steps of 16384.
- Positive: 671,744 through 1,294,336, in steps of 16384.

These are stored in the vehicle's steering-target vector at `+D8/+DC/+E0`. The initializer does not add the vehicle position or the current region origin. Normal civilian update `413FD0` passes that vector to the shared movement controller. Heading helper `40F498` subtracts current X/Z from target X/Z and chooses primary and secondary preferred directions. The target is therefore consumed as an absolute position in the frame returned by the position accessor, not as a fresh random turn at each junction.

This matters immediately at the first gate. Both ends have Z = 1,818,624, above the maximum generated target Z of 1,294,336. **Every generated target has a negative Z displacement there.** Depending on X separation, decreasing Z is either the primary or secondary preference. The same applies at the authored starting position.

Eight original initializer slices using the real original random generator and 32 original heading calls validated the mechanism. An exhaustive arithmetic census then evaluated all 32,768 low-state values, equally weighted:

| Sample location | Primary decreasing Z | Primary decreasing X | Primary increasing X | Primary increasing Z |
| --- | ---: | ---: | ---: | ---: |
| First gate, region 2 side | 74.37% | 24.88% | 0.75% | 0% |
| First gate, region 3 side | 75.12% | 24.88% | 0% | 0% |
| Authored player start | 77.34% | 18.42% | 4.24% | 0% |

These percentages describe preferred headings in a synthetic state-space census. They are **not observed vehicle counts, turn frequencies or gate throughput**. Live generator states need not be uniformly sampled. Road constraints and later arbitration can change the realised movement. The extracted positions were supplied directly to the original heading helper; this investigation did not capture a live Mission 4 position to independently confirm coordinate-frame correspondence during gameplay.

The source establishes an absolute-coordinate bias worth investigating before adding any new traffic-distribution feature. It does not establish whether that bias was intentional in the original design.

## Road rules preserve and redirect the flow

Traffic rule records at `4FF9F4` are 52 bytes each: sixteen local subcells with three candidate route bytes per subcell, followed by four metadata bytes. Helper `40F874` rotates the subcell lookup and route heading into the road tile's orientation.

Selectors `40F0D0` and `40F304` filter candidates for the incoming heading, then score how well each exit matches the preferred primary and secondary directions. They keep the first candidate on ties. This is deterministic ranking once the target, road piece and incoming heading are known. Repeating a route byte in two slots does not give it twice the probability.

There is also an explicit preference for the first route slot on rule families 18, 36, 37, 39, 40 and 52: the selector seeds that slot with score 33 when its heading matches. This can preserve the first route even when another exit exists. An isolated probe of 528 unique original selector cases confirms the ranking and first-slot behaviour. Calling every junction an equal-probability random choice would be incorrect.

The first-gate approach contains type-18 strips and type-33 sections. Type 33 has a constrained route pattern in the inspected table, while type 18 has subcells with multiple candidate manoeuvres. Tile rotation and the vehicle's entry direction matter, so a raw type number alone does not identify a left or right turn in world space. The combination of a persistent target, constrained road pieces and first-slot preferences can repeatedly feed some corridors while other connected roads receive less flow.

Ground-specific arbitration at `410494` and `4108F4` can rewrite a selected manoeuvre before movement. Thus the heading census is evidence of pressure on the route choice, not proof that three quarters of vehicles take one particular street.

## Spawning favours a subset of roads

Original activation helper `414408` allows only normalized tile types 2, 3, 18, 35–40, 51 and 52. In the actual sampled Mission 4 map, **type 18 is the only type present from that whitelist**. Other tiles can have valid traffic rules and carry vehicles without permitting direct ambient spawning.

The full original helper was executed for 256 tile codes in all four orientations: 1,024 cases confirm that distinction. Occupancy checks then reject a candidate if another registered vehicle already occupies the same 16384-unit X/Z cell. Three additional cases confirm that actual cell identity is checked, rather than simply rejecting every entry in the same hash bucket. This block does not test height or vehicle heading.

Consequently, longer stretches of eligible type-18 cells offer more opportunities for activation than roads made from other pieces. Nearby roads can receive those vehicles through movement, even when their own cells cannot spawn them. The gate's type-33 sections are not direct spawn sites in this branch; traffic there must arrive from elsewhere. This rules out the simplistic explanation that vehicles are spawned directly on every busy gate tile.

The search is also finite and view-dependent. It tries at most thirty candidates from a grid around the reference position, suppresses nearby candidates in the forward view, and stops at the first accepted cell. X and Z use one shared shuffled table with correlated index progression. It does not independently draw a new random X/Z pair for every attempt, and it does not balance each street's population.

Those correlations can interact with the road layout, but a full 32,768-state census at the relevant grid width does not show a strong generic diagonal preference. The stronger established effects are tile eligibility, first-valid stopping, occupied-cell rejection and the moving reference area.

## The starting dome has a larger population allowance

The map carries an explicit region-level density control. The active region's flags supply a two-bit value q. New activation compares each family count against `cap × (4−q)/4`; out-of-range recycling uses `cap × (6−q)/6`. Ground and airborne civilians have separate family caps, and separate flag bits can disable them.

| Mission 4 region | Eligible type-18 cells | All sampled cells with movement rules | Activation allowance | Recycling threshold |
| --- | ---: | ---: | ---: | ---: |
| 2, starting dome | 318 | 389 | 75% of family cap | 83⅓% |
| 3, beyond the first gate | 318 | 409 | 50% | 66⅔% |
| 4, later objective area | 514 | 663 | 50% | 66⅔% |

The starting dome therefore has a **50% larger nominal activation allowance than region 3**, despite the same number of sampled spawn-eligible cells. For illustration, a family cap of 120 would give activation thresholds of 90 and 60. That example does not assert the active original traffic profile in the user's running game.

These are controls on family counts evaluated against the current region, not independent quotas attached to every road. They can explain a generally fuller starting district; the directional target and network decide where vehicles accumulate within it. Different recycling and activation thresholds also mean population need not instantly settle to the new allowance on crossing a region boundary.

## Range, queues and mission objects add to the appearance

The inspected native build configuration has Atmosphere distance mode, scale 1, and civilian-range extension enabled. When the native camera/profile eligibility conditions are satisfied, this gives a far range of 296736 raw units. The source arithmetic then gives radius 19, a 39-by-39 candidate grid, a near-forward suppression distance of 301736 and an axis retention threshold of 326736. These are conditional configuration calculations, not sampled runtime globals. The extension leaves the population caps unchanged.

Vehicles beyond retention can be repositioned through the same activation search or deactivated. The reference position and view direction therefore affect which portions of the road network receive and retain ambient traffic. A broader range does not guarantee more vehicles on every visible street.

A busy-looking road can also have slow throughput. Ground vehicles wait for intersection phases and claims, and following logic can halve their requested speed or stop them behind another vehicle. Longer time spent in one place increases visible density even if the arrival rate is unchanged. The existing [traffic report](TRAFFIC-AND-SETMOOD-REPORT-20261106.md) documents those paths; this follow-up did not reproduce a queue or prove a stuck reservation at the gate.

Mission 4 additionally scripts aircraft in the starting area. Startup event 1 makes a group containing objects 11, 12 and 14 appear and patrol around `[450560, 20000, 1945600]`; another group is placed in region 3. These are authored mission actors, separate from the ambient spawn pool. If the reported concentration includes aircraft, mission scripting contributes another identifiable source. The four authored ground cars ordered OnRoad in event 12 are in region 4, so those placements do not directly explain cars at the first gate.

SetMood is not the controller for any of this: its supported command path remains a no-op, as established in the earlier report.

## What is established and what remains to measure

The source and probes establish uneven spawn eligibility, persistent absolute target bias, rule-family/first-slot preferences, region population scaling, and view-dependent activation/recycling. Together they provide a concrete explanation for why traffic need not spread evenly, with particularly relevant inputs around Mission 4's first gate. No special gate-density multiplier was found in the activation and selector paths inspected.

To attribute the exact observed concentration, a focused passive capture should count spawns, crossings and time spent stopped separately on the gate approach and a comparison road. For selected vehicles it should record the steering target, actual current-position frame, chosen rule/subcell, preferred and final manoeuvre, blocker, intersection claim and recycling reason. That would separate extra supply, repeated routing and queue dwell without changing traffic behaviour.

The [evidence record (reference)](HISTORICAL-REFERENCES.md#ref-673236b07673) retains the Mission 4 census, original-byte probe results, generator census, source addresses, configuration snapshot values and hashes. Working scripts and detailed traces are under `local/traffic-distribution-20261106/`. The preserved OEM snapshot SHA-256 is `26102bf8b21a4cea8b9a8bbe197543568d135b45aa051d421e01116b2903eb64`. Six original resource/catalog files were hash-checked unchanged. No live Mission 4 traffic count, full movement simulation, gameplay change or Windows test is claimed.
