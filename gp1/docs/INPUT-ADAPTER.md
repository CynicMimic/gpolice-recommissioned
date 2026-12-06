# Native input adapter review

`src/dinput.c` serves the DirectInput 5 ANSI system mouse and keyboard interfaces
observed in the original OEM startup. The original mouse format at 0x4f6410 has
16 bytes and seven objects; keyboard format at 0x4f7430 has 256 bytes and 256
objects. Their SetCooperativeLevel calls at 0x4831c2 and 0x4832e2 request flags 6,
foreground/nonexclusive. The joystick path is distinct and remains unsupported.

The review fixed four observable correctness problems:

- Acquire previously reset held keys/buttons to released. The event watch now
  tracks host button state while devices are unacquired; Acquire copies current
  held state and starts a fresh event history. Repeat keydown events do not add
  duplicate transitions.
- A device forcibly unacquired by focus loss could immediately reacquire while
  still in the background. Foreground loss now retains INPUTLOST, Acquire fails
  with OTHERAPPHASPRIO until focus returns, and explicit Unacquire remains the
  distinct NOTACQUIRED state.
- SDL event timestamps measured time since SDL initialization while guest
  GetTickCount used system monotonic time. A fixed clock-origin offset now places
  buffered input timestamps on the same millisecond clock as guest time queries.
- Raw mouse movement was limited by SDL's ordinary window pointer. The host now
  uses SDL relative mode for acquired exclusive mice, and for an acquired
  foreground mouse while the original program hides its system cursor. The
  latter is an explicit host delivery policy for G-Police's nonexclusive raw
  motion path; it does not claim exclusive DirectInput ownership. Unacquire,
  final device release and processed focus loss release the capture. Showing the
  original cursor disables the nonexclusive capture policy on the next read.

Device state and event queues are serialized against the SDL event watch, which
can run on another thread. The watch itself does not call guest code or change
video capture. EnumDevices callback arguments, context, early stop and type
filters were tested; force-feedback filtering returns no devices, invalid flags
fail, and no joystick is invented. Cooperative window handles are checked, and
background exclusive mode is explicitly unsupported for these system devices.
Wheel scaling now uses bounded arithmetic rather than signed overflow.

## Evidence

The expanded `tests/input.c` checks enumeration and filters; mouse relative axes
and reset; keyboard scan-code identity; transitions and repeat suppression;
event timestamp origin; held buttons before/across reacquisition; foreground
loss and recovery; buffer overflow, peek, size query and flush; and explicit
unacquired errors. It passes with SDL dummy drivers, as recorded in
`evidence/input-review-test.log`.

An additional optional `GP_TEST_INPUT_CAPTURE=1` mode runs the same test with an
actual SDL window. On an owned private Xvfb display it verified foreground
nonexclusive capture following ShowCursor(false), capture release following
ShowCursor(true), explicit exclusive acquisition, focus-loss release,
reacquisition and Unacquire. It passed; `evidence/input-capture-test.json` and
its adjacent local log record the scope. This mode must be run on a deliberately
owned test display, not the user's desktop. Neither test requires game assets.

These are API and host-input checks, not native flight/gameplay acceptance.
Full controller support, arbitrary data formats, object enumeration, event
notification handles and force feedback remain unsupported. Background global
input outside the SDL application is not provided. Full input latency,
Wayland delivery, thread-affinity portability, host hotkey interactions and
real mission controls still need testing through the running game. SDL capture
failure is an explicit diagnostic rather than silent success.

## Sources

API identity/constants and the old interface layout were cross-checked against
[Wine's maintained DirectInput header](https://github.com/wine-mirror/wine/blob/master/include/dinput.h).
No Wine runtime is used by this adapter. Microsoft's archived documentation
provides the shared acquisition and event concepts; its DirectInput 8 pages are
not evidence that every DirectInput 5 detail is identical:
[Acquire](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ee417818(v=vs.85)),
[foreground keyboard loss](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ee416312(v=vs.85)),
[buffered versus immediate input](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ee416236(v=vs.85)),
and [event timestamps and sequence numbers](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ee416611(v=vs.85)).
SDL documents that its [event watch may run on another thread](https://wiki.libsdl.org/SDL2/SDL_AddEventWatch)
and that [relative mouse mode provides continuous movement at window edges](https://wiki.libsdl.org/SDL2/SDL_SetRelativeMouseMode).

## Original menu relative-motion check

The November 1 private native probe confirmed that the OEM menu consumes raw
DirectInput movement, not GetCursorPos/ScreenToClient coordinates. Neither of
those User32 functions appears in this executable's imports. Original call
0x42ca4d obtains mouse state via 0x4837f4; instructions 0x42cdd5/0x42cdde add its
signed dx/dy directly to cursor integers 0x5052ec/0x5052f0. The original hit test
at 0x42d019..0x42d040 uses a hotspot 16 pixels beyond each stored coordinate.
Independent Capstone decoding of the hash-gated prepared original confirmed
these instructions; local/native-input-static.txt retains that private excerpt.

The presenter already converts absolute SDL window coordinates into guest pixels
for User32 messages. It must not divide DirectInput relative counts by display
scale. An absolute XTest pointer warp while SDL relative capture is active is
not an absolute placement of this game's accumulated cursor.

The probe now accepts `move: [dx,dy]` for XTest relative motion and `button: 1`
for a click without a pointer warp. Its original key and absolute click actions
remain available. In local/menu-relative-observed/result.json, read-only native
samples measured (0,0) → (200,200) after a +200,+200 movement, then (220,190)
after +20,-10, then (242,245) after +22,+55. Button-only input dismissed the
quit prompt. A separate seven-second run reached the visibly rendered main menu
(local/menu-relative-probe-v2/frame-7.png). Both used an owned Xvfb display,
software SDL rendering and dummy audio, never the user's desktop.

No mouse scaling or game-state change was made. This establishes the original
menu's relative-input path; flight steering and physical desktop latency remain
separate acceptance checks. The first observer prototype mislabeled orientation
storage as floats; those unused orientation samples are invalid and excluded
from the curated menu evidence. The current observer uses the verified 16-bit
fields described in NATIVE-OBSERVATION.md.
