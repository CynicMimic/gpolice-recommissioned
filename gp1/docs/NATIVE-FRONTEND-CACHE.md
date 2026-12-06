# Native menu command reuse

The 2026-11-03 [CRT output stage](CRT-PRESENTATION.md) retains this source-command
cache. Camera movement and the whole-screen FPS label independently invalidate
final composition, so an identical source does not freeze a camera transition.
After the transition, unchanged composition can also be retained. The menu FPS
counter measures actual presentation calls: an idle retained menu may show
1–2 FPS while animated highlights or cursor motion produce more frames.

A mission or idle demonstration can finish drawing its HUD as the engine changes to a frontend frame. The cached packet already contains the final padded positions, colour and translated HD font coordinates. The replay draws these directly. Reapplying the HUD atlas conversion during replay used to abort the demo return with “Unknown HUD font cell.” A GPU regression compares gameplay with two successive frontend frames for glyphs from both installed font atlases. [Runtime verification (public measurements)](measurements/control-setup-20261108.json)

`frontend_cache.c` retains bounded native draw descriptions for frontend frames.
It compares the complete ordered material, texture identity, vertices, indices,
fog, viewport and clear state. The original highlight pulse is preserved: a
colour change is a changed command and redraws the frame.

An identical prefix is deferred. At the first difference, the renderer clears
and replays that prefix followed by the new commands. A shortened command list
also redraws, removing obsolete geometry. Texture creation, update and release
flush deferred commands before the mutation and disable caching for that frame;
the earlier draw therefore uses the earlier texture contents. The cache limit
is16MiB. Allocation or capacity exhaustion draws normally and does not discard
the requested frame.

The cache stores descriptions, not readback pixels or copied legacy graphics
packets. The native GPU framebuffer remains owned by the renderer. An exact repeated frontend frame also skips its swap and waits4ms, preserving
the prior C058 idle behavior. A one-second refresh and SDL expose/restore/focus
events force a fresh presentation; changed commands present immediately.
`frontend_reused_frames`, `frontend_skipped_presentations` and completed
presentations remain distinct. The FPS counter counts only actual swaps. Gameplay does not use this cache. Frontend
rendering stays single-sample even when gameplay requests MSAA or SMAA.

Pure tests cover complete reuse, pulse changes, changed list lengths, changed
viewport/clear keys, texture mutation and bounded fallback. Off-screen GPU pixel
tests verify colour and ordering, including a blue draw followed by a texture
update and a white draw in the same frame. Optimized requests0/2/4 and ASan/UBSan
requests0/4 pass in `local/stage3/frontend-cache-pixels-final/results.json`.
These are frontend tests, so they do not establish gameplay2× support on that
software driver. The separate hidden Intel material test does establish exact
2× rendering, recorded in `local/stage3/material-pixels-host-2.txt`.

The final idle-presentation integration is checked by the hidden Intel fixture
in `local/stage3/frontend-idle-host-2.txt`: identical pixels/draw counts, one
skipped swap, expose-driven refresh, periodic refresh, changed pulse/list and
texture mutation ordering. `local/stage3/smaa-idle-host.txt` checks
SMAA gameplay→frontend→frontend→gameplay: four submissions, three actual swaps,
unchanged frontend pixels and restored gameplay AA. The refresh event watch only
sets an atomic request; all GL work remains on the renderer's owning thread.
