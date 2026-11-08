# Documentation audit — 2026-11-02

The documentation had been updated after implementation work, but its organization
and current guidance had fallen behind. Dated reports and the development ledger
contained the recent shadow changes, while the README, controls and several
renderer guides still described earlier behaviour. Readers had to reconstruct
the current system from multiple reports, and some completed integrations still
appeared to be blocked or unwired. The user's concern was therefore justified.

This audit corrects that documentation and establishes a required maintenance
rule. It changes no game implementation, binary, configuration or campaign data.

## Scope and method

The audit inventoried all 89 pre-existing tracked Markdown documents under
`docs/`, plus the repository README and G-Police skill. It searched the document
set for stale controls, integration status, shadow descriptions, current/default
claims and internal links. Current entry points and the affected feature guides
were compared with source commit `a3bb108`, the configuration schema, tracked
template, live INI, configured CTest catalogue and existing evidence records.

The source review concentrated on the active renderer and shadow pipeline,
material/session ownership, debug input and keyboard reservations. The audit
does not claim to rederive every original-code finding in the historical source
studies or to validate every campaign scenario. Existing evidence remains tied
to its own binary and settings.

## Findings and corrections

| Finding | Correction |
| --- | --- |
| README still listed F8 camera and F9 HUD; the test guide instructed users to press F10. | Current instructions now consistently use F2 camera, F3 HUD/FPS and F4 all-vehicle shadows. Keyboard reservation documentation matches the source. Historical key assignments are labeled as such. |
| Shadow descriptions stopped at player-only C060 or visible vehicles. | The baseline and README now describe all catalogued vehicle categories, offscreen lifetime tracking, selected-distance limits and receiver overlap selection. |
| Recent shadow logic was split across seven dated changes and the original port report. | Added [SHADOWS.md](SHADOWS.md), a current implementation guide covering the frame flow, source identities, exact silhouettes, caches, ownership, first-hit receiving, depth, CPU/GPU responsibilities, memory/failure limits, diagnosis and recovery. |
| Architecture still described only the original C060 mesh and suggested native activation was future work. | Updated the module map, active backend status and world/shadow/cockpit/HUD ordering. |
| Earlier material and resource investigations still appeared to be current no-go/unintegrated decisions. | Added explicit status notices with links to the integrated session, material and registration paths. Historical body hashes, experiments and failures remain intact. |
| The material guide said cutout could not coexist with blending, contradicting the later combat-effects fix. | Documented the current alpha threshold and keyed additive discard policy, with a link to the implementation report. |
| “Default” could mean parser fallback, starting template or the user's edited file. | Added a comparison table in [NATIVE-CONFIG.md](NATIVE-CONFIG.md), checked against all three sources. It records a dated snapshot rather than instructing later tasks to overwrite user choices. |
| Current test counts, hashes and historical sign-off results were mixed. | Current guidance points to the 97-test receiver checkpoint; 18/85/90–96-test results retain their historical identities. CPU benchmark scope and unverified views remain explicit. |
| Main navigation directed readers to a large append-only ledger and the completed Stage 3 plan. | Added a task-oriented [documentation index](README.md) with a complete catalogue, and made the ledger, plans and archives explicitly historical. |
| The README gameplay-probe example used the tool's dummy-audio default. | Updated the example to the project's isolated hardware-free audio route, while explaining dummy audio's diagnostic limit. |
| No durable rule required readable current implementation documentation. | Added tracked [AGENTS.md](../AGENTS.md) and [DOCUMENTATION.md](DOCUMENTATION.md), and updated the G-Police skill's routing and completion requirements. |

## The rule from this point forward

Every implementation change must update the relevant current guide in the same
change. It must explain what the user sees, how the implementation works, why
the approach was chosen, ownership and ordering, relevant settings and limits,
and what the checks establish. Substantial work also needs performance, failure
and maintenance detail. Small changes can update an existing section without
creating another standalone report.

The developer must reconcile affected controls, configuration, README/index and
baseline status, then add a dated ledger entry linking the detailed explanation
and evidence. An evidence JSON or terse append-only note alone is insufficient.
The completion review checks links, source facts and contradictions, and keeps
unverified behaviour visible. This is an instruction for project work, not an
automated claim that prose quality can be guaranteed by a test.

The rule lives inside the active native repository so it is versioned and
discovered when working there. The project skill also points to it for tasks
starting from the parent mirror. The synced parent instructions and read-only
`sources/` were not modified.

## Verification and boundaries

Local Markdown destinations were checked across the current guides and
historical technical reports; no section-anchor links were present. The two anonymized conversation files
retain deliberately redacted path placeholders; those are archive content, not
repairable current file links, and were left unchanged. The complete index
covers every documentation file. Exact check counts, identities and preservation
results are recorded in
[the audit evidence (reference)](HISTORICAL-REFERENCES.md#ref-bd528ee01d74).

The CTest catalogue contains 97 tests. The recorded receiver evidence reports
97 passes and agrees with the current binary hash; this audit did not rerun the
suite, GPU tests or gameplay. It made no new visual acceptance claim. The native
executable, live INI, saved control file, tracked source, configuration template
and conversation archives were checked for unintended changes.

The G-Police skill was updated separately from the repository. Its previous
contents are retained in `local/documentation-audit-20261102/` for recovery.
No remote, publication, deployment or retired Wine/DLL change was performed.
