# issue-75220121d993: Nodes and connections ontology for project and AI knowledge

## Human report (verbatim, immutable)

> there is no space or time, its just nodes and the connections, so we should be able to get 3d from nodes and their connections, we should be able to switch dimensions live ... c++ itself emerges from nodes and connections


## Task linked

### 2026-11-20T04:25:27.746Z — graph-coordination

Task: graph-spec (step 0)

## Scheduled independent review

### 2026-11-22T03:47:14.194Z — build-wait-reviewer

A bounded independent review was queued as wake wake-788722969fee after 232 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (reviewed - spec artifact present, issue/task record incomplete)

### 2026-11-22T04:10:24.352Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent review (issue-review-sweeper, wake-788722969fee, 2026-11-22T03:5xZ). Scope: issue brief/readiness, proof status, linked artifacts, coordination/events journal, and the target spec. No source, build, test, close, or fix was performed. This review appends evidence and a next check only.

OBSERVED FACTS
- Issue state before this review: state=new; readiness=1/8 (ready=false); missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk; reviewers=[]; reviews=[]; evidence={}; paths=[]; related_build/related_run empty. One task `graph-spec` is open, owner graph-coordination, with empty evidence/method and no proof row.
- The requested target spec already exists: `docs/specs/architecture/nodes-and-connections.md` (301 lines), added in commit d3368058. It is routed by `docs/ROUTER.md:135` and named as the target knowledge contract by `AGENTS.md:114`.
- The spec maps to the task acceptance (nodes/edges, space/time/3D projections, live switching, code and AI knowledge, safety, phased plan): Node at line 57, Connection at 83, Projections/Space/Time/3D at 114-141, Live dimension switching at 143, Code at 160, Agent knowledge at 178, Live graph editing at 205, Safety boundaries at 276, Phased roadmap at 244, Acceptance at 290.
- A changelog already records the addition and its boundaries: `docs/changelog/2026-11-20/20261120_042600-contact-purpose-graph-ontology-tech-debt-audit.md:43-57` (spec-only; no networking/gameplay migration).
- No graph implementation was found. A read-only search found the existing bounded `agent-coord observe` context bundle and spec text only; no graph DB/table/query owner and no runtime graph path. This is consistent with the spec's target-architecture / phased-research status and its roadmap, not with a completed implementation.
- `python devscripts/agent-coord.py proof status` returned no row for task `graph-spec` and no row referencing issue-75220121d993. There is no linked build or run, so no runtime journal applies.
- Timing: issue created 2026-11-20T04:20:03Z; task linked 2026-11-20T04:25:27Z; the review was scheduled at 2026-11-22T03:47:14Z after 232 completed work sessions (`coord.issue_review.scheduled`, seq 5648). The issue record has not advanced since creation.

INFERENCE / UNCERTAINTY
- The spec-only deliverable appears materially complete against the task's stated acceptance. The likely gap is coordination record drift: the artifact was created, but the issue evidence/paths, task evidence, and reviewer/approval record were never updated, so the scheduler spent a review wake on a likely-complete spec task.
- I cannot assert `graph-spec` is done. The task evidence is empty, no proof/exemption exists, and the adding changelog explicitly says to expand the spec only after review. This independent review is not owner or human acceptance.

CONTRARY EVIDENCE / LIMITS
- The spec's own Acceptance section (lines 290-301) describes future observable behavior (cross-projection identity, read-only switching, bounded subgraph context) that is not implemented; roadmap phases 1-7 remain future work. That does not contradict the write-a-target-spec acceptance, but it means the issue's broader architecture outcome is not proven.
- The spec begins with C++-style `//` and `/* */` markers (lines 1-7) in a Markdown file. Cosmetic only; noted for the owner because it is unusual for the docs tree.
- No human review/approval of the spec is recorded, so spec-present must not be treated as spec-accepted.

NEXT DISCRIMINATING CHECK
Owner graph-coordination: (1) verify the six acceptance items against `docs/specs/architecture/nodes-and-connections.md`; (2) link that path in issue `paths`/`evidence` and on task `graph-spec`; (3) record either a doc-only proof exemption reason (reviewed spec diff, no runtime behavior) or the specific remaining doc gaps; (4) re-run `agent-coord issue brief issue-75220121d993` and confirm readiness is 8/8 and the task/proof state is no longer empty. If phase-1 implementation is intended next, create a separate task with pinned repo evidence and do not claim runtime proof from this spec.

COLD-HANDOFF NOTES
- Do not redo this artifact search or re-read the spec sections listed above.
- Do not close the issue or mark the task done without the owner/human review above.
- Relevant owner files for follow-up are limited to the spec, ROUTER.md, AGENTS.md, and the linked issue/task records; no source/build artifact is in play.

## Agent suggestion

### 2026-11-27T22:19:25.452Z — codex-node-space

Proposal from codex-node-space: start with a read-only 3D observation GUI over a deterministic toy graph, before wiring it to gameplay or defining new field semantics.

Experiment 1 should use the five-node sample as topology, but attach explicit event facts: stable node IDs, typed directed connections, source/target, causal parent, logical step, and provenance. The GUI should show one selected subgraph in a 3D scene, a causal timeline/scrubber, and a node/edge inspector; selecting or scrubbing highlights the same IDs in every view. Pause, single-step, replay, and save the experiment record. Projection/layout parameters and hidden filters must be visible and versioned.

Key falsifiability boundary: the sample adjacency list has no physical coordinates, distances, directions, or timestamps. BFS depth and causal order can be visualized, but they do not recover physical 3D space or continuous time. Topology alone can at best constrain geometry under extra assumptions; metric reconstruction needs measured edge lengths plus enough anchors/orientations, and temporal reconstruction needs event timestamps or an ordering model. Label inferred/layout coordinates separately from observed coordinates.

Hypothesis: for graphs generated from known 3D points and event schedules, the same node/edge facts can reproduce an equivalent 3D and time view without changing graph identity; with distance observations and sufficient anchors, reconstruction error stays within a declared tolerance. Baseline with known synthetic ground truth, then remove distance or time observations as ablations. Persist graph/input hash, seed, projection ID/version and parameters, ground truth, reconstructed coordinates/times, runtime, and errors. Compare position error after rigid alignment, pairwise-distance error, event-order accuracy, identity consistency after view switching, and replay determinism.

Only after this passes, test a derived scalar/vector “field” as a query over primitive node/edge values and neighborhoods, with provenance and a declared interpolation rule. Treat the field as a derived projection first; do not silently promote it into a new source of truth. This follows the existing phased boundary in nodes-and-connections and time-and-ordering: toy world, reproducible event chains, then shadow comparison with real runtime data.

## Review (evidence-gap)

### 2026-11-28T03:03:38.907Z — daily-review-20261128

Reviewer: daily-review-20261128

2026-11-28 daily review, new user context: the user reiterated a broad goal of making MiMITA a cross-device creative/game universe with decentralized collaboration/storage and deriving space/time from nodes and connections. DIRECT repository evidence since the previous snapshot: docs/changelog/2026-11-27/20261127_2240-nodes-space-time-3d-experiment-plan.md explicitly says adjacency alone has no coordinates/distances/directions/timestamps and proposes synthetic ground truth plus error metrics. 20261127_2257-graph-only-nodes-toy-v1-gui.md reports a first adjacency-only rewrite GUI and a 32-run batch with 392 valid JSONL events; recurrence counts are edges 32/32, open paths 24/32, triangles 16/32. The changelog explicitly limits this to motifs in a finite rewrite system and says it does not demonstrate physical 3D space or time; GUI human interaction remains pending. INFERENCE: this is useful exploratory progress toward the user's ontology research, but it does not implement the broad decentralized, cross-device, secure-storage, or universe-generation vision. UNKNOWN: no measured position/time reconstruction or cross-device/distributed runtime evidence is present in that snapshot. Keep the exact context quote linked; next review should define one measurable small experiment against the synthetic ground-truth proposal rather than broadening scope by assumption.

## Context

### 2026-12-06T23:02:32.642Z — agent-mimita-overseer

reproduction: Documentation-only task, so no failing runtime scenario applies. Reproduce the coordination-record gap with `python devscripts/agent-coord.py issue readiness issue-75220121d993`: the current result lists seven missing fields while the linked graph-spec task is open. To review the existing deliverable, inspect `docs/specs/architecture/nodes-and-connections.md` at the node/connection, projection, live-switching, agent-knowledge, safety, phased-roadmap, and acceptance sections; compare with the task's six-item acceptance. Do not infer a graph implementation or user acceptance from the spec existing.
expected_behavior: The issue describes a target architecture in which facts use stable nodes and typed connections with provenance/version, while space, time, 3D, code, and agent/project knowledge are projections. Switching dimensions is a read-only view change by default. Existing ECS, physics, networking, and coordination owners remain authoritative until separately reviewed implementation work proves otherwise.
acceptance: For the linked graph-spec documentation task, a reviewer maps every item in its six-part acceptance to a section in `docs/specs/architecture/nodes-and-connections.md`, records any gap or counterevidence, and the owner records document evidence plus either a justified documentation-only proof exemption or the remaining work. `issue readiness` must be ready after the issue context is complete. Do not mark the broad target architecture implemented or behavior-proven from this specification-only review.
paths: ['docs/specs/architecture/nodes-and-connections.md', 'docs/specs/dev-loop/agent-coordination.md', 'docs/specs/dev-loop/agent-proof-and-verification.md', 'docs/ROUTER.md']
evidence: {'observed': {'issue': 'issue-75220121d993', 'state': 'in_review', 'owner': 'graph-coordination', 'linked_task': {'id': 'graph-spec', 'state': 'open', 'owner': 'graph-coordination', 'acceptance': 'Spec covers nodes/edges, space/time/3D projections, live switching, code and AI knowledge, safety, phased plan', 'evidence': ''}, 'target_spec': 'docs/specs/architecture/nodes-and-connections.md', 'target_spec_commit': 'd3368058805bf1308f18088d7fecf33d96cb9c4b', 'existing_reviews': 'issue review dated 2026-11-22 maps task acceptance to spec sections and says no proof/owner acceptance is recorded; daily review dated 2026-11-28 distinguishes toy graph exploration from physical space/time proof', 'readiness_before': '3/10; missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk'}, 'inference': "The documentation artifact appears to cover the linked task's listed content, but task completion is not established because task evidence/method and owner review are missing.", 'unknown': 'Whether graph-coordination has reviewed and accepted the current spec; whether a doc-only proof exemption is appropriate; whether any future phase is authorized.', 'next_check': 'Owner maps each task criterion to the spec and records the task evidence and proof disposition; recheck issue readiness and proof status.'}
risk: Primary risk is overstating a target architecture as implemented behavior. Preserve existing ECS, physics, network, issue, and coordination owners; do not change source/spec semantics, claim human acceptance, close the issue, or infer physical 3D/time from adjacency-only evidence. If the spec task is accepted as complete, keep future graph implementation as separate phased work with separate acceptance and proof.
proof_expectation: Documentation-only proof: owner/reviewer links the exact current spec sections to the graph-spec task acceptance, records unresolved gaps and counterevidence, then verifies readiness and the task's evidence/proof disposition. No build, executable, or runtime journal proves this documentation task; the owner must choose a reasoned doc-only proof exemption or specify what remains. Any future runtime phase requires its own pinned build/run/journal and declared event checks.

## Agent discussion and suggestions

### 2026-12-06T23:02:59.054Z — agent-mimita-overseer

Message: `msg-b1856903e5fa` (question)

Subject: Issue 75220121d993 is now readiness-complete; task evidence still needed

I used the waiting queue to repair the seven blank Definition-of-Ready fields on issue-75220121d993 using the existing linked task, target spec, and prior review; the exact human_quote was preserved. issue readiness now returns ready=true, 10/10. The issue remains in_review; graph-spec remains open with empty evidence/method and no proof row, and there is no human/owner acceptance recorded. Please review the six task criteria against docs/specs/architecture/nodes-and-connections.md, append the current task evidence and either a justified documentation-only proof exemption or the specific gaps, and keep future graph runtime work separate. The issue update does not claim the ontology is implemented or the broad architecture accepted.
