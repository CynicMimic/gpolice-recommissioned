# How the PAL Havoc strafes

On 7 November 2026 the original European *G-Police: Weapons of Justice* executable was run twice for this study, once at the MIPS-instruction level and independently as a complete emulated console in mission 1, *Back on Patrol*. With the digital controller, a lone R2 banks and moves the Havoc right. L2 mirrors it. On a level flight path, the settled world lateral speed is about 5,000 engine velocity units. In the mission, full bank first appeared 20 PAL video fields after pressing right and full sideways speed at field 25, approximately 0.40 and 0.50 seconds. The port maps the physical shoulders according to its [current controls guide](MOD-CONTROLS.md).

## Sources and what was measured

The REA 6.4.0 artifact graph inspected the private archive of original PAL disc members again. The boot and rotorcraft overlays were SHA-256 checked before executing their instructions and original sine table in Unicorn. The [instruction harness](../scripts/probe_woj_strafe.py) only needs the two privately retained members. A separate Beetle PSX process ran the local disc image, original PAL SCPH-5502 firmware, a new temporary memory card and a software digital controller. It ran without a host window or host sound device. A read-only observer sampled that emulator's own emulated RAM after each video field. The attached human gamepad and port campaign were outside this process. The [evidence (reference)](HISTORICAL-REFERENCES.md#ref-d9d7a9ee7a89) identifies the binaries, timing, representative per-field snapshots and exact hash of the 430-field CSV. The earlier [PAL controller study](WEAPONS-OF-JUSTICE-CONTROLS-20261107.md) documents pad calibration, menu assignments and the individual action masks.

## Shoulder logic, inertia and roll

Offsets below are relative to the start of the disc's GAMEGYRO.BIN at virtual 0x80108c90. The input block at +0x6c18 through +0x6d68 stores the old direction at player+0x265 and selects a new value at +0x264. Right alone is 1, left alone 2 and neutral 3. Digital and Analog 1 treat the two triggers together as the original hover action. In the mission this combination set the hover flag, kept the bank and accumulator at zero, and produced world velocity (0, 5051, 0) after 50 PAL fields. Analog 2 instead steers this action with the calibrated right-stick horizontal byte. Its positive range begins at 178 and its negative range ends at 77. The full positive and negative endpoints supply the same signed command limits as the digital shoulders.

The block at +0x6fac through +0x7258 stores a signed accumulator at player+0x254. Each full command moves it by at most 20 toward −400 on right or +400 on left. Holding from rest takes 20 physics calls to reach the limit. Holding the opposite shoulder at full bank takes 40 calls to reach the other limit. Releasing multiplies the signed accumulator by 95/100 with integer truncation toward zero. Meanwhile the existing local velocity continues to move. For example, after reversing from settled right, the instrumented local block still had +1,076 sideways velocity when the accumulator passed through zero. Five updates after a straight release from the same start the local sideways velocity was +3,738. After 20, 40 and 80 it was +1,703, +535 and +49.

At +0x89d0 through +0x8d4c, the neutral-thrust branch calculates a signed bank of trunc(3078 × accumulator / 400) in 65,536 angle units per turn. The extreme is about 16.91 degrees. Its commanded magnitude is abs(trunc(5000 × bank / 3078)). The sign of the combined original steering roll and strafe bank selects the projection direction. Their absolute combined angle, shifted right by four, indexes the original cosine at 0x8002b344 and sine at 0x8002b3e4. This matters in simultaneous turning and sliding. An instruction test with native roll +3078 and full right bank −3078 exercised the zero-angle branch and returned a local target of (−5000, 0). For level right strafe the full local target is (+4785, +1451). Left yields (−4785, +1451).

The current lateral and vertical components approach those targets by at most abs(accumulator) per call. Before this approach, neutral flight reduces local sideways speed by trunc(speed / 32) and snaps the small remainder to zero. The accelerating forward/reverse branch at +0x7c48 through +0x8080 applies the stronger sideways divisor of 8 and a vertical divisor of 16. This changes the diagonal speed substantially. With zero steering roll and the local result fed into the next original block, held right generated the following side velocities.

| Physics calls from rest | 1 | 5 | 10 | 20 | 25 | 40 | 80 |
|---|---:|---:|---:|---:|---:|---:|---:|
| Neutral fore/aft thrust | 20 | 271 | 991 | 3470 | 4785 | 4785 | 4785 |
| Forward/reverse branch | 20 | 256 | 776 | 2161 | 2668 | 3131 | 3200 |

The complete instruction vectors contain the exact projection and speed for every table entry. The console also accepted Cross and R2 together. With the mission's heading close to −90 degrees, the actual combined velocity at the end of the 75-field run was (−9695, +475, +3189). Forward motion and the slower diagonal side component were both present.

## From local velocity to a visible bank and world motion

The vehicle basis converts the incoming world velocity to local axes at +0x7c40 or +0x8968 and converts the result back to world axes. The neutral return conversion is at +0x8d60. The orientation block at +0xcac4 through +0xcb34 actually adds the stored bank to native roll, constructs the rotations for the vehicle and publishes the transform. This makes the cockpit horizon tilt in the private mission capture. Treating local +1451 as upward world thrust would give the wrong result. The rotated world lateral component settled near 5000, while the original hover/bobbing code continued to change world Y. The original hover path also applies pitch adjustments, ground and collision responses.

The movement vector is committed by GAMEGYRO+0x8fa0 through the boot routine at 0x80020628, which stores three signed velocities at transform+0x80. The boot integrator at 0x80020468 multiplies each by elapsed game-clock units, adds the previous low-byte fraction and shifts right eight to advance world position at transform+0x4c. Executing it with positive and negative velocities confirmed the carry across multiple updates. The OEM PC integrator at 0x479d84 uses the same divisor and fractional carry. The paired hover code in both executables also shares the 150-unit normal bob threshold and 6096-unit clamp. These anchors let the PC port use the original velocity scale.

## PAL timing and mission evidence

In MAING.BIN at +0x4e5cc through +0x4e740 the normal input scheduler compares target clock 0x800b4994 with current simulation clock 0x80040100. While at least 32 clock units remain, it advances the clock by 16, samples the controls and dispatches the step. At +0x4e7e4 through +0x4e800 the final pass uses the target clock. As a result, several consecutive displayed fields can repeat the previous bank and a subsequent field can expose two or three completed updates. The first ten fields of the rest-to-right trial recorded command values 0, −40, −40, −80, −80, −120, −120, −160, −160 and −200. A fixed host input rate calibrated to these observations is an approximation of the original batched scheduler.

| Mission sample | PAL fields elapsed | Signed bank | World velocity X, Y, Z |
|---|---:|---:|---|
| Right from zero command, residual drift | 1 | 0 | +1, −132, −62 |
| Right reaches full bank | 20 | −3078 | −98, +202, +4214 |
| Right nears full speed | 22 | −3078 | −115, +101, +4965 |
| Right at full speed | 25 | −3078 | −116, +90, +4998 |
| Reverse from settled right, first negative world Z | 29 | +1385 | −33, −28, −74 |
| Reverse reaches full left bank | 41 | +3078 | +88, +297, −3878 |
| Reverse reaches full left speed | 45 | +3078 | +114, +98, −5001 |

Each row belongs to the indicated run and uses a one-based field count after applying the pad mask. The actor clock advanced 417 and 522 units from the initial rest-to-right snapshot to the full-bank and full-speed rows. Yaw held at −16616, pitch and base steering roll at zero. Later in this same right-strafe run the city geometry curtailed motion while the strafe bank remained held, so the earlier clear-flight interval provides the speed measurement. Camera mode changes, every steering combination, terrain interaction in every mission, other vehicles, PAL input latency on original hardware and physical controller feel remain outside these measurements.

## Reproducing the observations

From the native checkout, run the following to regenerate the independent instruction vectors.

~~~sh
.venv/bin/python scripts/probe_woj_strafe.py local/woj-pal-rea
~~~

The private full-console files under local/woj-pal-rea/strafe-20261107 include the trace, original REA envelope, ordered button masks, runtime recorder, a cockpit view and local build instructions. Booting a new private card with those masks reproduced the earlier interactive mission's rest, reversal and speed samples. No original game member, save, memory dump or screenshot is part of the local Git evidence.
