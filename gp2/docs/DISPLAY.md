# Display settings and GPoliceWOJ.ini

<a id="desktop-safe"></a>
## Fullscreen without changing the desktop · 26 December 2026

The older player asked SDL to change the physical display mode for a fixed resolution. That can resize other windows during play. Restoring the old mode on exit cannot reliably put those windows back. Both fullscreen choices now use desktop fullscreen from the first window onwards. A lower resolution changes how many pixels the game renders. The picture keeps its proportions and fills as much of the desktop as possible. When the monitor lists 1920 × 1200, that picture on a 3840 × 2160 desktop occupies 3456 × 2160. The remaining 192 pixels on each side are black.

Use **Options → Graphics Setup → Window Mode**, then **OK → Keep**. The normal default is `[Display] Fullscreen = true` and `ResolutionMode = desktop`. For a smaller window on the next launch, use `./play --set-display --windowed --resolution 1280x720`. The [configuration rules](#where-the-settings-come-from) and F11 behaviour are unchanged. If a previous build already left your desktop resized, correct it once in the desktop's Display settings. This version takes the current resolution as it finds it.

[display.cpp](../native/mission/display.cpp) owns the window and its selected picture size. Startup, F11, temporary previews and rollback use only windowed or desktop fullscreen. The preview verifies the requested render size in fullscreen and client size in a window. Reverting a fullscreen resolution change simply restores the previous picture. The SDL window points to storage that stays valid when the host moves the window during the older hardware MSAA retry.

[fullscreen.h](../../shared/fullscreen.h) resolves the current render size and fits it within the drawable. [render.cpp](../native/mission/render.cpp) uses that size for the scene, camera extent, motion buffers, menus and overlays. It converts the pointer from window units to drawable pixels and removes the scaling and margins before testing CRT or flat controls. Input outside the picture misses. [Loading artwork](../native/mission/loading_art.cpp), [films](../native/mission/video.cpp) and [captions](../native/mission/subtitle_clock.hpp) use the same rectangle.

[main.cpp](../native/mission/main.cpp) and the film loop call `Window::swap` after the last overlay. For a smaller picture, the [window target guard](../native/mission/frontend_gl_state.hpp) temporarily selects the backbuffer for both reading and drawing, including during loading. The [compatibility pass](../../shared/fullscreen_gl.h) copies the lower-left rectangle into a reusable GPU texture, clears any margins and scales once with linear filtering. Older GL implementations can use a padded power-of-two texture. The texture lasts for the GL context. Desktop and windowed play skip the copy. A temporary smaller drawable uses its own size. An allocation failure is logged and the window falls back to Desktop. Choose a smaller size or Windowed to recover.

## Where the settings come from

Run `./play --check-config` to check your settings. Select an existing file with `--config FILE`. Otherwise the launcher uses `WOJ_CONFIG`, then `$XDG_CONFIG_HOME/gpolice-woj/GPoliceWOJ.ini` or `~/.config/gpolice-woj/GPoliceWOJ.ini`. Session overrides take precedence. See the [template](../config/GPoliceWOJ.ini) for supported values.

## Overlapping city walls

In Mission 8, bank around the Megadome supports. An opaque panel resting against the back of a larger wall could flash as the craft turned. The [face matcher](../native/mission/city_face_pairs.hpp) checks for opposite, coplanar triangles that share a placement and material and overlap over a positive area. Touching edges alone are insufficient. The [renderer](../native/mission/render.cpp) keeps the whole wall and redraws the front of a partial match with a small depth bias and depth writes disabled. This preserves the depth used by shadows and picking. Moving meshes retain the exact-pair rule. Separate materials, translucent panels and nearly coplanar surfaces fall outside this test.

The fix applies at every Effects level, without a new setting or cache conversion. [Mission 8 measurements](DEVELOPMENT.md#mission-2-seek) cover the three tested paths. Other camera angles and graphics drivers may differ.
