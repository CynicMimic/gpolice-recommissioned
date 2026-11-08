# Mission 1 acceptance evidence

**Accepted 2026-11-01:** the repaired native build completed Mission 1 through
normal controls, confirmed by the user and read-only objective/accomplishment
observations. Its save reloads into Mission 2 briefing. See TESTING.md and
[evidence/mission1-completion.json (reference)](HISTORICAL-REFERENCES.md#ref-28e1daa3154e).
The optional Epsilon objective was not completed. The following original-script
analysis and test-route notes are retained as reference, not pending acceptance.

This is a read-only analysis of the original OEM executable and Mission 1
resources, supporting private native playtests. It does not establish completed
gameplay acceptance. Source identities, all decoded portal coordinates, and
authored mission objects are in
`evidence/mission1-original-structure.json`. Raw extracted payloads and
disassembly remain under the ignored `local/mission1-analysis` directory.

## Mission route and objective sequence

Mission 1 has two primary objectives, “Scan Crates For Illegal Arms” and “Seek
Out And Destroy Smuggler”, and the secondary “Protect Ground Team Epsilon”.
These are the original MOT Mission1 labels. The briefing instructs the player
to scan containers, monitor suspicious cargo until the arrest team arrives,
and avoid firing unless fired upon.

The initially present aircraft is a fighter, not the cargo convoy. Startup
event 1 creates mission object 8 (`SHP fyter2Fyter2`, resource 7972) and gives it
a patrol waypoint at `[1516885,30000,1769472]`. Entering dome 3 activates the
“unidentified craft” message and, two relative-time units later, its attack on
the player. Event 4 detects that this fighter no longer exists and opens the
gate from dome 3 to dome 4. The transport and crate groups appear when the
player enters dome 4. This explains why scanning the initial scene does not
find the containers.

The original GRD gate loader at `0x460F90` provides this route. Coordinates
are signed original world units, in X/Y/Z order; they are navigation targets
for real flight controls, not values to write into guest state.

| Leg | Entrance center | Exit center | Direction |
|---|---|---|---|
| Devorr, dome 2 to dome 3 | `[622592,10240,1818624]` | `[1081344,10240,1818624]` | East, heading 90° |
| Dome 3 to dome 4 | `[1392640,10240,2064384]` | `[1392640,10240,2523136]` | Increasing Z, heading 0° |

Approach an entrance from inside its dome, lower to approximately Y=10240,
align with the tunnel axis, and cross using modest thrust. The native start
position around `[214016,27307,2014891]` is above the entrance center; a
previously raised position around Y=38000 is unsuitable for a straight entry.
The second gate remains closed until the fighter branch completes. These
coordinates identify authored centers; actual clearance, approach obstacles,
and safe speed require the native visual playtest.

The private flight's measured displacement establishes the heading convention:
heading 0° points toward increasing Z, and 90° toward increasing X. From the
initial X/Z position, the approach point `[590000,10240,1818624]` is therefore
around heading 117°, not 63°. A prior provisional compass interpretation was
incorrect; the coordinates themselves were correctly decoded.

Inside dome 4, the navigation waypoint is `[1135957,30000,3083946]`.
Proximity event 6 uses waypoint `[1159192,20000,3075072]`, with both threshold
fields set to 150000, and announces that the containers should be scanned.
The transport shape is resource 12159 (`transpt6Trana6`); crate shape 9550 is
`tcrateTcrate`. Event 17 identifies the group containing mission objects 19 and
20, announces illegal arms and Epsilon's dispatch, completes objective 0, and
makes objective 1 available. Completing any arbitrary aircraft scan alone
does not prove this mission objective transition.

## Scan procedure and observations

With the imported mod controls, tap the right mouse button and release it,
then hold the selected object in the acquisition box. C changes the view.
The original action mask is `0x80`; the repeat guard is 300 simulation ticks.
Holding Scan cycles the selected target and resets the countdown repeatedly.
A new selection initializes 5000 ticks. Leaving the acquisition box also
resets the countdown. Completion sets the counter to -1, sets the descriptor's
scanned bit, and calls the mission object's identification callback.

The inspected acquisition path uses projected screen position, bounds at
`0x509DBC`/`0x509DC0`, and render flags. A fixed world-distance scan limit has
not been established. Five thousand simulation ticks must not be reported as
five measured wall-clock seconds without checking the native clock.

| Read-only value | Meaning and original evidence |
|---|---|
| DWORD `0x51DC14` | Head of scan descriptor list |
| DWORD `0x51DC18` | Selected scan descriptor |
| Signed DWORD `0x53177C` | Countdown: reset 5000; completion -1 |
| Descriptor `+0` | Next descriptor |
| Descriptor `+4` | Classification |
| Descriptor byte `+8` | Bit 0 eligible in acquisition box; bit 1 scanned |
| Descriptor `+0xC` | Gameplay object pointer |
| Object DWORD `+0x18` | Gameplay type; this is not the mission object ID |
| Object DWORD `+0x68`, then record DWORD `+4` | Mission record and its authored object ID |
| Object DWORD `+0x2C`, then signed DWORDs `+0x68/+0x6C/+0x70` | Transform and cached X/Y/Z position |

List traversal must reject invalid pointers, detect cycles, and have a finite
node cap. External reads are non-atomic; a transition should be corroborated
over successive observations and by the displayed/audio result.

## Objective, health, and pause observations

| Address | Meaning |
|---|---|
| `0x531FCC` | Defined objective mask |
| `0x5321B4` | Available objective mask |
| `0x5321B8` | Completed objective mask |
| `0x5321AC` | Failed objective mask |
| `0x531314` | Current player pointer |
| Player `+0x1F3` | Signed raw health; HUD percent is `max(0,trunc(raw*100/5001))` |
| `0x532494` | Nonzero when paused |

For gate state, traverse DWORD `0x50A770`: each node has next pointer `+0`,
source-region word `+0x1C`, destination-region DWORD `+0x3A`, and open-state
DWORD `+0x4C`. Original `0x461A84` matches the source/destination pair and sets
the open state. A 0-to-1 transition for source 3/destination 4 independently
shows the fighter branch's gate unlock.

The original map counts bits 0–15 as primary and bits 16–31 as secondary.
Completed primary count is the population count of
`defined & completed & 0xFFFF`; secondary uses `0xFFFF0000`.
Command names at `0x50A598` and the dispatch table at `0x462B30` independently
identify Objective Done at `0x463059`, ObjectiveAvailable at `0x46309F`, and
Objective Fail at `0x4630C8`. The initial observed Mission 1 masks reported by
the parent probe are defined `0x10003`, available `1`, completed `0`, failed `0`.

The health calculation is the original HUD routine `0x452F20..0x452F58`;
it draws the number at `0x453066` and the CRITICAL label when the result is
at most 5. `+0x1F3` is health, correcting an earlier provisional fuel guess.
Pause writes are at `0x45873D` (1) and `0x451878` (0).

The read-only observer also exposes the original mission accomplishment flag
at `0x5321A0` and its time at `0x5321A8`. The original `MissionAcomplished`
command (opcode 12, `0x463123..0x463131`) sets these. Its execution, together
with the objective masks and original ending/debrief, is stronger evidence of
mission completion than a generic scene change.

For adaptive testing, `scripts/observe_native.py` traverses the loaded MOB root
at `0x5321E8`: record count WORD `+0`, first linked record DWORD `+8`, event
count WORD `+4`, event pointer array DWORD `+0x10`. Records contain next `+0`,
signed authored ID `+4`, presence bit `0x02` in byte `+8`, and category byte
`+9`. For live player/craft/vehicle/crate categories, `+0x18` points to the
gameplay object. Original `0x461B94..0x461BF5` and `0x461DBE..0x461DDB`
corroborate this layout. Event bytes `+0/+1/+2` are ID, active state and
condition; active state 1 is checked by the script engine. An inactive event
alone does not prove it fired, because scripts can explicitly deactivate it.

The observer caps records, events, scans and gates, detects list cycles and
duplicate event pointers, checks null/out-of-range reads, and rechecks roots.
Root stability does not make the full snapshot atomic. Loaded GRD region
rectangles provide `player_dome_by_bounds` only when exactly one region matches
the player's X/Z position. This matches original `IsInDome` at `0x461520`,
but does not prove tunnel traversal. Tagged resource handles are left unresolved
because invoking the resource resolver would change game state.

## After the illegal cargo scan

Objective 0 completion is an intermediate milestone. Event 17 creates Epsilon's
ground vehicles and activates their timed travel. Events 18/19 wait for their
arrival, then create the first suspect back in Devorr and a second fighter
group. Return through the original dome 4→3→2 tunnels, handling hostiles through
normal flight and weapons. Four suspect vehicles appear sequentially:

| Vehicle | Spawn X/Y/Z from original MoveAppear | Identification branch |
|---|---|---|
| Object 3 | `[453290,0,2087594]` | Event 27 identifies an innocent and creates object 4 |
| Object 4 | `[188416,0,2220032]` | Event 61 identifies an innocent and creates object 5 |
| Object 5 | `[499712,0,1944235]` | Event 62 identifies an innocent and creates object 6 |
| Object 6 | `[176128,0,1813163]` | Event 47 gives a positive weapons check and activates its attack |

These vehicles move; live mission-record/scan positions are the targeting
authority. The first three should be scanned and left intact. Event 49 detects
the armed smuggler's destruction, completes objective 1 and activates events
81/82, which call the original mission-accomplished command. Primary completed
bits should include `0x3`; `0x10003` additionally includes Epsilon's secondary
objective. The secondary attack/survival branch must not be forced to succeed.
This chain is decoded from `local/mission1-analysis/m1-events.json` and the
original Mission 1 MOB named in `evidence/mission1-original-structure.json`;
the accepted run now establishes the primary chain through actual play, as
recorded in evidence/mission1-completion.json. The secondary branch remains
unaccepted.

For a bounded collision test, record position, velocity, raw health and the
HUD before contact; show motion stopping at visible geometry; then use real
controls to retreat and show recovery. A health decrease establishes damage,
but does not alone identify a wall collision or certify the collision system.
A black world frame after contact needs separate investigation rather than
being counted as successful collision handling.

## Acceptance boundary

A useful progression is: cross the first tunnel; observe the original dome-3
message/hostile activation; defeat the fighter through normal combat; cross
the newly opened tunnel; complete one container scan; observe objective bit 0
and its original communication. Each achieved step can be reported separately.
No scripted outcome, gate, health, mission variable, or player position should
be forced to satisfy the test. This analysis neither launches the game nor
writes its state, and it does not claim complete Mission 1 or campaign coverage.

The earlier adaptive probe was stopped at the user's request after 147.67
seconds. The subsequent request to fix the combat crashes and finalize Stages
1 and 2 authorizes renewed independent development and testing. That earlier run recorded
1452 read-only observations, ordinary flight-key events, and private silent
audio. Health remained 100, but no tunnel crossing, hostile encounter or
objective completion was achieved. The game, private display and private audio
were cleaned up. See `evidence/native-navigation-observation.json` for the
checkpoint and observation timing; the local captures show the attempted
flight, not successful progression.
