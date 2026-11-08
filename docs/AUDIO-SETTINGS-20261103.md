> Historical and superseded: the 44,100 Hz effects option was removed on
> 2026-11-04 after pitch regressions. See [current audio settings](AUDIO-SETTINGS.md).
> Earlier test passes below did not establish correct pitch in all sound paths.

# Native audio rates and source channels

Sound Setup now offers **11,025 Hz**, **22,050 Hz**, and **44,100 Hz**. The
44,100 Hz option is the starting preference, and the normal profile is migrated
once for this requested change. Left and right cycle the three choices; accept
with the original **OK** button to save, or use **CANCEL** to discard the menu
edit. The existing Sound Mode selection remains independent. Stereo is the
current profile choice. The old labels incorrectly said thousands of kHz;
all three rate labels now use Hz.

The selected rate controls the original effects/speech mixer when the sound
engine is initialized. It does not retune the current buffer while a menu edit
is pending. The next sound-engine initialization, including a restart, uses
the accepted choice. Music continues to use its own original 44,100 Hz stereo
stream. Movies retain the original decoder's buffer formats and timing.

## What the original files contain

The [source inventory (reference)](HISTORICAL-REFERENCES.md#ref-6924f92e1818) was
produced directly from the preserved PC archives and the ten `.DA` music files
by `scripts/audit_audio_sources.py`. It follows root and embedded RDA binding
tables, deduplicates file payload locators, reads PCM WAV headers, and records
the SFXSTR header with its original mono loader contract. The empty `WAV `
catalogue placeholder is not an audio file. There are 776 distinct effects and
speech payloads across 775 named resource IDs, including a variant binding.

| Original source | Unique payloads | Rate | Channels | Stored samples |
| --- | ---: | ---: | ---: | --- |
| SFXSTR speech/effects | 631 | 11,025 Hz | 1, mono | 8-bit |
| SFXSTR speech/effects | 72 | 22,050 Hz | 1, mono | 8-bit |
| PCM WAV effects | 8 | 11,025 Hz | 1, mono | 16-bit |
| PCM WAV effects | 65 | 22,050 Hz | 1, mono | 16-bit |
| CD music aliases | 10 | 44,100 Hz | 2, stereo | 16-bit |

None of those sources has more than two channels. The original positional
sound engine pans mono effects into its stereo output. Stereo output does not
turn a mono recording into an originally stereo source. Movie packets are a
separate format and are not included in this archive census; their existing
stereo output validation is described in [Native movies](NATIVE-MOVIES.md).
PS1 VAG catalogue entries are outside this PC playback change.

A higher output rate does not recover frequencies missing from a recording.
At 44,100 Hz, all audited effects and speech retain their highest stored sample
rate and normal duration; music remains at its original rate. The existing
OEM WAV conversion/quantization is retained. This is a sample-rate change,
not a claim that the whole effects path preserves 16-bit source resolution.

## Implementation and ownership

`src/audio_settings.c` attaches immediately after the verified original state
is loaded. It checks the expected OEM option-table pointers and values before
allocating a process-owned extended token table. The first eight packed entries
remain unchanged; the ninth maps `44,100Hz` to option value 8. The original
11,025 and 22,050 choices retain values 2 and 3. Only the sample-rate parser and
its two original writers scan nine entries. Other original settings continue
using their original eight-entry bounds. No source asset or prepared snapshot
is rewritten.

`scripts/integrate_audio_settings.py` verifies the OEM executable hash and
counts every generated copy of the affected instructions before writing any
source. It adds the menu cycle, label and width lookups, configuration bounds,
and the new rate selection to both the menu and gameplay sound initialization.
The original mouse hit testing, selection feedback, OK/CANCEL and configuration
file writer remain responsible for the interaction. The script is part of
`scripts/lift.sh`, so regenerated builds receive the same integration. Repeating
it does not rewrite identical files; unknown seams fail before any writes.

The original DirectSound initialization accepted only 11,025 and 22,050 Hz.
The native integration admits 44,100 Hz while retaining the original format,
buffer sizing and lifecycle calculations. `0x008007EC` then records the actual
44,100 Hz effects-mixer rate; the buffer's byte rate follows that value. The
host DirectSound mixer in `third_party/pcrecomp/runtime/win32hle/dsound.c`
already outputs 44,100 Hz stereo, and `src/music.c` already queues the original
44,100 Hz stereo music. Neither adapter needed a rate override.

The original effects loader uses a half-rate flag for 11,025 Hz samples in a
22,050 Hz sample grid. The new mode preserves that flag and the original source
bytes, then halves the voice's fixed-point playback step when mixing at
44,100 Hz. Both initial voice creation and subsequent pitch changes use this
adjustment, after the original source-rate handling and pitch limits. Without
it, doubling the mixer rate would double playback speed. At normal pitch,
11,025 and 22,050 source samples advance at exactly their original rates.
The existing eight-bit fractional pitch representation remains; odd steps
round upward by half an original step in the new output mode. Existing lower
rate behavior is preserved. The original 11,025 mode can still discard every
other source sample from 22,050 Hz effects; the new default does not do this.

## Defaults, persistence and recovery

The missing-key in-memory starting value, `config/native-default.cfg`, and
`config/mod-settings.json` use the new choice. `GPOLICE.CFG` stores it as
`FX_SampleRate = 44,100Hz`. This original setting is not an additional native
INI key. New installs receive it through the existing configuration import.
The user's normal `local/play-saves/GPOLICE.CFG` is updated only for this rate;
future accepted menu edits remain authoritative and are not forced back to
44,100 on launch.

The pre-change executable and configuration are preserved under
`local/audio-rate-20261103/baseline/`, including a manifest. To return to the
old behavior using the new build, select 22,050 Hz and accept OK. A full binary
rollback should restore its saved CFG too, because the old executable does not
understand the new token. Preserve unrelated later changes when reverting
source files in this shared working tree.

## Validation and limits — 2026-11-03

`tests/audio_settings_original.py` compiles the real generated CFG codec,
sample loader, conversion routines and dynamic voice-pitch setter into a
focused fixture. Synthetic PCM and a synthetic quantization lookup make the
source-copy checks deterministic; heap allocation is the test boundary. It
checks nine token round trips, forward/reverse menu cycles, byte-identical
11/22 kHz sample loading between the 22,050 and 44,100 modes, 8,072 original
pitch cases, and exact normal-pitch duration. It also checks integration
idempotence and refusal of an unknown seam without partial writes. The fixture
passes optimized and AddressSanitizer/UndefinedBehaviorSanitizer builds;
alignment checking is excluded for the inherited packed x86 memory accesses,
and leak checking is disabled for the process-lifetime test heap.

The complete 113-test CTest suite passes. Private runtime results and the final
binary identity are recorded in [the dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-a47e6b09f382).
Tests use copied saves, an offscreen display, hardware-free silent audio and
owned-process cleanup. The original asset hashes are unchanged. The earlier
menu-only candidate omitted two parser/writer units from integration; the
corrected build includes them, and only its final records establish persistence.
An exploratory timed run also missed intro skipping; it is retained as an
incomplete navigation attempt.

The final private menu run verifies 44,100 Hz, a change to 22,050 and back,
and saving with OK. A fresh process loads that saved setting and reaches
Mission 1 flight with weapon firing, with the observed mixer remaining
44,100 Hz / two channels / 16-bit. Both captured output channels contain
nonzero samples. A separate process reloads the setting and exits normally
with code 0 when its window is closed during movie playback. Its timed menu
navigation was incomplete, so it is not evidence of an effects-only capture.
The normal play profile was then updated only at `FX_SampleRate`; other saved
files were hash-verified unchanged.

These checks do not certify speaker acoustics, subjective fidelity, every
mission, every Sound Mode/reverb combination, or Windows. The new helpers use
fixed-width types and the existing guest-memory interface, but a future Windows
port still requires its own build, device and gameplay tests.
