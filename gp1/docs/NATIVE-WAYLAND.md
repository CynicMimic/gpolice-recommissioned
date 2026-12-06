# Native Wayland capability check — 2026-11-01

The native executable displays the complete original startup dialog, intro
movie, original main menu and campaign movie through SDL's **Wayland** backend
inside a private headless Gamescope compositor. Keyboard taps delivered through
the compositor's private libei socket reach the original menu and flight logic.
A follow-up reaches Mission 1, changes heading, pitch and altitude, pauses and
resumes. Movie, menu and flight runs produced stereo PCM inside the verified
hardware-free audio sink.
This is a private compositor capability result, not acceptance on the visible
GNOME desktop, full mission completion, subjective audio parity, or normal game exit.

No game, USER32, GDI, SDL presenter or normal launcher code changed for this
check. New tools are `scripts/probe_wayland.py` and
`scripts/private_wayland_input.c`. They use the existing `PrivateAudio` helper.

## Evidence and identities

`evidence/native-wayland.json` records exact run paths, launch hashes, final PNG
hashes, backend, PCM counts and cleanup. Original logs/PNG/PCM remain under the
separate `local/wayland-*` directories. Unique `*-verified.png` copies contain
the original screenshot bytes, without editing or annotations.

All runs use prepared original state
`26102bf8b21a4cea8b9a8bbe197543568d135b45aa051d421e01116b2903eb64`
and existing Gamescope binary
`ab27c40c0d732dafc0c6b63753b874e947b6c30592a3ab7357133d6e392ec409`
(reported version 3.16.20+ds-1).

| Run directory | Actual SDL backend / renderer | Observed result | Native executable SHA-256 |
| --- | --- | --- | --- |
| `wayland-startup-probe` | X11 / software | Complete original startup dialog; Xwayland control only | `29fe540b57e51bb59d6320c6a78e6dfc07363a6d8a91ca6ea33f1e8971ce5bd7` |
| `wayland-startup-forced` | Wayland / software | Complete original startup dialog | same `29fe540b…` |
| `wayland-startup-default` | Wayland / OpenGL | Complete original startup dialog | same `29fe540b…` |
| `wayland-autoplay-probe` | Wayland / software | Original `INTA.MPG`; 984,192 nonzero stereo samples, peak 13,673 | same `29fe540b…` |
| `wayland-menu-probe` | Wayland / software | Keyboard skips intro; Return starts original `CAM1A.MPG`; 545,790 nonzero samples, peak 17,728 | `f5011966ecdc32a9d59a899daa89dba9c0af182bd067d6ac7bff2a4d76a5c51f` |
| `wayland-mainmenu-probe` | Wayland / software | Original main menu visible; 447,493 nonzero samples, peak 12,161 | same `f5011966…` |
| `wayland-flight-probe` | Wayland / software | Mission 1, steering/pitch/altitude input, pause/resume; 3,150,357 nonzero samples, peak 26,000 | same `f5011966…` |

**Correction to early commentary:** the logo-only startup diagnosis was invalid.
The image preview returned inconsistent images for the original `frame.png`
paths. All three final startup PNGs are byte-identical, SHA-256
`f2483a38a49550b3307a1394989c7c7a86e86cd11a2c625c6df6a43ab7eb7405`.
Decoded RGBA pixels include the grey controls at (1100,650) =
(192,192,192,255) and blue caption at (100,240) = (0,0,128,255). Reopening an
exact-byte copy with a unique basename visibly confirms the complete dialog,
including renderer options, buttons and version. No platform painting defect
was established and no speculative runtime fix was applied.

The original main-menu capture is
`local/wayland-mainmenu-probe/wayland-mainmenu-probe-verified.png`;
the native startup capture is
`local/wayland-startup-forced/wayland-startup-forced-verified.png`.

## Mission 1 and basic flight follow-up

`evidence/native-wayland-flight.json` retains the 42-second follow-up's checked
observations, input events, unique screenshot paths/hashes, executable identity
and cleanup. The original menus are traversed with private Escape/Return taps;
the Mission 1 loadout is visible at 8.5 seconds and the original active-flight
gate is 1 by 24 seconds. Screenshots show the rendered cockpit, HUD and world.

The observer opens the owned process's memory read-only. It never changes guest
state or calls game functions. Its measurements are non-atomic snapshots;
orientation units and position-cache caveats are in `NATIVE-OBSERVATION.md`.

| Real private keyboard action | Before | After |
| --- | --- | --- |
| Right at 28 s, held 1 s | Heading 0 at 27 s | Heading 28099, bank 61753 at 29.5 s |
| Up at 31 s, held 0.6 s | Pitch 0 at 29.5 s | Pitch 6083 at 32.5 s |
| S at 33 s, held 1 s | Raw position Y 37585 at 32.5 s | Y 53642 at 34.5 s; altitude change, not forward travel |
| Escape at 35 s | Pause flag 0 | Pause flag 1 and original pause menu visible at 36 s |
| Return at 38 s | Paused | Pause flag 0 at 38.5 s; flight remains rendered at 42 s |

X/Z stayed 214016/2014891 in these samples; no forward-travel claim is made.
The audio monitor captured 42.84 seconds, with 3,150,357 nonzero interleaved
stereo samples and peak 26,000. The process remained alive through the final
capture without a crash. Bounded cleanup removed the game, compositor and
private audio runtime; this was not the original normal quit path.

The reusable wrapper now accepts `--observe-state` and
`--capture-at 3,6.5,8.5,12,24,27,29.5,32.5,34.5,36,38.5`.
The exact input recipe is preserved in `local/wayland-flight-actions.json` and
the evidence JSON. Input `at` is the requested start time; `delivered_at` records
helper completion after key release, not the key-down timestamp. Each
intermediate frame has a unique basename, PNG completion
check and SHA-256; `status.json` and `observations.jsonl` expose read-only progress.

## Isolation and backend selection

The wrapper uses the preserved runtime at
`$HISTORICAL_CHECKOUT/tools/gamescope-runtime/usr`,
with its existing library/data paths, `--backend headless --expose-wayland`,
1280×960 output, fit scaling and nearest filtering. It does not change a host
display mode, connect a visible host window, or change the normal launcher.

Gamescope clears inherited `SDL_VIDEODRIVER` for its launched client. Therefore
the Python child sets `SDL_VIDEODRIVER=wayland` **after** entering the compositor
and removes `DISPLAY`. It validates that `WAYLAND_DISPLAY` resolves to a socket
inside the owned `/tmp/gpolice-private-audio-*` runtime. The native log must
independently report `[screen] wayland, renderer …`. Gamescope starts auxiliary
Xwayland services; their presence does not identify the application's backend.
The first control run accidentally used Xwayland and is explicitly excluded
from native Wayland proof.

The child hashes an opened native executable and executes that same descriptor,
so a concurrent replacement of `build/gpolice-native` cannot alter the recorded
launch identity. The first four runs predate this hardening but were completed
before the later rebuild. The last three use descriptor-based launch verification.

`PrivateAudio` verifies the only sink/source are `silent-test` and its monitor
before launch. It uses private PipeWire, WirePlumber policy, D-Bus and Pulse
socket, with explicit SDL Pulse routing. Every run has retained topology,
recorded PCM and successful audio cleanup. All seven game children and private
runtime directories were also verified gone. Cleanup is bounded termination of
owned process groups; the intro capture required the final kill timeout. It is
not evidence of the game's normal quit path.

The libei helper accepts only a socket whose real parent equals its private
`XDG_RUNTIME_DIR`, with a `/tmp/gpolice-private-audio-` prefix. Host or foreign
sockets and invalid key/duration arguments are rejected before connection.
The standalone `tests/wayland_input.py` verifies nine rejection cases;
`evidence/wayland-input-confinement.json` records all passing. The helper was
built with `-Wall -Wextra -Werror`. It uses Linux input keycodes: Escape = 1,
Return = 28. Private Escape taps at 1, 1.5 and 2 seconds expose the original
main menu; an added Return tap at 4 seconds starts the original campaign movie.
The helper also accepts relative `move`, absolute pointer positioning, button
taps (1 = left, 2 = right, 3 = middle), and absolute left clicks. These retain
the same private-socket guard; invalid or nonfinite coordinates and malformed
button/click arguments are rejected before a connection. The wrapper action
format is, for example, `{"at":2,"absolute":[1028,592]}` followed by
`{"at":4,"button":1}`. No ordinary desktop input endpoint is used.

## Repeating the bounded test

From this native-recomp directory, build only the optional input helper:

```sh
gcc -Wall -Wextra -Werror -O2 \
  -I $HISTORICAL_CHECKOUT/tools/libei-dev/root/usr/include/libei-1.0 \
  scripts/private_wayland_input.c -Wl,-l:libei.so.1 \
  -o local/private-wayland-input
python3 tests/wayland_input.py local/private-wayland-input
```

Use a **new** output directory for each probe:

```sh
python3 scripts/probe_wayland.py local/original-v2.gpn local/data-view-v2 \
  --runtime $HISTORICAL_CHECKOUT/tools/gamescope-runtime/usr \
  --output local/wayland-new-startup --seconds 5
```

For the menu, add `--autoplay --seconds 6 --actions` followed by a JSON file
containing `[{"at":1,"keycode":1},{"at":1.5,"keycode":1},{"at":2,"keycode":1}]`,
and `--input-helper local/private-wayland-input`. The input helper is optional
for startup/movie captures. The wrapper refuses existing output directories,
limits duration to 1–45 seconds, saves unique screenshot basenames and verifies
PNG completion before hashing. Private socket creation requires the same local
sandbox permission as the existing private X11/audio probes.

## Limits and diagnostics

The visible desktop, native Wayland relative mouse capture, broader flight and
mission objectives, focus loss/reacquisition, resize, high DPI and full-game quit
remain separate checks.
The first intro run's optional debugger attach failed (`ptrace: Inappropriate
ioctl for device`), despite GDB returning zero. No stack was captured; the wrapper
now separately reports whether stack frames were actually returned. No host
debugging policy was changed. Gamescope/libdecor warnings remain in the logs but
did not prevent the captures above.

## Startup mouse investigation — 2026-11-01

The user's visible native Wayland startup report was investigated independently
with real private-compositor pointer input. On the original f5011966… native
binary, moving to Exit at compositor position (1028,592), then pressing and
releasing the left button, reaches original `ExitProcess(0)` and naturally
closes the application/compositor. This proves startup button routing on the
private 1280×960 compositor. Both native child and private audio services were
gone after cleanup; captured startup audio was all zero. Exact identities,
actions and PNG hashes are retained in `evidence/native-wayland-mouse.json` and
`local/wayland-mouse-startup-before/`.

The host omitted `hle_screen_cursor_hook`. The generic frontend initially hides
the SDL cursor and, without a hook, keeps it hidden. G-Police's Win32 ShowCursor
state starts visible, but was never connected to that presentation decision.
This is a demonstrated cursor presentation defect; it does not establish that
the user's GNOME button events were being discarded. The narrow integration
sets the existing hook to `hle_cursor_shown`, so original ShowCursor state
controls the system arrow. No HLE input-coordinate or DirectInput scaling change
is needed for that correction.

A read-only Mutter DisplayConfig query reported one eDP-1 output at 3200×2000,
119.9999 Hz, scale 2.0, logical layout mode 1. Thus the visible desktop's scaling
is different from the private test. Source inspection confirms `to_game`
converts SDL window points to renderer pixels before applying picture offsets
and guest scaling. The inverse SetCursorPos warp lacks that HiDPI conversion,
but this original executable does not import SetCursorPos or GetCursorPos; it
is not evidence for this startup report and was left unchanged. Actual GNOME
200% pointer acceptance remains a user-session check.

After integration, both real button checks pass on binary
`f6425596ff27231d642ee714373cfd7949ac750a6eac26391fd24c142030505b`:

- `local/wayland-mouse-startup-after`: the same Exit motion/button sequence
  closes the original application with status 0; the frontend logs the system
  arrow. The native process and all private audio services were cleaned up.
- `local/wayland-mouse-play-after`: moving to (788,592) and pressing the left
  button starts original `INTA.MPG`; the six-second frame visibly contains the
  movie. The isolated monitor records 231,488 nonzero samples, peak 13,667.
  This run ends by bounded cleanup, not normal game quit.

The second run's optional `--protocol-log` records the **native client** protocol
only. It confirms output scale 1, a real non-null cursor surface after pointer
focus (`wl_pointer.set_cursor(3, wl_surface#14, 3, 1)`), actual left-button press
and release, then a null cursor when original ShowCursor hides it during game
startup. The frontend independently logs “the system arrow”, then “drawn by the
game”. Gamescope screenshots do not contain that system arrow; the startup PNGs
remain identical despite the corrected cursor request. Thus this is protocol
and input verification, not a claimed visible-pointer screenshot or GNOME 2×
acceptance. Exact protocol lines and cleanup results are in the evidence JSON.
