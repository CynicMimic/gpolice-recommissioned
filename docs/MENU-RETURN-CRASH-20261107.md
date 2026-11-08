# Extreme return-to-menu crash and diagnostic expansion

A later, separate graphics-style refresh failure is documented in
[Graphics style refresh after mission return](GRAPHICS-REFRESH-20261107.md).
The metadata-exhaustion evidence below remains historical and unchanged.

## Failure and cause

The user reported a crash while returning to the menu after enabling Extreme.
The original report in `local/play-runs/20261107-104919-kj2lqu9l/` identifies build
`c1b74de4805d36acfaa45aafa904f06eaf52a0c7d9bd25b4330d8da3fa022110`, SIGABRT,
and texture registration at `004A1CB4` failing with “PAL resource unavailable”.
The texture handle `0051CC7C` maps through the original noncontiguous resource
pages to TEX 1635, `graph8`. Its palette is PAL 1634 at `0051CC78`.

A private Mission 4 run reproduced the same failure by selecting Pause → Quit
→ Yes. Added diagnostics show the original palette already resident, but all
4,096 native resource-copy metadata entries occupied. Only one entry had an
active lease. Returning to the frontend retains native texture images because
original registration indices can still refer to them across a mode reset;
it therefore also retained the resource owner and its accumulated copies.
Extreme's larger asset set exposed this previously untested limit. The failure
was bookkeeping exhaustion, not a missing archive, GPU texture limit or lack
of physical video memory.

The first private probe stopped at Pause, and the second selected the default
“No” on the confirmation screen. Neither is crash-reproduction evidence. The
third, `local/menu-crash-20261107/repro-confirm/`, confirms Yes and reproduces the
original texture, callback and palette failure. Its expanded report explicitly
records `transition=return-to-menu`, animation 3, effect mode 2 and
`metadata=4096/4096 pinned=1`. A selector can change during mission teardown:
the event history records gameplay selector 3 before return selector 4. These
are zero-based internal selectors, not evidence of playing Mission 5.

## Bounded resource-copy reuse

`src/render/oem_resources.c` retains the 4,096-entry bound. An acquisition first
reuses the entry for the same resource handle, then an empty entry. If the table
is full, a rotating cursor chooses an entry with no active native leases and no published texture identity. It
never discards a copy whose pointer has been handed to a consumer and not yet
released. If every entry is leased or retained for a texture identity, acquisition still fails explicitly.

The candidate's old copy remains intact until the incoming original block has
passed its owner, size and pin checks and has been successfully copied. Only
then is the old native copy freed and its metadata replaced. Reusing a slot for
a different handle always assigns a fresh monotonically increasing revision,
even if its bytes happen to be identical. Existing consumers therefore cannot
mistake a recycled entry for their previous resource identity.

Published texture descriptors carry revisions referenced by registration tokens
through deferred uploads and GPU suspension. `gp_oem_resources_mirror_tex_index`
marks those descriptor entries retained until the complete resource-owner reset.
They cannot be recycled merely because the immediate lease ended. Palette and
bitmap snapshots do not carry that token identity and remain eligible for reuse.
This matters: indiscriminate reuse of unleased descriptors could invalidate
later texture lookups. The regression protects both a pinned copy and an
unleased, published descriptor through the full reuse traversal.

These entries own CPU copies used for texture description and validation. They
do not own original archive records, original resident resource blocks, GPU
images or logical registration tokens. Those owners remain unchanged. Original
pin increments/releases still balance on every successful or failed path.
Reacquiring a reclaimed copy may require another CPU copy and, when registration
rechecks its revision, another image upload; correctness takes precedence over
keeping every historical snapshot. This is not an FPS improvement claim.

Increasing the limit would postpone this exhaustion and retain more historical
data. Safe reuse addresses the lifetime problem while keeping the existing
bound. No graphics option is downgraded, and saves/settings are not modified.

## Crash evidence retained automatically

The main engine thread now publishes bounded diagnostic text through
`src/crash_context.c`. The latest state includes the internal mission selector,
frontend/game and loading indicators, frame and registration counts, pending
reset, effective original graphics settings, native dimensions/sample count and
Racc enable state. Eight recent events retain monotonic timestamps, explicit
mission-entry/return-to-menu transitions, loading/screen changes and resource
resets. Registration failures add the exact texture handle and flags, plus the
resource owner's failing handle, resident cell, occupied slots and leased slots.

The signal handler copies only lock-free atomic diagnostic storage; it does not
read guest memory, format with stdio, allocate, unwind or wait for the publisher.
Version checks discard interrupted/concurrently changed records. Reports are
bounded to 16 KiB, including the existing registers and last 32 indirect calls.
The normal launcher retains the report in both `crash.txt` and `run.log`; the
short failure summary includes the latest transition and resource reason.
The real game build enables GNU feature declarations before forced headers so
x86-64 host instruction/stack pointers are available consistently.

These are last-published observations, not a complete replay or native backtrace.
State refreshes every 60 rendered frames, during loading, at mode changes and
before explicit renderer aborts. A signal can interrupt publication; that record
is labeled unavailable rather than guessed. No keyboard text, screenshot,
automatic upload or whole-process memory dump is added. Existing full startup
INI values and exact executable/configuration hashes remain in the run evidence.
See [crash reporting](CRASH-REPORTING.md) for signal and platform limits.

## Raccoon assessment

Extreme changes which billboard models the original game loads. Its replacement
table maps `GpAdboard1..8` (the sumo family) to `GpAdbrdc1..8`, whose textures are
`ATX desl001`, `ATX gd01` and `ATX mam1`. Those models do not reference the sumo
`ATX hsign10` artwork. The raccoon matcher is correctly restricted to the
original sumo image and its known slots, so it cannot appear on these replacement
boards even with `Racc=1`. The standalone `GpBlbrd03` sumo board is also replaced.

The same original selection evidence shows Low/Normal/High retaining the sumo
rotating family; High already replaces the standalone sumo board. This assessment does not add the raccoon to unrelated Extreme adverts,
force lower-tier billboard models, or change the accepted supplied artwork.
See [raccoon ownership](RACCOON-BILLBOARD.md) and
[original tier evidence (reference)](HISTORICAL-REFERENCES.md#ref-e99ca9805c6b).

## Validation and recovery

The complete 120-test suite passes, and the final synthetic crash-report check
passes after warning cleanup. [Evidence (reference)](HISTORICAL-REFERENCES.md#ref-6dca211fef9a)
records build hashes and logs. The resource regression
fills all 4,096 entries, recycles across more than a complete cursor traversal,
keeps an old lease pinned and a published texture identity retained, checks their stable revisions, verifies a reclaimed
identity receives a new revision, rejects all-slots-leased exhaustion, and
recovers after one lease is released. Synthetic real-signal tests cover main and
worker failures, stack overflow, long bounded event records, history rollover,
report persistence and inclusion of transition/resource detail in the summary.
The new resource regression fails against the preserved old owner and passes
with the repair under AddressSanitizer/UndefinedBehaviorSanitizer (leak detection
disabled in this sandboxed run). The longest synthetic report is 9,693 bytes,
within the 16 KiB limit, with its end marker intact.

The final installed executable is
`97b94ada166d2175a68af06c724128a5bb2b7c08407ac3adb3b90a6351fe6976`.
`local/menu-crash-20261107/final-exit/` repeats the exact Mission 4 → Pause →
Quit → Yes route at 3200×2000, 2× MSAA and Extreme. It reaches the campaign
menu at 50 seconds, with no native crash or resource rejection; compositor
cleanup returns zero, the native child is absent and owned silent audio cleanup
passes. The earlier `fixed-repeat` run also reaches the menu, but its attempted
reload remained in a submenu, so it establishes only the first successful exit.
That earlier compositor aborts during forced cleanup after captures; it is not
a native game crash and all owned children/audio are gone. A second attempted repeat also remained in the campaign/frontend menus;
these attempts do not establish same-process mission reload acceptance. The second repeat wrapper reports 143 after persisting its result; the result
records compositor cleanup zero, no native child and successful audio cleanup.
It is not counted as a clean full repeated-cycle test. The
separate final-exit run confirms the same repair on the final installed build.

Normal INI and CFG hashes remain equal to the pre-task copies. These are bounded
Mission 4 and synthetic checks, not campaign-wide, long-session, all-assets or
performance certification. Supplied raccoon pixels and original archives were
not edited.

Pre-change implementation files, executable and configuration copies are under
`local/menu-crash-20261107/baseline/`. Restore only the changed implementation
files and rebuild to reverse the repair; restore the saved executable only while
the game is closed. Do not restore the full dirty working tree or overwrite
later user settings. The new resource-copy policy uses portable C. Atomic
report publication requires lock-free integer atomics; signal handling and
monotonic timestamps currently use the Linux/POSIX host route. Windows,
full-campaign and long-session performance acceptance remain separate work.
