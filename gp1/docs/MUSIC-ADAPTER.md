# Native CD music adapter

Music has always used this adapter's **44,100 Hz stereo** stream, independent
of the original 11,025/22,050 Hz effects setting. The temporary 44,100 Hz
effects option was removed; see [audio settings](AUDIO-SETTINGS.md).


`src/music.c` implements the original program's CD-audio MCI calls using the ten locally extracted OEM WAV tracks and SDL queued audio. It does not access a system mixer or optical drive. The adapter accepts the preserved extraction's 44.1 kHz, stereo, signed 16-bit PCM format and exact track lengths.

Playback now follows the selected MSF or TMSF time format. An omitted end position means the end of the disc. Ranges can cross tracks, including the original gaps. Status reports track starts, current position, whole-disc or individual-track length, playback mode and disc presence. Pausing retains playback position; a volume update rebuilds the remaining samples while the device stays paused. Stop resets the current track position, close releases the SDL device, and reopening restores the default MSF format. Successful, superseded and aborted notifications are distinguished; completed playback is reported once. Short `MCI_WAIT` playback is also exercised.

The original CUE and WAV headers establish eight 150-frame gaps and one 149-frame gap before track 5. All nine corresponding ranges were read directly from the preserved source BIN: every PCM sample was zero. `evidence/disc-gap-check.json` records byte counts, sample checks and hashes. The adapter inserts those verified silent gaps; it does not discard time between tracks. The CUE's track starts remain the basis for the original game's disc validation.

## Verification

`tests/music.c` exercises the public shim calls using synthetic PCM. Controlled queue consumption makes cross-track positions, pause/resume, stereo volume, cancellation and notifications deterministic. A final test opens the real SDL **dummy** driver, submits nonzero stereo PCM, waits for the queue to drain and checks one completion event. No game or hardware audio was launched for these tests.

The suite passed with GCC 15.2 at `-O2`, and at `-O0` with AddressSanitizer and UndefinedBehaviorSanitizer. The adapter/test translation unit was instrumented; the existing HLE library was not rebuilt with sanitizers. Leak detection was disabled. The CMake `music-test` target compiles `tests/music.c` alone because that file includes the adapter to observe SDL queue and notification boundaries.

A later threading regression found that `MCI_WAIT` held the guest-machine lock while sleeping. A second guest caller requesting Close after 20 ms remained blocked for 1,066 ms by one second of playback. The wait now releases the lock around its delay, then checks a playback generation before touching the SDL device. Stop, close and replacement invalidate the old wait; a volume change preserves the logical playback. At O2, the added concurrent-close and concurrent-replacement tests returned after 87 ms and 22 ms respectively. The replacement remains paused with its own pending notification, and the original wait does not follow its new queue. See `evidence/music-wait-regression.log`. These newer concurrency checks were not part of the earlier sanitizer result.

## Limits

These are adapter tests, not native-menu or native-mission audio acceptance. The synthetic tests do not establish fidelity of actual music playback, synchronization with game events, mixing with sound effects, or hardware output. Reported progress follows SDL queue consumption and can precede audible output by the device buffer latency.

Volume currently uses a linear PCM amplitude multiplier for each channel. Windows documents perceived/logarithmic volume behaviour, with device-dependent control resolution; matching the original hardware's loudness curve remains unverified. Only MSF/TMSF formats and the implemented command subset are supported. Seeking, optical-door operations, non-CD MCI devices and the complete Windows MCI contract are not implemented. The original disc TOC and fixed extraction lengths make this adapter specific to the verified OEM disc.

## API references

- [MCI_PLAY: time format, current-position default and media-end default](https://learn.microsoft.com/en-us/windows/win32/multimedia/mci-play)
- [MCI_STATUS: disc/track length and position](https://learn.microsoft.com/en-us/windows/win32/multimedia/mci-status)
- [MCI_STOP: CD position reset](https://learn.microsoft.com/en-us/windows/win32/multimedia/mci-stop)
- [MM_MCINOTIFY: completion, supersession and cancellation](https://learn.microsoft.com/en-us/windows/win32/multimedia/mm-mcinotify)
- [auxSetVolume: channel ordering and volume interpretation](https://learn.microsoft.com/en-us/windows/win32/api/mmeapi/nf-mmeapi-auxsetvolume)

## Mission 1 ending: original caller time-format leak

The user-completed Mission 1 run on 2026-11-01 used native build
`c17bff62884e3097636f5a98ca45c68df96099fe8d1698d9b830efe269cb935a`.
Its retained `local/play-runs/20261101-154736-gu_uyu7_/run.log` records success
music on track 3 at lines 107–109, a rejected resume request at lines 110–117,
and successful menu-music submission on track 2 at lines 124–126. The user
reported mission completion without a crash and making a save. Queuing these
PCM ranges establishes submission to SDL; the log alone does not measure the
sound heard at the speakers or exact transition timing.

The rejected request is explained by the original program's format handling:

1. The original TOC reader `0x00412FF0` selects MSF (value 2) at
   `0x0041304D..0x00413069`, reads track positions, and returns at `0x00413285`
   without restoring the previous time format.
2. Pause routine `0x00412B74` calls the position getter `0x00412F94` at
   `0x00412BA0`. It saves the returned packed value unchanged to `0x0052C344`
   at `0x00412BD7`. Wrapper `0x00412894` then closes the device.
3. Reopen routine `0x0041276C` explicitly selects TMSF (value 10) at
   `0x004127FF..0x0041281B`.
4. Resume routine `0x00412C08` copies the cached word to the `FROM` parameter
   at `0x00412C4F..0x00412C54`, then issues `PLAY | FROM | TO` at
   `0x00412CB2`, without converting that saved MSF position.

The logged `FROM=0x000b1b39` represents absolute MSF **57:27:11**: exactly
15 seconds into track 3 according to the verified disc TOC. Its correct TMSF
representation would be `0x000f0003`. Interpreting the supplied word as TMSF
instead requests track **57**, outside this disc's audio tracks 2–11. The
unchanged `TO=0x011e0003` is TMSF track 3, 00:30:01. Consequently,
`src/music.c` rejects the `FROM` value in `decode_time` and returns error 282.
This is neither an unavailable WAV nor an SDL device-open failure.

Microsoft documents MSF as the default CD-audio format, and that choosing
MSF or TMSF determines how position values are interpreted. The explicit
format selections above, rather than the reopen default, explain this case.
[Microsoft: set time format](https://learn.microsoft.com/en-us/windows/win32/multimedia/set).
`MCI_PLAY` uses the format selected by `MCI_SET_TIME_FORMAT` for both endpoints.
[Microsoft: MCI_PLAY](https://learn.microsoft.com/en-us/windows/win32/multimedia/mci-play),
[Microsoft: MCI_SET](https://learn.microsoft.com/en-us/windows/win32/multimedia/mci-set).

No runtime change was made when this Stage 2 finding was recorded. The generic
adapter's rejection is consistent with the selected format. Exact original-device
transition parity remained Stage 3 work; no fresh Windows/Wine comparison was performed.
The success/menu PCM submissions and completed mission support bounded
functional Mission 1 acceptance, not uninterrupted music or complete audio
fidelity. If a later compatibility correction is chosen, preserve and restore
the prior format around the original TOC-reader calls through a guarded
integration hook. A regression should cover TOC inspection during track-3
playback followed by pause, close, reopen and resume at the same frame, while
retaining strict rejection of invalid TMSF tracks.

The compact record is `evidence/music-mission1-transition.json`. The sampled
mission history, including cargo/suspect scans, both primary objectives,
27 accomplishment samples and player teardown, is retained in
`local/combat-crash/user-handover-20261101-154735/validation-mission-completion.json`.
Its observation times are non-atomic sample bounds; the audio log has no
per-command timestamps and cannot establish exact alignment with those samples.

## Stage 3: native TOC format scope

The native source now preserves the caller's selected time format around the
complete original TOC reader. `scripts/integrate_music.py` inserts a paired
`gp_music_toc_begin`/`gp_music_toc_end` scope at `0x00412FF0` and its return at
`0x00413285`. The reader still selects MSF, reads every track position, checks
the original length tables and follows its original errors. Its callers see
their previous format again after it returns. The later alternate entries
do not select MSF and receive no scope.

This is compiled native C integration. No original instruction bytes are
patched at runtime, no cached position is guessed or converted, and invalid
MCI time values retain their existing errors. `src/music.h` exposes the small
scope token; `src/music.c` owns its device generation and saved format. A token
from a closed or replaced device cannot change a subsequent opening, which
continues to default to MSF. The helpers use the same guest-machine locking
contract as the adapter and do not modify guest registers or flags.

The integration checks the exact OEM executable SHA-256 and the entire known
generated reader body before writing. Unknown entry, body or return expansions
fail without changes. A check-only invocation does not write; reapplying the
same integration leaves both content and modification time unchanged.

`tests/music.c` now covers the observed track-3 position at 15 seconds,
TOC inspection, pause, close, reopen and resume. The resumed position must be
TMSF `0x000f0003`; the remaining **2,648,352 bytes** must contain precisely the
synthetic track tail followed by the original 150-frame silent gap. The test
compares every remaining audio byte and verifies every gap byte is zero. TOC
inspection must not restart playback or alter queued sample count. Additional
checks retain MSF callers, nested scopes, closed/reopened devices, and rejection
of the original malformed TMSF word `0x000b1b39` and tracks 0 and 12.

`tests/music_integration.py` independently extracts 11 existing lifted functions
into a private test executable. This includes the original TOC reader,
pause/close and reopen/resume chain, position getter and memory-fill helpers;
there are no substitute guest functions. The original snapshot supplies its
unchanged tables, strings and imports. A negative control with the uncorrected
reader reproduces the cached MSF word and failed resume. The corrected reader
preserves TMSF, and the actual original pause/resume routines restore the exact
same remaining samples. Both versions also run the existing adapter suite.

The component suite and corrected original-function fixture passed at O2. The
corrected fixture also passed at O0 with AddressSanitizer and UndefinedBehaviorSanitizer;
the adapter, test, snapshot loader and selected lifted functions were instrumented,
while the pre-existing HLE library was not. Leak detection was disabled. Eight
integration guard/idempotence checks passed. Compact results are in
`evidence/music-stage3.json`; raw local artifacts are under
`local/stage3-music/integration-v1/`.

These tests use synthetic PCM, controlled queue consumption and SDL dummy audio.
They establish the corrected native call-chain and sample position, including
the previous failure as a negative control. They do not establish speaker output,
subjective fidelity, every mission transition, or a new full-game acceptance run.
The main lift/build pipeline must apply the integration before a game binary
contains this correction.

For a possible future Windows port, the reusable finding is the original
caller-owned MSF/TMSF mismatch and its explicit scope correction. The source
uses fixed-width types and SDL, with no Linux-specific logic in the new helpers.
This does not certify Windows build support, a Windows audio backend, or the
behaviour of historical CD drivers. Windows implementation and testing remain
deferred; none were performed for this correction.
