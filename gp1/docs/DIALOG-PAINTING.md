# Native startup dialog rendering

Verified on 2026-11-01 with the corrected zero-initialized snapshot
`local/original-v2.gpn`, SHA256
`26102bf8b21a4cea8b9a8bbe197543568d135b45aa051d421e01116b2903eb64`.
The original OEM resource 101 now visibly displays its caption, original logo
bitmap, render-mode options, Play/Exit controls and version label. The original
code selects 8-bit software and disables unavailable hardware options.

`evidence/native-dialog-v2.png` is the reviewed local screenshot;
`evidence/native-dialog-v2.json` records the binary hash and acceptance scope.
The screenshot is proprietary local evidence and is ignored by Git. A real
pointer press/release on the displayed Exit control 103 went through SDL,
USER32 hit testing, the original dialog procedure's WM_COMMAND, teardown and
ExitProcess(0). The private Xvfb and native test process were then cleaned up.
No normal game installation, desktop display or audio hardware was used.

## Root cause and changes

Pinned pcrecomp's USER32 kept control state and generated WM_PAINT, but its
ordinary dialog/button/static/combo handlers validated paints without drawing.
No GDI window surface existed during this startup. A further GDI defect ignored
both DC coordinate origins during bitmap blits, placing the original logo at
screen (0,0) rather than inside its child control.

`patches/pcrecomp-dialog-paint.patch` changes only upstream `user32.c` and
`gdidc.c`:

- Lazily allocate a GDI surface when ordinary controls first paint. Draw the
  dialog, push/radio/check buttons, group boxes, static text/bitmaps and ordinary
  selection fields through the existing GDI primitives and original control
  state. Existing owner-drawn paths continue to call the guest.
- Invalidate changed static image/text/font state so it actually repaints.
- Apply source and destination viewport/window origins to bitmap blits.

This is a classic-style host control subset with substituted fonts and existing
fixed dialog-unit conversion. It is not pixel-identical Windows 95 UI. It does
not complete combo dropdowns, arbitrary edit/list widgets, themes, non-client
window controls, or comprehensive clipping/z-order. The original startup's
unavailable hardware selector is disabled. No replacement game menu has been
invented; texts, geometry, bitmap and command IDs come from the original resource.

## Repeatable checks

`dialog-test` is registered with CTest by the project CMake integration. It uses
synthetic controls and no proprietary game data. It checks visible face/text,
checkbox mouse input and repaint, disabled-input suppression, text replacement,
and bitmap source/destination origins. This test failed before implementing the
missing drawing/invalidation behaviour and now passes.

To repeat the actual native original-resource capture, supply existing paths:

```sh
python3 scripts/capture_dialog.py local/original-v2.gpn /absolute/path/to/game-data \
  --xvfb /absolute/path/to/Xvfb \
  --output local/dialog-capture-new
```

The output directory must be new. The script hash-gates the snapshot, creates a
private display via Xvfb's displayfd, uses SDL software rendering and dummy
audio, stores its own saves, captures the display, clicks the visible Exit
button, asserts the original control/command route and exit code, and cleans up
only processes it owns. It requires ImageMagick `import`, libX11 and libXtst.
The screenshot still needs visual review; a successful exit alone is insufficient.

This accepts startup rendering and the Exit input path on private X11. It does
not accept native game menus, mission rendering, gameplay, sound fidelity, or
the user's Wayland desktop backend. Earlier captures with the initial snapshot
are retained as diagnostic history; the v2 capture above is the valid checkpoint.
