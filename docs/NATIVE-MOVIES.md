# Native presentation of original movies

With `[CRT] Enabled=true`, decoded frames now pass through the shared
[CRT presentation](CRT-PRESENTATION.md). The first launch video is height-fitted
4:3 immediately; later videos expand from the monitor while the room and
reflections fade away. Videos themselves have no reflections at full zoom.
The CRT path enforces aspect-preserving height fit; when disabled, the existing
`[Movies] ScaleToHeight` choice described below applies again. The decoder,
soundtrack, skip behaviour and queue ownership remain as documented here.

The active native OpenGL path presents the original decoded movie frames directly.
The original MPEG parser, finite native transform kernels, custom soundtrack,
audio buffers, frame queue, timing, skip handling and decoder cleanup remain in
the compiled original code. No movie is transcoded or replaced on disk, and no
DirectDraw surface or API packet is converted into a native rendering command.

`src/render/movie_frame.c` owns decoded-plane copies, an RGBA8 image and its GPU
texture. The guarded source seams are:

| Original entry | Native responsibility |
|---|---|
| `4ABE5C` | Begin video presentation on the existing native window, clear black |
| `4D8920` | Validate original macroblock dimensions and allocate native frame storage |
| `4D8B28` | Read the frame selected by the original queue, convert its Y/Cb/Cr planes and present |
| `4AC528` | Release native video storage before original decoder-arena cleanup |

The decoder's `4D8780` body is preserved. Its original nonzero surface-input
check additionally accepts an active native movie owner. No placeholder object
or fake surface pointer is supplied. The original graphics object fields stay
zero. The original `4DF75C` queue chooses frames and calls `4D8B28` at the same
point as before; after a successful native presentation, frame flag bit0 is
cleared exactly as in the original. The original audio setup and cleanup are
separate and remain unchanged. Window close now requests the original decoder
cancellation and waits for those routines to release their resources before
destroying engine services; [MOVIE-CLOSE.md](MOVIE-CLOSE.md) documents the
guarded ownership correction and original comparisons.

Frame record offsets are `+14` Y, `+18` Cb/blue and `+22` Cr/red. Dimensions are
the original padded macroblock counts at decoder context `52A65C`, words at
`+2568/+256A`, multiplied by16. The original supplied movies are320x240.
Checked reads copy complete planes before drawing. Invalid dimensions, absent
data, unexpected ownership and unsupported graphics state fail explicitly.

The RGB8 arithmetic retains the original `4D90A0` lookup construction and
`4D96B4` channel order: red coefficient`166E9`, blue`1C5A1`, green coefficients
`B6D2/5817`, arithmetic floor division by65536, signed contribution clipping
and the original green byte subtraction. In particular, the original green
offset wraps when the clipped contribution is-128; the native path preserves
that behavior. This is the original full-colour output arithmetic, without the
later RGB555/RGB565 presentation quantization.

The GPU texture keeps the source dimensions. Subsequent frames update the same
allocation and preserve its handle; configured mipmaps are regenerated. This
avoids per-frame handle churn. `Movies.ScaleToHeight` uses the existing centered
4:3 native viewport. When disabled, the original doubled source size is centered
and only shrunk when necessary to fit. Gameplay MSAA is disabled for movies.

Root startup must call `gp_native_movie_attach(&memory, scale_to_height)` after
the native session is attached. Close calls `gp_native_movie_detach()` before
the session and graphics context are destroyed. No additional runtime library
is needed beyond the renderer's existing SDL2 and libm.

## Verification boundary

`tests/native_movie_original.py` executes the hash-pinned original compiled
table builder and compares all16,777,216 Y/Cb/Cr combinations with the native
conversion. Optimized and ASan/UBSan variants pass. Malformed dimensions/spans
are rejected without modifying output.

`tests/native_movie_pixels.c` checks real OpenGL RGB8 output, plane order,
original frame release flags, repeated frames, texture updates, repeated video
ownership, unchanged presentation counters on duplicate presents, stale
texture rejection and zero legacy-object fields. Optimized and ASan/UBSan
fixtures pass on private Xvfb Mesa core at samples0/4; exact2 is explicitly
unsupported by that driver. No game or audio is opened by these fixtures.

Real native movie probes now show changing original INTA frames. Build9
(`7ed55d5ec7763608357246309a78782b6961d20d0b96675fa802a1aad3b5ffd8`)
presented 173 frames before an actual window close at 8.2333 seconds and
exited normally at 8.2869 seconds. Its six-second screenshot was reviewed.
The private audio route exposed only a null sink and monitor; recorded stereo
PCM contains 472,191 nonzero samples across both channels. All owned audio
process groups and the private runtime were removed. The same close also exits
normally with the reference renderer. Neither probe required forced process
cleanup or produced a crash report/X11 protocol error.

Evidence is in `local/stage3/native-movie-close9`,
`local/stage3/reference-movie-close9` and
`evidence/movie-close-stage3.json`. This accepts bounded original movie
presentation, actual stereo output and clean close during playback. It does
not establish full natural movie completion, measured audiovisual
synchronization, all movies, or a complete menu-to-gameplay sequence. Ordinary
completion and skip behavior have exact original lifecycle component
comparisons in `tests/movie_close_original.py`; close during early setup has
component evidence only. Windows remains documentation only; the plane parsing
is little-endian and the native presentation retains SDL's platform-independent
context ownership.
