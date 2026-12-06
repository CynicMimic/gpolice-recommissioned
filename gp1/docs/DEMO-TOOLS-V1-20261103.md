> Historical first restoration, superseded later on 2026-11-03 by [the current demo tools](DEMO-TOOLS.md). The 80-second cap, restart-to-record UI and recording isolation below apply only to that earlier build. Its measurements remain unchanged.

# Native Play Demo and Record Demo

The Linux port exposes the original hidden paused Play Demo and Record Demo
operations through new native controls. Recording restarts the current mission;
it is not a snapshot of an arbitrary moment in flight. Playback also restarts
that mission and feeds recorded input through the original game simulation.
Demo sessions remain isolated from campaign advancement and saving.

## Controls and files

Pause with Escape, then press **R**. The confirmation explains that Enter restarts
the current flight and starts recording. Escape cancels. Recording lasts up to
80 seconds; to finish early, pause and press R again. Completed recordings appear
in **P**, the demo browser. Select one with Up/Down and press Enter while paused
to restart and replay it. Escape during playback stops it through the original
demo exit path. Returning from demo play does not resume the old interrupted flight.

P also opens the recordings list at the main menu. Start the listed mission at
its recorded difficulty, then pause and use P to play it. This follows the original
paused restart contract; the browser does not automatically choose mission archives
or loadouts. Use the same aircraft/loadout, native control settings and render dimensions
for repeatable checks. The reader enforces matching mission, difficulty and the
original render dimensions; it does not validate every native setting. Empty and partial recordings are not listed. Headers and file lengths are checked
when building the list; record contents are checked again before playback, so a
file with damaged input data is rejected when selected. Errors appear in the panel
and `[demo]` log messages.

P and R were unused in the checked keyboard preset and saved flight mapping.
They are menu-scoped controls, not new global flight reservations. Later custom
bindings may use those letters during flight without opening a demo screen.
The existing B weapons and L level controls remain available. Changing ammunition inside a recording is not an input event; the paused weapons
editor and playback browser are therefore blocked while capture is active. Stop
the recording with R before using those tools. Detached free-camera operation is
also outside the recording contract; the stream describes aircraft input.

Files live in `demos/` beneath the active save overlay. For the normal launcher
that is `local/play-saves/demos/`. Names include mission, local date/time and a
collision suffix. The writer creates a private `.part` file exclusively, checks
writes, updates the header, flushes/synchronizes it, then publishes a unique
`.gpd` file without replacing an existing recording. An interrupted process may
leave a `.part`; it is ignored. Demos do not modify game assets or existing saves.
There is no automatic upload or sharing.

## Original code and new work

The original executable already contains paused states 9 (Record Demo) and 10
(Play Demo), mission restart, a reset random seed, a timestamp/action-bit stream,
a replay catch-up loop and the normal action dispatcher. It also includes five
attract-mode demo resources. Those simulation and restart paths are reused.
The previous hidden file path expected `demo.rec`, did not safely handle all
file failures or end-of-file cases, and did not describe modern mouse/strafe input.

The visible confirmation and recordings browser are **new Linux-port UI**, drawn
by `src/debug_tools_draw.c` and controlled by `src/debug_tools.c`. The bounded file
reader/writer, unique names, native recording format, input extensions, diagnostics
and campaign-state isolation are **new native code** in `src/demo_tools.c`.
These are repairs and replacement controls around original functionality, not a
claim that the original executable contained these panels or this file format.
Legacy raw `demo.rec` files are not imported as native recordings. The shipped
attract demos continue through their existing menu-idle path; they are not user
recordings in the browser.

## Capture and replay flow

The checked integrator (`scripts/integrate_demo_tools.py`) reconnects the original
open/write/close/load calls and adds bounded cursor checks before reading a record.
It also distinguishes a native playback buffer from an original archive resource
when releasing it. Shipped resources contain 4,096 eight-byte records plus two
trailing bytes; they must stop at the record boundary rather than read past it.
The integration checks exact source shapes and alias counts before writing. There
are currently 163 guarded source seams, including 36 aliases of each mission-loop
boundary. Native buffer release happens after the input runner returns, in the
original state-12 cleanup; the input runner never releases an archive handle it
did not acquire. The five known shipped streams retain their existing 75-second
cutoff as well as the new 4,096-record bound.

A native header identifies format version 1, mission, difficulty, original render
setup dimensions, record count and initial ammunition. Each 32-byte record carries
timestamp, action mask, pre-dispatch heading/pitch, strafe direction, random-state
diagnostics and a post-simulation comparison hash. Multibyte fields are explicitly
little-endian. Reads validate header, exact length, count (at most 131,072), monotonic
timestamps, the 80-second limit and strafe direction before allocating game input.

Capture follows the port's mouse/key processing but precedes the original action
dispatch; record output follows simulation. Playback suppresses live flight input,
retains Escape as a stop control, restores recorded heading/pitch and strafe before
action dispatch, and compares the resulting state. The normal collision/movement
and simulation code still runs. Native playback skips the original attract-only
camera change at `0x458881`: that branch draws another random number every four
seconds, which would otherwise change simulation randomness compared with a
recording. The shipped attract demos retain their original camera behavior. An input recording is not a video or a complete
world-state snapshot; a reported simulation difference must not be called exact
replay. The same-mission contract does not serialize every world, craft or loadout
choice. See the validation record for what actually matched in gameplay.

Before entering a demo, native code snapshots the campaign continuation, selection,
original progression guard, relevant options/cheats and ammunition. It holds the
guard through original result handling and restores the snapshot on frontend return.
Stopping capture closes the file but leaves the run isolated until that return.
This protection is separate from real campaign selection: choosing campaign levels
with L now uses original advancement and Save, as described in
[DEBUG-TOOLS.md](DEBUG-TOOLS.md).

The implementation uses POSIX directory/exclusive-file/synchronization primitives.
Windows needs equivalent checked publication and directory handling; Linux success
does not establish Windows support. Source regeneration must run the demo integrator
after the existing input/debug integration, as recorded in `scripts/lift.sh`.

The principal original entry points are the paused record/play transitions at
`0x46650d` and `0x466530`, restart states at `0x458d48` and `0x458cb8`, and input
runner `0x4684a0`. The native controls mirror the original clearing of pause/menu
state before requesting either restart. The original path through `0x458293`
resets the random seed at `0x458319` and simulation clock at `0x45837d`; the
native restart hook also resets playback cursor/stop state and native strafe state.
The original file routines at `0x45985c`, `0x4598bc`, `0x45990c` and `0x459930`
are replaced by checked native open/write/close/load callbacks. Capture hooks
follow the two ordinary input polls at `0x46867b` and `0x4686ba`; replay extensions
apply after cursor advancement at `0x4685cf`, before action dispatch and simulation.
The recorded comparison hash and replay comparison both occur after simulation.

The browser uses a cached list, refreshed on initialization, opening the browser,
and completing a recording. Drawing the panel does not rescan the directory.
Native recordings are limited to 80,000 milliseconds and 131,072 simulation steps;
reaching either bound ends capture. The header is 128 bytes and each record is
32 bytes, with little-endian integer fields and reserved bytes for this version.
A header does not establish cross-build replay compatibility, and format changes
that alter simulation input require a new version rather than silently reinterpreting
older files.

## Validation, recovery and future work

The 2026-11-03 corrected private run recorded 1,489 steps over 19.9 seconds in
Mission 2. Heading/pitch changed and both Q/E directions were present in the file;
all recorded comparison hashes matched during playback. EOF returned to frontend
with campaign continuation 2 and the pre-demo zero progression guard restored.
The comparison covers the two random-state words, heading/pitch and player position,
not every object in the world. The initial candidate diverged at 4.029 seconds;
skipping the original attract-camera randomness fixed that observed failure.

The final binary repeated the complete recording and replay path with 1,480 steps
and no comparison mismatch. B/P attempts while paused during active capture could
not open editing or playback; R stopped/saved, P then replayed, and EOF restored
campaign continuation 2 with the original zero guard. All 102 CTests pass.
A preceding build also loaded an existing copied save into Mission 2 briefing with
level selection disabled; the only later menu correction preserves original
Escape/Resume input while recording is paused. Campaign/save code is unchanged.
Normal settings, configuration and save hashes remain unchanged; all private
native/audio children were cleaned up. Exact identities are in the evidence.

[The dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-4f0b5c624050) records build identity,
automated checks, private runtime observations and preservation checks. Unit tests
exercise unique names, malformed input, empty files, cursor limits, mouse-angle and
strafe fields, campaign restoration and checked integration. These do not alone
establish deterministic gameplay or physical device support. Automated runtime
checks use a private display, disposable saves/settings and hardware-free silent
audio; never use the player's running game as a test fixture.

The prechange executable and settings copies are retained under
`local/campaign-demo-20261103/baseline/`. Roll back only the executable when comparing
behavior; preserve newer user saves/settings and recordings. The old build ignores
native recordings. Disabling `[Debug] LevelSelection` hides that chooser without
reverting campaign progress or altering demo files.

**Required follow-up requested by the user:** revisit demo capture behavior when
controller and joystick support improves. Check analog axis values and calibration,
controller mode, dead zones, throttle, button mapping, polling/timestamp behavior,
and whether every input reaches capture before simulation. Repeat record/replay
comparisons with real devices and decide whether the format needs a new version.
Do not assume the present keyboard/mouse/strafe extension captures future analog
controller behavior correctly. This follow-up is documentation, not a scheduled task.
