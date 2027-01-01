# Code both games share

<a id="presentation-20261226"></a>
**26 December 2026.** Both players now embed the supplied [settings face](SettingsFont.bin). The production files supersede the earlier contributor font instructions. [Artwork and verification](PRESENTATION.md).

<a id="shared-stick-output"></a>
**29 December · [Linux stick output](stick_force.h).** The two players build the same C driver. GP1 supplies [PC force events](../gp1/docs/FORCE-FEEDBACK.md). GP2 supplies flight events. Keep `stick_force.c` and `stick_force.h` together in source packages. Each game owns its device selection and settings.

This folder holds the code and data that G-Police (`gp1/`) and Weapons of Justice (`gp2/`) both use and that must stay identical in the two games. It was created on 16 December 2026 for the surface marks and completed on 17 December 2026.

**26 December 2026.** [Dome range](dome_range.h) sets common fade thresholds. [Surface shading](surface_shading.h) selects the material and lighting features for each Effects level. [Fire cards](fx_card.h) and [fire artwork](fire_art.h) describe the animation and texture layout. The [artwork builder](fire_art.py) packs the project’s own drawings into [FireArt.bin](FireArt.bin).

For optional timed English captions, see the [GPSB format](SUBTITLE-PACK.md), [timeline](subtitle_timeline.hpp) and [presenter](subtitle_s1.cpp). Both builds embed the [Lato Bold coverage table](SubtitleFace.bin) under its [font licence](SubtitleFace-LICENSE.txt). Both English tracks ship with the source.

**The rule.** G-Police is the main game and Weapons of Justice its expansion (the user, 16 December 2026). G-Police builds, installs and plays from `gp1/` and `shared/` alone. Weapons of Justice may use G-Police's folder. Its build uses it twice: G-Police's baked weapon-effect meshes, [weapon_fx_assets.h](../gp1/src/render/weapon_fx_assets.h), and the gamma oracle of the check program `woj-display-check`, which [build-gamma-reference.py](../gp2/tools/build-gamma-reference.py) builds from G-Police's [catalog_bloom_gamma.py](../gp1/scripts/catalog_bloom_gamma.py). Neither game's build names the other's folder otherwise. *(18 December 2026: this sentence earlier named only the meshes.)* The G-Police test `standalone-gp1-tree` fails if G-Police's build names `gp2/` ([how it works](../gp1/docs/TESTING.md#standalone-tree)).

**What belongs here.** Only code that both games use now and that should stay identical. When the games do the same job with different code, each keeps its own version: G-Police keeps `weapon_fx.c` and Weapons of Justice keeps `remaster_effects.cpp`, for example. The `.h` headers compile as both C (G-Police) and C++ (Weapons of Justice); keep them that way. The `.hpp` headers, `mark_patterns.hpp` and `weapon_cooling.hpp`, are C++ only: G-Police reaches them from its C++ sources (`gp1/src/render/surface_marks.cpp` and its test) behind a C interface. *(Corrected 18 December 2026: this sentence earlier said every header compiles as C and C++.)*

## Contents

| File | What it is | G-Police uses it in | Weapons of Justice uses it in |
| --- | --- | --- | --- |
| [stick_force.c](stick_force.c), [stick_force.h](stick_force.h) | Linux device checks, conversion and playback. Empty on other systems | PC force requests | Flight and combat pulses |
| [shared.cmake](shared.cmake) | The one build file each game includes. It sets `GP_SHARED_DIR` and includes `settings_font.cmake`. | `gp1/CMakeLists.txt` | `gp2/CMakeLists.txt` |
| [settings_font.cmake](settings_font.cmake), [settings_font_data.h.in](settings_font_data.h.in), `SettingsFont.bin` | The prepared settings body face, embedded at configure time as `settings/settings_font_data.h` in the build folder. `embed_settings_face(FACE TEMPLATE HEADER)` is the function that does it. | the settings pages (`src/graphics_menu.c`); its metallic titles, `gp1/src/SettingsTitles.bin`, use the same function | `native/mission/frontend.cpp` |
| [settings_layout.h](settings_layout.h), [settings_type.h](settings_type.h) | The 512 × 256 settings canvas, its row positions and the body face's advances. | `src/settings_ui.h`, `src/graphics_menu.c` | `native/mission/frontend.cpp`, `graphics_page.cpp`, `graphics_menu.hpp`, `controls_page.cpp` |
| [windows_replace.h](windows_replace.h) | Windows only: waits up to two seconds when another program has a file open that is being replaced. A real refusal still fails at once. | settings, saves and demos (`src/config_store_windows.inc`, `src/windows_demo_storage.c`, `src/original_config.h`, the campaign launcher and a framework patch) | `native/mission/platform/windows_host_file.hpp` |
| [crash_host.h](crash_host.h) | Linux crash diagnostics: the startup probe and the incident probes. | `src/crash.c` | `native/mission/crash_log.cpp` |
| [crt_presentation.h](crt_presentation.h) | The CRT presentation's state and geometry, without a renderer. | `src/render/native_render.h`, `tests/crt_presentation.c` | `native/mission/crt/monitor.hpp` |
| [menu_target.h](menu_target.h) | The orange menu sight, drawn on a 512 × 512 grid. | `src/render/engine_texture.c` | `native/mission/render.cpp` |
| [opengl_version.h](opengl_version.h) | The `[Native] OpenGLVersion` values and their support tiers. | `src/config.c`, `graphics_settings.c`, `main.c`, `render/legacy_render.inc` and three tests | `native/mission/display_config.cpp`, `graphics.cpp` and two verification programs |
| [readonly_file.h](readonly_file.h) | Read-only file mappings for local audio. | `src/audio_remaster.c`, `src/music.c` | `native/mission/audio.hpp` |
| [gl_proc.h](gl_proc.h) | Looks up an OpenGL function, and returns nothing when the calling thread has no current context (30 December 2026). | `src/render/native_render.c` | `native/mission/platform/gl_proc.hpp`, and the subtitle presenter on Windows |
| [windows_environment_path.hpp](windows_environment_path.hpp) | Reads a path from the environment as Unicode on Windows. | the subtitle presenter | `native/mission/platform/windows_host_file.hpp` and the subtitle presenter |
| [StageWindowsRuntime.cmake](StageWindowsRuntime.cmake), [test_readonly_file_windows.c](test_readonly_file_windows.c) | Windows builds only: copies a checked compiler DLL beside the game, and tests `readonly_file.h`. | `CMakeLists.txt` | `CMakeLists.txt`, `cmake/windows_platform_tests.cmake` |
| [fullscreen.h](fullscreen.h), [fullscreen_gl.h](fullscreen_gl.h) | Desktop fullscreen with a fixed picture, pointer mapping and the compatibility OpenGL scaling pass. [GP1 presentation](../gp1/docs/NATIVE-RENDERER.md#desktop-safe) · [GP2 display](../gp2/docs/DISPLAY.md#desktop-safe) | `src/main.c`, `src/graphics_menu.c` and `src/render/native_render.c` | `native/mission/display.cpp`, `render.cpp`, movies, loading and captions |
| [window_msaa.h](window_msaa.h) | The exact-sample window formats the legacy renderers ask for. | `src/render/native_render.c` | `native/mission/main_menu.cpp`, `verification/native-context-check.cpp` |
| [smaa/](smaa) | The official SMAA shader and lookup tables (see [Licence](#licence)). | `src/render/native_smaa.c` | `native/mission/graphics.cpp`, and GPed's preview library through it |
| [smaa_shader.inc](smaa_shader.inc), [embed-smaa.py](embed-smaa.py) | `SMAA.hlsl` as one C string literal, generated by the script. Each game includes it as the initialiser of its own shader string. | `src/render/native_smaa.c` (`gp_smaa_shader_source`) | `native/mission/graphics.cpp` (`smaa_shader_source`) |
| [smaa_settings.h](smaa_settings.h) | SMAA's quality settings as shader text, placed before the shader. The High preset with an edge threshold of 0.05 since 1 January 2027 ([why](../gp1/docs/NATIVE-SMAA.md#threshold)). | `src/render/native_smaa.c` | `native/mission/graphics.cpp`, and GPed's preview library through it |
| [texel_edges.h](texel_edges.h) | Smooth texel borders and cutout outlines with MSAA, as shader text with each draw's state (1 January 2027, [how it works](../gp1/docs/NATIVE-MSAA.md#texel-edges)). | `src/render/texel_edges.inc` | `native/mission/graphics.cpp`, `render.cpp` |
| [mark_patterns.hpp](mark_patterns.hpp), [weapon_cooling.hpp](weapon_cooling.hpp) | The rules of the surface marks and the cooling light's figures (C++); since 17 December 2026 also the missile scorch and its explosion's figures. | `src/render/surface_marks.hpp` | `native/mission/surface_marks.hpp`, `remaster_effects.cpp`, and since 17 December 2026 `session.cpp` |
| [marks-golden.txt](marks-golden.txt) | The reference masks both games' marks checks compare against. Written by `gp2/tools/marks-design-figures.py --golden`. | the `surface-marks` test | `woj-surface-marks-check --golden` |
| [hud_glyphs.h](hud_glyphs.h) | The angular vector glyphs, '*' to 'Z' in a 10 × 10 cell, of G-Police's HUD text and both games' FPS counters. Moved here from `gp1/src/render/` on 18 December 2026; the sequel had kept an unchanged copy. | `src/render/hud_text.c`, `fps_overlay.c`, `crt_renderer.inc`, `src/demo_bar.c`, `src/debug_tools_draw.c`, `tests/hud_coverage.c` | `native/mission/fps_glyphs.hpp`, which includes it inside `woj::mission::fps_glyphs` for `fps_counter.cpp`; read as text by `docs/font-design/specimens.py` |

## How the builds reach it

Each game's `CMakeLists.txt` includes `../shared/shared.cmake` near its top. Sources include the shared headers by relative paths, so a header's path always says that it is shared:

```c
#include "../../shared/opengl_version.h"       /* from gp1/src */
#include "../../../shared/crt_presentation.h"  /* from gp1/src/render or gp2/native/mission */
```

The games do not add `shared/` as an include directory. Relative paths mean the many scripts that compile one source file on their own, such as G-Police's `tests/*_original.py` and Weapons of Justice's `verification/*.py`, need no new `-I` option, and a header in `shared/` can never hide a game's own header of the same name.

The settings faces are embedded at configure time. `shared.cmake` runs `embed_settings_face` for `SettingsFont.bin`, and `gp1/CMakeLists.txt` runs it again for G-Police's own `src/SettingsTitles.bin`. Each call writes a header into the build folder's `settings/` directory, which the consuming source files add to their include path.

## Changing a shared file

A change here changes both games. Build both, and run both games' checks for the file you changed; the table above names the users.

- **SMAA.** After updating `smaa/SMAA.hlsl`, run `python3 shared/embed-smaa.py` and commit the regenerated `smaa_shader.inc`. `python3 shared/embed-smaa.py --check` confirms they match; G-Police's CTest runs it as `smaa-shader-embed`. After changing `smaa_settings.h`, run G-Police's `native-smaa-pixels` and the sequel's `woj-smaa-check`, and compare enlarged stills of both games.
- **The settings faces.** `python3 gp1/scripts/prepare_settings_fonts.py` prepares `SettingsFont.bin` here and G-Police's `gp1/src/SettingsTitles.bin` from G-Police's interface and metallic menu faces in `gp1/assets/fonts` (Pillow needed). With `--check` it writes nothing and reports whether both files match; on 17 December 2026 both matched byte for byte with Pillow 10.2.0. Both files are in this repository.
- **The marks.** From `gp2/`, `python3 -B tools/marks-design-figures.py --golden ../shared/marks-golden.txt` rewrites the reference masks from synthetic inputs. G-Police's `surface-marks` test and Weapons of Justice's `woj-surface-marks-check --golden ../shared/marks-golden.txt` compare against them.

## Packages

A package must carry `shared/` beside `gp1/` and `gp2/`, or neither game builds from it. The Debian builder [gp2/tools/beta2/build.py](../gp2/tools/beta2/build.py) exports `shared` from the public commit when it has the folder, and otherwise copies it from the checkout ([details](../gp2/tools/beta2/README.md)). The shipped Beta 2 package was built before this folder existed and is unchanged.

## Licence

`smaa/` holds the official SMAA 1x files from [iryoku/smaa](https://github.com/iryoku/smaa), commit `71c806a838bdd7d517df19192a20f0c61b3ca29d`: `SMAA.hlsl`, `AreaTex.h`, `SearchTex.h` and their MIT licence, [smaa/LICENSE.txt](smaa/LICENSE.txt). They are byte-identical to the copies each game kept in `third_party/smaa` until 17 December 2026. `smaa_shader.inc` is derived from `SMAA.hlsl` and carries its copyright notice in the shader text. [.gitattributes](.gitattributes) keeps Git's whitespace checks off the vendored files so they stay byte for byte as published. Everything else here is the project's own work under the [project licence](../LICENSE.md).
