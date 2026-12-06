# Original `494068` material-mode selection

**Current integration — 2026-11-02.** `native_session.c` calls this selector
using an explicit native capability policy, then mirrors the selected mode
globals and resets the frame material owner. Those inputs describe what the GL
backend supports; they are not a reconstruction of an unidentified historical
Direct3D device. The standalone investigation below predates that integration.
See [NATIVE-RENDERER.md](NATIVE-RENDERER.md) for the current session contract.

`engine_material_mode.c/.h` reconstructs the bounded selector at original
`4941AF..49424D`, including its fallback labels at `494834..49488C` in
`generated/recomp_0092.c`. This is the part of `494068` that writes
`5429B8/BC/C0/C4/C8/CC` and `5795B8`. The surrounding original
initialization calls into renderer/device setup, so the selector accepts
the **already observed** capability bytes `5797D9`, `5797CC`, `5797D0`,
`5797E4` and the original `4A7184` result stored at `57969C`. It does
not manufacture those values from a native GL context. The caller must
mark them verified; otherwise the selector fails without changing output.

The common values written at `4941C5..4941EE` are blend pairs `5,6` and
`5,6`, selected alpha-state ID `27`, state-21 value `2`, and stipple
setting `0`. Capability byte `5797D9` bit `0x10` sets `5795B8=2`.
When that bit, `5797CC` bit `2`, and `5797D0` bit `2` are all present,
and `57969C==0`, the source changes only the primary blend pair to
`2,2` and sets `5795B8=6` (`494207..494851`). If `5797D9` has bit
`0x20` but not bit `0x10`, it instead selects alpha-state ID `33` and
sets `5795B8=1`, retaining blend pairs `5,6` (`494226..49488C`).
`5797E4` bit `8` changes state-21 value from `2` to `4` (`49423A..494243`).
The source order matters: with both `0x10` and `0x20`, the alternate
state-33 branch is bypassed. The `5795B8=6` fast-pair value also differs
from the initializer's exact `==1` stipple-enable test.

`tests/native_material_mode_original.py` verifies the hash-pinned full
`494068` lifted body against `src/render/oem-seams.json`, then executes
its verbatim mode-selection source slice through the handoff at `49424D`.
The slice is used because the full body invokes original COM/device
functions before and after selection. Both optimized and ASan/UBSan runs
passed 16,384 input combinations, including 1,024 fast-pair and 4,096
alternate-alpha selections; the separate decoder unit also passed in
both modes. This proves the selector **given its five inputs**, not that
native setup currently supplies those OEM inputs. There was no game run.

The safe boundary before `engine_material_initial` is to obtain or
reconstruct those capability bytes and renderer-result semantics from
the actual source configuration/capability path, then call this pure
selector and preserve its output as validated logical globals. If any
input is unavailable in a direct-render session, leave the mode
unresolved. In particular, do not assume `5429C8=27`, primary blend
`5,6`, or `5795B8=0` for the real session on the basis of common values
alone. The module is included in the native library and test suite, but is
not integrated into the session or bridge.
