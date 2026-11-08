# HUD source investigation and phosphor review — 2026-11-04

**Later status:** The user subsequently authorized installation. See [the installed HUD guide](HUD-PHOSPHOR.md). The review-only statements below describe the earlier checkpoint.

The user requested an accurate high-resolution reconstruction of the original HUD with the restrained local glow shown in C037's phosphor concept, and explicitly required review before replacement. The deliverable is an [offline review package (text)](design-reviews/hud-phosphor-review-v1/Browse.txt). The game continues to use its existing HUD. No executable, source runtime, texture pack, configuration, launcher or save was modified by this investigation.

During review the user excluded the cockpit, then rejected the proposed G-Police, Krakov, Nanosoft and Civilian symbol reconstructions. Those symbols and all cockpit material remain original and are excluded from the candidate set. The package retains original source extracts for provenance. Rejected symbol candidates were removed from the current preview and candidate directories. See the explicit [scope record (reference)](HISTORICAL-REFERENCES.md#ref-b3bd0a8ed5aa).

## Source ownership and extraction

The probe reads the native project's owned OEM v1.19.2 files in `local/oem-v1.19.2-game-data/`. The `RES.RDI` names and the resource-location tables in `RES.RDA`, `RES.RDT`, `DISK1.RDT` and `DISK2.RDT` identify each TEX descriptor and its PAL/BMP payloads. Every stored locator remains recorded, even where multiple mission tables resolve to identical payloads. The reused `Resources` parser refuses ambiguous payload variants.

The pixel decoder follows `src/render/engine_texture.c`: palette components are six-bit values multiplied by four; packed textures store the left pixel in the low nibble; TEX bit 0 keys palette index zero. Extracts retain physical storage orientation. TEX 7064 has the separate storage-transposition bit, so an additional logical-orientation preview and SVG transpose present its altitude rungs correctly while preserving the physical source file.

The [source manifest (reference)](HISTORICAL-REFERENCES.md#ref-f4f0435a2684) records 63 source textures, their dimensions, flags, palette and bitmap IDs, payload hashes, locator records and five source-container hashes. This inventory includes smaller/larger partners, font references and the unchanged target symbols. Inventory membership does not imply that an asset is a replacement candidate.

| Element | Original resources and source evidence |
| --- | --- |
| Radar arcs/fills | 7066/7067, 7072/7073, 7083/7084, 7106/7107; original `44CC70` |
| Curved ladder frames and fills | 7068–7071, 7074–7081, 7100–7103; original `451D28` |
| Shield ring | Eleven states at 7089–7099 and 7112–7122; original `452F14` |
| Altitude tape | 7064 `gph6`; original `454B9C` slices the texture according to height |
| HUD text | Maz 7082/7105; 49 cells from table `509AB0`, entry `44C184` |
| Segmented numerals | Maz atlas strip, 11 cells from table `509A58`; entries `44B854`/`44BC38` |
| Reticle and weapon bars | Drawing primitives in `45570C` and `4534FC`, rather than static TEX assets |

The higher-resolution `aradar`/`audcirc` sources are selected by original branches at logical width at least 640 and height at least 480. The shield selects the larger `ashiel` set when width reaches the original threshold, normally 512. The HUD page maps resource IDs into handles beginning at `514AF0`; the complete mapping and glyph coordinates are in [source-code-findings.json (reference)](HISTORICAL-REFERENCES.md#ref-6db6dd2dc7db).

## How the artwork is reconstructed

The outputs are standalone SVG geometry and transparent PNG renderings. The source textures are not enlarged and presented as newly recovered detail. Ladder components recover the original vertex envelopes, with continuous thin strokes and open ends where source tiles are clipped. Radar line samples constrain an ellipse fit with a horizontal initial tangent. Shield states share ten smooth annular segments with the actual colours from each original frame. Filled overlays use simplified source palette contours. These curve and contour fits are reconstruction choices requiring visual review; they are not bit-exact reproductions of the raster edges.

The original Maz and segmented numeral styles reuse the saved v4 geometric outlines in `assets/fonts/g-police-interface-fonts-v4.zip`. The atlas builder fits them to the actual OEM cells and occupied bounds. The old solid placeholder remains a placeholder. The later C033 angular vector font is not treated as original 1997 geometry. The reviewed menu integration and current HUD runtime are unaffected.

`geometry/` retains the original texture coordinate canvas. `core/` and `phosphor/` add four source units of transparent padding on each side, with the same origin offset in both versions. Their nominal artwork resolution is 2048 pixels on the longer texture axis; padded output dimensions are larger. Scalable SVG remains the editable master. Individual font specimens are supplemental previews.

The phosphor filter uses a 1.10 colour gain for the crisp core, a Gaussian radius parameter of 0.168 source pixels at 0.36 opacity close to the line, and 0.6 source pixels at 0.30 opacity for the wider halo. Colours remain tied to each source element. There are no full-scene scanlines or cockpit changes. This is an offline visual effect, not a new runtime setting.

### aradar02 smoothing revision — 2026-11-04

At the user's request, resource 7107 now uses a single smooth elliptical arc instead of a simplified pixel contour. The quarter ellipse spans the original occupied bounds `(1,1)`–`(95,30)`, retaining the flat bottom/left edges, source fill `#003800`, 128×32 texture canvas, padding and phosphor settings. At occupied column centres its upper boundary differs from the decoded raster boundary by 0.306 source pixels RMS and at most 0.705 pixels. Clean and phosphor PNGs remain 2176×640. Only this candidate's five SVG/PNG files changed; other candidates, fonts and source extracts were hash-checked unchanged. The [updated preview (reference)](HISTORICAL-REFERENCES.md#ref-2599525fb31e) was visually inspected. This revision remains review-only.

## Dynamic geometry evidence

`tools/trace_dynamic_primitives.py` runs a bounded slice of the original hash-identified executable inside isolated Unicorn memory. It supplies an explicit 3200×2000 viewport, a centred projection and chosen ammunition values, intercepting drawing calls instead of starting the game. The three weapon samples use ammo 99, 50 and 10. The two reticles preserve original green and orange branches, a four-pixel central half-gap, original one-pixel strokes, fading endpoints and alpha. Every run returned successfully and produced the expected four drawing calls.

The exact source addresses, intercepted calls, state-provider stubs, chosen state and crop are recorded in [dynamic-source-samples.json (reference)](HISTORICAL-REFERENCES.md#ref-b9c170ae94a9). Dynamic exports retain that sample's geometric units and crop; they do not use the texture-padding convention. This is evidence of the original drawing arithmetic for those states, not a live gameplay test or complete coverage of every moving target bracket and camera mode.

## Review, verification and later integration

Open [Browse.html (text)](design-reviews/hud-phosphor-review-v1/Browse.txt), choose Original, Clean or Phosphor, and click an image for a larger view. The [comparison sheet (reference)](HISTORICAL-REFERENCES.md#ref-61b1694fcf4a) keeps matching source and reconstructed elements at the same scale. The package README explains rebuilding and artifact ownership.

Validation checks SVG parsing, PNG integrity and transparency, source identity, review links, source/destination anchor conventions, the original-code trace, and explicit exclusion of cockpit and symbol candidates. The validation record also distinguishes external concurrent changes from this task's output-only writes. No game was launched or rebuilt. Visual approval, actual gameplay brightness, all dynamic states, performance and Windows remain unverified.

After user review, a later implementation would need to preserve texture registration identities, source cropping, native flips/transposition, original anchors, state colours and current values. Phosphor padding would require explicit compensation at the draw boundary. Dynamic reticles and bars would need an appropriate drawing treatment rather than a texture substitution. None of these integration changes is authorized by this review package itself.
