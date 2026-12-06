# Documentation policy

Documentation must explain the actual implementation in enough depth for a
person to understand, maintain and test it without reading the task conversation.
This is a project requirement requested on 2026-11-02 and enforced as a working
instruction by [AGENTS.md](../AGENTS.md). Updating documentation is part of
completing the work, not an optional follow-up.

## Where information belongs

The [documentation index](README.md) routes readers to the relevant subject.
[NATIVE-BASELINE.md](NATIVE-BASELINE.md) answers what currently works and what is
still limited. A feature guide explains how the current feature works. Dated
reports preserve an experiment or implementation milestone, including failures
and exact evidence. [DEVELOPMENT.md](DEVELOPMENT.md) is the chronological ledger;
it links these documents rather than serving as the only implementation manual.

For example, [SHADOWS.md](SHADOWS.md) describes today's shadow system, while
[SHADOW-OPTIMIZATION-20261102.md](SHADOW-OPTIMIZATION-20261102.md) preserves the
measurements from the optimization change. Updating the current guide must not
change that older report's binary hash or convert its historical limitations
into claims about a later build.

| Change | Documents to review and update when affected |
| --- | --- |
| Renderer or shadows | Current feature guide, ENGINE-ARCHITECTURE, NATIVE-RENDERER, NATIVE-BASELINE, TESTING, dated evidence report |
| Controls or shortcuts | CAMERA-TOOLS or MOD-CONTROLS, KEYBOARD-CONFIG reservation rules, NATIVE-CONFIG, TESTING and relevant feature guide |
| Setting, default or persistence | NATIVE-CONFIG, feature guide, template comments and CONFIG-PERSISTENCE where applicable; distinguish parser fallback from the shipped template and current user file |
| Build, integration or dependencies | README, BUILD-REPRODUCIBILITY, architecture/source integration notes and relevant test procedure |
| Portability assumption | WINDOWS-PORT-NOTES and the feature guide; Linux success must not become a Windows test claim |
| Investigation or rejected approach | Dated report with observations, hypothesis, experiment and outcome; current guide only where the evidence changes established understanding |
| New guide or changed status | Documentation index, baseline and affected incoming links |

Not every change needs a new document. Prefer improving the existing guide.
Create a dated report when exact experiment history, substantial implementation
detail or a reproducible evidence package merits its own record.

## What an implementation explanation must cover

Start with the user's problem and the resulting behaviour. A concrete example
is often more useful than a list of function names. Then explain how information
moves through the system: who creates it, who transforms it, who owns it, and
when it is consumed or released. Include source paths and function names beside
the explanation so a maintainer can find the relevant code.

For substantial work, cover the following subjects in an order that reads well:

1. **Behaviour and scope.** What triggers the feature, what the user sees, which
   modes and objects participate, and what remains unsupported.
2. **Reasoning.** The established cause of the problem, the reason for the
   chosen approach, and any consequential tradeoff. Distinguish confirmed causes
   from plausible explanations that have not been reproduced.
3. **Implementation.** The data flow, source integration points, algorithms,
   ordering and ownership. Explain coordinates, units, bounds, caches and
   invalidation when they matter. Identify CPU and GPU responsibilities for
   rendering changes.
4. **Operation and failure.** Settings, controls, persistence, defaults, fallback
   behaviour, allocation/capacity handling and useful diagnostics. Explain what
   a failure looks like rather than merely naming an error counter.
5. **Validation.** The checks actually performed and where evidence is kept,
   including build identity, relevant settings, expected result and any failures.
   Separate unit/original-code comparisons, GPU fixtures, private gameplay,
   user visual reports and broad acceptance.
6. **Maintenance.** Known limitations, performance scope, portability, a concrete
   rollback route where relevant, and the next unresolved question.

Scale this to the work. A minor hotkey change does not need a new architecture
essay, but it does need the current mapping, collision/reservation policy,
affected instructions and honest verification. A subsystem change cannot be
documented by writing only “97 tests pass; see JSON.”

## Readable prose and precise claims

Use familiar words and complete sentences. Explain a technical term when it
first matters: a “receiver” is a surface that can carry a shadow, for example.
Use tables for mappings and diagrams for flows that benefit from them. Leave
spaces between words and quantities: “128 cache entries,” not “128entries.”
Addresses and hashes support the explanation; they must not replace it.

Label dated snapshots explicitly. “Current user profile as checked on
2026-11-02” and “parser fallback when the key is absent” can legitimately have
different values. Do not use “default” for both. A benchmark must identify what
it times and what it excludes; a CPU preparation improvement is not a measured
whole-game frame-rate improvement.

Preserve provenance. User screenshots can establish a visible defect without
establishing its cause. A controlled regression can establish a mechanism
without reproducing the user's exact camera angle. State both facts plainly.
Do not rerun a disruptive test just to refresh a documentation timestamp.

## Completion review

Before committing or reporting completion, compare the explanation with the
final source and configuration. Check current keys and settings, entry-point
status, test names/counts, capacity values, failure paths and source pointers.
Check relative Markdown links from the file containing them, including the
index and new cross-references. Read the edited sections as prose, not just a
diff, to catch contradictory paragraphs and unexplained shorthand.

When a feature supersedes older behaviour, put a short status notice near the
top of the older guide and link the replacement. Keep the original experiment
body, timestamps, counts and outcomes intact. Conversation archives and synced
reference sources must not be rewritten to make history agree with the present.

Finish with a dated development entry explaining the result and linking the
current guide and evidence. The final user response should identify the useful
documentation and any material validation limit. A paused task needs a readable
checkpoint describing what is done, what is unverified and what must happen next.
