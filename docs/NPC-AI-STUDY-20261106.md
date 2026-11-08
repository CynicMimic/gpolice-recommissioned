# NPC AI investigation and improvement assessment — 2026-11-06

Follow-up: the [expanded traffic and SetMood report](TRAFFIC-AND-SETMOOD-REPORT-20261106.md)
adds original-byte traffic/command probes, establishes timing in milliseconds,
and shows that SetMood takes an unread scalar with no explicit NPC target. Its
intended consumer remains unknown; it should not be described as a recovered
NPC aggression control. The initial study and its evidence below remain intact.


The native port has a substantial original NPC system worth improving in focused
steps. Combat craft already have mission orders, target selection, route handling,
line-of-sight checks and skill-dependent firing. Ground traffic already follows
roads, yields at intersections and brakes behind other vehicles. The strongest
opportunities are consistent simulation timing, fairer aim error, better target
choice within scripted constraints, and smoother traffic response.

This is an assessment, not an installed enhancement. No normal executable,
generated source, gameplay setting or save was changed, and no game was launched.
The work combines current source tracing, a fresh mission-resource census, isolated
execution of two lifted routines, and execution of original aim-spread bytes in an
emulator. These establish specific mechanisms; they do not establish how often a
player encounters poor behaviour or demonstrate improved gameplay.

## Scope and evidence

The active target is the native Linux port's OEM v1.19.2 logic. The prepared
snapshot SHA-256 is `26102bf8b21a4cea8b9a8bbe197543568d135b45aa051d421e01116b2903eb64`,
derived from original executable SHA-256
`7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`.
The [evidence summary (reference)](HISTORICAL-REFERENCES.md#ref-c2f49503a031) records source
identities, probes, results and limitations. Reproduction scripts and detailed
outputs live under [the local study directory (reference)](HISTORICAL-REFERENCES.md#ref-07d0e46ac442).

REA reported that its configured Ghidra provider's Java runtime was unavailable.
No new REA decompilation was obtained, and no tool installation or configuration
change was needed. The investigation continued through the available generated
original C, prepared bytes, Capstone disassembly and Unicorn emulation. These are
local source/emulator findings, not REA Evidence records. Existing documentation
was checked against the relevant source paths rather than treated as a new live
measurement.

## How decisions flow

Mission event handlers translate authored orders into a pending order byte and a
target reference. `465028` writes mission record `+2A`, target `+2C` and the pending
bit `4` in `+8`. A group record has marker `-1` at `+4` and five member slots at
`+8`; orders reach each populated slot. Later orders replace the pending order
and target. Patrol also maintains a destination back-reference in one type-0
case. The isolated probe exercised active/inactive subjects, sparse groups,
overwriting, patrol references and the special class-6 callback gate.

The mission-craft controller `40A50C` consumes pending orders into active byte
`+2B`, resolves target `+30`, and records the change time at craft `+104`. Craft
`+68` points to the mission record. The movement and weapon layers then work from
that state. Ambient traffic enters through a separate lifecycle but shares parts
of the movement machinery. These field names describe traced roles, not recovered
original C structure names; the layouts must not be substituted for one another.

| Authored order | Internal order | Verified route |
| --- | --- | --- |
| Attack | 6 | `462DC1` → `465028`; active attack/approach branch `40D970` |
| Patrol | 7 | `462DDC` → `465028`; movement branch `40DA60` |
| Move | 8 | `462DF7` → `465028`; shared movement entry `40C7B8` |
| Flee | 4 | `462FE1` → `465028`; away-target branch `40D860` |
| AttackSide | 13 | `4636B0` → `465028`; faction/class selection through `40B824` → `464AE8` |
| MoveCarFast | 14 | `462E12` → `465028` |
| SideFlee | 4, filtered subjects | `463723` → `464C60` → `465028` |

The dispatcher lives in [recomp_0063.c (reference)](HISTORICAL-REFERENCES.md#ref-7e32be351da9), the event
branches in [recomp_0058.c (reference)](HISTORICAL-REFERENCES.md#ref-c1d676517e0d), and the controller and
movement entries in [recomp_0005.c (reference)](HISTORICAL-REFERENCES.md#ref-48a9d48e7b9c) and
[recomp_0006.c (reference)](HISTORICAL-REFERENCES.md#ref-e460eb01e1fd). Generated files contain overlapping
entry-point copies; original instruction addresses are the durable navigation
keys for this snapshot.

### Mission scripts are a compatibility boundary

The fresh census parsed 51 mission scripts, including all 35 `M1`–`M35` campaign
scripts, directly from the port-owned archives. Source hashes were unchanged
before/after the census. Counts below are authored command occurrences, not
counts of commands observed executing.

| Command | Campaign occurrences | Campaign scripts containing it |
| --- | ---: | ---: |
| Attack | 399 | 34 |
| Patrol | 142 | 33 |
| Move | 595 | 35 |
| Flee | 29 | 10 |
| AttackSide | 99 | 20 |
| SideFlee | 56 | 17 |
| Stop | 58 | 11 |
| MoveCarFast | 67 | 9 |
| SetMood | 242 | 27 |

`SetMood` is particularly easy to misinterpret. Opcode 31 in the original jump
table at `462B30` resolves to `46387C`, which increments the command index and
continues. The generic argument-dispatch path also needs to be distinguished
from an actual mood implementation: the dedicated command branch performs no
mood behaviour. The same branch is used by `Wreck` and `ChangeCamView`. Their
names alone do not prove missing active features that can safely be restored.
Adding semantics to `SetMood` would activate authored instructions in 27 campaign
missions and must be treated as an intentional gameplay change.

## Combat targeting and firing

### Target selection varies by order

`40B770` chooses a target from a group by starting at a random offset and scanning
up to five slots cyclically. It takes the first eligible record; there is no
distance or threat score in this selector. Null and inactive ordinary members,
and ordinary members with pending order 1, are skipped. Marker `-2` receives
special acceptance. An explicit individual target bypasses the random group
selection. The 163-case lifted-code probe confirms these rules with synthetic
records and controlled random returns; it does not measure whether a particular
choice was tactically good.

It would be wrong to describe all targeting as random. `40B824`/`464AE8` implement
a separate nearest-eligible selection for the side/class order. Distance helper
`47B580` uses an original approximate metric: largest absolute component plus
middle component plus one quarter of the smallest. Opportunistic search
`411E64`/`411F70` scans expanding grid rings and returns an eligible object.
`40B690` also resolves target positions and routes across regions via
`461458`/`4619A8`. Replacing every target mechanism with one global nearest-enemy
search would discard these distinctions and potentially mission intent.

A useful optional enhancement would score only the group members already allowed
by the current order, considering reachability, distance and threat, and retain
the current target unless a replacement is materially better. Preserve explicit
script targets and target-loss events. The existing five-slot bound makes this a
small candidate set, but its callers and selection cadence still need runtime
tracing. This is a medium-sized implementation with significant mission-balance
validation, not a proven current target-switching defect.

### Firing already has perception and skill gates

`411BDC` in [recomp_0010.c (reference)](HISTORICAL-REFERENCES.md#ref-3643e95149a2) checks the next-fire time,
range, facing, weapon availability and line query `47FE54`. That query reaches the
collision ray routines `47FEF4`/`4803F4`. The range calculation uses
`abs(dx) + abs(dz) + abs(dy)/4` against original global `50A780`; it is not a
physical distance in metres. Weapon mounts at craft `+70/+74` and used-mask `+F4`
control firing. A masked random value must exceed 800 out of values 0–1023 in one
gate; this is not a whole-encounter firing probability.

Skill byte `+110` selects delays 1100, 700 or 400 game-clock units for values
1, 2 and 3. Weapon codes `0x38`/`0x3C` multiply those delays by seven. These
constants alone do not establish shots per second because other gates and update
cadence intervene. There is no basis here for claiming NPCs lack line of sight,
firing delays or skill differences. Whether all weapons and paths correctly avoid
friendlies, lead moving targets or handle partial cover remains unresolved.

### A confirmed one-sided aim-error calculation

The launch path `4151F8`, specifically `415276`–`4153C6` in
[recomp_0012.c (reference)](HISTORICAL-REFERENCES.md#ref-38957c9ad3fb), adds independent random offsets to
three signed vector components and then normalizes at `4153CA`. RNG `469060`
returns a value masked to 0–32767. The measured formulas are:

| Skill byte | Offset per component | Possible range before normalization |
| --- | --- | --- |
| 1 | `(rng % 150) - 300` | −300 to −151 |
| 2 | `(rng % 70) - 140` | −140 to −71 |
| 3 | `(rng % 35) - 70` | −70 to −36 |

All offsets are negative. Nine executions of the actual original x86 branches,
with controlled legal RNG returns, matched the three-component formula. An
exhaustive arithmetic sweep covered all 32,768 possible masked values per skill.
This confirms biased vector perturbation, rather than symmetric spread. Weapon
flags whose low two bits equal 1 take a different mount-forward-vector path and
bypass this spread.

This is a strong candidate for an optional aiming correction, but not yet a
proven gameplay bug: projectile behaviour, coordinate interpretation, normalization,
intentional difficulty tuning and hit rates still need checking. A centred error
cone should be compared at matching angular dispersion, across headings and
skills, while preserving reaction delays and weapon identity. Simply centring the
existing values could make some enemies substantially more accurate. No spread,
damage or difficulty changes were made.

## Civilian traffic and navigation

Ambient constructor `41330C` installs the traffic lifecycle; `4137B4` updates the
body, runs `413FD0` → `40C7B8`/`40C7D4`, and schedules its next decision using
interval `+9C`. The shared state machine uses road/cell helpers, state `+AC`,
route vectors `+B8/+C4`, direction byte `+112`, intersection pointer `+E4` and claim
flag `+113`. These are inferred semantic roles. The source is mainly
[recomp_0011.c (reference)](HISTORICAL-REFERENCES.md#ref-f687c6d4abf7),
[recomp_0006.c (reference)](HISTORICAL-REFERENCES.md#ref-e460eb01e1fd) and
[recomp_0009.c (reference)](HISTORICAL-REFERENCES.md#ref-b83aa5c47e7e).

Existing mechanisms include:

- Intersection occupancy checks, claims/releases and stopped waiting states at
  `40CA94`–`40CC1B`, with a 120-tick retry on an occupied path.
- Ground-only forward search `410118`, entered when field `+98` is zero, with a
  bounded route horizon of `0x4000` raw planar distance.
- Leader-speed matching, half leader speed within `0x3000` raw distance, and a
  stop threshold below raw speed 250. The planar metric is largest absolute
  component plus half the smaller, not Euclidean distance.
- Height, direction, segment and lateral filters in `410B04`, plus activation,
  respawn, population and timed retry paths in the ambient lifecycle.
- Special treatment allowing mission traffic to remove/recreate an ambient
  blocker in `410249`–`4102B3`. Any new recovery must preserve mission ownership.

These mechanisms rule out a simplistic diagnosis that traffic has no avoidance
or recovery. Abrupt threshold changes make smoother braking a reasonable design
candidate, but stop/start oscillation and jam frequency have not been measured.
The moving decision interval is based on `(segment_length << 8) / speed`, with a
16-tick zero-quotient fallback; stopped traffic uses 120 ticks. Measure interval
and reaction latency before changing the scheduling policy. Ground following
thresholds must not be generalized to flying civilian craft.

### Rendering can influence traffic decisions

This is the strongest architectural finding. Original `402038` runs with the
outer drawing cadence and advances vehicle orientation. A stopped candidate in
`410B04` lacks a velocity direction, so `410C93`–`410CB0` reads its transform's
forward direction instead. That heading affects whether the candidate counts as
traffic ahead. The existing [offscreen orientation correction](SHADOW-ORIENTATION-20261103.md)
changes animation eligibility for shadow vehicles; its documented potential to
change traffic is consistent with this consumer. [Demo playback](DEMO-TOOLS.md)
already journals animation timing and visibility because they can affect replay.

The improvement is to evaluate traffic-critical orientation at simulation time,
with rendering consuming/interpolating that state. It must preserve animation
callbacks and replay ordering; blindly increasing AI frequency or running every
animation twice would be unsafe. The dependency is confirmed by source. No new
live experiment here proves that a camera direction, F4 toggle or frame-rate
change currently causes a visible jam.

The [civilian collision option](SHIP-COLLISIONS.md) enables player–civilian contact;
it does not add all civilian–civilian or civilian–NPC contacts. Collision masks,
avoidance decisions and road reservations are separate mechanisms. Enabling
more contact pairs is not by itself an AI improvement.

## Recommended development order

Effort and risk below are engineering judgments, not measured delivery estimates.
All proposals should retain an original-behaviour option. No new setting names
or features in this table currently exist.

| Priority | Work | Expected benefit and implementation boundary | Relative effort / risk |
| --- | --- | --- | --- |
| First | Bounded decision telemetry | Record order/target changes, rejection reasons, LOS/fire gates, route progress, blocker, interval and simulation time. Stable IDs must include object lifetime to handle address reuse. Sample/aggregate rather than logging every inner-loop check. | Small–medium / low if observation remains read-only |
| High | Simulation-owned traffic heading | Make traffic sensing consistent across visibility and rendering cadence; separate authoritative heading from visual interpolation. Preserve expiry callbacks and replay event order. | Medium–large / high compatibility risk |
| High | Optional centred aim error | Remove measured directional spread bias if encounter testing confirms improved fairness. Match spread and skill curves; preserve reaction/cooldown and weapon-specific bypass. | Small arithmetic change / medium–high balance risk |
| Medium | Target scoring within permitted groups | Prefer reachable threats and avoid unnecessary switches without overriding explicit mission orders. Keep nearest-side and opportunistic modes distinct. | Medium / medium–high mission risk |
| Medium | Smooth following and bounded blocked recovery | Use relative speed and clearance for braking; add recovery only for reproduced prolonged no-progress. Retain intersection reservations, route constraints and mission priority. | Medium–large / medium–high traffic risk |
| Later | Wingman formations and coordinated attacks | Potentially improve escort spacing and attack roles, but wingman command ownership and mission-specific expectations need a dedicated trace and encounter recordings first. | Large / high campaign risk |

Do not start by replacing the whole state machine, adding a general navmesh,
raising weapon accuracy globally, implementing `SetMood` by guessing its meaning,
or allowing NPCs to pursue enemies across scripted restrictions. The existing
engine has reusable navigation, perception and event machinery; preserve those
contracts while improving a demonstrated weakness.

## Validation completed and next acceptance gates

Completed checks:

1. Fresh read-only parsing of 51 scripts, including 35 campaign scripts; all read
   archive hashes unchanged.
2. Actual lifted `465028`: 28 dispatcher invocations covering order storage,
   five-slot groups, replacement, patrol reference and special callback gating.
3. Actual lifted `40B770`: 163 selector cases, including every combination of
   five start positions and 32 active masks, null/special/order-1 handling and
   direct-target results.
4. Both lifted-code probes passed AddressSanitizer and UndefinedBehaviorSanitizer.
   Alignment checking was excluded for original x86 unaligned memory fields;
   this is not an unrestricted sanitizer pass. Their external calls were stubbed
   as described in the individual reports.
5. Nine original-byte spread cases and three exhaustive arithmetic sweeps passed;
   normalization and projectile creation were not executed.
6. Documentation/source-pointer and local-link checks. No runtime implementation
   changed, so no whole-game rebuild or unrelated test-suite rerun was performed.

The dispatcher harness initially used the wrong synthetic return-stack
expectation; it was corrected to supply the original return slot. That was a
probe setup failure, not an NPC defect. The final results above use the corrected
harness.

Before implementing behavioural changes, add the bounded telemetry and capture
private, silent encounters using copied saves/settings. Compare the same traffic
scenario at 30/60/120 rendered frames per second, camera directions and shadow
states; measure route progress, stopped durations and minimum separation. For
combat, compare spread across headings, hit rates by skill/weapon, time to first
shot, LOS rejection, target switches and objective completion. Test explicit
orders, group-target loss, escort objectives, closed gates, cross-region routes,
pause/time-stop, and record/replay/rewind. A changed deterministic AI policy may
require an explicit demo compatibility revision; equal player inputs do not imply
equal NPC outcomes.

No broad campaign, wingman formation, flying-civilian avoidance, turret-specific
behaviour, CPU performance or Windows acceptance is claimed. There is no live
before/after gameplay result and no installed AI enhancement to roll back.
