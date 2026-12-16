# Stage 3 independent specification audit prompt

**Status:** EXECUTED 2026-12-15 by reviewer identity
`opencode-creative-platform-stage3-review`; findings/corrections/verdict and
implementation readiness are recorded in
[`2026-12-15-creative-platform-stage3-review-findings.md`](2026-12-15-creative-platform-stage3-review-findings.md)
(APPROVE_WITH_CORRECTIONS; all recorded corrections applied; no product
implementation/build/runtime/Gate 1/Gate 2 claim). The prompt text below remains
the reproducible review contract.

**Prepared:** 2026-12-15 by `opencode-creative-platform-audit` for the creative
platform / video editor program.
**Executed:** 2026-12-15 by `opencode-creative-platform-stage3-review`; see
`docs/investigations/2026-12-15-creative-platform-stage3-review-findings.md`.

## You are the independent reviewer

You are a separate coding agent with no participation in the investigation that
produced this package. Your job is to **actively attempt to disprove** the
completeness and correctness of the implementation specification. Do not merely
summarize, applaud, or approve the original investigation. Find counterexamples,
missing execution paths, overlooked reusable implementations, unnecessary work,
false claims, licensing/security problems, bad ordering, and verification that
could pass while the product is broken.

You may inspect the repository freely (read-only source/spec analysis; you may
run read-only search and non-build validation commands). Do not implement product
features, do not request builds, do not edit source, and do not rewrite the
original audit into a new narrative. Produce a review with durable, evidenced
corrections. If the host workflow lets you append to the tracker issue, append
one finding per issue-suggestion entry and link the durable review document.

## Inputs to review

- User prompt (authoritative assignment, Stages 1–2):
  `C:\Users\guita\OneDrive\Desktop\porm.txt` (2052 lines). If unavailable on
  your machine, treat the summary in the master investigation as the claim set
  to verify, and say so.
- **Investigated commit:** `53c5b2fbfb4019b790f942aeec583992dc4e3b4e`
  (`codex/creative-studio` branch). The working tree already contained
  unrelated uncommitted edits, including
  `docs/specs/creator-tools/{creator-studio,mimita-daw,video-editor}.md`,
  `docs/specs/creators/image-editor.md`, other specs, source files, and issue
  docs. Confirm what is current now; do not assume the baseline is clean.
- Durable investigation and ledger:
  - `docs/investigations/2026-12-15-creative-platform-investigation.md`
  - `docs/investigations/2026-12-15-creative-platform-capability-matrix.json`
- Proposed architecture spec (DRAFT):
  - `docs/specs/creator-tools/creative-platform-architecture.md`
- Master parent issue and dependency-linked child issues created by this
  investigation. Find them from `docs/issues/README.md` / the ledger
  `issue_mapping` and inspect their generated docs under `docs/issues/`.
- Existing specifications and issues cited by the package. Read them directly;
  never accept a quoted line as true without opening the file.

## What to check (required audit dimensions)

For every finding, classify it under one or more:

1. **Missing requirements** — compare the full user prompt section by section
   (§0–§49, including the 28 required issue contents, 7 capability
   classifications, 20+ ledger fields, event/assertion/negative/mutation/
   fault/convergence/Gate sections, completion-report fields) against the
   package. Find requirements that are absent, weakened, silently narrowed, or
   only mentioned in chat.
2. **Incorrect assumptions / false claims** — verify every cited
   `path:symbol:line`, symbol existence, caller, event name, test name, status
   classification, count, and claim of absence. Re-run searches and open source
   files. Check that `MISSING` is not merely unsearched, and that `IMPLEMENTED`
   or `VERIFIED` is not a declaration/placeholder/config/GUI button/spec claim.
   In particular inspect the `src/live-code/*` references in
   `docs/specs/live-collaboration/live-collaboration.md` against the actual tree.
3. **Unnecessary implementations / overdesign** — identify proposals that build
   a parallel system where an existing owner already exists or where a smaller
   general mechanism covers the concrete applications. Challenge every new
   layer, packet, registry, store, event family, job system, collaboration
   algorithm, or native binding. Demand concrete beneficiaries.
4. **Overlooked existing capabilities** — search independent roots (`src`,
   `config`, `shaders`, `devscripts`, `docs`, `tools`, `external`, `include`,
   `website`, `coordinator-server`) for owners the investigation missed:
   PostFX, replay editor/exporter, video project store, world project store,
   GUI layout/widgets, host worker/job bridge, clipboard/window bridges,
   notifications, terminal registry, Luau host/runtime/code editor,
   collaboration packets, avatar/mod transfers, account/auth, scenario runner,
   perf gates, world edit sessions, map editor gizmos, animation/replay camera
   systems. Verify with exact evidence.
5. **Better external implementations / licensing** — check the external reuse
   table against upstream facts where reachable. Verify license compatibility
   with MiMITA's MIT license and each library's transitive licenses (e.g.
   GPL/LGPL/MPL and FFmpeg build flags, Blender GPL, aubio GPL, MLT LGPL,
   Yjs/Automerge MIT, OpenFX, Syncthing MPL). Flag any recommendation that
   would introduce incompatible code or an unverified license claim. Identify
   missed better candidates only with specific evidence.
6. **Security problems** — scrutinize Lua sandbox/permission defaults (for
   example current empty capability list = allow all), path traversal and
   untrusted project/archive handling, remote capability discovery/execution,
   script transfer versus execution authorization, shader/effect execution,
   quotas/DoS, authentication/authorization, room-code privacy, encrypted
   transport gaps, asset hash-versus-safety confusion, and host migration
   split-brain/rollback attacks.
7. **Architectural duplication / spec contradictions** — find two owners for
   one visible quantity, event family, store, identity, permission model,
   project format, undo model, time base, or transport path. Check the
   contradictions listed in the investigation (`.mproj` universal vs separate
   stores; default visibility private vs public; undo models; Lua vs Luau and
   reviewed bindings; duplicate/raw specs; unowned gaps) and look for more.
8. **Incorrect dependency ordering** — test the dependency graph and
   leverage ordering for cycles, impossible prerequisites, missing prerequisites
   (e.g. verification/capability registry before operations, licensing decision
   before codec/library integration, replay capture before composed editing,
   admin/auth before remote permissions), and work that should be parallel.
   Confirm every child issue prerequisite exists and points the right way.
9. **Weak verification criteria** — verify every capability has observable
   state assertions, not just "function invoked/success event". Check event
   contracts specify exact existing naming/envelope, emitter location, required
   and optional fields, correlation IDs, ordering, multiplicity, time bounds,
   must-appear and must-not-appear conditions. Check assertions include
   observed/expected data, comparison, tolerance and justification, time window,
   failure behavior. Check that negative events are independently observable
   and that absence of an error is not used as proof. Check regression tests
   specify stable IDs, initial state, inputs/actions, expected/prohibited events,
   expected state, resource bounds, cleanup, reproducibility. Check mutation
   tests identify an intentional break, expected rejecting assertion, actual
   result/evidence, and restoration. Check whether existing infra (scenario
   runner, `perf-goal-gate.py --self-test`, network trace tests) is reused
   rather than duplicated.
10. **Tests that could pass despite broken functionality** — construct
    adversarial cases: duplicate operation applied twice, unauthorized op
    accepted, stale base accepted, dropped operation not detected, keyframe
    wrong value/time/interpolation, undo of another author's operation,
    unknown/missing event tolerated, corrupted asset marked verified, partial
    sync claimed complete, render completion emitted for invalid/missing file,
    stale host accepting authority, two hosts claiming canon, partition
    producing silent divergence, setup events satisfying experiment assertions,
    client journal substituting for server journal, FPS/tick averages hiding
    overruns. State which assertion/test in the package would reject each; if
    none would, that is a high-severity finding.
11. **Traceability** — verify every product requirement maps to capability(ies)
    and to issue acceptance/proof; every required capability maps to
    implementation work and verification; no orphaned requirement or
    unverified capability is hidden. Check ledger JSON parses, IDs resolve,
    source locations exist, statuses agree with evidence, and issue fields
    match the ledger/issue docs. Count classifications from the ledger and
    compare with the completion report.
12. **Process requirements** — check that Stages 3–6 were not falsely claimed;
    no product implementation, build, Gate 1/Gate 2, or human acceptance was
    claimed; Stage 3 prompt exists but is marked prepared-only; pre-existing
    uncommitted work is preserved; coordination/ownership/validation requirements
    from AGENTS.md are reflected without inventing authority.

## Required method

- Work from the repository, not from the investigation's prose. Run searches
  with recursive tools (`rg` / recursive grep) and read source/spec lines around
  each citation. Do not use a non-recursive directory search as proof of absence.
- Perform at least these independent checks and record commands/results:
  1. Enumerate every capability whose status is `VERIFIED` or `IMPLEMENTED`
     and verify source + evidence exists; downgrade unsupported ones.
  2. Enumerate every `MISSING` capability and run searches over `src`,
     `config`, `docs`, `devscripts`, `shaders`, `tools`, `external`, `include`
     for its action key, consumer symbol, proof event, and a positive control.
  3. Reconcile the user prompt's section list against the master document and
     issue acceptance; record any section or bullet with no owning requirement.
  4. Validate ledger JSON and cross-links; run read-only repository checks that
     do not build or launch the game.
  5. Inspect existing scenario definitions and test infrastructure to verify
     the claimed assertion gaps and proposed reuse (e.g. whether ordered-event,
     cross-event, causal, tolerance, assertion_id support has since landed).
  6. Check the dependency graph for cycles/missing nodes and that each child
     issue's dependency IDs exist and match the graph.
- For external claims, pin the exact upstream repository/version/commit and
  license file you consulted; if network access fails, mark the claim
  unverified rather than repeating it.

## Findings format (durable output required)

Create a new durable review document (suggested:
`docs/investigations/2026-12-15-creative-platform-stage3-review-findings.md`,
or the host's review-document convention) and append product corrections to the
relevant tracker issue(s). Every finding must include:

- Finding ID (`S3-001`, …), severity (`blocker|high|medium|low`), category.
- Exact claim or omission challenged, with its location in the investigation,
  ledger, spec, or issue.
- Independent repository evidence: commands and results, `path:symbol:line`
  references, URLs for external evidence, or explicit "could not verify".
- Why the package is wrong or insufficient; a concrete counterexample or
  adversarial scenario where applicable.
- Required correction (what to add/remove/change in docs/ledger/spec/issues),
  and whether it changes classification, ordering, dependencies, events, tests,
  or acceptance.
- For items checked and found correct, a short verification log (not only
  findings), so reviewers can see coverage.
- A final verdict: `APPROVE_WITH_CORRECTIONS` or `REJECT`, with the list of
  blockers that must be fixed before Stage 4 implementation.
- A count summary by category/severity and confirmation that reviewer made no
  product implementation/build/human-acceptance claim.

Do not manufacture findings to appear thorough. Do not accept claims without
evidence. Do not silently edit the original investigation to hide findings:
corrections are append-only/follow-up or are applied by the owning agent after
review, with the review trail preserved.
