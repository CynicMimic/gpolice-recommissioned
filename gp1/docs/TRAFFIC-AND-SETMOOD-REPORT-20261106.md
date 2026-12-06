# Traffic AI and SetMood: behaviour, limitations and improvement plan

The later [density assessment](TRAFFIC-DENSITY-20261106.md) verifies the saved
High profile, traces the shared collision capacity selected with each preset,
and probes its unsafe exhaustion boundary. It adds a concrete prerequisite to
any proposed population increase; no higher setting has been installed.


Report date: 6 November 2026. Target: the active native Linux G-Police port,
using its preserved OEM v1.19.2 logic and original mission resources.

The later [Mission 4 distribution investigation](TRAFFIC-DISTRIBUTION-20261106.md)
explains heavier traffic near the first gate through absolute steering targets,
road-rule preferences, spawn eligibility and region population controls. It adds
focused original-byte probes and distinguishes those mechanisms from unmeasured
live road counts.

## Assessment

Traffic is the stronger development opportunity. It already has road following,
intersection rules, vehicle sensing and recovery. Its main architectural weakness
is that sensing can depend on orientation maintained by the rendering/animation
path. Its speed and update calculations also contain sharp transitions worth
measuring in controlled encounters. Improving those mechanisms offers a more
grounded route than replacing the entire traffic system.

`SetMood` is not established as an NPC personality or aggression control. The
original command takes one scalar value, with no explicit NPC/group argument,
and the inspected executable never consumes that value in its command handler.
It is widely authored in mission data, but that does not make it an active AI
feature. The expanded evidence supports retaining it unchanged while recovering
its intended meaning, rather than guessing what its three values should do.

This report expands the [initial NPC assessment](NPC-AI-STUDY-20261106.md).
No game, normal build or installed behaviour was changed. The new results come
from source tracing, archive parsing and isolated execution of original x86
instructions. They are not new live gameplay measurements. The
[evidence summary (reference)](HISTORICAL-REFERENCES.md#ref-e0113a635dd3) links the reproducible
probes and detailed census.

## 1. What traffic currently does

### Separate ownership, shared movement

Ambient traffic has its own creation, activation, destruction and respawn
lifecycle. Constructor `41330C` creates that object family; scheduled callback
`4137B4` advances it and calls `413FD0`, which reaches the common movement code
through `40C7B8`/`40C7D4`. Mission vehicles use some of this movement machinery
but retain their mission records, orders and objectives.

This distinction matters. A civilian car, a mission escort and a flying civilian
are not interchangeable objects. Copying a mission controller onto a smaller
ambient object would be structurally unsafe, and making all traffic obey the
same avoidance policy could break scripted vehicles.

The traced fields include the scheduled interval at `+9C`, movement speed at
`+A0`, desired speed at `+A4`, movement state at `+AC`, route vectors at
`+B8/+C4`, intersection reference at `+E4`, direction at `+112` and participation
flag at `+113`. These are inferred descriptions of original fields, not recovered
source-code names. Addresses are hexadecimal; physical distances and speeds are
kept in original units.

### Roads and intersections already constrain movement

The movement state machine consults road/cell helpers, selects routes and checks
intersection state. The `40CA94`–`40CC1B` path can claim/release participation,
stop a vehicle and retry. Intersection helpers `4110F8` and `41121C` use a
four-phase timing scheme: each phase spans 10 seconds in a 40-second cycle. This
is an internal intersection selector; the trace does not prove a corresponding
visible traffic-light animation at every junction.

The selector also considers participant and priority counts and can skip
unneeded directions in a waiting state. It is not an unconditional ten-second
stop for every approach. Shared records maintain per-direction participants,
active claims and the claimed direction; removal and cell transitions have
release paths. Those paths need lifecycle testing before any new timeout policy.

A stopped vehicle is therefore not automatically stuck. It may be waiting for
an allowed phase, another participant, an authored stop or a blocked route.
Any diagnostic or recovery system must distinguish these legitimate waits from
failure to make progress.

### Ground vehicles already look ahead

The forward-following path `410118` is entered from a ground-only branch where
field `+98` is zero. It follows road segments and queries nearby candidates with
`410B04`/`410D98`, over a bounded raw planar-distance horizon of `0x4000`.
Candidates are filtered by height, direction, segment position and lateral
clearance. These are not unrestricted nearest-object searches.

For a selected leader, the existing response can reduce the follower's desired
speed to the leader's desired speed, or half that speed when closer than
`0x3000` (12,288 raw distance units). A resulting speed below 250 becomes zero.
It does not increase the follower's existing desired speed in this branch.
The planar distance approximation is the larger absolute axis difference plus
half the smaller. None of these numbers is asserted to be metres or kilometres
per hour.

Seven executions of the original following arithmetic confirm the threshold
behaviour. The following examples use synthetic inputs after leader selection;
they do not demonstrate a real collision or jam:

| Distance input | Follower desired speed | Leader desired speed | Resulting follower desired speed |
| ---: | ---: | ---: | ---: |
| 12,287 | 6,000 | 4,000 | 2,000 |
| 12,288 | 6,000 | 4,000 | 4,000 |
| 12,287 | 6,000 | 0 | 0 |
| 12,288 | 6,000 | 0 | 6,000 |
| 12,000 | 6,000 | 499 | 0 |
| 12,000 | 6,000 | 500 | 250 |

The one-unit changes expose discontinuities in the requested speed. They do not
prove instantaneous changes in world velocity: other movement/interpolation
code participates. In particular, a stopped leader outside the close threshold
leaves desired speed unchanged on this branch, but other sensing or route rules
may still stop the vehicle.

This makes smoother braking a plausible improvement. It does not justify the
claim that cars currently have no obstacle avoidance. Both the examined following and intersection-claim branches are ground-only.
These results do not describe flying civilian avoidance.

### Update timing is variable and tied to travel

The expanded trace establishes milliseconds through original timer `482540`, its
`timeGetTime` import, and the scheduler path through `4684A0`/`47A7DC`. This
refines the initial report's conservative description of “game-clock units.”

Stopped retries use 120 ms. A moving branch calculates approximately:

`interval = (segment_length × 256) / speed`

It uses a 16 ms fallback only when the integer quotient is zero. Sixteen is not
a minimum interval. When the quotient is nonzero, the code also recalculates
movement speed from the segment length and rounded interval. Eight original-byte
branch probes establish these examples for the tested path:

| Raw segment length | Raw speed | Resulting interval | Recalculated raw speed |
| ---: | ---: | ---: | ---: |
| 4,096 | 6,000 | 174 ms | 6,026 |
| 4,096 | 1,500 | 699 ms | 1,500 |
| 4,096 | 250 | 4,194 ms | 250 |
| 24 | 6,000 | 1 ms | 6,144 |
| 256 | 6,000 | 10 ms | 6,553 |
| 16 | 6,000 | 16 ms fallback | 6,000 |
| 4,096 | 0 | 120 ms stopped retry | 0 |

These are legal synthetic arithmetic examples, not measured delays in a played
mission. The callback may also be affected by lifecycle or other scheduled
activity. What they establish is that the formula admits both short and long
intervals and participates in movement construction.

The active callback schedules from its previous due timestamp, and the event
scheduler processes due records in time order. A slow rendered frame can cause
multiple due decisions to run. Position evaluation separately advances movement
from elapsed time and velocity; a long decision interval does not imply the car
visually teleports or moves only once per interval. Some recovery paths add fixed
speed increments per decision, such as +500, which would also change if the same
controller were simply called more often.

Consequently, a simple “cap every AI update at 100 ms” patch would be poorly
justified. A useful redesign would separate sensing opportunities from the
scheduled end of a movement segment, preserving travel duration and trajectory.
First measure the intervals actually used in traffic and which events can cause
an earlier reassessment.

### Recovery and mission priority already exist

The ambient lifecycle includes range-based removal, activation retries,
population constraints and recreation. Failed activation can retry after
1–1.999 seconds; spawn-search attempts are bounded. There is also a specific
path at `410249`–`4102B3` that allows a mission vehicle to remove/recreate an
ambient blocker under its existing conditions.

These mechanisms may be deliberate compromises to keep authored action moving.
An enhancement should record why a vehicle was removed or recycled and preserve
mission priority. Replacing them with universal collision or persistence rules
could turn an unobtrusive compromise into a blocked escort objective.

## 2. The important rendering-to-traffic dependency

Vehicle orientation is not always solely a simulation result. Original outer
animation routine `402038` runs with drawing cadence and may skip invisible
objects. The native offscreen-shadow correction permits additional eligible
vehicles to animate, so their shadows retain their heading.

Traffic sensing provides a concrete consumer. In `410B04`, when a candidate's
planar velocity is zero, `410C93`–`410CB0` falls back to the candidate transform's
forward direction. That direction helps decide whether it is a vehicle ahead.
A rendering-controlled orientation can therefore enter an AI decision.

```mermaid
flowchart LR
    A[Drawing cadence and animation eligibility] --> B[Vehicle orientation]
    B --> C[Stopped-candidate direction test]
    C --> D[Leader selection]
    D --> E[Traffic speed decision]
    F[Simulation position and velocity] --> C
```

The dependency is source-confirmed. A new live comparison has not established
how frequently it changes traffic in practice, nor that it causes a particular
jam. The [existing orientation investigation](SHADOW-ORIENTATION-20261103.md)
already documents that the shadow eligibility change can affect traffic. The
[current demo system](DEMO-TOOLS.md) records animation cadence and visibility
because replay needs those inputs.

The preferred architectural change is to give simulation ownership of the
orientation needed for sensing, while rendering evaluates or interpolates the
visual pose. This is more precise than forcing all animations to run constantly.
Some original animation paths also invoke expiry callbacks; blindly running a
second tick could duplicate effects or destruction. The new ownership must be
traced through those callbacks and through record/replay/rewind.

### Existing native changes must be accounted for

The port already expands civilian candidate range in selected graphics modes.
`src/world_options.c` and its guarded integrator adjust the traffic search grid
and selected ranges; they retain a byte-domain grid-radius limit of 127 instead
of the original 14 when the extended table is prepared. Those limits are grid
radii, not guarantees of 127 vehicles or a new traffic-density setting. Search
range has its own bound, and the original population/lifecycle rules still matter.

Original startup also sets both ambient family population caps according to
profile byte `504FDD`: value 4 gives 120 per family, value 3 gives 60, and the
fallback gives 20. Region rules further disable or scale family populations.
For region field `q` in 0–3, the inspected activation threshold is
`cap × (4−q) / 4`, while the active recycling threshold is `cap × (6−q) / 6`,
using original integer arithmetic. These are source rules, not a measurement of
the user's current profile or actual visible vehicle count. Initial snapshot
values alone would give a misleading answer because startup overwrites them.

The range extension does not proportionally increase those population caps.
A larger candidate area can therefore plausibly spread the same population more
widely. Sparse nearby streets may be a distribution issue rather than weak route
AI; that hypothesis needs measurements before increasing density. Count active
vehicles by family and distance band separately from vehicle decisions.

The [civilian collision option](SHIP-COLLISIONS.md) adds player–civilian contact.
It does not simply enable every civilian–civilian or civilian–NPC pair. More
collision pairs could create new blocking situations without improving decisions.
Tests should distinguish the original traffic policy, the expanded candidate
range, offscreen animation eligibility and player contact.

## 3. SetMood: what the original data and code actually establish

### It is a scalar command with an inactive handler

The original descriptor table identifies `SetMood` as opcode 31, argument class
14. The same argument class is used for several scalar commands. The loader's
class-14 branch at table `4607EC` goes directly to `460B84`, without relocating an
object pointer. Authored `SetMood` records contain a scalar 0, 1 or 2 at offset
`+4`; none of those argument words is a resource relocation.

At execution time:

1. The generic dispatcher reads opcode 31 and argument class 14.
2. Argument handler `462C94` puts the command-record pointer into local frame
   slot `+62`. It does not read the scalar itself.
3. Opcode table `462B30` sends command 31 to `46387C`.
4. That branch advances the command index and continues the event.

Twelve executions of the original x86 command path covered all three authored
values and four inherited argument contexts, including previous and dynamic
subject/target references. The scalar at `command+4` was never read. All observed
writes were dispatcher-frame bookkeeping; no NPC order routine was called.
The probe stopped at the next command boundary, so it does not claim to execute
whole event conditions or event cleanup.

This is stronger evidence than a label search or an apparently empty function.
For this supported executable, the traced command has no mood-setting effect.
There is no “turn SetMood back on” switch or known replacement behaviour.

There is also no explicit subject in the command record. That weakens the idea
that it was a direct per-NPC personality instruction. It does not prove the
original design was global: an unfinished implementation could have used an
implicit event actor. The intended scope and consumer remain unknown.

### Authored usage is extensive but uneven

The new census examines 51 original mission scripts. It finds 274 unique authored
SetMood command records in 33 scripts. Of those, 242 occur in 27 of the 35
campaign missions:

| Scalar | Campaign occurrences | All inspected scripts | What the campaign context supports |
| --- | ---: | ---: | --- |
| 0 | 93 | 105 | 58 occur under a top-level `NotExists` condition; 16 under `Startup`. Often accompanies transitions after an entity/group ceases to exist. |
| 1 | 131 | 149 | 111 share an event command list with `Attack`. Strong association with combat-related authored events. |
| 2 | 18 | 20 | Spread across presence, absence, destruction, startup and timing conditions. No reliable semantic label recovered. |

These are occurrences in stored command lists, not counts of events that execute
in a campaign playthrough. Conditions may never become true, and event activation
controls execution. Nested conditions and the subject arguments are not fully
interpreted by this census.

The data is consistent with an authored encounter/intensity cue. It does not
prove that 0 means “passive,” 1 “aggressive” or 2 “flee.” Nor does it prove a music
mood controller: an adaptive soundtrack is a plausible alternative interpretation,
but no consumer or original enum defining those meanings was recovered. The
bounded printable-string scan of the prepared image found the `SetMood` name,
not human-readable labels for its three values.

### Concrete Mission 1 examples

Event numbers here are zero-based table indices from the original mission data,
not player-facing objective numbers.

| Event index | Top-level condition | Relevant command context | What can be concluded |
| ---: | --- | --- | --- |
| 12 | `TimeRelative` | `Attack`, `SetMood(1)` | Attack has its own active order path; the inactive mood command is not required to issue that attack. |
| 32 | `NotExists` | `Communicate`, `SetMood(0)`, `DeactivateEvent` | Value 0 accompanies an absence-related transition. The subject and narrative meaning are not inferred here. |
| 55–57 | `NotExists` | `Communicate`, `SetMood(2)` | Value 2 is not restricted to attack events; its intended meaning remains unresolved. |
| 85 | `NotExists` | `Objective Fail`, `DeactivateAll`, `Communicate`, `SetMood(0)` | A simple “0 means everything is safe” interpretation would be unjustified. |

Another Mission 1 event contains both `Attack` commands and `SetMood(0)`, so even
the strong value-1/combat association is not a universal rule.

### Relationship to traffic

No link from this inactive command path to the traffic controller or intersection
state was found. Making civilians panic, flee, accelerate or stop in response to
SetMood would be a newly designed feature. Its widespread placement would affect
many scripted transitions, including failure and cleanup contexts.

The correct preservation action is to keep the original command behaviour and
its data. For further research, an observational event trace can display the raw
scalar alongside surrounding commands without assigning a behavioural meaning.
If another original build, platform implementation or authoring document later
reveals the intended consumer, that evidence can guide a separate compatibility
assessment. Absence of the effect here does not prove the same command was unused
on every release or platform.

## 4. Recommended improvement programme

### Stage A: observe and classify

Add bounded, optional traffic telemetry before changing decisions. Capture
entity identity plus lifetime generation, time, position, route progress,
actual/desired speed, state, scheduled interval, selected blocker, intersection
participation, animation eligibility and the reason for waiting or recycling.
Use a bounded buffer with an explicit dropped-record counter so diagnostics do
not silently create unbounded memory use or per-frame file overhead.

Distinguish planned waits from failures. A red-phase wait, scripted stop or
intentional escort hold should not count as a jam. Progress should be measured
along the route or between valid route transitions; straight-line distance to
the destination alone can misclassify a vehicle taking a necessary detour.
SetMood tracing should record raw values and event identity only. It must not
change traffic or add meaning to those values.

### Stage B: separate sensing from visual updates

Prototype simulation-owned sensing orientation in an isolated candidate build.
Retain the original option for comparison. Reuse known transforms and fixed-point
rules; avoid making collision decisions depend on a visually smoothed pose.
Account explicitly for animation callbacks and object destruction/reuse.

Compare equivalent private scenarios across camera direction, shadow state and
rendering rates. First test whether the current build diverges, then whether the
candidate removes the relevant dependency without breaking movement or replay.
Do not promise that this change alone fixes all traffic congestion.

### Stage C: smooth following and improve responsiveness

Within existing lane and height constraints, consider a braking rule based on
clearance and relative closing speed. Use separate entry/exit thresholds for
braking so a vehicle does not repeatedly change policy at a single boundary.
Preserve speed limits and mission-specific priority.

If recorded intervals cause delayed reactions, schedule extra sensing separately
from segment completion. Do not shorten a travel duration while leaving its speed
recalculation unchanged. This work should start with ground traffic; flying
traffic requires its own clearance and three-dimensional route assessment.

### Stage D: recover only from demonstrated failures

For reproduced persistent blockage, choose a bounded progression: reassess the
blocker, verify intersection participation, attempt a legal alternate route or
small recovery movement, then use the existing ambient recycling policy only
where its conditions allow. Never recycle a mission-critical vehicle merely
because it has been stationary for a timeout.

Increasing traffic density, enabling every collision pair, adding a new navmesh
or inventing a SetMood-driven global panic system should be separate projects.
They broaden the behavioural change and make cause-and-effect testing harder.

## 5. Acceptance criteria and practical limits

| Question | Useful measurement or scenario | Acceptance boundary |
| --- | --- | --- |
| Does presentation alter decisions? | Same scenario at different camera directions, shadow states and 30/60/120 rendering rates; compare route/blocker decisions at simulation times. | Explain original differences and remove the intended dependency without duplicated callbacks. |
| Is following smoother? | Stopped and moving leaders, threshold crossings, sudden braking, queues. Measure minimum clearance, collisions, speed changes and stop/start transitions. | Smoother behaviour must not increase contact or violate lane/height rules. |
| Are junction waits correct? | Each approach over complete 40-second phase cycles, competing cars and blocked exits. | Planned waits remain valid; ownership is released when appropriate; no starvation introduced. |
| Is recovery safe? | Ambient blockage, mission escort, closed gate, despawn/reuse and player contact. | Preserve scripted objectives and distinguish deliberate stops from failure. |
| Is replay compatible? | Record/playback/seek/rewind, pause and time-stop, with both policies. | Preserve exact supported behaviour or explicitly version/reject incompatible recordings. |
| Is performance acceptable? | Busy traffic with the existing extended range, diagnostic buffer saturation and several sensing rates. | Report measured CPU and memory costs; do not infer whole-game FPS from arithmetic probes. |
| Has SetMood acquired new meaning? | Trace actual event executions with raw values; compare against authoritative original implementation evidence if found. | No behaviour change based solely on the name or co-occurrence statistics. |

The original-byte probes test arithmetic and command dispatch, not full traffic
physics, real intersection lifecycle, mission completion or subjective feel.
All automated gameplay validation proposed above must use private offscreen
displays, hardware-free silent audio, copied saves/settings and owned cleanup.
No such game launch occurred for this report. Windows, full campaign acceptance
and flying-civilian behaviour remain outside the measured results.

## 6. Evidence, reproduction and source map

The prepared original snapshot has SHA-256
`26102bf8b21a4cea8b9a8bbe197543568d135b45aa051d421e01116b2903eb64`.
All inspected archive hashes were unchanged before/after the fresh census.
The following results belong to this expansion, rather than rebranding the
initial NPC study's tests as new results:

- [SetMood census (reference)](HISTORICAL-REFERENCES.md#ref-24d13d3a5e33): 274 command
  records across 33 scripts, with per-mission values and complete surrounding
  event command names. Reproduce with
  [census_setmood.py (reference)](HISTORICAL-REFERENCES.md#ref-1602d362c88f).
- [SetMood execution probe (reference)](HISTORICAL-REFERENCES.md#ref-804034000a1b):
  12 original-byte cases, memory-access trace and dispatch disassembly.
  Reproduce with [probe_setmood.py (reference)](HISTORICAL-REFERENCES.md#ref-edbee10a213f)
  using the project's existing `.venv` Python and Unicorn/Capstone libraries.
- [Traffic arithmetic probe (reference)](HISTORICAL-REFERENCES.md#ref-5c7c6b08dc06):
  22 original-byte cases: seven following branches, eight interval branches and
  seven complete phase-wait calls. Reproduce with
  [probe_traffic.py (reference)](HISTORICAL-REFERENCES.md#ref-994195d6ce55) using the
  existing `.venv` Python. All inputs are synthetic, not encounter measurements.

| Subject | Original addresses | Current source |
| --- | --- | --- |
| Ambient lifecycle and scheduled callback | `41330C`, `4137B4`, `413DE0`, `413FD0` | [recomp_0011.c (reference)](HISTORICAL-REFERENCES.md#ref-f687c6d4abf7) |
| Route/intersection states and interval calculation | `40C7D4`, `40CA94`, `40D48A` | [recomp_0006.c (reference)](HISTORICAL-REFERENCES.md#ref-e460eb01e1fd) |
| Following and stopped-heading fallback | `410118`, `4102F6`, `410B04`, `410C93` | [recomp_0009.c (reference)](HISTORICAL-REFERENCES.md#ref-b83aa5c47e7e) |
| Intersection phase selection/wait | `4110F8`, `41121C` | [recomp_0009.c (reference)](HISTORICAL-REFERENCES.md#ref-b83aa5c47e7e) and [recomp_0010.c (reference)](HISTORICAL-REFERENCES.md#ref-3643e95149a2) |
| SetMood argument loading | `460B10`, table `4607EC` | [recomp_0055.c (reference)](HISTORICAL-REFERENCES.md#ref-e8a84df91441) |
| SetMood command dispatch | `462C94`, `462D20`, `46387C` | [recomp_0058.c (reference)](HISTORICAL-REFERENCES.md#ref-c1d676517e0d) |
| Expanded traffic candidates | Native helpers and guarded original reads | [world_options.c](../src/world_options.c), [integration](../scripts/integrate_world_options.py) |
| Animation/replay ownership | Original outer tick and visibility journal | [demo_tools.c](../src/demo_tools.c), [demo guide](DEMO-TOOLS.md) |

The repository's generated files contain overlapping entry-point copies; the
original addresses identify the relevant logic more reliably than line numbers.
No runtime replacement was installed, so there is no gameplay rollback operation.

## Appendix: campaign SetMood distribution

The table below includes missions with no SetMood commands. Counts are static
authored records; values remain deliberately unnamed.

| Mission | Value 0 | Value 1 | Value 2 | Total |
| --- | ---: | ---: | ---: | ---: |
| M1 | 8 | 8 | 4 | 20 |
| M2 | 5 | 11 | 3 | 19 |
| M3 | 4 | 6 | 2 | 12 |
| M4 | 8 | 10 | 5 | 23 |
| M5 | 4 | 7 | 0 | 11 |
| M6 | 2 | 1 | 0 | 3 |
| M7 | 2 | 2 | 0 | 4 |
| M8 | 1 | 2 | 0 | 3 |
| M9 | 0 | 0 | 0 | 0 |
| M10 | 2 | 1 | 0 | 3 |
| M11 | 5 | 3 | 1 | 9 |
| M12 | 13 | 13 | 0 | 26 |
| M13 | 9 | 12 | 0 | 21 |
| M14 | 7 | 11 | 0 | 18 |
| M15 | 8 | 14 | 1 | 23 |
| M16 | 3 | 3 | 0 | 6 |
| M17 | 1 | 6 | 0 | 7 |
| M18 | 1 | 3 | 0 | 4 |
| M19 | 1 | 0 | 0 | 1 |
| M20 | 0 | 0 | 0 | 0 |
| M21 | 1 | 1 | 0 | 2 |
| M22 | 4 | 5 | 0 | 9 |
| M23 | 1 | 1 | 0 | 2 |
| M24 | 0 | 0 | 0 | 0 |
| M25 | 0 | 0 | 0 | 0 |
| M26 | 0 | 0 | 0 | 0 |
| M27 | 0 | 0 | 0 | 0 |
| M28 | 0 | 0 | 0 | 0 |
| M29 | 1 | 1 | 1 | 3 |
| M30 | 0 | 0 | 0 | 0 |
| M31 | 0 | 1 | 0 | 1 |
| M32 | 1 | 1 | 0 | 2 |
| M33 | 1 | 3 | 0 | 4 |
| M34 | 0 | 1 | 0 | 1 |
| M35 | 0 | 4 | 1 | 5 |
| **Total** | **93** | **131** | **18** | **242** |
