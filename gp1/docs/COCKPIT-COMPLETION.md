# Marked cockpit completions — 2026-11-03

The normal native build now completes the six regions marked by the user at
FOV 100 and 16:10. Both ships use the same interior. The original lower cockpit
pieces now appear during flight as well as pause, retaining the lower access
panel seen in the user's preferred paused reference. The lower translucent
sheet that caused pink joins is omitted, and the two small console closures
are drawn last so the original lower lip cannot cut notches back into them.

The user rejected broad shoulder panels and side wings. The additions remain
limited to two side braces, two lower sill gaps and two small console gaps;
there are no new instruments, surface decorations or central backing. The
original archives, settings and saves are preserved. Restart the ordinary
G-Police: Recommissioned shortcut to load the updated executable.

The [Blender model (reference)](HISTORICAL-REFERENCES.md#ref-cfe35d6e6911),
[model preview (reference)](HISTORICAL-REFERENCES.md#ref-be0360c19081)
and [native FOV 100 capture (reference)](HISTORICAL-REFERENCES.md#ref-daea8bc4d5d1)
remain available. The native capture is the current appearance reference;
the Blender inspection retains the earlier preview setup described below. The original
[candidate evidence (reference)](HISTORICAL-REFERENCES.md#ref-ee5371307a4b),
[brace-join evidence (reference)](HISTORICAL-REFERENCES.md#ref-510f35047dec) and
[live rendering evidence (reference)](HISTORICAL-REFERENCES.md#ref-239c394d08d5) preserve the
successive checkpoints.

## Geometry and both ships

The original high-detail cockpit tables, resources 6607 and 6609, select the
same six interior resources: 6416, 6506, 6391, 6508, 6502 and 6507. The low-detail
tables 6608 and 6610 substitute 6501 for 6416 in both ships. Only the final
shadow resource differs. Thus Havoc and Venom share this interior; there is no
second distinct interior to redesign. The implementation recognizes both centre
variants, preserving the separate exterior hulls and shadows.

Inspection of the original side and bottom components supplies most of the
missing forward-view geometry. The final data has ten quadrilateral faces
(twenty triangles), grouped into the user's six marked regions:

| Marked area | Geometry used | Appearance |
| --- | --- | --- |
| Left and right side braces | Original face 0 of resources 6508 and 6502, with a small underlap beneath the centre frame | Original plain grey, RGB 60/60/60 |
| Left and right lower sills | Original top strip and inner wall from resource 6391 | Two plain grey tones, RGB 57/57/66 and 37/37/44 |
| Left and right console openings | Downward closures from centre edges 144–145–155 and 146–147–156 | Plain dark grey, RGB 37/37/44 |

The four console faces extend their existing boundary vertices down by 1,200
original model units. This is an internal coordinate convention, not a real-world
measurement. The sill and brace vertices come directly from the original meshes
with each shape's fixed-point scale applied. The brace joining edges have a 0.5% longitudinal underlap beneath the centre
frame to cover the raster seam described below. The original archives are not
rewritten, and the original centre mesh, controls and textures remain intact.
The first candidate's outward shoulder points and central backing are absent.

The editable data is [extension.json](../assets/cockpit/extension.json).
[build_cockpit_data.py](../scripts/build_cockpit_data.py) validates its finite
coordinates, face sizes and colours, then produces the small compiled array in
`src/cockpit_extension_data.inc`. After editing the data, regenerate that array;
`--check` verifies it without writing. The native draw uses this array, not the
Blender file. Blender is an inspection and editing artifact, with the original
pieces kept in a separate collection and the additions grouped by marked area.

The Blender package retains five original opaque meshes and twenty packed
images. The glass was omitted by the original inspection export. Original side
and bottom pieces are hidden in that earlier inspection render to avoid
preview overlap; their complete mesh data remains in the Blender file. This
preview setup reflects the earlier forward-only submission, not the corrected
runtime, which now draws the original bottom component and its access panel.
The inspection camera has opposite horizontal handedness to the native view,
matching the user's marked Blender reference. The game instruments are not
mirrored. Flat colours and first animation frames in Blender are approximate;
the native capture is the runtime appearance evidence.

## Native drawing and ownership

[cockpit_extension.c](../src/cockpit_extension.c) participates only when
the option is enabled, which is the default with no environment override.
`GP_COCKPIT_EXTENSION=0` disables the additions and restores original cockpit
selection, glass and ordering for a developer comparison. Explicit `1` enables
it; other explicit values disable it. There is no INI change or new key.
*(9 December 2026: the hook runs for every drawn model, so it now checks the
archive locator first and reads the variable only for the two cockpit
interiors. The result is the same; see
[traffic density frame rates](TRAFFIC-PERFORMANCE-20261209.md#4-cockpit-extension-tests-the-model-first).)*
It also requires active gameplay and a matching original centre resource. The
archive locators `0x2e0d9345` and `0x2e134505`, scale 539 and the original
157-vertex/245-edge/89-face header identify the two supported variants. An
unrecognized model, invalid address or unavailable view simply skips the pass.

[integrate_cockpit_extension.py](../scripts/integrate_cockpit_extension.py)
inserts the supplement before the existing shadow draw scope and original
shape submission at 0048FBBE, 0048FBDC and 004901C0: nineteen lifted aliases in
`generated/recomp_0090.c`. It preserves the adjacent shadow scope as one intact
block. The normal lift sequence invokes it after shadow integration. The
integrator pins the OEM executable hash, validates complete site counts and
supports an idempotent read-only check. Unknown or partial sites fail before
the generated file is written.

At each matched draw, the supplement reads the actual model transform, scale,
camera position, normalized projection matrix, focal dimensions and screen
origin. It transforms the authored vertices into camera space, clips them to
the current near and far depth planes and submits opaque triangles through the
native material renderer. The GPU performs viewport clipping. Like the existing
cockpit layer, these faces do not read or write scene depth. Drawing them before
the original centre allows the original controls and panels to cover joins.
The four console faces are submitted after the original bottom component
instead, so its stepped lip cannot reopen the small openings. There are no
new heap allocations, texture uploads or world objects, and the supplement's
geometry routine does not write guest memory. Material submission failure
reports the renderer error and stops the native run.

### Consistent original pieces and pink seams

The original `sub_00450400` has two submission paths. When `0x53113c` is nonzero,
it chooses pieces using the old direction flags; a straight-ahead flight view
submits only the centre. Pause takes the complete path and also submits the
original sides, top, bottom and lower glass. This explains both the disappearing
parts in the user's recording and the subtle lower-panel changes in the first
candidate. The recording's launch record additionally showed that it used the
previous normal executable, which did not contain the candidate additions.

At the exact `0045050D` selection seam, the integrator chooses the complete
path whenever cockpit completion is enabled. Viewport clipping handles the
original opaque pieces. It does not change the global flag or simulation pause
state. At `00450747`, it skips the call for slot `0x51449c`, original glass
resource 6507. A private comparison isolated this lower translucent sheet as
the pink colour visible through joins; the opaque interior stays intact.
At `0045079B`, after slot `0x5142cc` draws bottom resource 6391, the native
finish hook draws the four console closures using the same original transform.
This keeps the preferred access-panel detail and covers the two small notches.
The original call and flag handling remain available when the feature is off.

The two generated files are prepared together and only written after all
nineteen shape hooks and the three cockpit selection/order seams validate.
The original shadow scopes stay adjacent to their original draw calls. No
world mesh, exterior ship, shadow setting, HUD or control mapping is changed.

## Verification and limits

The normal and low-detail centre resources have identical original scaled
vertex data. The final live/pause implementation passes all 109 CTests, including
the two focused cockpit checks. Earlier candidate and brace-join checks remain
in their dated evidence records. The
focused fixture checks both centre variants, disabled/frontend/
exterior gates, original-memory preservation, FOV 100 edge coverage and 811
near-plane positions. It also samples triangle coverage against six viewport
regions derived from the user's marks. An accidental broad shoulder fails that
scope check. Address and undefined-behaviour sanitizers pass; leak detection was
disabled because the sandbox does not support the leak-sanitizer exit tracer.
These checks establish geometry bounds and submission contracts, not user
appearance acceptance.

A Blender reopen check verifies all five retained original meshes against their
exported vertices, face counts and source hashes, checks ten addition faces and
confirms all twenty images are packed. Blender saved and rendered successfully;
its installed shutdown audio path then hung under the sandbox. The completed
renderer was terminated, and the reopen validation explicitly exits after its
checks and writes. A thumbnail-cache permission warning did not affect either
the saved model or the render.

Private, silent native gameplay uses copied settings and saves, hardware-free
audio and an owned offscreen display. Candidate comparisons use separate
executables; final verification also runs the actual normal executable privately. The FOV 100, 3200×2000 capture records
camera focal 1343. It shows the side braces reaching the edges and the four
small lower completions without the rejected shoulders. The native test covers
Havoc; Venom participation is established from the shared resource tables and
the two centre-variant tests, not a separate Venom gameplay run. Arbitrary view
angles, maximum FOV, other drivers, Windows and full campaign coverage remain
unverified. No performance improvement is claimed.

The first full regression run after adding the source hook found an adjacency
conflict with the shadow integration guard. Moving the cockpit call before the
intact shadow scope fixed that conflict without weakening the existing test.
The evidence record retains the failed run and final verification results.

## Deployment, recovery and rejected history

The normal shortcut runs `build/gpolice-native`, now rebuilt with this correction.
The launcher and `GPoliceNative.ini` are unchanged. The earlier live/pause candidate (before the later brace underlap)
remains at `local/cockpit-extension-20261103/build/gpolice-native`. The pre-update
normal executable is preserved at
`local/cockpit-extension-20261103/live-fix/normal-before-install`, with its hash
in the live evidence record; the earlier baseline directory is also retained.
For a temporary developer comparison, `GP_COCKPIT_EXTENSION=0` restores original
submission and disables fills. For a full executable rollback, restore the
recorded backup to `build/gpolice-native` while the game is closed. Do not restore
old settings or saves as part of that rollback.

Earlier statements that the candidate was opt-in and the normal binary was
unchanged describe the pre-deployment checkpoint. They are superseded by this
live rendering correction.
The rejected broad-panel version is retained under the task's `rejected-v1/`
directory. Older `candidate-*`, `final-01`, `review` and their Blender images are
historical experiments, not the final marked-region result. An intermediate
marked version closed the front console edges but left a small side sliver;
the final version closes both boundary segments. Use the review artifacts at
the top of this guide and the exact final evidence identity when continuing.

## Two small brace joins — follow-up on 2026-11-03

The user marked hairline openings where each new brace met the original centre
frame. The separately scaled original side and centre pieces differed by a few
model units at those endpoints. Only the four joining vertices were moved:
the right brace now shares centre vertices 23 and 22 exactly; the left shares
124 and 125. A Blender reopen comparison confirms those are the only changed
vertices, all faces and remaining geometry are unchanged, and all twenty images
remain packed. The render replaces background pixels at the joins with frame
grey. Meaningful image changes stay in the brace strips and adjoining edges;
one-level render rounding accounts for other small pixel differences.

Both focused geometry/data CTests pass. Updated artifacts use the same review
links above; previous versions remain in the private `brace-joins/before-*`
checkpoint. Runtime verification and hashes are in the
[brace-join evidence (reference)](HISTORICAL-REFERENCES.md#ref-510f35047dec).

## Live and paused appearance — follow-up on 2026-11-03

The user reported pause-only geometry and pink fillings, then selected the more
complete paused appearance while asking to close the small centre-bottom gaps.
Private tracing reproduced the difference: before the selection correction,
only the centre appeared in the flight submission trace; pause added the other
opaque pieces. After correction, all 103 traced opaque packets (including the
ten supplement faces) matched exactly between a paused frame and the first
resumed frame. That diagnostic preceded the final split ordering and glass gate.

The final production candidate was tested at 3200×2000, FOV 100, over the city,
through flight, pause, resume and a second pitch. The pink seams are absent and
the lower lip notches are covered. Six sampled opaque regions in paused/resumed
captures show unchanged panel/sill interiors; twelve antialiased edge pixels in
the lower-console sample changed by at most five channel levels during resumed
simulation. This is distinct from the former missing pieces and changing shape.
The actual normal executable was then checked with the simulation stopped at
one pose: all six sampled panel/sill/closure regions were pixel-identical in
unpaused, paused and resumed captures. The original simulation timestamp stayed
15582 in all three observations while the pause flag changed 0 → 1 → 0. The
same run includes ordinary flight before and after this fixed-pose comparison,
a second pitch, and clean owned-process/audio cleanup. The normal executable
identity and complete measurements are recorded in the
[live evidence (reference)](HISTORICAL-REFERENCES.md#ref-239c394d08d5). No separate Venom mission,
arbitrary free-look angle, Windows build or full-campaign acceptance is claimed.

## Banked canopy hairline — follow-up on 2026-11-03

The user's banked city screenshot exposed a thin background line at the right
brace junction. A private flight using the previously installed executable
reproduced a one-pixel dark seam while banking. Matching the two components'
authored endpoints alone was insufficient at rasterization: the original and
supplement use separate projection paths. This follow-up supersedes the exact
endpoint placement described in the earlier brace-join section.

Only the two near vertices of each supplemental brace move. Each moves away
from its corresponding far endpoint by 0.005 times that edge vector, about 19
original model units. This creates a small longitudinal overlap underneath the
original centre frame, which still draws afterward and retains the visible
junction outline. Both mirrored joins receive the same repair. The far ends,
colours, ten-face count, all lower fills, instruments and original meshes stay
unchanged. The editable JSON, generated native array and Blender mesh agree.
No renderer hook, settings, controls or transparency behaviour changes.

The normal executable was rebuilt and privately tested at 3200×2000, FOV 100,
through pitch, bank, time-stop, pause and resume. In the reproduced seam column,
ten sampled pixels changed from RGB 28/28/28 to solid frame RGB 59/59/59.
Both sampled join regions are pixel-identical across fixed-pose unpaused,
paused and resumed frames. These are separate runs over the city, not a replay
of the exact user screenshot. Both focused cockpit CTests pass, and Blender
reopening confirms that only four addition vertices moved, all original mesh
geometry is unchanged and twenty images remain packed. The previous full
109-test result belongs to the earlier build; it was not rerun for this data-only
repair. Private game/audio cleanup completed and all eight tracked user files
were preserved. See the [gap repair evidence (reference)](HISTORICAL-REFERENCES.md#ref-3e5809fa4476).

The updated normal binary is used on the next ordinary shortcut launch.
For rollback, `local/cockpit-extension-20261103/brace-gap/normal-before` preserves
the preceding live/pause-corrected executable; restore only that executable while
the game is closed. The older live-fix backup belongs to the earlier checkpoint.
Venom remains supported by shared resources, without a separate live mission.
