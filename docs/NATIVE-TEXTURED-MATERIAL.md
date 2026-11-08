# OEM textured polygon material events

The four OEM callbacks `499138`, `499608`, `49B5E4`, and `49B5F4` write
ordered render-state commands before their triangle fans. The last pair calls
shared body `49BC80` with alpha `255` or `579608`. The source decoder in
`engine_textured_material.c` reproduces those command pairs and the associated
cache changes; it does not resolve them to OpenGL or submit geometry.

Input state is the original cached render-state word `57963C`, desired word
`579644`, last bound texture `579640`, new binding from original texture slot
`5694D0 + 24*slot + 8`, texture record byte `+5`, face byte `+6`, opacity
gate/value `579604/579608`, capability `5796A0`, chosen alpha state ID
`5429C8`, and the source/destination factor values at `5429B8..5429C4`.
Texture record `+0` remains the owning resource handle for native image
lookup; the slot binding is only the original device state-1 value.

All four conditionally emit state 1 (texture binding), then state 9 value 1
(flat shading) if cached bit `0x2` was set. The routines then differ:

| Original entry | Alpha/key and factor behavior |
| --- | --- |
| `499138` | Clears a cached alpha-enable bit `0x8`, then face byte `+6` bit 0 may enable the selected alpha state or state 41 colour key. Other cached material fields remain inherited. |
| `499608` | When general opacity is enabled, it enables selected alpha state if needed. With opacity disabled, it preserves the previous alpha-enable state. Texture record byte `+5` bits `0x10/0x20/0x40` drive the factor/stipple branches. |
| `49B5E4/49B5F4` | Shared `49BC80` compares effective opacity with 255 to disable or enable selected alpha state, then handles face byte `+6` bit 0 and the same factor/stipple branches. Vertex alpha remains the wrapper value even if the opacity gate is off. |

When texture byte `+5` has none of bits `0x70`, the original code compares
desired and cached bits `0xC10` and may emit source/destination blend states
19/20 and stippled-alpha state 33. When those texture bits are present, their
branches act on the current cache. Each event keeps its original ID and value,
including the device-selected alpha ID at `5429C8`; this can be 27 or 33.
Unchanged cache bits remain unchanged. A polygon count below three has no
material events or fan.

The decoder rejects any alpha state ID other than the two observed original
modes (27/33), a polygon count outside the original unsigned 16-bit range,
or a variable opacity above 255. The source tests only specific bits in the
texture/face flag bytes and treats the remaining bits as inherited data.
Blend-factor values are emitted exactly as read from the original source;
the shared material tracker validates whether it can represent them.

The original lifted-code differential oracle passed **32,768 cases and 89,391
ordered render-state events** in optimized and ASan/UBSan modes. It compared
the original command packet event count, every `(state ID, value)` pair in
order, final `57963C` and `579640`, prepared vertex alpha, and fan count. It
checks extracted bodies against current generated source and the pinned
source hashes where present. The bounded unit test also covers inherited
alpha, both factor paths, key and stipple state, count handling and invalid
input. Original packed x86 loads require the isolated oracle compilation to
exclude alignment instrumentation; the new native decoder and unit test retain
full address/undefined-behavior instrumentation. No game or GL draw occurred.

These events are a handoff to the shared material-state tracker. A future
adapter must apply them in order and carry inherited alpha, key, stipple,
blend-factor and depth states across primitive families. State 33's original
stipple pattern is not yet reconstructed for native pixels, and these four
callbacks do not issue state 14 `ZWRITEENABLE`; depth-write state remains
inherited. The decoder does not add a draw hook or promote the direct backend.
