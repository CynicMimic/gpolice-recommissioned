# Original `4A09D0` material initializer

**Historical investigation status — clarified 2026-11-02.** This records the initial standalone decoder. The current native session consumes the initializer through its material owner; see [NATIVE-MATERIAL-TRACKER.md](NATIVE-MATERIAL-TRACKER.md) and [NATIVE-RENDERER.md](NATIVE-RENDERER.md). The body below retains the original evidence and scope.

`src/render/engine_material_initial.c/.h` projects the 18 ordered
`D3DOP_STATERENDER` pairs and four cache/token globals written by original
`4A09D0` in `generated/recomp_0101.c`. It is a pure decoder included in the
native library and unit suite; no session, bridge, generated source, or game
path was changed.

The original packet starts at `4A09DB` with states 8=3, 9=2, 7=0,
29=0 and 22=1 (`4A09EB..4A0A4B`). State 4 follows `579610` bit 0 and
sets cache bit `0x1`; state 26 follows `579628` bit 0 and sets cache bit
`0x20` (`4A0A55..4A0A91`). The packet then emits state 21 from `5429CC`,
state 33 enabled only when `5795B8==1` (cache bit `0x10`), state 41=0,
and the selected state ID `5429C8`=0 (`4A0A97..4A0B08`). The blend pair
is `5429B8/BC` only for mode `579600==4`; otherwise it is
`5429C0/C4`. The choice sets cache bit `0x800` or `0x400`, respectively.
The final commands are states 17/18 (value 2 when `57960C` bit 0 is set,
else 1), 28 (`579618==1`), 34 (`579624`), and 2 (`579638==1`).

The body resets `57963C` and `579640` at `4A0A30..4A0A45`, then stores
the resulting cache in `579644` and the zero texture-token cache in
`579648` at `4A0C01..4A0C0B`. These are **logical cache writes**.
There is no state-1 texture binding command: the physical binding remains
unknown. There is also no state-14 `ZWRITEENABLE` command, so the physical
depth-write state remains unknown. The decoder's event list is the intended
original packet, not proof that a device executed it. Every physical field
must retain its own validity state until established by source-backed
execution or measurement.

There is a subtle state-33 order case. If `5429C8==33` and `5795B8==1`,
the packet first emits `(33,1)` for the stipple setting and later emits
`(33,0)` as the selected alpha-state reset. The final intended state 33 is
therefore zero even though cache bit `0x10` remains set. A logical tracker
must apply all 18 events in order; the cache word alone is insufficient.

`tests/native_material_initial_original.py` hash-pins the entire lifted
`4A09D0` body (SHA-256
`104bfe26959083a1aae0c31c17f1acbde67d2f863c3cce41f56836988c2e73c9`)
and executes it in private memory. It compares all 18 packet pairs,
header, final packet pointer, and `57963C/579640/579644/579648` to the
decoder over 8,192 inputs. Both optimized and ASan/UBSan runs passed
147,456 ordered-event comparisons; a separate decoder unit passed in both
modes. The oracle neither initializes nor queries a real Direct3D device.

For later `494A18` handoff, this decoder supplies a source-backed cache
baseline **if** the same mode globals are known and the session owner has
reproduced this setup packet's logical effects. Its output cannot simply
be copied into a direct-render session: other original setup paths and
skipped hooks may intervene, and states 4/17/18/26 need an owner before
their material effects can be treated as known.
