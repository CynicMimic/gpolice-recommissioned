# Gunship strafe in Recommissioned

Q/E, the configured mouse strafe buttons, mapped controllers and native demo playback feed one gunship slide. In the Modern controller profile, LB/RB slide left/right, pressing both cancels the slide and the D-pad controls hover. The original console profile keeps its two-trigger hover chord. The existing PC airbrake releases lateral demand while preserving native braking. The bindings and enable switch remain in the existing `[Strafe]` and input sections of the live INI. [Controller layouts](NATIVE-CONTROLLER.md)

## Flight response

The digital gunship slide follows the PAL *Weapons of Justice* `GAMEGYRO` routine. The previous C055 customization used an exponential approach to 2,500 lateral velocity, a horizontal speed budget and a separate display lean of about 10°. These no longer run in ordinary gunship flight.

| Response from rest | PAL behavior used by the port |
| --- | --- |
| Press left or right | Increase the signed command by 20 per physics step towards +400 left or −400 right |
| Hold | Reach full command and ±3,078 units of roll (16.91°) in 20 steps. In the sampled console mission, full bank took 20 PAL fields and roughly 5,000 world lateral speed took 25 fields |
| Release | Multiply the signed command by 95 and divide by 100 each step, truncating toward zero. Momentum continues to decay after the command reaches zero |
| Reverse at full bank | Traverse the full signed range in 40 steps. Velocity takes additional time to settle on the other side |
| Slide while thrusting | Apply the original stronger lateral damping. In the isolated original block, sustained forward/reverse thrust approaches 3,200 craft-local lateral units, compared with 4,785 when hovering |
| Slide while banking to turn | Compute the local target from the sum of native bank and slide bank. The original sign change at zero combined bank also applies |

The PAL angle unit is one 65,536th of a turn. The disc computes bank as `3078 * command / 400`, then thrust magnitude as `abs(5000 * bank / 3078)`. It selects the Q12 sine and cosine for the absolute combined bank after dropping the four least significant bits. The port reproduces the original 4,096-scale trig values mathematically. All 1,025 quarter-wave table entries matched. The lateral and vertical components approach their targets by at most the absolute command per step. Hover damps local side and surge by 1/32. With forward/reverse thrust the side damping is 1/8 and the vertical damping is 1/16. Each affected damping pass also zeroes small residuals.

A full right slide at zero native turn bank produces a **local** target of (+4,785, +1,451). Once the aircraft banks, its actual movement is almost horizontal. In the PAL mission the same input produced world velocity (−116, +90, +4,998) on one sample and (−201, −110, +4,996) on another. The sign changes in world Y include ordinary hover movement. [Disc analysis and original mission measurements](WOJ-STRAFE-20261107.md)

## Native integration

The original Windows ship and PAL ship use the same spatial velocity scale. OEM `0x479d84` and PAL `0x80020468` both integrate world position as velocity times elapsed timestamp divided by 256, retaining the low byte for the next movement. Both games' hover paths use the same 150-unit bob threshold and ±6,096-unit vertical limit. Thus a PAL velocity of 5,000 maps directly to a PC velocity of 5,000.

The PC adapters read the actual player transform and the current world velocity, including contact responses. They apply the change in craft-local velocity to the world vector before the native altitude calculation and velocity setter. Applying the change preserves an established world vector between physics steps even at non-cardinal headings. Native thrust still computes surge, and the PC simulation still handles altitude, collision resolution and position integration. The original two gunship roll builders receive the combined bank. Hull, attachments, camera and projected shadow then consume the actual aircraft transform. The alternate vehicle keeps its OEM flight logic.

The PAL code batches steps as frames are published. It dispatches 16-unit catch-up steps while at least 32 clock units remain, then dispatches the final remainder. Recommissioned advances the recovered slide rule on a 20 ms guest-time bridge independent of monitor refresh. This matches the observed 20 PAL fields to maximum bank and 25 to full world speed. Exact scheduling for arbitrary original frame stalls, effects of unrelated sequel vehicle physics, and identical trajectories across different missions are outside this conversion. Menu, pause, focus and owner changes use the existing input gates. Pausing freezes the bank and requires held controls to be released on resuming.

## Verification and rollback

`strafe-motion` checks original instruction results for left, right, release, reversal, simultaneous thrust and a pre-existing 3,078-unit turn bank. `native-strafe-adapter` checks both gunship branches, keyboard/mouse/pad, collisions while held, airbrake, owner and pause/focus gates, cadence from 25 to 400 Hz and repeated zero-time calls with a non-cardinal heading. The historical speed-budget and display-matrix tests have test-only implementations. The executable's guarded integration report records every translated alias. [Native hook report (reference)](HISTORICAL-REFERENCES.md#ref-67190a5f65c2) · [Original PAL movement oracle and mission data (reference)](HISTORICAL-REFERENCES.md#ref-d9d7a9ee7a89)

An independent differential check compiled the active C routine and compared its signed command, bank, side, vertical and surge with the original MIPS for 1,536 seeded ticks. This covers arbitrary starting velocities, ±8,192 native turn bank, both throttle modes, all three directions and the exact combined-bank sign crossing. All 7,680 output values matched. To reproduce with the private local PAL files:

```sh
.venv/bin/python scripts/compare_woj_strafe.py local/woj-pal-rea
```

In the installed Mint build’s Mission 4, the sampled lateral world velocity settled at −5000 with LB and +5001 with RB. The measured bank matrix gave 16.87° against the PAL command of 16.91°. During reversal the ship passed through zero bank at 398 ms while still moving left at −1049. On release it coasted below 80 at 1.32 s and was at rest by 2.12 s. Sampling followed a running PC mission, so these elapsed times bracket transitions at the observed frame cadence. [Native Mission 4 velocity traces (reference)](HISTORICAL-REFERENCES.md#ref-521f9b8b3382)

To disable gunship slide intentionally, close the game, set `[Strafe] Enabled = false` in the active game INI and relaunch. To restore the previous movement model while retaining the Modern profile, revert the local gunship-strafe implementation commit, regenerate the ignored translated C from the bundled OEM executable, and rebuild the native game. From the active repository:

```sh
scripts/lift.sh ../../legacy-g-police/baselines/oem-v1.19.2/original-install/gpolice.exe
cmake --build build
ctest --test-dir build -R 'strafe|controls' --output-on-failure
```

The preceding controller-only commit is `d3da0a7`. Preserve personal INI files, save folders, prepared media and the recovery export during rollback. A clean lift is needed on rollback because archived versions of the hook installer predate the PAL flight hooks.
