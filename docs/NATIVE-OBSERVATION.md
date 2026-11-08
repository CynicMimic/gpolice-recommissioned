# Read-only native state observation

`scripts/observe_native.py` reads a small fixed set of diagnostic fields from an
already owned `gpolice-native` process. It verifies `/proc/<pid>/exe`, locates
`g_mem_base` using the native ELF symbol table and mapping base, and opens process
memory with `O_RDONLY`. It never attaches a debugger, changes permissions, calls
guest routines or writes guest state. Access must already be permitted, normally
because the private probe is the process's parent.

`scripts/probe_native.py --observe-state` records samples at screenshot times.
The standalone observer also accepts an owned PID. The probe flag is incompatible
with its debugger mode because that changes the parent/child arrangement.
Samples are explicitly non-atomic. Null player pointers mean there is no current
player object; invalid or concurrently changing pointers are reported rather
than treated as trustworthy position data.

| Guest field | Recorded representation | Evidence |
|---|---|---|
| 0x5052ec, 0x5052f0 | Signed cursor x/y and hotspot x+16/y+16 | Original 0x42cdd5/0x42cdde and 0x42d019..0x42d040 |
| 0x5324ac | Raw menu/game gate integer | Existing original-state diagnostic address; interpretation remains contextual |
| 0x532494 | Pause flag, nonzero paused | Original pause write 0x45873d and resume clear 0x451878 |
| 0x53177c | Signed scan countdown, initialized to 5000, completed at -1 | Original scan initialization 0x4463d8 and completion path 0x44f3c9 |
| 0x51dc18, descriptor+8 | Scan-target pointer and byte flags; bit0 eligible in reticle, bit1 scanned | Original acquisition/update paths 0x44638e and 0x44f3c9 |
| 0x51dc14 | Bounded scan-candidate linked list; next/class/flags/object at +0/+4/+8/+12 | Original target acquisition traversal |
| 0x531fcc, 0x5321b8, 0x5321b4, 0x5321ac | Defined, completed, available and failed objective masks | Original command jump table 0x462b30; Done 0x463059, Fail 0x4630c8, Available 0x46309f; count at 0x45de10 |
| Player+0x1f3 | Signed raw health; HUD percent max(0, raw*100/5001) | Original HUD 0x452f20..0x452f58 and numeric draw 0x453066 |
| 0x531314 | Player pointer | Original 0x44f25a |
| Player+0x2c | Transform pointer | Original 0x44f261 |
| Transform+0x68/+0x6c/+0x70 | Three signed cached world-position integers | Original accessor 0x479b40 returns transform+0x68; its callers consume a three-dword vector |
| 0x5095b4/+2/+4 | Heading/pitch/bank as three unsigned 16-bit words, with signed pitch/bank degree views | Original word writes 0x44a13b/0x44a142/0x44a149 and cardinal heading values at 0x44a3e7..0x44a3fd |

Angles use 65536 counts per full turn. Heading wraps; signed pitch/bank views
interpret their words as two's complement. Cached position units are kept raw;
no conversion to meters or other physical units is asserted. The observer never
calls the original position-cache updater, so a sample can reflect the most
recent update rather than current interpolated rendering coordinates. It checks
that both player and transform pointers still match after reading the position.
Candidate traversal stops at 256 nodes, detects cycles and reports invalid
pointers. Candidate positions use the same cached transform fields. Objective
bits 0..15 are primary and 16..31 secondary; a mask alone does not identify a
specific objective without matching the original mission resources.

The source addresses and field meanings agree with the preservation project's
existing NATIVE-STRAFING-C054.md and MOUSE-RELATIVE-FIX.md. Exact original
instructions were independently decoded from the pinned snapshot for this
implementation. `tests/observe_native.py` validates 16-bit widths, signed angle
interpretation, three integer position components, cursor hotspot calculation,
and null/out-of-range pointers against a private sparse-file fixture. Its test
never opens real game memory.

The first private menu probe used an early observer that erroneously interpreted
orientation as three floats. Those orientation values are invalid and excluded
from the curated results. Cursor fields in that run were read at their correct
addresses and widths. Future probes use the corrected word representation.
