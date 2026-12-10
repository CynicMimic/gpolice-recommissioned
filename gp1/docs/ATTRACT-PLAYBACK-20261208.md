# Shipped demo playback: frame-rate dependence and future work — 8 December 2026

**Status.** This is an investigation report. The work it describes added diagnostic logging and checking tools only. Demo play did not change, and no fix has been chosen or started. The current feature guide is [ATTRACT-DEMOS.md (reference)](HISTORICAL-REFERENCES.md#ref-20f53402de77). Its [diagnostic log section (reference)](HISTORICAL-REFERENCES.md#ref-da981d3e2ca0) explains how to switch the log on and what each line means. This report collects what was learned so that later work on demo playback can start from it rather than repeat it. Builds, commands and inputs are in the development record, for [the runs](DEVELOPMENT.md#attract-diagnostic-log) and for [this report's analysis](DEVELOPMENT.md#attract-playback-report).

Each finding below is labelled by how it is known:

* **Observed** — measured in a game run, with the run named.
* **Static** — read from the lifted code in `generated/` or from earlier documentation, without running the game.
* **Lead** — a plausible explanation that no experiment has tested yet.

## Summary

On the user's machine, the fourth idle-menu demo once ended in **Mission Failed** and showed the failure screen. It happened in one of five plays of demo 4 there. It never happened in 17 logged demo runs, on the user's machine or in private runs on this workstation.

The investigation established that the shipped demos do not replay identically from one machine, frame rate or settings profile to another. The recordings hold only the player's inputs. Work that the game does once per drawn frame, outside the recorded steps, draws values from the same random generator that the simulation uses. A faster frame rate, or settings that show more of the city, make more of those draws. The simulation then sees different random numbers, and the mission world drifts from the recording. The player's own route stays within 472 world units of other runs, but mission objects and events change in the 45–52 second window where the failed run went wrong.

Not yet known:

* which objective failed;
* which per-frame code makes the extra draws (static evidence points at three routines, below);
* whether any of the fixes below would prevent the failure.

The next useful evidence is a logged failure from the user's machine.

## How shipped demo playback works

**Static**, from `generated/recomp_0050.c` and `generated/recomp_0065.c`, unless stated.

### The flow from the idle menu to the menu again

1. **The menu starts a demo.** After the root menu has been idle for 30 seconds, the frontend sets the replay flag `0x509E64`. It loads the mission named by the demo's selector, 47–51 for demos 1–5. The demo's recording is a buffer of time-stamped input records.
2. **The mission begins.** At seam `0x458293`, `gp_ship_collision_mission_begin` decides whether this is a shipped demo and applies the original civilian rules. The diagnostic log opens here and records both random generators as they stand.
3. **Both random generators are reset to zero.** At `0x458317`, the mission start puts zero in `eax` and calls `0x4690A8`, which writes it to both seeds. This is the only place in the lifted code that sets the seeds, so each mission start that passes through it, demo or not, begins its random streams from zero.
4. **Mission setup runs.** Loading the mission draws a number of values from the visual generator before the first recorded step. In the logs, that number depended on the demo and the settings, not on the frame rate (observed; see [Measurements](#measurements)).
5. **Each host frame runs the playback routine `0x4684A0`** from the main loop at `0x45885A`. The routine keeps taking records while the simulation clock `0x509E90` is no later than the target time in `0x50AFE0`. For each record it performs one *step*: it writes the record's time into the simulation clock, calls the input routine held in `0x5324A0`, reads the record's actions at `0x4685CF`, and calls the step function held in `0x5324A4` when gate `0x5324AC` bit 1 is set. It then calls `0x47A7DC`. A fast machine runs many host frames with no step at all. A slow one runs several steps in one host frame.
6. **The rest of the host frame runs.** This includes drawing the world, animation and the HUD. None of it is part of a recorded step.
7. **The demo camera may switch view.** Back in the main loop, at `0x45888C`, if more than 4,000 ms of simulation time have passed since the last switch (`0x531954`), the game draws one gameplay random value at `0x45889D`. The value modulo 5 becomes the demo camera mode in `0x531184`, and `0x43EA78` applies it. This check runs once per host frame, after all of that frame's steps.
8. **The demo ends.** The playback routine ends the demo when a record's time is negative, which marks the end of the recording (`0x468559`), or passes 75,000 ms (`0x468574`, then `0x468586`). It also ends it when the input routine leaves a non-zero value (`0x468580`), which the existing guide describes as a key press. Each path sets `0x5324B4` to 1 and the exit code `0x531940` to 12. The port adds one more ending: `gp_demo_tools_next` stops a shipped stream whose read offset passes 32,760 bytes or is misaligned, so a damaged resource cannot be read past its end. The main loop sees the ending at `0x458868` and jumps to the mission teardown at `0x458C2A`. There the collision preference is restored, and the log closes once it has watched the menu return.

### Addresses

| Address | Role |
| --- | --- |
| `0x509E64` | Replay flag, set for a shipped demo and for other replays |
| `0x458293` | Mission-begin seam: collision scope, log opens |
| `0x458317`, `0x458319` | `xor eax, eax` then `call 0x4690A8`: both seeds set to zero |
| `0x4690A8` | Seeds both generators from `eax` |
| `0x469084` | Gameplay generator, state at `0x50B034` |
| `0x469060` | Visual generator, state at `0x50B030` |
| `0x45885A` | Main loop calls the playback routine |
| `0x4684A0` | Playback routine (`sub_004684A0` in `recomp_0065.c`); `0x468505` is a second lifted entry into the same code |
| `0x50AFE0` | Target time: records up to this time are due |
| `0x5324A0` | Input routine called for each record |
| `0x4685CF` | A record's actions have been read |
| `0x5324A4`, `0x5324AC` | Step function pointer and its gate |
| `0x47A7DC` | Called after each step |
| `0x509E90` | Simulation clock, set from each record's time |
| `0x468559`, `0x468586` | End of playback (end of recording; cutoff or input): `0x5324B4` = 1, exit code 12 |
| `0x458868`–`0x45887C` | Main loop sees the end and leaves for teardown |
| `0x45888C`–`0x4588B6` | Demo camera switch every 4,000 ms of simulation time |
| `0x531954`, `0x531184` | Time of the last camera switch; demo camera mode |
| `0x4588BB` | Main loop checks whether it is recording (`0x531A1C`) |
| `0x458C2A` | Mission teardown |
| `0x509EA0` | Frame phase, which decides some visual-generator draws |

### Both generators

Both generators are the same linear congruential generator: the next state is `state × 0x3039 + 1`, and the returned value is the low 15 bits. The only instructions in the lifted code that read or write either state are the two generators and the seeding routine.

| | Gameplay | Visual |
| --- | --- | --- |
| Function | `0x469084` | `0x469060` |
| State | `0x50B034` | `0x50B030` |
| Distinct call instructions | 55 | not counted |
| Lifted call copies (`RECOMP_CALL`) | 173 | 2,060 |
| Drawn | inside the steps and outside them (observed), including the demo camera switch (static) | inside the steps and during mission setup, never outside the steps (observed) |

The lifted main loop, including the mission-begin and teardown labels, exists in 36 copies in `recomp_0050.c`. The playback routine's seams also appear twice, in `sub_004684A0` and `sub_00468505`. A change made by hand to one copy would miss the others. The existing seams are placed in every copy by `scripts/integrate_ship_collisions.py` and `scripts/integrate_demo_tools.py`, which `scripts/lift.sh` runs; the generated C alone is not the maintained implementation. Add any new seam the same way.

### The port's seams in this flow

| Seam | Where | Owner |
| --- | --- | --- |
| `gp_ship_collision_mission_begin` | `0x458293` | `src/ship_collisions.c` |
| `gp_ship_collision_attract(0)` | `0x458C2A` | `src/ship_collisions.c` |
| `gp_demo_tools_frame` | Entry to `0x4684A0`, once per host frame | `src/demo_tools.c` |
| `gp_demo_tools_next` | Before each record is taken; bounds the read offset | `src/demo_tools.c` |
| `gp_demo_tools_replay_step` | After `0x4685CF` | `src/demo_tools.c` |
| `gp_demo_tools_after_step` | After `0x47A7DC` (`0x468603`) | `src/demo_tools.c` |

For shipped demos, `src/demo_tools.c` only bounds the reader and forwards these seams to the diagnostic log in `src/attract_log.c`. The port's own recordings use the same seams to journal and restore state, as described in [Prior work](#prior-work-the-ports-own-demo-player).

## Where the frame rate enters

### Draws outside the steps

**Observed.** In every logged run, code outside the recorded steps drew from the gameplay generator, and never from the visual generator. Because both the steps and this outside work share one gameplay stream, each outside draw shifts every value that later steps receive. The number of outside draws follows the number of host frames, and it follows the settings even more strongly.

* With the reference settings at 640 × 480, 14–55 % of host frames drew outside the steps, one to three values each.
* With the user's settings at 1920 × 1080, 90 % or more of host frames did so in demos 1–4, three to nine values each. Demo 5 drew little in either profile.

**Static.** Three routines that run once per drawn frame call the gameplay generator directly or through one or two calls:

| Routine | Path to the gameplay generator | Earlier finding |
| --- | --- | --- |
| Animation tick `0x402038` | Direct call at `0x40211C` | Turns vehicle matrices that traffic reads; animation expiry can run callbacks ([DEMO-TOOLS.md](DEMO-TOOLS.md#streaming-playback-and-ownership)) |
| World walk, effect factory called at `0x47AD9C` | `0x405A5C`, which calls the generator at `0x405E1F` | Creates map effects as the world is drawn ([DEMO-TOOLS.md (reference)](HISTORICAL-REFERENCES.md#ref-460e1586c64a)) |
| World walk, effect factory called at `0x47AEF2` | `0x405F78`, then `0x406504` | Same |

This is a reachability check over direct calls only; indirect calls were not followed. **Lead:** the world walk covers more of the city when the draw distance is unlimited, so it would create more effects and draw more values. That would explain why the user's settings multiply the outside draws, but it has not been tested.

### The demo camera

**Observed.** The camera switch at `0x45889D` is itself an outside draw, and it uses the shifted gameplay stream. In every pair of demo 4 logs, the camera picked a different view at the first or second switch, 4.02 or 8.03 seconds in. **Static.** The switch is tested once per host frame, after that frame's steps. When one host frame holds several steps, the draw lands after the last of them, so its position in the stream also depends on the frame rate.

**Observed.** From the first differing camera view, the visual generator also made different numbers of draws inside the steps, for example 10 against 2 at step 208. **Static**, from [DEMO-TOOLS.md](DEMO-TOOLS.md): the simulation reads the camera position, view and visibility decisions, and the visual generator feeds the simulation. So a different camera changes the simulation, not just the picture.

### Before the first step

**Observed.** At the first playback frame, the gameplay generator stood at 0 in 16 of the 17 logs and at 1 in one, the user's first demo 4 of the 21:24 launch. In that run one gameplay value had been drawn between the reset and the first step. Which code drew it is not known. **Observed.** The visual generator had drawn 283–297 values during setup with the reference settings and 499–513 with the user's. For a given demo and settings profile the count was always the same, including between the software-Mesa and GPU runs.

### State carried between demos

**Observed**, 8 December runs `demo4-true` against `rotation-true`: a demo 4 started fresh with `--demo 4` differs from the demo 4 reached after three earlier demos from 1.1 seconds on. Both generators are reset at every mission start, so the carried state is something else. **Lead:** the reuse of earlier allocations, which changed a vehicle's equipment in a Mission 28 recording ([DEMO-TOOLS.md (reference)](HISTORICAL-REFERENCES.md#ref-460e1586c64a)), is one candidate.

<a id="measurements"></a>

## Measurements

**Observed.** All 17 logs below ended with exit code 12 at the 75-second cutoff, had no failed objective and returned to the root menu. Draw counts come from each log's `END` lines. Setup draws were counted by stepping the generator from zero until it reached the state logged at the first playback frame.

* **Mesa** is the software-Mesa run `log-demo4`, player `f61545a7…`, 640 × 480 on Xvfb.
* **GPU** is `nvidia-rotation2`, player `e27429c3…`, a GeForce GTX 1660 SUPER, offscreen, uncapped, at 640 × 480.
* **User** is the user's launch `20261208-212433-b9683k1q`, player `367d90c4…`, at 1920 × 1080 fullscreen on the same model of GPU with the user's settings.

| Run | Demo | Host frames | Steps | Gameplay in steps | Visual in steps | Gameplay outside | Frames drawing outside | Visual setup draws | Lowest health |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Mesa | 4 | 3,482 | 4,096 | 5,345 | 54,667 | 1,779 | 758 | 290 | 5,001 |
| GPU | 1 | 27,812 | 4,023 | 2,831 | 65,391 | 24,572 | 13,229 | 297 | 5,001 |
| GPU | 2 | 26,003 | 4,096 | 0 | 62,247 | 14,448 | 4,820 | 284 | 4,955 |
| GPU | 3 | 25,624 | 4,096 | 3,973 | 58,872 | 15,704 | 4,914 | 289 | 4,905 |
| GPU | 4 | 17,834 | 4,096 | 4,582 | 60,799 | 8,829 | 4,003 | 290 | 5,001 |
| GPU | 5 | 33,836 | 4,096 | 537 | 49,447 | 5,021 | 4,823 | 283 | 5,001 |
| GPU | 1 again | 35,623 | 4,023 | 1,158 | 63,548 | 29,451 | 19,621 | 297 | 5,001 |
| User | 1 | 13,555 | 4,023 | 33,483 | 67,531 | 123,219 | 13,552 | 513 | 5,001 |
| User | 2 | 25,317 | 4,096 | 5,340 | 68,294 | 92,204 | 22,799 | 500 | 4,955 |
| User | 3 | 21,008 | 4,096 | 7,038 | 72,479 | 70,591 | 20,963 | 505 | 4,723 |
| User | 4 | 17,718 | 4,096 | 14,349 | 64,316 | 110,549 | 16,881 | 506 | 5,001 |
| User | 5 | 17,349 | 4,096 | 687 | 35,637 | 2,553 | 2,357 | 499 | 5,001 |
| User | 1 again | 20,809 | 4,023 | 33,559 | 74,798 | 158,374 | 20,791 | 513 | 5,001 |
| User | 2 again | 25,686 | 4,096 | 5,189 | 61,660 | 93,454 | 23,274 | 500 | 4,955 |
| User | 3 again | 27,275 | 4,096 | 5,296 | 72,920 | 85,933 | 26,605 | 505 | 4,905 |
| User | 4 again | 18,544 | 4,096 | 15,876 | 59,553 | 106,637 | 18,525 | 506 | 5,001 |
| User | 5 again | 22,161 | 4,096 | 687 | 41,066 | 3,175 | 2,944 | 499 | 5,001 |

Every log recorded 18 camera switches and no visual draws outside the steps.

Points to note:

* At similar frame counts, the user's demo 4 drew about 12 times as many values outside the steps as the GPU reference (110,549 against 8,829 over about 17,800 frames).
* The user's settings also raised the gameplay draws *inside* the steps: 33,483 against 2,831 in the first demo 1. So those settings change the simulation itself, not only the per-frame work. **Lead:** more traffic or effects within reach of the unlimited draw distance.
* Demo 5, the authored hover described in [ATTRACT-DEMOS.md (reference)](HISTORICAL-REFERENCES.md#ref-fd4ab5aaaee6), draws little either way.
* GPU demo 2 drew no gameplay values inside its steps; the user's demo 2 drew about 5,300. Why is not known.

### How demo 4 parted

**Observed**, from `scripts/read_attract_log.py` and a pairwise comparison of the same four demo 4 logs. Every pair replayed identical recorded input at every step.

| Pair | Gameplay generator first differs | Camera view first differs | Player position first differs | Largest gap |
| --- | --- | --- | --- | ---: |
| Mesa, GPU | step 2 (18 ms) | step 208 (4.02 s) | step 1,449 (26.97 s) | 472 units |
| Mesa, user first | step 1 (2 ms) | step 208 (4.02 s) | step 1,449 (26.97 s) | 398 units |
| Mesa, user second | step 2 (18 ms) | step 420 (8.03 s) | step 1,449 (26.97 s) | 472 units |
| GPU, user first | step 1 (2 ms) | step 208 (4.02 s) | step 1,829 (33.87 s) | 76 units |
| GPU, user second | step 2 (18 ms) | step 208 (4.02 s) | never | 0 |
| User first, user second | step 1 (2 ms) | step 208 (4.02 s) | step 1,829 (33.87 s) | 76 units |

The player's position parts only during neutral-throttle hovers, where a different vertical velocity (for example 32 against 150) moves the aircraft a little. It never parted by more than 472 units, and the player never lost health in demo 4. The mission world varied more, between 45 and 52 seconds:

* mission object record 19 cleared between 45.2 and 45.6 seconds;
* events 19 and 20 toggled at 50.5, 51.0 or 52.0 seconds, or not at all;
* in one run mission vehicle record 34 was removed at 51.5 seconds.

## The failure on the user's machine

**Observed**, from `local/play-runs/20261208-201547-icd6m229/run.log`, written by the 20:15 launch with player `c6a82284…`, before the log existed. The launcher recorded snapshot `26102bf8…` and the user's settings file. Demos 1–3 (missions 47–49) ended normally. During demo 4 (mission 50):

| `run.log` line | What it shows |
| ---: | --- |
| 646 | About 55 seconds into the demo, the music changes to CD track 4. No other logged or reference demo played track 4. |
| 658 | About 20 seconds later the renderer reports `phase=frontend` at the full 1920 × 1080 game resolution while the mission is still loaded: a frontend screen inside the mission. The user saw the failure screen. |
| 667–674 | Track 4 again, then `view=submenu`: the return opens a submenu, not the root menu. |
| 677–701 | The frontend at 640 × 480, then track 2 repeatedly. |
| 703 | `transition=enter-mission … mission_index=0`. |
| 708 | `termination={"kind": "exit", "code": 0}`: a clean exit. The run's `crash.txt` is empty. |

**Lead.** Track 4 is probably the music the original plays for a failed mission. Neither that nor the meaning of the submenu and the entry into mission 0 has been checked against the original code. Mission 0 may have been the user's own action after the failure.

### The user's settings against the reference

**Observed**, from the log headers. The guest option bytes `0x504FD0`–`0x504FDF` were identical in both profiles, including traffic density 4 and view depth 4. The active settings differed in:

| Setting | Reference (private template) | User |
| --- | --- | --- |
| `[Display]` size and mode | 640 × 480, windowed | 1920 × 1080, fullscreen |
| `[Camera] DrawDistanceMode` | `atmosphere` | `unlimited` |
| `[Camera] UnlockedDrawDistance` | `false` | `true` |
| `[Shadows] Setting` | 0 | 4 |
| `[Graphics] Anisotropy`, `TextureFilteringMode` | 1, `trilinear` | 2, `anisotropic2` |
| `[Graphics] Preset` | `medium` | `custom` |
| `[Controls] ApplyKeyboard`, `[Controller] InvertPitch` | `true`, `true` | `false`, `1` |

The control settings do not affect a replay. Which of the others raise the draws has not been measured one at a time.

## What is established and what is not

**Established by observation:**

* The civilian collision exemption is effective in shipped demos.
* The recorded inputs replay identically in every run.
* Work outside the recorded steps draws from the gameplay generator, which the steps also use. The amount depends on the frame rate and much more on the settings.
* The demo camera switch therefore differs between runs, and through it the visual draws inside the steps.
* The mission world, but not the player's route, drifts between runs of the same demo.

**Plausible, not confirmed:** demo 4 fails when the drifted world decides one of its objectives differently in the 45–52 second window. The player being hit is unlikely, since no run lost health.

**Unknown:** the failing objective, the code behind the outside draws, the single extra draw before the first step, why GPU demo 2 drew no gameplay values in its steps, and the state that carries from one demo to the next.

<a id="prior-work-the-ports-own-demo-player"></a>

## Prior work: the port's own demo player

**Static**, from [DEMO-TOOLS.md](DEMO-TOOLS.md). The port's version-2 recordings already replay exactly, with zero state differences across 40 private playbacks. They do so because the recorder journals the render-side inputs that the simulation was found to read:

* the camera and view blocks before and after each action;
* the visibility decisions the simulation reads, at 54 original read sites;
* the animation tick `0x402038`, replayed from the journal while the live tick is suppressed;
* the map effects created by the world walk at `0x47AD9C` and `0x47AEF2`;
* scan completions, with live HUD scanning skipped;
* the visual generator's state before each step, and the frame phase `0x509EA0`.

That player leaves the gameplay generator unforced and checks its result instead.

The shipped demos have none of this. They hold only the input records and keep the original playback path, with the port's separate bounded reader. A journal for a shipped demo could only be made by playing it. It would also derive from the player's disc, so it could not be committed or published with the port.

**Lead.** Live HUD scanning runs in shipped demos too. If demo 4 has a scan objective, the frame rate could change when a scan completes.

## Options for a fix

The options differ in their goal. One makes a failure harmless; the others make playback less dependent on the machine. None has been tried. Each one keeps the original civilian rules in shipped demos, and none changes the port's own recordings.

| Option | What it changes | Expected effect | Cost and risk |
| --- | --- | --- | --- |
| **A. Harmless ending** | When a shipped demo reaches the failure path, end it as the cutoff does (exit 12) and return to the root menu without the failure screen | The user never sees **Mission Failed** in a demo; the drift remains | Small. Needs a logged failure first, to find the exact failure path and the address to intercept. Must not affect real missions or replays outside the attract scope. |
| **B. Separate the outside draws** | In shipped demos only, save the gameplay generator after each step (`gp_demo_tools_after_step`) and restore it before the next (`gp_demo_tools_replay_step`), so draws between steps no longer reach the simulation | Removes the frame-rate effect of the per-frame draws. The camera switch, the visual draws and the render-side inputs still differ | Small to moderate. As written it also discards the camera draw's effect on the stream, which the original kept; either keep that one draw in the saved stream or accept the change. Measure before judging it. |
| **C. B plus a per-step camera** | Also run the camera switch test after the step that crosses 4,000 ms, rather than once per host frame | Same camera views on every frame rate, so fewer differences in the visual draws inside steps | Moderate. Visibility and draw-distance inputs still differ between settings profiles. |
| **D. Fixed render-side inputs** | Apply the version-2 journaling contract to shipped demos with inputs fixed by the port: a canonical animation tick per step, and effects, visibility and camera computed for a fixed reference view | Identical replay on any machine and settings profile, if every input is covered | Large. The original demos would no longer depend on the player's draw distance, which is a behaviour change to document. Needs every input that DEMO-TOOLS.md found, and any new one. |

**Not a fix, but a cheap experiment:** VSync is the only frame-rate cap. Running the user's settings with `[Graphics] VSyncMode = on` would show whether a capped rate lowers the outside draws enough to matter. It would not make playback deterministic. Mesa at about 46 frames a second still parted from the GPU at step 2.

**Recommendation at the time of writing.** First obtain a logged failure. With it, option A can be targeted at the real failure path, and B or C can be judged against the objective that actually failed. Option D is only worth it if identical demos on every machine become a goal in their own right.

The [optimisation and graphics-feature rule](DEVELOPMENT.md#optimisation-rule) concerns speed changes and is not the governing rule here. Any of these changes is still a gameplay change to an original routine, so it needs the full documentation and verification set out in [DOCUMENTATION.md](DOCUMENTATION.md).

## How to verify a change

Use the tools from [ATTRACT-DEMOS.md (reference)](HISTORICAL-REFERENCES.md#ref-ea297955d1b6). All write only into private output directories under `.local`.

| Tool | What it does |
| --- | --- |
| `scripts/verify_attract.py OUT [--demo N] [--seconds S] [--collision true\|false] [--driver x11\|mesa\|nvidia] [--cpus LIST] [--attract-log] [--binary PATH]` | Private launch of the idle menu or one demo, 0.2-second state samples, optional log |
| `scripts/compare_attract.py RUN… [--json FILE] [--tolerance UNITS]` | Flight end, menu return, collision state and route comparison from the samples |
| `scripts/read_attract_log.py LOG [LOG] [--tolerance UNITS]` | Summary of one log, or the first differing step between two |

A useful check covers:

1. **Both rates.** A full software-Mesa rotation (`--seconds 640`, x11) and a full GPU rotation (`--driver nvidia`), both with `--attract-log`.
2. **The user's profile.** `verify_attract.py` has no option for arbitrary settings yet. Add one (for example `--ini-set Camera.DrawDistanceMode=unlimited`) or a private INI copy with the user's display, draw-distance and shadow values. The offscreen GPU driver can then measure that profile without touching the user's file.
3. **The measures that should change.** For option B, the gameplay generator should match between the Mesa and GPU logs at every step. For C, the camera view should match too. For D, everything should match, including position, and across settings profiles. For A, a captured failing run should end with exit 12 and `CLOSED returned to the main menu`.
4. **The measures that must not change.** All five demos and the wrap to demo 1 complete. The original civilian masks hold in flight. The configured preference is restored in the menu. Version-2 recordings still replay with zero differences (see [TESTING.md](TESTING.md)).

## Open questions and the experiments that would answer them

1. **Which code draws outside the steps?** Add a temporary attribution to the log: while the outside window is open, record the caller of each draw at `0x469084`, for example from the guest return address, and count by caller. Check it against the three routines found statically.
2. **Which objective fails in demo 4?** Needs a log of a failing run: the user switches `AttractLog` on and leaves the menu idle until a demo fails. The `E` lines will show the objective words and mission records.
3. **What do track 4, the submenu and mission 0 mean?** A static check of the music selection and the frontend path after a failed mission, then a comparison with the 20:15 `run.log`.
4. **Which setting multiplies the draws?** Repeat the GPU rotation with one of the user's settings changed at a time, beginning with `DrawDistanceMode = unlimited`.
5. **What drew the single gameplay value before the first step?** Extend the log's attribution to the frames between the reset at `0x458319` and the first playback frame.
6. **What carries from one demo to the next?** Compare a fresh `--demo 4` with a demo 4 reached in rotation, using logs rather than samples, and look at the first differing event.

## Practical lessons from this investigation

* **Startup films.** The menu descriptor reads idle while a startup film plays. The offscreen loop in `verify_attract.py` therefore detects open films from the player's `[native-movie]` lines and waits for 15 seconds of idle root menu.
* **Offscreen capture.** Capturing frames in an offscreen run left OpenGL error `0x502`, which the 3.2 renderer treats as fatal, and the game aborted. Offscreen runs do not capture frames.
* **Stopping a private game.** `kill $(pgrep -f …)` can match the shell running it. Confirm the process belongs to the private run (its private `HOME` in `/proc/PID/environ`), then end its process group.
* **Comparing logs.** Compare only logs made at similar frame rates and settings, or treat those as differences being measured. A log still being written can end in a partial line; the reader ignores `S` lines without `x=`.
* **The user's own runs.** The user's launches keep their logs beside `run.log` in `local/play-runs/`, which Git ignores. Read them in place, and never start, stop or reconfigure the user's game for a check.

## Evidence kept on this workstation

These directories are private and ignored by Git; disc-derived captures stay under `.local`.

| Location | Contents |
| --- | --- |
| `.local/attract-20261208/log-demo4/` | Software-Mesa demo 4 log |
| `.local/attract-20261208/nvidia-rotation2/` | GPU rotation: six logs, `samples.jsonl`, `result.json`, `game.log` |
| `.local/attract-20261208/rotation-true/`, `rotation-false/` | Software-Mesa rotations with collisions on and off: samples and frame captures, no logs |
| `.local/attract-20261208/demo4-*`, `demo5-*` | Single-demo runs, no logs |
| `.local/attract-20261208/before/` | The players that were installed before this work |
| `local/play-runs/20261208-201547-icd6m229/` | The user's failing launch, `run.log` only |
| `local/play-runs/20261208-212433-b9683k1q/` | The user's logged launch, ten logs |
