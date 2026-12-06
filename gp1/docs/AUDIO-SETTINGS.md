# Native audio rates and source channels

## Current behaviour — 2026-11-04

Sound Setup again offers the original **11,025 Hz** and **22,050 Hz** choices.
**22,050 Hz is the maximum and default** for effects and speech. The extra
44,100 Hz option has been removed at the user's request. The shipped defaults
and the normal play profile have been restored to `FX_SampleRate = 22,050Khz`.
The original token/label uses an incorrect kHz suffix; its actual rate is
22,050 samples per second. Accept OK to save the choice and restart to ensure
the sound engine uses it; changing a menu selection does not retune an existing
mixer buffer.

CD music already played at **44,100 Hz stereo** before the removed feature and
continues to do so. Music uses its own adapter independently of Sound Setup.
The host DirectSound output also remains 44,100 Hz stereo and resamples the
original effects mix as needed. Neither requires a 44,100 Hz effects option.
Movies keep their existing decoder path. No original recording was modified.

## Why the extra option was removed

The 2026-11-03 integration adjusted one sound-start path and the dynamic pitch
setter but missed the other two start paths (`0x004A84B8` and `0x004A86D3`,
six and seven generated copies). Those paths retained a 256-unit step at a
doubled mixer rate, producing double-speed, high-pitched playback. Briefing
narration reaches the second path via `0x0043E020` and `0x004A9A80`.
The previous tests exercised the pitch setter and sample loader, not every
sound constructor. Observing weapon firing and nonzero captured PCM did not
establish correct pitch. The [historical guide](AUDIO-SETTINGS-20261103.md) and
its evidence are retained as that earlier checkpoint, with this correction.

Removing the feature restores all fifteen original integration seams, the
eight-entry option table and original voice steps. The extension helper,
startup hook, lift pass and feature-specific fixture are removed from the
current build. The source-format inventory remains useful and is retained.
No wholesale file rollback was used, preserving unrelated later changes.

A 44,100 Hz effects mix could not add detail to the original 11,025/22,050 Hz
recordings and did not improve the already-44,100 Hz music.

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

## Briefing audio at 22,050 Hz

The user also reported fast, high-pitched briefing audio with 22,050 selected.
A fresh private launch after the rollback reads setting 3 and initializes the
actual effects mixer at 22,050 Hz, stereo, 16-bit. Mission 1's `M1BRF` source
contains 1,308,309 unsigned 8-bit samples at 22,050 Hz: 59.3337 seconds.
The observed narration voice uses step 256, and source position advances at
approximately 22,050 samples per wall-clock second. Comparing captured audio
to the original PCM establishes normal-speed playback in this bounded case.

The former menu's setting label could show 22,050 while the existing mixer
still ran at 44,100 until reinitialization. This is a possible explanation for
the report, not a reconstruction of the user's session. No speculative global
slowdown has been added to audio that matches its source rate after restart.
Other mission briefings and physical speaker output remain separate checks.

The final private recording matches five one-second source excerpts starting
at 3, 10, 20, 40 and 55 seconds, all with exactly the same 12.899-second capture
offset. Normal-speed normalized correlations are 0.876–0.950 despite mixing
with UI sounds; half/double-speed alternatives match poorly. Read-only voice
positions fit 22,059.6 samples/second (0.044% from 22,050, with 1,024-sample
buffer granularity). The source position reaches its full 1,308,309 samples
between the 70- and 72-second observations after starting around 12 seconds.
The complete narration therefore has its original 59.33-second duration,
not half that duration. Gameplay and cannon firing follow in the same run.
All 113 current CTests pass. These results establish the tested fresh-launch
case; they do not assert that the user's earlier 22,050-labelled session was
running that actual mixer rate.

The fast rotating briefing model was a separate per-frame update. Its repair
is documented in [menu preview rotation](LOADOUT-SPIN.md).

## Recovery and evidence

The pre-removal binary, feature source and profile are preserved under
`local/audio-pitch-20261104/baseline/`. That backup contains the pitch regression
and is evidence, not the recommended playable version. The original source
media and unrelated saves/settings are preserved. See the
[dated repair evidence (reference)](HISTORICAL-REFERENCES.md#ref-8ed2a876dc77) for exact
binary identity, capture comparisons, test outcomes and private-session scope.
Windows, full-campaign playback and subjective speaker fidelity are unverified.
