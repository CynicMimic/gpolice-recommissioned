# Traffic density setting and increasing its limits

**9 December 2026 · Frame-rate cost measured and reduced.** High traffic was measured against Low in four flight states, at three resolutions and four shadow settings, on both architectures, and its shadow work was made cheaper without changing the pictures. The population caps and traffic logic below are unchanged. [Traffic density frame rates](TRAFFIC-PERFORMANCE-20261209.md)

## Rendering High traffic on Mint — 8 November 2026

Each additional vehicle submits textured faces to the same ordered renderer as the city. The earlier Mission 4 experiments found 417–574 extra draw submissions per fixed spawn frame with High traffic compared with Low. AI, collisions, spawning and moving geometry also execute during flight. The measurements do not isolate a CPU time for those systems individually.

The native bridge now looks up an already-resident texture once on its ordinary path, including the current menu substitution. Unuploaded textures still go through the original checked metadata, upload and validation path. The linked-face GPU decoder validates every edge before committing the counted vertices and indices. A triangle with three vertices no longer clears and copies storage for 256 vertices. It explicitly initializes the unused UV components on untextured vertices. A rejected face leaves the caller’s buffer untouched. The reference decoder still zero-fills its output.

During each ordered OpenGL stream, the first ordinary draw sets the complete material state. Subsequent draws only update changed depth, blending, texture, emission, fog and shader settings. The cache expires at stream boundaries and on return from the specialized smoke pass. This retains the original draw order, visible geometry, texture revisions, emission masks and overdraw. Smoke replays begin with a fresh state. Traffic population budgets, traffic logic, collision volumes and draw distances keep their existing values. The changes also apply to other world meshes using this path. The normal launcher uses the rebuilt executable without an INI switch.

On the final High preset, the fixed-camera probe counted 25,207 shader-uniform updates per frame before the change and 1,320 afterwards. The corresponding draw counts were 3,231 and 3,227 per frame across the two launches. The moving High-to-Low traffic comparison measured 0.94 ms per frame against 2.70 ms in the earlier study. Those fresh-load comparisons include simulation and visibility variation.

The 4K runs, including release identities and rollback steps, are in [the comparison report](TRAFFIC-SHADOW-4K-20261108.md). The traffic High/Low diagnostic changes the configuration in a private benchmark copy at mission start.

## Original density assessment — 6 November 2026

The saved native profile already selects
`GFX1_TrafficDensity = HIGH` in `local/play-saves/GPOLICE.CFG`. There is no higher
supported menu setting or numeric traffic multiplier in the native INI.
Increasing traffic beyond High is feasible as a native feature, but increasing
only the two population constants cannot be called safe. The original setting
also sizes a shared collision system with an unsafe exhaustion path.

This investigation changed documentation and added an isolated probe. It did
not change the executable, game code, INI, CFG, saves or original assets, and did
not launch or inspect a running game. The saved profile is an on-disk observation,
not a reading of the current session's selected profile or vehicle population.

## What Low, Medium and High mean

The original CFG loader maps the words through the five-entry table referenced
by `504D4C`: OFF=0, ON=1, LOW=2, MEDIUM=3, HIGH=4. The traffic-specific loader is
`41DECA..41DEF7`; the common enum decoder is `41F648`. During gameplay setup,
`458293..4582F5` assigns both family caps and a collision allocation parameter:

| Traffic choice | Ground cap | Air cap | Shared collision slots |
| --- | ---: | ---: | ---: |
| Low | 20 | 20 | 100 |
| Medium | 60 | 60 | 200 |
| High | 120 | 120 | 400 |

These are population budgets, not vehicles per road or guaranteed visible counts.
The ground and air families are ambient civilians, separate from authored mission
actors. The collision slots are shared with other objects. The setup branch has
only these three cases: every byte other than 3 and 4 takes the Low budget.
Writing a larger number or an unsupported word into the CFG does not extend
High. A native multiplier would need an explicit implementation applied before
collision allocation and ambient construction, with a new mission/session setup.

The native world-range extension changes candidate search and retention ranges,
not these caps. Its 127 limit is a grid radius, not a vehicle count. With the
previously documented atmosphere scale 1 camera conditions, the candidate grid
is 39 by 39 cells; each activation search still tries at most 30 candidates.
Eligible road tiles, occupancy and view filtering can prevent the budget filling.
See [world options](NATIVE-WORLD-OPTIONS.md) and
[distribution analysis](TRAFFIC-DISTRIBUTION-20261106.md).

## Dome allowances and recycling

The current region's high flag byte can disable either family. Its two-bit value
q reduces new activation to `floor(cap * (4-q) / 4)`. The out-of-range recycling
path instead uses `floor(cap * (6-q) / 6)`. At High these thresholds are:

| q | New activation limit, per family | Recycling threshold, per family |
| --- | ---: | ---: |
| 0 | 120 | 120 |
| 1 | 90 | 100 |
| 2 | 60 | 80 |
| 3 | 30 | 60 |

They are different lifecycle decisions, not an immediate purge to the activation
limit. Existing vehicles can survive until normal recycling/deactivation.
Mission 4's starting region 2 has q=1; regions 3 and 4 have q=2, as established
by the earlier mission extraction. Thus High ordinarily targets up to 90 ground
and 90 air activations in the starting region, versus 60 each in regions 3/4,
subject to availability and spawn success. This is calculated policy, not a
measured population in the user's encounter.

The initialization loop `414D96..414DD9` constructs cap-ground + cap-air records
when the traffic catalogue is present. Its original inclusive family comparison
has a small asymmetry: equal caps of 120 request 121 ground and 119 air records.
The active cap tests still use 120 for each. That means the nominal q=0 air
budget is not an exact promise of 120 simultaneously available ambient records.
The probes preserve this original behavior; no off-by-one repair was installed.

## The capacity issue behind a larger setting

Setup passes 100/200/400 to `47C550`. It creates a collision-slot pointer table,
a row-offset table and an eight-byte record for every unordered slot pair.
Total requested table storage is `4*N*(N-1) + 8*N` bytes, excluding allocator
headers and actual entity, collider, transform, model and texture allocations.
For N=400 this is 641,600 bytes; N=500 is 1,002,000 bytes; N=800 is 2,563,200 bytes.
Doubling slot capacity therefore approximately quadruples these tables. This
is an allocation calculation, not a measured fourfold frame-time cost.

Ambient activation `414A20` calls collider creation at `414B70`, which reaches
`47C704` and slot selection `47C654`. With a full N-slot pointer table, the slot
selector returns N and decrements the free count below zero. The constructor
then stores the collider pointer at index N without rejecting it. An isolated
probe at N=400 confirmed that 399 occupied entries allocate the last valid slot;
400 occupied entries cause the following constructor store to overwrite the
one-past-table sentinel. This is a proven unsafe local exhaustion path under
synthetic inputs, not a claim that ordinary High traffic currently crashes.

Some other creation paths inspect the free count against 20, but the inspected
ambient activation/creation path has no such check. Raising two family caps to
240 while leaving 400 shared slots can demand more ambient colliders than that
system can hold in a fully enabled region, even before mission actors. A modest
increase also reduces reserve capacity for other objects and needs measurement.
The native source has no discovered replacement for this OEM allocator.

## Practical recommendation

A cautious first candidate is 125% of High: 150 per family. This is a proposed
experiment, not a validated safe setting. In Mission 4 region 2 the calculated
activation limit would rise from 90 to 112 per family; in region 3 from 60 to 75.
An initial capacity design could scale collision slots from 400 to 500 at the
same time, but this does not replace a safe exhaustion contract and measurement
of the peak shared-slot demand. Raising only the region allowance would retain
the original finite record pool and change mission-authored policy; it is not
a general density control or a recommended shortcut.

Before enabling an increase for ordinary play:

1. Add bounded independent configuration for the density multiplier, keeping
   the original mode available. Size the population and collision resources
   together before construction; preserve region disables and reductions.
2. Make collider exhaustion fail safely through the caller's lifecycle, without
   leaving a partly created entity or silently borrowing mission-object slots.
   Review related indexing, allocation failure, teardown and recording/replay.
3. Compare original High and 125% in private silent Mission 4 runs with copied
   settings/saves. Measure active counts by family and distance, slot high-water
   usage, allocation failures, frame time, queues and successful spawn attempts.
   Include the first gate, a less busy road, combat, region transitions and reload.
4. Broaden only if those results justify it. Higher counts add sensing, animation,
   collision scheduling, drawing and shadows. Existing junction/following rules
   can turn extra population into longer queues rather than fuller moving streets.

A larger draw distance alone can make a finite population look thinner. Density
should therefore be evaluated at the user's actual range, shadows and effects.
No performance threshold, all-mission safety or issue-free multiplier has been
established here. Windows and full campaign acceptance remain untested.

## Evidence and reproducibility

Run `.venv/bin/python local/traffic-density-20261106/probe_density.py` from the
native repository. [Evidence (reference)](HISTORICAL-REFERENCES.md#ref-c83ccebd8066) contains
snapshot and current-file hashes plus the results. The probe uses the immutable
OEM snapshot in isolated Unicorn memory. It executes all 256 profile-byte cases,
six construction-loop cases, six collision allocation sizes, and two slot-boundary
cases. Constructor calls are stubbed to count requested records; heap allocation
is stubbed with scratch storage. It does not execute complete vehicle construction,
full collision simulation or gameplay. The first run's two-million-instruction
budget was insufficient for the largest table initializer; a ten-million budget
completed all cases without changing original instructions.

Stable source pointers are `generated/recomp_0017.c` (CFG loader),
`generated/recomp_0050.c` (budget setup), `generated/recomp_0012.c` (ambient
construction/activation) and `generated/recomp_0078.c` (collision capacity and
slot selection). Original virtual addresses above are more stable than line
numbers. The previous [traffic AI report](TRAFFIC-AND-SETMOOD-REPORT-20261106.md)
and distribution probes supply the regional policy and spawn-rule context.
