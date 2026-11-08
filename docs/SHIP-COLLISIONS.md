# Player collisions with civilian ships

The native build can now collide with ambient civilian traffic using the mission
ship contact response. Previously the normal player's collision profile excluded
all eight ambient traffic classes, even though civilians already owned swept
collision hulls and damage/destruction callbacks. Allied and enemy mission ships
already participated. The change enables player–civilian pairs, reuses the original
ship deflection routine, and matches the mission-ship contact health rules.

## Control and scope

The live file is `build/GPoliceNative.ini`, beside the executable:

```ini
[Gameplay]
CivilianShipCollisions = true
```

The default is `true`, including when the key is absent from an older INI. Set it
to `false` and restart the game to restore the original civilian collision
behaviour. This is a launch-time setting, not a hot reload or debug key. The
starting template and parser agree, and the ordinary live INI has the switch
explicitly enabled. Other settings and user saves remain untouched.

All eight original ambient collision classes are covered, including ground
traffic that shares these profiles. The four hull classes in each of the two
traffic families retain their own sizes, motion and health. This does not enable
new civilian–civilian or civilian–NPC pairs, change traffic density, alter weapon
damage, or change existing allied/enemy collisions. The OEM special player
profile at `50A844` retains its existing behaviour; the normal player profile
at `50A81C` gains the missing civilian pairs.

## Implementation and ownership

After loading the original snapshot and before creating entities, `src/main.c`
passes the INI value to `src/ship_collisions.c`. The module validates the normal
player profile identity and the eight civilian identities. It adds civilian
bits to the normal player's contact masks and the normal player bit to the
corresponding civilian masks. Only offsets 8, 20, 24 and 36 change. Hull shape
selection, pair exclusions, inactive-object gates, positions, velocities,
collision times and the original scheduled contact dispatch remain authoritative.
The off path restores these bits to their original values; it does not modify
snapshot files on disk. A failed profile identity check stops startup before
partially changing tables.

Original `47CD58` determines pair eligibility and `47D5B8` performs collision
classification. `47DA88`/`47DB90` deliver contact callbacks to the entities. Merely
opening the filter would be insufficient: civilian and mission-ship callbacks
use different layouts and different default damage paths.

The player callback `441FD8` therefore interprets civilian class bits as their
corresponding mission-ship classes for its three response tests. It does not
rewrite the contact record or the entity's faction. This selects the existing
player ship-contact health rules, avoiding the separate OEM ambient-object
response. Unchanged enemy/allied bits pass through unchanged.

The civilian callback `414030` retains ownership of civilian health at offset
`D0`, destruction, statistics, teardown and respawning. Immediately after its
ordinary damage lookup, the added helper handles contacts from the normal
player only. It calls original `41831C` to deflect both bodies and original
`43E060` with the mission contact sound's arguments. `41831C` uses common entity
and transform fields, so the smaller civilian object is safe; the larger mission
callback itself must never be called with a civilian object. Guest register
arguments are saved/restored across the helper's calls.

Mission ship contact does not deduct a new fixed amount on every first touch.
The first callback at a collision timestamp causes deflection and sound; a
repeated contact at that same timestamp deducts 50 health from the ship and 100
from the player under the existing player difficulty/protection conditions.
The civilian helper uses the original collider's callback timestamp/count to
recognize repetition; the player continues using its original last-contact
field. Civilian health then flows through the existing death check rather than
a new explosion or mission-object handler. Weapon contacts and the disabled
setting retain the original damage lookup, including its original values.

`scripts/integrate_ship_collisions.py` installs four exact, count-checked seams
in the generated C. `scripts/lift.sh` reapplies them after regeneration. It
checks the OEM executable hash, is idempotent, and refuses changed markers
before writing any generated file. The generated source alone is not the
maintained implementation.

## Validation — 2026-11-03

The normal build succeeded. All 110 then-registered CTests passed. The additional
original-branch test was subsequently registered as test 111 and passed alongside
the configuration and collision tests. The [evidence (reference)](HISTORICAL-REFERENCES.md#ref-b0f69007a5a1)
records build identities, logs and the private runtime result.

The module test covers eight traffic classes, both callback masks, unchanged
mission classes, guest argument preservation, first/repeated civilian damage,
special-profile exclusion, idempotence, exact off restoration and transactional
profile refusal. The configuration test covers default-on, explicit false/true,
and rejection of invalid values. The source integration was separately checked
for idempotence and refusal without partial writes.

`tests/ship_collisions_original.py` compiles and executes the actual generated
OEM pair selector, player callback and civilian callback in an isolated arena.
It checks 32 directional on/off pair cases, compares player health changes for
all eight civilian classes with their mission equivalents, and exercises
civilian health through destruction. Original transform/deflection and sound
calls are recorded at their interface, not executed by this fixture. Its final
ASan/UBSan run is fail-fast and passes with alignment checking excluded because
the OEM guest structures intentionally use unaligned x86 fields. The initial
run reported these alignment accesses; it is not counted as a clean sanitizer
pass. See [original-branch evidence (reference)](HISTORICAL-REFERENCES.md#ref-36c036112ad1).

A 36-second private 1280×800 native X11 flight check used copied saves, silent
hardware-free audio and the final ordinary binary. The capture was inspected,
normal flight was reached, the compositor exited with status 0, and no owned
game/audio processes remained. The first sandboxed attempt could not start its
private audio server; the successful isolated run followed with the necessary
host permission. The flight check did **not** demonstrate a player–civilian
impact. Visible deflection/contact feel, dense traffic, all missions and Windows
remain unverified; the automated evidence establishes filter and health logic,
not comprehensive gameplay acceptance.

## Recovery and further work

Use `CivilianShipCollisions = false` and restart for normal recovery. There is no
save migration. The pre-change binary, live INI and directly edited startup,
build and generated-source files are preserved under
`local/ship-collisions-20261103/baseline/`; restore them only as a deliberate
rollback, preserving any later unrelated work. Existing source changes in this
checkout were retained. The next gameplay acceptance check is to approach a
moving civilian at low and high relative speeds, compare repeated contact with
an allied ship, then repeat with the switch disabled using disposable saves.
