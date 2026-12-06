# Briefing and loadout model rotation

## Original loadout correction

The OEM v1.19.2 executable, SHA-256
`7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`,
adds `0x164` (356) to the weapon's 16-bit preview angle at `0x00427890` on
every rendered frame. The native host can render hundreds of frames per second,
so that update makes the loadout weapon spin much faster than intended.

The source integration replaces that one add with elapsed-time motion. The
chosen reference is the OEM 356 units per frame at **30 frames per second**:
10,680 angle units per second, or about 58.7 degrees per second. The original
instruction itself does not encode a target frame rate; 30 fps is an explicit
reference assumption for a period-correct preview speed and can be adjusted
without changing the host's frame rate. Fractions carry across frames, so
rendering at 30, 60, 120, or 240 fps produces the same angle after ten seconds.

The first update for an object establishes the time origin. A weapon-object or
external angle change resets it, and a gap over 250 ms discards the elapsed
interval to avoid a jump after focus loss or a pause. Millisecond clock wrap is
handled by unsigned arithmetic. That initial correction affected only the loadout-preview angle. The
2026-11-04 extension below also covers the separate briefing callback.
Simulation timing and the global rendering rate are unchanged.

The copied Mission 2 save reproduced the excessive rotation on the reference
path. A private native loadout run measured about 2,670 angle units per quarter
second after the correction and exited normally; evidence is in
`local/stage3/loadout-spin-fixed-host-2/`. The component test covers 30, 60,
120 and 240 fps, first use, object/angle replacement, focus stall and clock
wrap. The 30 fps reference is a documented speed choice rather than a rate
encoded in the OEM instruction. The player's own next loadout visit is the
appropriate subjective check that the preview now turns at a comfortable rate.

## Briefing model correction — 2026-11-04

The reported fast briefing models use a second OEM callback, `0x00427A20`.
It reads the model owner at `0x00505450`, adds 356 to the angle in `EBX` at
`0x00427AAE`, and stores the angle at object offset `0x20`. The previous
loadout correction uses the other owner at `0x00505454` and never reached
this instruction. At hundreds of rendered frames per second, the untouched
briefing callback therefore made multiple rotations each second.

`integrate_loadout_spin.py` now validates both original sites before writing
its generated unit. It replaces the briefing addition with
`gp_briefing_spin_next`, preserving the register's upper bits and addition
flags. The ordinary loadout entry still calls `gp_loadout_spin_next`. Each
owns a separate elapsed-time state and both use the same pure step routine;
interleaved calls cannot reset each other's clock. First use, an externally
changed angle/object, time wrap, fractional carry and gaps above 250 ms retain
the existing handling. The chosen reference remains 356 units at 30 fps,
or 10,680 units/second (58.67 degrees/second). The game is not frame capped.

The component test now exercises both actual callbacks with a controlled
monotonic clock, interleaved at 30, 60, 120 and 240 fps. All produce the same
angle after ten seconds. AddressSanitizer and UndefinedBehaviorSanitizer pass;
all 113 current CTests pass. The integration is idempotent and a deliberately
unknown briefing seam fails before changing the file.

A private 1280×800 session with a 120 Hz compositor and VSync off displays
354 fps on the reviewed briefing frame. Read-only observations across two
adjacent two-second intervals measure 58.64 and 58.62 degrees per second,
consistent with the chosen speed within observation/clock sampling. The full
Mission 1 briefing then transitions through loadout to flight and cannon
firing. The run uses copied saves and silent isolated audio, with no remaining
owned game or audio processes after bounded cleanup. See
[dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-8ed2a876dc77).

The accompanying [audio rollback](AUDIO-SETTINGS.md) restores the original
22,050 Hz effects maximum. Audio source position and captured-waveform timing
are checked independently of model rotation. No global timing slowdown or
audio pitch multiplier is introduced.

Rollback copies of this helper, integration and executable are under
`local/audio-pitch-20261104/baseline/`. Preserve unrelated changes when
reverting: the old binary also contains the removed audio regression. Windows
still needs its platform clock and runtime validation; the pure step routine
uses fixed-width integers and has no platform dependency.
