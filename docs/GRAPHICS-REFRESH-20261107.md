# Graphics style refresh after mission return

## Reported failure

The user reported “TEX resource unavailable” in Graphics Setup, followed by a
SIGABRT when starting a mission. The saved run is
`local/play-runs/20261107-143909-kiu0fgam/`, build
`9325c74524dd5790a1834d6d62c8a3ab458b78bb6d831d1257e89ab6b85cb0f8`.
Its log shows repeated mission entry/return, graphics saves, then many original
“FM Unprepared” archive seek/read errors after another graphics-menu opening.
The later “Modal interaction required; native startup is incomplete” text is a
generic native fallback for an original error dialog; the game had already
completed startup and played missions.

This is separate from the earlier [resource metadata exhaustion](MENU-RETURN-CRASH-20261107.md).
That repair remains in place. The failure addressed here is reopening dormant
mission archive resources during a frontend style refresh.

## Cause and resulting behavior

Menu/HUD style changes apply after a completed frame. Previously,
`gp_native_session_refresh` suspended all uploaded textures and then prepared
every registered handle through `gp_engine_textures_prepare`. The cache retains
mission registrations across frontend return because original registration
indices can still refer to them. Preparation reacquired their TEX descriptors,
palettes and bitmaps through the OEM resource owner. For an unloaded handle,
that owner invokes the original archive loader. Outside a mission load the
archive can be unprepared: this emits file-manager errors, fails the settings
transaction and can leave original resource state unusable for the next load.
Retrying the same path during rollback does not repair that state.

The current refresh never acquires original resources. Successful normal
texture registration in `src/render/engine_texture.c` retains an owned snapshot
of the 32-byte TEX descriptor followed by its palette and bitmap. Refresh uses
these exact bytes and their recorded revisions to run the existing decode,
menu/font/HUD replacement and emission-selection logic under the new style.
The original file manager is never involved. Normal mission loading and lazy
first uploads retain their existing resource acquisition paths.

## Lifetime, failure and cost

A snapshot belongs to one published texture identity. The engine cache owns it;
callers never borrow or release it. Source sizes are checked for allocation
sum overflow. Snapshot allocation and replacement GPU creation occur before
publishing the new entry. If decoding or upload fails, the unpublished source
copy is freed and the previous GPU image/source remain available. A successful
refresh reuses its snapshot rather than duplicating it. Identity changes during
staging, explicit removal and cache destruction release the owned copy.
Suspending GPU resources does not discard source data.

`gp_engine_textures_refresh` skips staged entries that have never been uploaded.
It does not eagerly decode unused mission textures. It preserves resource
handles, revisions and registration indices. A reused original CPU address
may already have been revoked; refresh does not reclaim that address from its
new owner. Each replacement GPU image is created before releasing its old one.
The existing settings transaction restores previous selectors on failure and
refreshes again from the same retained data. This is per-image replacement,
not an all-cache atomic GPU swap; a persistent GPU allocation failure can also
prevent rollback and is still reported.

The tradeoff is retained CPU memory for original indexed texture bytes, bounded
by the existing 2,048 texture-entry capacity and each loaded source's size.
These are not extra HD master images or retained decoded RGBA buffers. Sources
can duplicate palette/bitmap data already held by the bounded OEM copy cache;
that cache may independently reclaim unleased dependencies. No FPS or whole-game
memory improvement is claimed. The implementation uses portable C and the
existing renderer API, but Windows has not been tested.

No new option, INI key, restart requirement or save migration is introduced.
The ordinary build is rebuilt in place. The texture repair itself does not
change the INI; the subsequent user-requested weapon-wheel repair below changes
only its two wheel bindings.
A process already affected by the old archive failure must be closed and
relaunched with the corrected executable.

## Validation and recovery

The final build and exact checks are recorded in
[the evidence file (reference)](HISTORICAL-REFERENCES.md#ref-99158da28603). The
`billboard-texture` fixture checks 25 handle/palette pairs. After upload it
forbids archive access and overwrites original palette/bitmap bytes, injects a
failed upload and verifies that the old image survives, then performs two
successful refreshes and compares all 4,096 RGBA pixels each time. Lease and GPU
release counts balance. AddressSanitizer, UndefinedBehaviorSanitizer and leak
detection pass. The sandbox's traced leak detector could not run; the same
check passed outside that tracing restriction.

The frozen old build reproduced the exact “TEX resource unavailable” notice
and original “FM Unprepared” errors by playing Mission 4, returning, and saving
Medium from Original. The screenshot is
`local/graphics-refresh-20261107/repro/repro-frame-75.png`. The `verified` run
successfully saves Original → Medium → Original after the same mission return;
75/85-second captures show the actual presentation changes. Both runs use
1600 × 1000 private X11 displays, copied saves/settings and silent hardware-free
audio. The old-build reproduction deliberately stops at the notice; the user's
later SIGABRT remains supported by their saved log rather than a second induced
abort. The initial `before`/`candidate` probes saved the already-active Original
preset and then entered Sound Setup, so those runs do not validate style refresh. The `verified` and `mission` runs then remained in
Sound Setup/mission menus because the script had not reached the main menu;
they do not demonstrate a subsequent mission load. The `final` script reached the additional quit-current-game confirmation
but did not accept it. Its gameplay wheel and menu/style checks remain valid;
the `complete` script used Up and still selected No in that horizontal dialog.
The `accepted` script uses Right to select Yes before loading again.

All 123 CTests pass on the isolated hardware display. The separate renderer
update fixture also passes its 48 AA/filter transitions. These checks do not
establish full-campaign, long-session, other-driver or Windows acceptance.

The frozen pre-change files and executable are in
`local/graphics-refresh-20261107/baseline/`, with their hashes in `manifest.json`.
For a selective rollback, compare its copies of `engine_texture.c`,
`engine_texture.h`, `native_session.c` and `billboard_texture.c` against current
files, reverse only this repair, and rebuild. Do not restore the whole dirty
checkout or overwrite newer settings. The frozen executable is a reproduction
reference and retains the reported defect.

## Weapon-wheel follow-up

While this repair was being validated, the user reported that the gameplay
wheel no longer changed weapons. The current INI had
`MouseBindings.WeaponSelectUp=0` and `WeaponSelectDown=0`; both actions were
unassigned. The SDL/DirectInput event path still delivers wheel deltas, and the
graphics event watcher is inactive outside its menu. The Mouse Setup reset path
in `src/mouse_menu.c` explicitly cleared all mouse bindings before restoring
Fire/Scan, including the native wheel assignments. That disagreed with the
native schema/template defaults of 9/10. The exact action that previously
changed the user's file is not established by these values alone.

Restored those two INI values to 9/10 and changed accepted Mouse Setup defaults
to restore both wheel directions. Ordinary saves still preserve custom/unbound
choices, and Cancel after Defaults still writes nothing. The existing
`native-mouse-menu` fixture now asserts 9/10 after accepting defaults. Six focused
mouse/control/graphics-input checks pass, including the existing gameplay wheel,
pause/focus gates and menu scrolling tests. The source repair uses the existing
settings transaction and live-apply callback; no graphics event-routing change
was needed. Rollback copies of `mouse_menu.c` and its fixture are also retained
in the task baseline. See [current Mouse Setup behavior](MOUSE-MENU.md).

The final private flight also delivers actual wheel events through its isolated
X11 display. Captures at 31/33 seconds show Rockets selected after wheel up and
Cannon after wheel down. The gameplay trace records wheel bindings 9/10 and
original weapon-selection masks `0x8000`/`0x10000`. The 66.8-second menu capture
checks wheel scrolling separately. The final rebuild passes all 123 CTests and
48 hardware AA/filter transitions again; the retained-texture sanitizer result
covers the unchanged renderer source. The gameplay-tested binary is
`a61a4a8757d63b4dc38de241667f604e48b9562c3f7897aeaaa39e9fbfcad696`.
A final reset refinement preserves an explicit new button assignment made after
pressing Restore Defaults, with an added passing regression; it changes no
gameplay/graphics input or texture code. The installed build is
`de1e7319fa1df1f5fffc8d8831f686dd8eb6220b74f5ab8d24e30ac36734e623`.

The final `accepted` run uses that exact installed build and completes the whole
sequence: Mission 4 → return → save Medium → save Original → confirm leaving
the current game → load Mission 4 again → return. Both mission entries and
returns appear in the log; there are zero “FM Unprepared” or native fatal
messages. Wheel-up/down selects Rockets/Cannon in both flights, including after
the style changes (captures 128/130). All input deliveries succeed. Final
captures complete, no native child remains and isolated audio cleanup passes.
Evidence is under `local/graphics-refresh-20261107/accepted/`. This is a bounded
Mission 4 regression, not full-campaign acceptance.
