# Billboard image selection and rendering — 2026-11-03

The supplied screenshot shows two original 64×64, 16-colour billboard textures:
`TEX isign19` (resource 5505, the yellow character graphic at right) and
`TEX hsign67` (5522, the yellow/blue repeated cake lettering at left).
These identifications were checked by decoding the original indexed bitmap and
palette resources and visually comparing a contact sheet with the screenshot.
The contact sheet is in `local/billboards-20261103/signs.png`.

## Authored selection and reuse

The artwork is shared across missions, while the mission's resource table and
world geometry choose which billboard models and animation families occur.
It is not a distinct image file created for each level. Polygon records contain
explicit references to texture or animated-texture resources. The inspected
references establish authored selection; they do not support a random advert
picker. The original artwork and runtime were not modified for this study.

An animated texture (`ATX`) contains an ordered list of texture (`TEX`) references.
`ATX sign10` (8077) has ten entries: 8080–8085 followed by 5505 four times.
The repeated final frame encodes a hold in the frame list. `ATX hsign60` (9666) has
21 entries: 9669, 9670, 9671, 9672, 9672, 9673, 9674, 9675, 9675, 5522,
9675, 5522, 9675, 5522, 9675, 9674, 9673, 9672, 9671, 9670, 9669.
This sequence moves and multiplies the cake text, flashes its colours and reverses.
`ATX isign10` (12336), used by a blimp model, duplicates 8077's payload.

The resource census found 27 archived copies of 8077 with identical payload
hashes and 23 copies of 9666 with identical payload hashes. Repeated archive
storage does not mean different artwork. Other families include the abstract
white emblem, face, concentric rings, small moving dots, geometric yellow/white
shapes and lightning/text sequence.

| Internal level resource table | Relevant animation families | Dome geometry references |
| --- | --- | --- |
| M1 and M2 | Both pictured families and six other sign animations | Both eight-strip billboard sets |
| M8 | Cake, rings and dots families | Cake-family eight-strip set; no 7870–7877 set |
| M14 | 8077 and 8078 | Neither of these eight-strip sets in the inspected Dome references |

These are internal archive labels, not independently verified displayed mission
titles. Resource presence alone does not prove visibility at a particular camera
position. M14 illustrates why animation availability must not be equated with
placement of the same billboard model. The full census, including tables without
sign animations, is in [the evidence (reference)](HISTORICAL-REFERENCES.md#ref-edbd5f97128a).

## Geometry and GPU rendering

The narrow vertical divisions are supported by actual segmented model data.
`SHP GpAdboard1` through `GpAdboard8` (7870–7877) form eight strip models;
the cake family uses `GpAdbrd11` through `GpAdbrd18` (9624–9631).
Each inspected strip has 15 vertices and 14 faces, with twelve image-bearing
faces referencing three fixed animation families. Four faces use each family.
The first strip's texture U range is 0–28 in the original coordinates; the
next uses 28–60. Thus each strip samples a slice of the artwork rather than
repeating the entire picture. The mission-specific `GRD Dome` resource (7058)
contains explicit relocated references to these model sets. Static counterparts
such as `GpAdboard1a` use ordinary TEX references instead of ATX references.
The exact moving-strip pose at the screenshot instant was not sampled.

After animation resolves a TEX, the native texture owner reads its dimensions,
palette handle and bitmap handle. `src/render/engine_texture.c` implements
`gp_engine_texture_describe`, `gp_engine_texture_decode`, staging, registration
and cache invalidation. It expands indexed palette pixels to RGBA and uploads
through `gp_render_texture_rgba`. The image is mapped onto world polygons using
the model's UV coordinates and normal scene depth/material processing.
The native projected 3D path uses perspective-correct texture interpolation;
see [the screen-edge rendering report](EDGE-RENDERING-20261102.md).
These are textured world models, not HUD images or camera-facing sprite cards.

The bridge into native texture staging is `src/render/engine_bridge.c:67`;
`src/render/engine_material_resolve.c` translates original material state.
Historical boundary of this first pass: the original ATX frame-update routine was not conclusively located in this
pass. Header values 300 (8077) and 600 (9666) remain uninterpreted timing
fields: their units, exact playback rate and strip synchronization are unverified.
The ordered archive lists establish the intended frames, not measured playback.

## Evidence and limits

The investigation used the native port's owned OEM archives and existing parser
in `work/ship-export-v1/resources.py` in the parent project. The reproducible
contact-sheet/reference probe is `local/billboards-20261103/probe.py`.
Relocation tables were used for model references rather than arbitrary byte
matches. Mesh decoding cross-checks polygon edges against vertex connectivity.
The compact evidence retains animation lists and hashes plus each level's
animation availability and relevant Dome model references.

No gameplay was launched, and no normal executable, settings, saves or source
assets changed. The evidence is an archive/source investigation, not a new
runtime or full-campaign visual pass. Exact screenshot object identity, strip
motion/phase and all mission placements remain unobserved at runtime.

## Follow-up: animation trace and raccoon addition

The [raccoon implementation](RACCOON-BILLBOARD.md) identifies the original ATX
initializer/selector and confirms the interval unit as milliseconds. Its added
native presentation schedule preserves original archives and sumo animation.
