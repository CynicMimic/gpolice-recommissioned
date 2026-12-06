# Combat effects and city performance — 2026-11-02

The user's `25c4b0f4` combat run stopped at the native `49E9F0` sprite boundary,
called from `46C1C0`, because a colour argument exceeded 255. The original game
accepts full 32-bit colour arguments: `(alpha<<24)|(red<<16)|(green<<8)|blue`.
Higher bits can enter neighbouring packed channels. Independent byte casts or
clamping would change that result. The native bridge now uses the original
packing and retains the original full alpha word for the separate blend test.
The analogous tinted sprite (`49E480`) and direct quad (`49C2D4`) paths are
corrected too. Invalid pointers and bounded geometry checks remain in place.
The supplied crash directory and original screenshots are preserved.

Hash-pinned original-code comparisons cover 2,048 sprite, 16,384 tinted-sprite,
and 4,096 direct-quad cases, including overflowing colours and alpha `0x100`.
A further 24,576 original UI-material cases / 37,202 ordered events verify
full-word alpha comparisons separately from the low byte packed into vertices.
The direct native bridge and OpenGL pixel tests also exercise overflowing values.
These prove the corrected boundary semantics; they are not a replay of the
exact enemy encounter from the crash report.

## Blue squares

The private trace reproduced blue rectangles on thrust and weapon impacts.
For example, source handle `0x515284` / native texture `65643` had TEX flags
`0x0005`, palette index zero `(4,4,252,0)`, and additive ONE/ONE blending with
colour-key state off. ONE/ONE ignores alpha, so the old native draw added that
blue marker to the framebuffer despite its zero alpha.

The original TEX key bit now travels with the owned image to material
resolution. For a keyed ONE/ONE draw, the native material enables the existing
texture-alpha discard before fog and depth writes. This is a native transparency
translation based on source metadata. The original logical state tracker,
palette RGB, source assets, and upload pixels remain unchanged. There is no
search for blue colours, image replacement, black-background patch, wrapper,
or new shader effect. Unkeyed blue remains visible.

The regression uses the full source texture decode/upload/material/draw path,
vertex alpha 127, nonblack fog, and depth writes. It verifies that a keyed
corner contributes neither colour nor fog and cannot occlude a later surface;
opaque red and unkeyed blue still draw. Existing alpha/cutout tests remain.
Nearest filtering is the user's profile; this work is not a separate acceptance
of every bilinear or mipmapped edge appearance.

## Ordered uploads

Adjacent compatible batching still preserves draw order. A second bounded
queue now collects the geometry for consecutive draws across different textures
and materials, uploads that geometry together, then issues each draw in its
original order with its own state. It holds at most 32,768 vertices, 98,304
indices, and 2,048 commands. Capacity, oversized packets, texture mutation,
readback, suppression transitions, end-of-frame, and teardown flush the queue.
Submission errors remain latched until close/reopen. No draw sorting, world
simplification, distance/FOV reduction, or scene skipping is used.

Per-draw view/material words and the indexed decoder's contiguous scene globals
are read in checked groups. These remain live per-call reads, not frame caches;
queued objects can change origin, dimensions, depth bias, tint and fog.
The GPU decoder retains scalar fallback for partially readable scene blocks.

`GP_RENDER_STREAM=0` is a developer comparison switch. Ordinary launches use
streaming. The existing `GP_RENDER_BATCH=0` switch independently controls
adjacent batching. A four-way pixel test compares both switches on/off exactly
across transparency, material/texture/fog changes, lines, all three queue limits,
oversized draws, texture lifetime, readbacks, suppression, frame boundaries and
error/reopen. The test also passes ASan/UBSan; LeakSanitizer is unavailable under
the test container's ptrace restriction.

## Controlled measurements

All rows use the same private 3200×2000 Mission 1 starting city, menu-only
startup, copied seed saves, full detail, atmosphere draw distance, nearest
filtering, AA/AF off, and Intel Iris Xe OpenGL. There was no concurrent build or
heavy test during these measurements. Traffic and vertical hover vary naturally;
they are not deterministic frame replays. The raw ten-second intervals and
camera observations are retained in `evidence/native-combat-effects-20261102.json`.

| Build/mode | Last three stationary FPS intervals | GL submission ms/frame |
|---|---|---|
| Starting build `25c4b0f4` | 66.6, 68.8, 69.3 | 4.18, 4.06, 4.02 |
| Grouped-read candidate, stream off | 66.4, 72.5, 73.4 | 4.66, 4.19, 4.14 |
| Same candidate, stream on | 85.7, 91.3, 93.7 | 1.06, 1.00, 0.99 |
| Final release `a493ae56` | 93.7, 90.3, 92.6 | 0.98, 1.03, 0.97 |

The candidate's last two intervals improve about 26–28% with streaming alone.
Relative to the starting build in this session, the combined improvement is
about one third. The older 77–84 FPS observation came from a separate session;
it is not substituted for this paired baseline. This is not a controlled
comparison with the former Windows wrapper, a promise of 120 FPS everywhere,
or a hardware GPU execution-time measurement. The remaining roughly 9 ms outside
GL submission includes original engine work and native packet processing.

## Final verification

The deployed binary is SHA-256
`a493ae56b59e0dda12b538cbcb1cc0a1c8c19c083d6261fe82e55b59aed195eb`.
All 89 host CTests pass; the 13 framework patches match the pinned sources.
Config validation and the normal launcher check also pass. The normal build
and frozen `release/` binary are byte-identical.

The exact release completed a 166.9-second private hardware-GL run: all 40
requested inputs succeeded, camera turns reached 315/45 degrees, repeated cannon
fire and impacts rendered without the keyed blue squares, pause/resume states
were observed, and the original menu exit returned ExitProcess(0). All 12
captures completed. No crash was recorded and no owned game/audio/display
process remained. A prior complete candidate run also exited normally.
The user's campaign save, original game config, and native INI hashes stayed
unchanged. Temporary diagnostics are absent from the final binary.

A brief cyan strip in an impact capture was identified by the user as the
landing pad's animated texture. It remains unchanged; it is not evidence of
an effect transparency bug. The corrected image path is verified by pixel
regressions and reviewed gameplay captures, not by claiming that every campaign
effect or the exact reported enemy encounter has been replayed.

## Reproduction and rollback

Private artifacts, frozen binaries/configs and input sequences are under
`local/combat-fix-20261102/`. `baseline/` contains the prior binary and identical
INI. Restore its binary to `build/gpolice-native` to roll back this change;
that also restores the reported sprite crash and blue-key issue. Preserve the
normal saves and settings. The ordinary application shortcut continues to use
`build/gpolice-native` through `scripts/play_native.py`.

Campaign progression remains the user's testing. The earlier graphics-menu
availability integration gap is separate and remains recorded in DEVELOPMENT.
Windows implementation and tests remain deferred.
