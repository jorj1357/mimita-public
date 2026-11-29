# Independent bounded review of issue-394f2607b148

- Task ID: wake-b958b86bcdde
- Agent: issue-review-sweeper
- Focus: one read-only review of the "spec review: build queue, runtime registry, subagents, self-improvement" docs issue, its readiness/proof/linked artifacts, the current build queue and latest build journals, and a short process review
- Summary: Appended one independent review (review id 621, verdict `reviewed - integration queue adopted; preview/cohort/runtime-registry/subagent/retro unproven; not cold-handoff ready`) to `issue-394f2607b148`, and one process-improvement proposal to `issue-91e3384b219b`. No source edit, build request, test run, close, proof exemption, owner change, or fix claim.
- Status: complete (review only)
- Date, time, timezone: 2026-11-29T04:09Z, ISO 8601

# Pre-existing changes

- The shared checkout contains extensive pre-existing modifications from other agents and active generation-874 build/runtime work. This session edited no source, reverted nothing, and touched only issue records through `agent-coord.py`, coordination state, and this changelog. No compiler, `build.py`, module worker, second dev-loop, or game runtime was invoked.

# Requested behavior

Run one bounded independent review of `issue-394f2607b148`: inspect issue brief/readiness, proof status, linked artifacts, and the latest relevant journals; append one evidence-grounded review with observed facts, inference/uncertainty, contrary evidence, and a next discriminating check; then a short development-process review with one specific proposal to the best existing improvement issue (or none if unsupported). Do not edit source, build, close, or claim a fix.

# Specification alignment

- AGENTS.md gates 0b/0c/0d, 2, 3, 4: coordination begin/sync/observe; observations separated from inference; no compiler/build/second dev-loop in a review wake.
- `docs/specs/dev-loop/agent-self-improvement.md`: periodic evidence-backed review, observed vs inferred vs unknown, measurable process proposal, no self-approval.
- The four reviewed specs (`agent-build-queue.md`, `agent-runtime-registry.md`, `agent-subagents.md`, `agent-self-improvement.md`) are policy docs; correct proof is per-spec conformance plus adoption evidence, not a gameplay journal.

# Exact implementation changes

None. No source, specification, or configuration change.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/issues/docs/20261120-spec-review-build-queue-runtime-registry-subagen-issue-394f2607b148.md` | 1 review (id 74) + scheduling note | + review id 621 | required independent review record | remove only the appended review text |
| `docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md` | prior suggestions/discussion | + 1 process proposal | required process-improvement proposal | remove only the appended proposal text |
| `.dev/agent-coord/brain.db` | no review id 621 / no new suggestion | review id 621 + suggestion | coordination record | restore from backup if withdrawn |
| `docs/changelog/2026-11-29/20261129_0409-issue-394f2607b148-independent-review.md` | absent | new changelog | one changelog per repository-touching session | delete file |

# Contract / ABI changes

None.

# State / schema changes

- `issue_review` added review id 621 to `issue-394f2607b148` (state stays `in_review`, owner `coordination-v2` unchanged).
- One agent suggestion appended to `issue-91e3384b219b`; no ownership, task, or proof mutation.

# Diagnostics

- Readiness `issue-394f2607b148`: `ready=false`, score 0/8, state `in_review`, 0 tasks; missing human_quote, reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk; created 2026-11-20T02:48:38Z; `paths=[]` despite four named spec files.
- Proof: no record for this issue (`proof status` shows 6 global exemptions, none for it); `proof_exempt_paths=[]`, empty reason. Scheduler note 2026-11-29T04:05:06Z (seq 25971/25972) is not fix evidence.
- Build queue: 100 requests, **all `kind=integration`**; statuses 32 published, 27 superseded, 20 failed, 18 proposed, 1 building, 2 rejected. All 100 created after 2026-11-21T23:00Z; 32 published after it. 0 preview, 0 cohort, 0 overlay, 0 `base_generation>0`. `build/game/cohorts/` still absent.
- Per-agent pointers: `build/game/agents/` now has 19 entries (prior review saw 1).
- Build approvals: 210 rows; actors auto:no_peers 48, auto:peers_idle 37, auto:no_response 27, auto:ask 51, auto:resource_pressure_idle 7, plus named peers. The 2026-11-27 approval policy is implemented and exercised.
- Subagents/cohort: agents table 306 rows, 0 with parent, 0 with cohort, 0 with non-empty budget; no subagent/budget CLI or enforcement path (schema column only at `devscripts/agent_coord.py:652`).
- Runtime registry: `agent-coord runtime` = register|list|update (no show/start/stop/health); `runtime_registry` table 0 rows; `runtime list` = []. `evidence-watch list --json` shows 2 live MiMITA processes from run 20261129_005539 (client pid 1436, server pid 33628) launched via the dev-loop run manifest, not registered in the registry.
- `agent-coord retro` still rejected as an invalid choice; the mandatory-reflection CLI in the spec does not exist.
- Latest build attempt `game-dll-20261129T035949996954Z-aa954b` (gen 874, 167.859s): resource sidecar 145 samples, mean host CPU 81.249%, peak 99.8%, min available 780,394,496 B; runtime_alignment unavailable and matched_prebuild_resource_baseline / host_commit_charge_and_limit / journal-aligned live metrics unavailable. Same gap class already recorded on `issue-136d4553ff92`; not duplicated.

# Validation

- `agent-coord.py begin/sync/observe`; `issue brief`/`show`/`readiness`; `proof status`; `build list` (status/kind/cohort/overlay aggregation); `runtime list`/`runtime --help`; `issue --help`/`issue review --help`; `evidence-watch.py list --json`; read of the four spec docs and the issue doc; sqlite read of `build_approvals`, `agent_registry` (agents), and `runtime_registry`; read of `.dev/build-timings/game-dll-20261129T035949996954Z-aa954b` + `.resource.json`.
- `issue review` appended review id 621; `issue suggest` appended the process proposal.
- No compiler, build request, module worker, second dev-loop, or game runtime was invoked.

# Findings

1. The integration half of `agent-build-queue.md` is now genuinely adopted (100 requests, 32 published after 2026-11-21; 210 approval rows across auto policies), narrowing the prior "aspirational queue" concern to the preview/cohort subset.
2. Preview/cohort, the runtime registry, subagent budgets, and mandatory `retro` remain unexercised or unimplemented; the issue stays 0/8 readiness with no acceptance, so no agent can declare review complete.
3. The issue was re-reviewed after 977 sessions with no readiness change, repeating the same next check.

# Confidence

High on readiness, proof absence, build-queue composition, approval-row counts, registry emptiness, agents-field emptiness, missing `retro`, and build-resource sidecar values (direct reads/commands). Unknown: whether the spec authors intend preview/cohort/runtime-registry/subagents to be normative-now or target-only; missing samples are unknown, not zero.

# Proof

No proof claim. Read-only review; evidence is source-tier, coordination-DB-tier, and build-journal-tier. No behavior change introduced.

# Regression review

- Regression entry appended: no
- Why: no confirmed code change or fix; observations recorded on the issue.

# Human acceptance

- Visual, gameplay, multiplayer review: none (not applicable)
- Still unverified: preview build with only base+overlay, cohort pointer atomicity, runtime-registry view over live run manifests, subagent budget enforcement, and the `retro` command.

# Agent handoff context

- Owner: `coordination-v2`; human/owner decision needed on normative-now vs target-only per spec/section.
- Next exact step: fill this issue's human_quote/acceptance/paths (`docs/specs/dev-loop/agent-{build-queue,runtime-registry,subagents,self-improvement}.md`)/evidence/proof_expectation/risk so readiness > 0; then, if preview/cohort is normative, run exactly one preview request with a real `--base-generation` + one `--overlay` and one cohort pointer, and verify `build/game/cohorts/<cohort>/current.json` plus the generation journal. If runtime-registry is normative, register/launch one runtime and confirm `runtime list` matches an `evidence-watch` pid/run.
- What another agent should not redo: do not re-report the same missing-field/preview-zero gap as new; do not infer runtime-registry/subagent adoption from schema or docs alone; do not mark the issue review-complete without a human/owner acceptance decision.

# Automatic evidence

- Git status: shared dirty tree preserved; this session added one issue review, one agent suggestion, coordination DB changes, and this changelog.
- Build identity: gen 874 ready (unrelated to this issue; no build requested).
- Journal/artifact paths checked: `.dev/build-timings/game-dll-20261129T035949996954Z-aa954b.{json,resource.json}`, `.dev/agent-coord/brain.db`, `build/game/agents/`, `build/game/cohorts/` (absent).

# How to reverse

- Remove only the appended review (id 621) text from the `issue-394f2607b148` doc; do not rewrite prior text.
- Remove only the appended process proposal from `issue-91e3384b219b`; do not rewrite prior text.
- Restore `.dev/agent-coord/brain.db` from backup if either is withdrawn.
- Delete this changelog. No commit to revert.
