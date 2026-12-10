# Native recording and playback

**Controls update, 8 November 2026.** The native game now uses [Mouse and keyboard and Gamepad setup](CONTROL-SETUP.md). Debug shortcuts start unassigned. Key names and menu instructions below describe the earlier bindings used for the recorded feature checks.

Assign **Record demo** in the Debug controls section. Press the assigned input during flight to start recording from the current moment. Press it again to stop and save. Campaign objectives, advancement and saving continue normally. Closing, restarting or switching the mission finalizes the recording automatically.

The old 80-second and 131,072-step limits have been removed. Files stream to disk;
there is no configured recording duration limit. Storage, filesystem capacity
and the original engine's own long-running limits still apply. “Unlimited” does
not mean that multi-day sessions have been tested. Pauses and T time-stop do not
add stationary wall-clock time to the recording.

This supersedes [the first restoration](DEMO-TOOLS-V1-20261103.md), whose restart
confirmation, recording isolation, file layout and bounded validation remain
historical evidence. The weapons editor and persistent campaign chooser are
covered by [DEBUG-TOOLS.md](DEBUG-TOOLS.md).

## Playing and navigating a recording

Start the recorded mission at its recorded difficulty and display size. Pause with Escape and use the assigned **Demo browser** input. Select a recording with Up/Down and press Enter. Opening the browser at the main menu shows the recordings and their mission numbers. Starting playback requires the matching mission to be loaded. Leaving playback returns through the original mission cleanup.

Playback initially hides the HUD, cockpit and FPS display, and removes the
original blinking DEMO label. It saves the prior HUD setting and restores it when
playback finishes. The small bottom bar is independent of HUD visibility.

| Control Setup action or input | Effect during playback |
| --- | --- |
| Demo play / pause or Time-stop | Pause or resume the recorded action while keeping the camera movable |
| Seek backward / Seek forward | Move five seconds |
| Seek to start / Seek to end | Go to the beginning or end of the clip |
| Hold Demo pointer | Give the mouse to the playback bar. Click a button, drag the timeline to scrub, or use the wheel to jog |
| Show demo bar | Show or hide the bar |
| Cycle demo view | Cycle the original camera views |
| Mouse movement | Look around independently of the recorded aircraft |
| Free camera, camera movement and Camera boost | Detach and move the spectator camera |
| Toggle HUD | Show or hide the HUD |
| Escape | Exit playback |

The pointer and camera share the same mouse sample. Release **Demo pointer** to return mouse look to the camera. Focus changes require releasing held inputs before using them again.

`[Demo] ShowControls=true` starts with the playback bar visible. **Show demo bar** and the bar’s close button change visibility for the session. Playback pauses on the final frame so the clip can be rewound. Rewinding rebuilds the mission, resets camera detachment and preserves the requested transport pause state.

Stop an active recording with **Record demo** before opening the weapons editor or playback browser. Playback transport bindings take effect during playback. [Binding contexts](CONTROL-SETUP.md)

## What was original and what is new

The OEM executable already contains hidden paused Record Demo and Play Demo
states, mission restart with a fixed random seed, timestamp/action records, an
input replay loop and five attract-mode demo resources. The original mission
loader, action dispatcher, physics/events and view functions remain in use.

The Linux recordings browser, continuous mission history, start/stop recording
without restarting, streaming version-2 format, 64-bit timeline, rewind/seek,
playback bar, spectator mouse controls, animation-tick journaling, semantic
camera/visibility-decision capture, HUD policy and safe file publication are
**new native-port work**.
They were not hidden finished interfaces recovered
from the original executable. The prior native Record confirmation has been
removed because recording no longer restarts. The new code replaces the old
`demo.rec` file assumptions and extends input capture for native mouse/strafe.
Raw OEM `demo.rec` files are not imported. Shipped attract demos retain their
original menu-idle path, time cutoff and separate bounded-resource reader.
On 8 December 2026 that original path was found to depend on the host frame
rate and on the display settings, because it journals none of the render-side
inputs listed below. [Findings and options](ATTRACT-PLAYBACK-20261208.md#prior-work-the-ports-own-demo-player).


## How an in-flight start is reconstructed

An input recording cannot safely begin at an arbitrary moment by storing only
future keys: all earlier events, vehicles and random state matter. Rather than
serializing process pointers or host resources, `src/demo_tools.c` keeps a
private temporary input journal from the start of each ordinary mission. R marks
the clip's starting time and copies the preceding journal into its new file.
Playback reconstructs that preceding history before presenting the chosen clip.
Stopping R marks its end; the background journal continues, allowing several
clips from the same flight. Ordinary recording never sets the OEM demo/cheat
flags, changes ammunition rules, or acquires the campaign progression guard.

The temporary journal is an exclusively created, immediately unlinked file in
the save overlay's `demos/` directory. Its open handle owns its lifetime; mission
cleanup or process exit releases it. It grows with mission duration even when
no recording is active. Each action, scan, animation tick or visibility-query
chunk costs 288 bytes. Actual growth depends on the combined input, animation and
query-event rates; the validated sample used about 9.96 MB for 106.699 seconds
of mission history. A saved clip also includes its required preceding history. Starting
a late clip copies that history synchronously and can briefly stall a very long
mission. RAM use is bounded to small buffers, rather than the length of the file.

The integrator captures after original input processing and before action
handling, then writes after simulation. The mission entry seam begins a new
journal; the common mission teardown finalizes recording before destroying its
state. A recording ending with no new journaled action/event creates no empty clip.

## Streaming playback and ownership

The browser validates the file header and exact length before selection. The
reader enforces mission, difficulty and original render dimensions. Use the same
aircraft/loadout, assets and native control settings as the recording: the file
does not establish compatibility across all loadouts, builds or settings.

For native playback, `gp_demo_tools_frame` replaces the original input-runner
entry at `0x4684a0`. It polls physical input once per rendered frame for spectator
and transport controls, then dispatches recorded steps through the original
action callback and event simulation (`0x47a7dc`). Recorded heading/pitch,
strafe, ammunition, gameplay options and targeting state precede each simulation
step. Original traffic/simulation logic also consumes preceding render outputs:
the semantic camera position/matrix, eye-camera position, current view and
visibility decisions. Camera inputs are installed for each action or scan event.
The recorded camera blocks and view are scoped to simulation; the spectator's
camera/view globals and associated OEM camera configuration are saved and restored
around that work. Two view fields and two complete nine-word camera-configuration
blocks preserve the state before the action callback and its state afterward,
captured by `gp_demo_tools_simulation_begin` before simulation. Playback installs
each view and its configuration block at the corresponding boundary, including
automatic opening-sequence view changes. The original visual
random generator also feeds simulation, so its recorded pre-step state is restored.
The gameplay random generator remains unforced, and its result is checked. The
original clock accessor uses recorded time during playback; camera movement
uses the independent host clock. Catch-up work has a per-frame budget, keeping
input and drawing responsive during a seek. Reader offsets and timeline fields
are 64-bit. Backward seeking requests the original mission restart and rebuilds
from the start; forward seeking advances the same reader.

The configuration blocks are simulation inputs, not merely spectator values to
save and restore. Original routine `0x44a638` evolves camera distance `0x531150`
inside simulation and changes view once the opening has run for four seconds
and that distance falls below 250. An earlier private candidate restored the
spectator configuration without installing the recorded simulation configuration,
discarding this evolving state. The current layout carries both complete
configuration blocks, including the full fixed-point words at `0x531224` and
`0x531228`; preserving only their upper 16 bits is insufficient.

Original routine `0x402038` also runs once per drawn frame, outside the input/event
runner. It turns vehicle matrices that traffic AI reads later, and animation
expiry can invoke callbacks. Revision 5 records each of these ticks as a type-3
event and replays it in its original file order alongside actions and scans.
The live outer-frame tick is suppressed during version-2 playback, including
seeks, so a different spectator/render cadence cannot add ticks. Paused playback
does not advance these recorded animations. Preserving callback and same-time
event order is part of the replay contract, not merely animation presentation.

The old HUD also performs target acquisition and scan completion. Playback skips
that live scanning routine, even if F3 temporarily reveals the HUD, to prevent
spectator aiming from changing mission events. Capture records scan completions
as separate event records; replay resolves their mission-object IDs and invokes
the original mark-scanned and mission-trigger routines at the recorded time.
Normal action records restore the recorded target and flags. Objects without
mission IDs use a tagged, bounded scan-list ordinal; that fallback relies on
deterministic object-list ordering and is checked during resolution. A missing
target pauses with an error rather than guessing or loading a stored pointer.
Real-game scan objectives still need broader mission/device acceptance.

Visibility capture records the decisions actually read by original simulation,
through 54 original read sites in `integrate_demo_tools.py`. The original 51
address-sorted site numbers stay unchanged; revision 5 appends animation/expiry
sites `0x401f5a`, `0x40209a` and `0x402db6` as IDs 51–53.
`gp_demo_tools_visibility` is active only inside action/simulation, recorded
scan or animation callbacks. Each query records its site number and returned visibility bit;
rendering and HUD reads outside that scope remain untouched. Type-2 chunks precede
the corresponding action/scan/animation record, and no chunks are emitted if it made no
queries. The bound is 65,536 queries per action/simulation step, scan or animation event,
requiring at most 64 KB of tokens per sequence. This is a per-step safety bound,
not a recording duration limit.

Playback validates chunk completeness and the exact read-site sequence and query
count, then substitutes only the read result's low bit. Other returned flag bits
are preserved, and no object flags are overwritten. Unknown sites, missing/extra
queries or changed order pause playback with a diagnostic; they are not silently
accepted. If a mismatch is discovered after an action has executed, a failure
latch prevents K or T from replaying that already-consumed action. A subsequent
seek first rebuilds the original mission state; Escape can leave playback.
Site numbering is a file-format contract and must not be reordered.

The [shadow orientation correction](SHADOW-ORIENTATION-20261103.md) changes the
live decision at animation/expiry IDs 51–53 only. When enhanced shadows are on,
a catalogued vehicle within the selected render-camera distance can animate
despite its real visibility bit being clear. `gp_demo_tools_animation_visibility`
applies that policy before the existing journal captures the bit. Replay bypasses
the policy and its lazy-transform refresh, then consumes the recorded decision.
Changing the spectator view or F4 during playback therefore cannot choose a
different animation branch. No site IDs, record sizes or revision numbers change;
older revision-5 recordings retain their original decisions. Rendering visibility
flags and the other 51 simulation queries are untouched by this policy.
An earlier development experiment captured whole spatial-list bitmaps, but private
runtime checks found temporary rendering effects changed that list despite matching
gameplay random state. That rejected design is not the current capture contract.

Playback saves the campaign selection, continuation, relevant options and
ammunition, then owns the original progression guard through result cleanup.
Actual mission completion/failure during playback is routed to the original
state-12 demo cleanup. Intentional loading/rewind keeps the reader; a real mission
exit releases it. Frontend return restores the saved campaign state. That
isolation applies only to playback. Recording a real campaign flight preserves
its actual progress and saves, even with level selection subsequently disabled.

The file does not contain a video or complete world-state snapshot. Diagnostic
comparisons cover random-state words, aircraft heading/pitch and cached player
position. They do not prove every object or presentation effect is identical.
A `[demo] Replay state differs` message is a real validation failure to investigate,
not a reason to describe the replay as exact.

## Format, persistence and errors

Version 2 uses magic `GPNDEMO2`, a 256-byte header and 288-byte records, all integer
fields explicitly little-endian (camera bytes retain the original x86 layout).
The 32-bit header field at offset 28 is **layout revision 5**. The header holds
mission/difficulty/render dimensions, 64-bit record count, clip start index/time,
end time, initial gameplay options, initial view and ammunition. The count includes
action, scan, animation and visibility records, rather than only simulation steps.

Type 0 is an ordinary action, type 1 a scan-completion event and type 3 an original
`0x402038` animation tick. Their common
fields include the original 32-bit clock, action mask, heading/pitch, strafe
direction, random-state diagnostics, comparison hash, event type at offset 28,
extended 64-bit time, ammunition, gameplay options and target identity/flags.
The 30-byte semantic camera is at offset 128. The 12-byte eye-camera position
from `0x509464` is at offset 172. Offset 188 stores the pre-action view, and offset
184 stores the post-action/pre-simulation view. Playback sets 188 before the
original action callback, then 184 before simulation; both view fields accept
values 0–7. Offset 192 holds nine 32-bit pre-action camera-configuration words;
offset 228 holds nine post-action/pre-simulation words. Their order follows
`view_words` in `src/demo_tools.c`: `0x53116c`, `0x53117c`, `0x531150`, `0x509444`,
`0x509458`, `0x531240`, `0x531224`, `0x531228`, `0x50944c`. All are full words,
including the fixed-point fields. Playback installs each block alongside its
view and afterward restores the spectator view, camera blocks and all nine
spectator configuration words.

Type 2 carries visibility queries: starting query index at offset 8, total query
count at offset 12 and up to 248 one-byte tokens at offset 40. A token is
`(site << 1) | visible`, with site IDs 0–53 and visible 0 or 1. Successive chunks
belong only to the following action, scan or animation event; they are emitted for every
step that has queries. Chunk boundaries, total count, token sites and complete
ordering are checked before use. The simulation must consume exactly the recorded
site sequence and count. Visibility records retain the common timestamp fields.
Extended time carries 32-bit clock wrap; the reader requires its low word to match
the raw game clock.
Record timestamps must be monotonic and within the declared end. Invalid records
pause playback with a log message rather than reading outside the file or
repeatedly retrying on every rendered frame. Escape still exits.

Earlier private version-2 development layouts are rejected rather than interpreted
as layout revision 5. This includes the rejected spatial-bitmap layout and the
private layouts with incomplete camera/view-state capture.
Revision-4 recordings lack the animation-tick ordering required by revision 5.
Published version-1 native recordings remain readable with their original
initialization contract. Their smaller format cannot acquire the newer capture
fields. Native files are streamed and validated without imposing the previous time/count cap;
shipped archive streams still have their original 4,096-record boundary.

Files live under the active save overlay: normally `local/play-saves/demos/`.
Names contain mission, local date/time and a collision suffix. Recording creates
an exclusive `.gpd.part`, writes only complete records, updates the header,
flushes and synchronizes, then publishes a unique `.gpd` without replacing an
existing file. Normal mission close/restart/switch follows that same finalization.
A storage failure keeps recoverable data as `.part` where possible and logs the
reason; interrupted/partial files are not listed in the browser. A force-killed
process cannot promise automatic finalization. No assets or existing saves are
replaced and no recordings are uploaded.

The browser caches at most 256 validated names, newest filenames first, refreshing
when opened or after a successful save. This is a browser capacity, not a recording
duration limit. The implementation uses POSIX directory, exclusive-file,
unlinked-temporary-file, 64-bit seek, truncate, synchronization and hard-link
publication operations. A future Windows port needs equivalent checked lifecycle
and no-overwrite semantics; Linux testing does not establish Windows support.

## Validation and recovery

Current implementation validation is recorded in
[the transport evidence (reference)](HISTORICAL-REFERENCES.md#ref-29ef73898f53). The earlier
[campaign/demo report (reference)](HISTORICAL-REFERENCES.md#ref-4f0b5c624050) validates the first
restart-based version, not this streaming transport. Unit tests exercise long
streams, clips, wrap, malformed files, lifecycle, ownership, semantic camera/view
scoping, both complete view/configuration boundaries, visibility-query/chunk
validation, failure-latch recovery and transport input; private gameplay checks
must separately exercise the rendered user path. See [TESTING.md](TESTING.md) for
the procedure and honest boundaries.

The private revision-4 investigation replayed a 91-second recording on its first
pass but failed direct rewind. Tracing found a stopped car with a different
orientation at 32.620 seconds, seven extra gameplay random calls at 51.702 seconds and a later
visibility-query failure at 56.213 seconds. This led to journaling the outer
animation tick. That earlier failure remains in the evidence history.

The final revision-5 executable passed all 104 CTests and focused address/undefined
behavior sanitizer checks. A private Mission 2 run recorded a 91.012-second clip
while flying, stopped recording without pausing or restarting, and replayed through
the end without a comparison-hash or visibility-query failure. Its 106.699-second
journal, including 15.687 seconds of preroll, contains 34,572 records and occupies
9,956,992 bytes. This is a measured sample, not a fixed storage rate.

A second private run checked the bar's mouse pause and timeline drag, keyboard
play/pause, Home/End, backward seeks, and a direct five-second rewind from the end
followed by returning to the end. No replay difference was logged. While playback
was paused, the simulation clock and player position stayed identical as detached
camera movement and mouse look visibly changed the view. Inspected captures show
the HUD, cockpit, FPS and old DEMO label absent, and H hiding the bar independently.
Escape returned to the front end and restored the campaign guard. Exact build
identity, captures, observations and cleanup are recorded in
[the dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-29ef73898f53).

A third run started recording during flight, then used the original Quit Mission
confirmation without stopping recording manually. Mission cleanup published the
6.042-second clip as a valid `.gpd`, left no `.part`, and returned to the front end
with normal campaign continuation. All three final runs cleaned up their owned
game/compositor/audio processes. Restart and switch use the same teardown seam
and have lifecycle test coverage; each menu route was not separately exercised
in the final private runtime checks.

These runs used a private offscreen 3200×2000 display, 2× MSAA, disposable copied
saves and hardware-free silent audio. The normal INI, saved keyboard controls and
campaign save remained unchanged. This is bounded Mission 2 runtime validation;
it does not establish every mission/objective, full world-state equality, real
controller capture, audible playback or Windows behavior. LeakSanitizer could
not run under the sandbox's process tracing restrictions; the address and
undefined-behavior checks passed with leak checking disabled.

The previous executable, settings/saves and adapter sources are preserved under
`local/demo-transport-20261103/baseline/`. Restore only the relevant executable or
reviewed source changes when comparing; retain newer player saves, settings and
recordings. The previous executable cannot read version-2 files. Regeneration
must run the guarded demo integrator from `scripts/lift.sh`; hand edits to lifted
source are not the maintained implementation.

## Required follow-ups

**When controller/joystick support improves, revisit capture behavior.** Check
analog axes, calibration, mode, dead zones, throttle, button mapping and timing;
verify every input reaches capture before simulation and compare real-device
record/replay. Do not assume this keyboard/mouse/strafe stream already captures
future controller behavior. A changed input contract requires a format revision.

**When menus improve, add a visible Demo Playback option.** It should browse
recordings and load the correct mission/difficulty/loadout directly, replacing
the current manual matching-mission/P workflow. These are documentation follow-ups,
not scheduled tasks or claims that those future features are already present.
