# Isolated native audio capture

`scripts/private_audio.py` supplies a context manager for the native probe:

```python
from private_audio import PrivateAudio

with PrivateAudio(run_dir) as audio:
    env = audio.env
    env.update(DISPLAY=private_display, SDL_VIDEODRIVER="x11")
    subprocess.run(native_command, env=env, check=True, timeout=duration)
summary = audio.summary
```

Import from the `scripts` directory. `audio.env` is a fresh copy, available
after startup verification; preserve its audio variables when adding display
settings. The caller owns the native process and must finish/terminate it
before leaving the context. Server/policy/recorder process groups belong to
the helper. Exceptions propagate after capture and cleanup.

The helper creates private runtime, config, cache, state and data directories.
It starts PipeWire using `scripts/silent-pipewire.conf` and runs WirePlumber
on a private D-Bus session. Versions advertising `--profile` use the policy
profile. Mint 22.2 ships WirePlumber 0.4.17, which exits with status 64 for
that option. On this interface the helper selects `--config-file policy.conf`
and adds the metadata and default-nodes modules under the temporary policy
configuration. The policy links streams while those two modules let Pulse
set the default sink and source. Device monitors stay unloaded. The selected
arguments are written into `audio-topology.json`.

SDL clients inherit an explicit unavailable session-bus address. Otherwise
SDL can autostart a desktop portal in the temporary runtime and leave its
FUSE document mount behind. WirePlumber gets its own valid session bus from
`dbus-run-session`. The ordinary game launcher continues to use the desktop
bus and audio server.

The configuration is an
exact copy of the previously verified hardware-free G-Police configuration.
Only the `silent-test` sink and `silent-test.monitor` source are accepted.
SDL is set to `pulseaudio`; Pulse server, sink, source and client configuration
are explicit, with autospawn disabled. Commands do not address the normal user
audio server. No hardware node provider is included in the configuration.

Capture starts before the context returns, using `parec` with an explicit
private socket and monitor device, signed 16-bit little-endian stereo at
44,100 Hz. Artifacts in `run_dir`:

- `audio-monitor.s16le`: raw monitor PCM.
- `audio-summary.json`: duration, sample/frame counts, nonzero counts, overall
  and per-channel peak, partial trailing bytes, and cleanup results.
- `audio-topology.json`: verified sink/source listing and server details.
- `audio-cleanup.json`: owned process groups, any remaining groups, and runtime
  removal. Verification occurs in the same process namespace that created them.
- `audio-{pipewire,policy,monitor}.log`: service/recorder diagnostics.

Existing artifacts are refused. `audio.finish_capture()` can explicitly stop
recording and return the statistics early; otherwise context exit does it.
The helper terminates only process groups it created. Tests need permission
to bind local Unix sockets; a restricted sandbox may deny that operation.

Run the synthetic smoke with
`python3 scripts/private_audio.py --smoke local/audio-smoke-NEW`, or the complete
failure/cleanup regression with
`python3 tests/private_audio.py --out local/audio-tests-NEW`.
The tested SDL route captured 88,252 nonzero samples with left/right peaks
6,000/3,000. Normal exit, caller exception, recorder startup failure and
existing-artifact refusal passed. See `evidence/private-audio-verification.json`.
These checks prove isolated signal production/capture and cleanup; game sound,
timing, music and fidelity acceptance require actual native gameplay probes.
