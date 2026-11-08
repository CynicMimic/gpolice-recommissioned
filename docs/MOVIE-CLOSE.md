# Movie cancellation before engine shutdown

The input owner correction in [INPUT-LIFETIME.md](INPUT-LIFETIME.md) removes
the recycled-interface crash. Its actual window-close rerun still left the
original decoder running in `4D9BF8→4DB6E0→4DF75C`, because engine shutdown
removed audio and timer services before the nested movie loop returned.

The original window-close handler `4699F4` sets engine exit flag `532684`,
then immediately tears down engine services, input and the window. Movie
cancellation is a separate existing operation: `4ABE50→4D9860` sets `52A818`.
The original decoder sees that flag at `4D9D07`, bypasses draining timed video
frames, kills its timer and joins/closes its audio worker. The original movie
wrapper `4ABD10` then releases video presentation, movie audio and its arena.

`scripts/integrate_movie_close.py` changes three guarded source boundaries:

1. At `469A1E`, when movie ownership flag `53256C` is set, retain the exit
   request, call the original cancellation routine and return through the
   existing stack epilogue. Engine services and the window remain alive while
   the decoder releases its resources.
2. After the decoder's initial cancellation reset at `4D9C26`, call that same
   original cancellation routine if an engine exit is already pending. This
   preserves a close received during movie setup, before the first frame.
3. At `46AE93`, after `4ABD10` has returned and movie ownership is cleared,
   complete original `4699F4` engine shutdown and call the existing original
   `ExitProcess(0)` import, the endpoint used by normal `WM_QUIT` at `46A405`.
   The ordinary postmovie window/input reinitialization is skipped only for
   an engine exit. A defensive source epilogue handles a test import that
   returns, although actual `ExitProcess` does not return.

No decoder, audio, timer, queue or frame-presentation code is replaced. Normal
completion and Escape skipping retain their original control flow. The fix
applies to both reference and direct GPU rendering. It does not turn SIGTERM
into a window event or catch process crashes.

The integrator checks the OEM executable SHA256
`7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`
and pins complete original source bodies:

| Body | Original lifted source SHA256 |
| --- | --- |
| `4699F4` | `620ae9ac57104f266d43ea4ff0e296cec6311984cd42aab82078818a7126af4a` |
| `46AD94` | `413dcfe877687ca16c0f1892d56f6a9b1bd894f51540848996cee3797e9fa45b` |
| `4D9BF8` | `2146cf00541943b6e03962dc9d2fd4d2aa87efb7d6be697d4bf1128ac57553c7` |

All generated bodies are scanned for the three instruction addresses. No
additional current aliases contain them; a new alias is rejected before any
file is changed. Missing, duplicated or altered bodies also fail before writes.
Reapplication is idempotent, including upgrading the initial two-boundary
version to the final three-boundary version. No runtime source or additional
link dependency is required. Run the integrator after the ordinary lift and
input lifetime integration:

```sh
python3 scripts/integrate_movie_close.py ORIGINAL_EXE generated
python3 tests/movie_close_original.py --exe ORIGINAL_EXE
python3 tests/movie_close_original.py --exe ORIGINAL_EXE --sanitize
```

The test compiles six independently hash-pinned original bodies: the three
above, `4ABE50`, `4D9860` and `4ABD10`. Engine and platform dependencies use a
controlled memory/interface fixture; the original movie message pump,
cancellation routine, decoder cleanup and movie wrapper execute. Actual video
decompression is outside this component fixture. Normal completion and Escape
skip compare original versus corrected event sequences, CPU registers and all
fixture memory below the argument stack. Missing/disabled movies and closing
outside a movie retain their original return/stack behavior. Both close during
playback and close during setup verify cancellation, decoder timer/audio
cleanup, movie video/audio/arena release, engine teardown, and the process exit
endpoint, with no reinitialization. Optimized and ASan+UBSan runs pass; leak
sanitizing is disabled for this isolated compatibility fixture.

The component reports are
`local/stage3/movie-close-original.json` and
`local/stage3/movie-close-original-sanitize.json`.

Build9 actually passed the same `WM_DELETE_WINDOW` action in both renderers,
using ELF SHA256
`7ed55d5ec7763608357246309a78782b6961d20d0b96675fa802a1aad3b5ffd8`:

| Private probe | Close delivered | Process exited | Result |
| --- | --- | --- | --- |
| `local/stage3/native-movie-close9` | 8.2333 seconds | 8.2869 seconds | `ExitProcess(0)`, 173 native movie presentations |
| `local/stage3/reference-movie-close9` | 8.0033 seconds | 8.0481 seconds | `ExitProcess(0)` |

Both use copied saves and an owned private display. Neither needed harness
termination, and neither produced a crash report or X11 protocol error. The
native six-second capture was reviewed and shows the decoded intro. These are
real guest exits, without a debugger whose own exit status could mask a fault.
The maintained `scripts/probe_native.py --close-at 8` delivers the actual
window event and records its delivery time.

The native probe also used a private PipeWire server with only a
`support.null-audio-sink` and its monitor; no physical audio endpoint was
exposed. It recorded 8.34 seconds of 44,100 Hz, two-channel s16 PCM, including
472,191 nonzero samples (237,760 left and 234,431 right). The audio cleanup
report verifies no remaining owned process groups and removal of its runtime
directory. The reference comparison used dummy audio. This establishes actual
stereo output during the bounded native movie run, not full soundtrack parity
or audiovisual synchronization measurement.

`evidence/movie-close-stage3.json` records these results and the source/report
hashes. The earlier no-crash-but-still-running probe remains preserved in
`evidence/input-lifetime-stage3.json`. Natural full movie completion and closing
at every timing boundary remain outside this runtime observation; the early
setup-close behavior has component evidence only.

Future Windows port: use the same cancellation-before-destruction ownership
order and preserve the decoder thread/timer join before destroying engine
services. This source correction does not depend on SDL/OpenGL; no Windows
runtime validation is claimed.
