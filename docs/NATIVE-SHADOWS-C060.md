# Native C060 player shadow port

**Historical first native player-shadow port.** The implementation and test
records below describe the C060-derived player path and its earlier soft/collision
receiver stages. Use [SHADOWS.md](SHADOWS.md) for the current hard all-vehicle
system, F4 toggle, offscreen casting, owner-aware receiving, first-hit clipping,
depth bias and CPU/GPU responsibilities. Old default-off, player-only, softness
and F10 references below must not be used as current instructions. Historical
hashes and test outcomes are preserved for provenance.

## Provenance and direct modules

`src/render/shadows/{project,mask,receiver-mesh}.{c,h}` and `models.h` were originally
byte-identical copies of the read-only C060 source under
`../outputs/aircraft-shadows-c060/src/shadows/`. The native mask now has a separate half-soft kernel entry; its original entry
retains the original output. The historical source SHA-256 values are:

| Source | SHA-256 |
|---|---|
| `project.c` | `1b4a00e091956db4de0ab682715b833472a94189ed6d98a1fd4144a2391dfb1d` |
| `mask.c` | `e7fdc96ab005fef3c3756afd82645d68f654776943a67abae74c66ae56e2e81e` |
| `receiver-mesh.c` | `f6613eb4b122c72cbb646f791440f518be3d8b905c70cea78ac87ca080ad4fb5` |
| `models.h` | `e0c8ae82330d44e249d4636f74fae8faf491f39ba4ece29fbb618f777858e973` |

`native_shadow_mesh` owns the mask, scratch, 4096 receiver triangles and face
opacity bytes. It uses C060's 2-level subdivision, 4-unit height tolerance,
Q14 minimum normal Y of 8192 and 16000-probe limit. Its collision ray begins
32 units above the highest rotated source vertex and drops at most 200000.
Successful hits gain C060's 2-unit surface bias. The native adapter remaps Gaussian
coverage through smoothstep up to a dense core at half coverage, scales vertex
alpha by opacity (current default 250), and interpolates it across triangles and
near/far clipping intersections. Face-average alpha remains diagnostic only.
Both models are embedded source data: Havoc 259 vertices/286 triangles, Venom
188/318. Empty receiver results are transparent. Allocation failure, query
failure and probe/capacity exhaustion omit the enhanced geometry.

`native_shadow_collision` is a guest-addressable adapter to the original
`47FEF4` collision query. It validates the source ray bounds, hit drop and Q14
normal before exposing a receiver. It does not install a DLL hook or duplicate
the old fixed-address 512 KiB/4 MiB arena patches. Its source call contract is
from C060 `collision-native.c`; bounded live Mission 1 probes exercised the
original query through this adapter without a guard abort or crash.

`native_shadow_project` transforms the owned world triangles using the
source-backed camera Q14 matrix/position convention in `world_options.c` and
continuous subpixel projection (updated in the depth report). `gp_world_object_frame` stores
transformed depth divided by 16 before original primitive decoding; the shadow
projection uses that same depth domain for clipping, reciprocal W and native
depth. Its absolute receiver world coordinates already include translation,
so it does not add the current queued object's depth bias. Native near/far planes clip the
bounded geometry; the draw uses black alpha blend, depth test on, depth writes
off, and leaves original material cache state alone. This projection and the
separate draw are native replacements for the old SHP payload, face-alpha DLL
hook, and resource-slot swap, none of which are carried over.

## Optional native integration

The enhanced option is wired only into the selected native renderer and
defaults off. Original `440CDF` calls `449E54` to update player shadow pose;
`449EB0` inside that routine calls original collision `47FEF4`. Original
queue/direct sites `47A51C` and `47A526` call `48F6F8` and `48FF4C`;
`469549` and `469581` are destruction/lifetime hooks, not draw sites. The
native adapter refreshes and stores the source pose after the original update.
It checks the exact player shadow (`531304`), model identity at record `+10`,
and Havoc/Venom resource slot at record `+2` before doing C060's extra receiver
queries and geometry build, at most once per original update tick. It calls the complete original
queue/direct routine. Suppression wraps the actual resolved shape draw at
`487988`, including deferred queue drains after enqueue returns. It rechecks
player, shadow, source payload, transform and model identity against the staged
replacement. The draw sink validates packets and omits only their GL submission.
A bounded one-frame copy of
projected geometry and camera is staged. Original `458A44` joins the optional
`4718AC` world/grid pass before `450400` cockpit and `44C7D8` HUD paths; the
enhanced mesh submits there. If the enhanced mesh/camera is unavailable, the
original queue draw remains active. Original material and resource transitions
are not bypassed. Frame begin, phase/mission changes, missing world completion
and frame end discard an unsubmitted snapshot. The world-complete guard
rechecks the exact player, shadow, model and staged resource slot before draw.
The adapter takes
camera position from `541D60 + 0x16`, Q14 matrix from `53DEA4`, focal terms
from `53E05C/53E05E`, and a current native engine view; those source fields
are used in `gp_world_grid_frame` and `gp_world_object_frame`. C060 visual lean
uses the existing strafe visual roll. The old C060 implementation relied on
an original `47A51C` queue callback and patched queue/resource slots;
those techniques are not an acceptable native integration.

`scripts/integrate_native_shadows.py` checks the original OEM SHA, three
exact lifted update/queue statements, all 36 lifted copies of the `458A44`
join, and all 19 lifted resolved-shape calls in the queue/direct paths before
atomically changing generated source.
The source integration is idempotent, and `lift.sh` runs it after the native
renderer integration. Its single scoped draw sink covers native triangles and
lines and counts suppressed packets. An exact player-shadow record with
successfully built bounded projected geometry stages the enhancement after the complete
original queue/direct call, then submits it at `458A44`. The original placeholder can emit no
native draw packet, so its packet count is diagnostic and cannot decide
whether the larger C060 receiver mesh is visible.

The delayed collision calls still use original `47FEF4` and its shared
`51E30C` scratch/cache state. They now run just before an exact player-shadow
record's original queue/direct call rather than at the update tick; multiple
matching queue calls after one update reuse the receiver mesh. The original
queue/direct call, including its lifetime and material effects, runs in full.
`hle_call_guest` saves/restores guest general registers, flags, x87, MMX and
SSE state; that preservation does not imply the collision routine has no
global-memory effects. The timing of its original scratch/cache writes is a
remaining source-level behavioral difference for this optional enhancement.
The `458A44` seam follows the original world/grid branch, so any world
transparency drawn inside that branch precedes the enhanced shadow. The
original source does not expose a proven opaque-only receiver boundary here;
the native shadow retains depth testing and does not force depth or opacity.

## Historical initial-port verification

The initial synchronous suppression below missed deferred original draws.
Current direct/deferred regression and live evidence supersede it; see the
appearance report linked above.


`native-shadow-mesh` covers both craft, roof/ground discontinuity, bounds,
opacity, empty receiver, invalid input and repeated builds. `native-shadow-project`
checks bounded projected vertices, depth and alpha material submission, and
invalid camera rejection. `native-shadow-collision` checks the original call
ABI and fail-closed ray/normal guards. `native-shadow-live` checks source
record selection, staged world-complete draw order, phase/mission/frame reset,
original fallback, nesting and guest register preservation, zero-packet
replacement staging, empty-replacement suppression and failed-build fallback. `native-shadow-source-integration`
verifies guarded update/queue/world application, idempotence and atomic
rejection of a changed site.
All five CTest targets passed in the optimized local build. Standalone `-O2`
and fail-fast ASan/UBSan runs passed for collision, projection and live scope
(LeakSanitizer disabled for the sandboxed run because its tracer startup fails).
The complete native executable links. Private 640x480 Mission 1 probes with
copied saves and dummy audio reached active flight, steering, detached camera,
HUD toggle and normal exit. The initial forward-cockpit comparison prepared
642 receiver meshes (865–903 triangles), but saw no player-shadow record in
the 47A51C/47A526 calls; it therefore submitted no enhanced pixels. A later
detached-camera probe found one exact record and a successful projection call
(its index count was not yet recorded), while the
unmodified original queue emitted no native packet. This prompted the
source-identity/nonempty-projection correction above. An optimized,
same-binary, same-action enabled/disabled pair then returned 0. The enabled
run submitted 119 exact-record meshes, with 2,472 projected indices each, but
built 1,367 meshes at about 12.5 ms each; last-ten-second presentation was
about 8.9 versus 27.1 frames/second in the same private Xvfb setup. This
measured waste motivated the source-record-gated build above. The later
same-binary optimized pair (SHA-256
`6ae4d364de1d4950df93a8f8f267fe1667c9b28baa4b57c4c915b0b2f88d27d6`)
also exited normally with the same copied save and wall-clock actions. The
enabled run made 347 exact-record submissions with 2,472 indices each and
347 builds taking 4.459 seconds cumulatively; its last ten-second sample
presented 218 frames versus 316 with shadows disabled. Game simulation and
camera motion diverged between runs, so those frame counts measure this private
probe rather than a controlled benchmark. Captured ground pixels did not yet
show an unambiguous shadow difference. Subsequent source review found and
corrected a 16-fold shadow depth-domain mismatch, with optimized and
ASan/UBSan projection regression tests passing; an updated live pixel probe
was then needed. A later optimized Mission 1 replay on binary
`217cce78af8401be66a7f2dced7eaad03f5495f4cc2362a25931adb59bc74c36`
exited normally and submitted 258 source-record-matched shadows. A deliberate
downward free-camera angle brought the projected receiver within the 640×480
viewport (first bounds approximately x295–344, y141–263). Enabled and disabled
same-action screenshots still did not show an unambiguous darkened ground
area; game motion diverges, and simple regions near the receiver showed the
same small brightness drift as control regions. That left a live pixel
acceptance gap at that checkpoint. A private OpenGL fixture with an occluding depth
plane darkened 108 ground pixels at no MSAA and 105 at 4× MSAA with the
corrected shadow depth, versus zero with the former 16-fold depth in both
cases. The fixture also checks that opt-in read-only depth sampling sees the
occluding plane and restores framebuffer bindings before the shadow draw.
This isolates the depth/alpha behavior. The local Debug build measured about
42–50 ms per mesh.

After moving submission to `458A44`, a private optimized Mission 1 replay
with the same copied save, downward free-camera action and normal window close
exited 0. Opt-in read-only GPU observations on binary
`e59f1b97ec1aa274004d83bcefc8496aaffcf8dc9d2ba5926fc66a1c288e019a`
measured a logical rectangle x294–346, y142–258, covering 24,128 output
pixels at 1280×960. Immediately before versus after the C060 draw, 5,902
pixels changed, all darkened, with none brightened. A sample changed from RGB
8,98,166 to 8,96,163 and remained 8,96,163 at frame end after cockpit/HUD.
The sample's scene depth was 1.000000; no depth test or bias workaround was
applied. The screenshot difference is subtle because the projected receiver
largely overlaps the player's craft, so the bounded GPU crop is stronger
evidence of actual native pixel effect than unregistered cross-run screenshots.
These observations preceded a separate correction to source-equivalent
per-frame material initialization. A subsequent optimized 640×480 private
replay after that correction (binary SHA-256
`595b7a893f433d73d8d7e90a2ad9f46f863c9aeaa43d8d0df7eb3cd974db638c`)
again exited normally. Its 22,200-pixel bounded receiver crop changed 5,584
pixels, all darkened, and a sampled changed colour remained at frame end.

The selected 3200×2000 Intel Mesa/OpenGL Wayland replay with two gameplay
MSAA samples used that same binary, copied saves, a private headless
compositor and isolated silent audio. It reached active Mission 1 flight,
detached/downward camera and normal cleanup. The last shadow report recorded
269 exact-record staged/submitted meshes and a 3,634 ms cumulative lazy
collision build time. The bounded high-resolution receiver crop at
`local/stage3/shadow-wayland-3200-msaa2-01` changed 4,595 of 18,816 pixels,
all darkened with none brightened; its 3200×2000 captured frame and full run
log are retained there. A visible screenshot alone is subtle at this camera
angle; the same-frame GPU crop establishes a real rendered footprint.

After removal of a temporary UI diagnostic, optimized binary SHA-256
`427c355278c49e2fa8642fc363f779d83dd35d9c42ee2d51b35fe62b5e2f964b`
passed eight focused shadow/bridge CTests. A matched, sequential private X11
pair used that exact binary, copied save, same input schedule and 33-second
normal window close. With the shadow enabled, its 22,600-pixel crop darkened
5,597 pixels and a changed sample persisted at frame end; 146 exact meshes
were staged/submitted, with 2,125 ms cumulative lazy collision build time.
At the approximately 30-second renderer reports, enabled and disabled runs
had presented 2,263 and 2,164 frames respectively; over the preceding ten
seconds they presented 482 and 502 frames. Simulation and camera work vary
between the runs, so these counts are a bounded diagnostic rather than a
controlled FPS comparison. The optional shadow remains off by default.
These probes are not whole-campaign validation. Windows and campaign
progression remain untested/reserved for the user.

## Current selection — 2026-11-02

The user explicitly enabled enhanced real-time shadows for the next build.
Both `build/GPoliceNative.ini` and `config/GPoliceNative.ini` now contain
`[Shadows] Enabled=true`, with opacity raised from 210 to 250 by the later
appearance correction. The parser fallback without an
INI remains disabled. The former default-off statements above describe earlier
acceptance passes. This is native C/OpenGL functionality; no former DLL or
wrapper is activated. Current-profile runtime evidence is indexed in
`evidence/native-shadow-appearance-20261102.json`. Broader Venom/campaign visual
acceptance remains open.
