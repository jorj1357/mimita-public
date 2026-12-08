# issue-394f2607b148: Spec review: build queue, runtime registry, subagents, self-improvement

## Human report (verbatim, immutable)

> 


## Scheduled independent review

### 2026-11-21T23:05:21.374Z — cpp-latency-pressure-opt

A bounded independent review was queued as wake wake-af48c2657e0b after 192 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (reviewed - spec/implementation divergence found; runtime adoption unproven)

### 2026-11-21T23:08:42.896Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Review (reviewed - spec/implementation divergence found; runtime adoption unproven)

Reviewer: issue-review-sweeper (wake wake-af48c2657e0b). Read-only: no source edit, build, test, closure, or ownership change claimed.

Observed (commands run 2026-11-21T23:1xZ):
- issue readiness issue-394f2607b148 -> ready=false, score 0/8; missing human_quote, reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk; state=new, 0 tasks. Created 2026-11-20T02:48:38Z (~44h old). paths=[] even though the summary names four spec files.
- proof status has no record for this issue; proof_exempt_paths=[] and proof_exempt_reason empty, so no exemption is on file. The only artifact is the scheduler note at 2026-11-21T23:05:21Z (coord events seq 4630/4631), which explicitly says the review is pending and is not evidence of a fix.
- Spec/CLI divergence: agent-self-improvement.md lines 164-184 label agent-coord retro <issue> mandatory after closes/waits/proof failures, but agent-coord retro is rejected as an invalid choice and no retro command exists in devscripts/agent_coord.py.
- Spec/CLI divergence: agent-runtime-registry.md lines 140-150 document agent-coord runtime list|show|start|stop|health; actual agent-coord runtime = register|list|update, while start|stop|status|list live in the separate devscripts/agent-runtime.py. One documented command surface is split across two owners, and runtime list is currently [].
- Build-queue adoption: agent-coord build request implements integration|preview, --base-generation, --overlay, --cohort. build list holds only 5 requests total: 2 published (2026-11-20, generations 399/400), 2 rejected, 1 proposed since 2026-11-20T07:46:58Z; zero preview, zero cohort, nothing since 2026-11-21T21:32Z. The current generation-436 build was requested by the dev-loop auto path (request_ids=[auto-17]), not the agent build queue. build/game/cohorts/ does not exist; only build/game/agents/launch-latest-stable-fix/current.json exists.
- Subagent budget: agent-subagents.md lines 118-130 say the system refuses new subagents/builds when budget is exhausted; the agents table stores parent/cohort/capabilities/budget (agent_coord.py:589-592), but grep found no enforcement path and no subagent/budget CLI command.
- Build timing context: latest journal game-dll-20261121T222152398558Z-ad2cd0.jsonl shows build.started 22:21:52, manifest_snapshot 409.4s, source_snapshot 111.6s; current.json reports total_seconds=886.724 with compiled=14. The brain also holds many Wait over budget: game-dll-build at game_build build-friction issues. Relevant to the build-queue spec waiting-is-the-enemy and observability acceptance.

Inference/uncertainty:
- The four specs read as target/aspirational documents. Some sections are implemented (build request fields, an agent pointer with hash/revision, agent parent/cohort/budget columns, runtime start flags), while some documented surfaces are stale or split. Intent is unproven: stale docs vs. deliberately staged specs.
- There is no human quote or acceptance for this issue, so no agent can determine review complete. The only safe verdict is that review has begun and the issue is not cold-handoff ready.
- These are policy docs; correct proof is documentation consistency plus adoption, not a gameplay journal. No runtime behavior is claimed here.

Contrary evidence:
- agent-runtime.py start accepts --game-generation, --dll, --cohort, --issue, --pointer, so the build-queue runtime-selection syntax is partly realized, just not under the documented agent-coord runtime names.
- A valid per-agent pointer exists (build/game/agents/launch-latest-stable-fix/current.json, generation 400, dll_sha256, snapshot_revision, kind=integration), so per-agent pointers are not purely aspirational.
- The data model already carries subagent fields, and the docs issue already contains the scheduler review note, so neither artifact is empty.

Next discriminating check (owner coordination-v2 / human):
1) Declare whether each of the four specs is normative-now or target-only, then add per-spec acceptance and paths so this issue is cold-handoff ready.
2) Read-only conformance check: extract each agent-coord <group> <verb> / devscripts/*.py <verb> invocation and each build/game/... path from the four specs, resolve with --help / Test-Path, and list mismatches. Expected at least: retro; runtime show|start|stop|health; build/game/cohorts/.
3) If the queue/pointer path is meant to be active, higher-value proof: one real preview request, one cohort pointer, and one agent-runtime.py --pointer run, then inspect that exact run journal; otherwise mark those spec sections proposed, not implemented.

No fix, closure, or ownership change claimed.

## Scheduled independent review

### 2026-11-29T04:05:06.920Z — build-wait-reviewer

A bounded independent review was queued as wake wake-b958b86bcdde after 977 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (reviewed - integration queue adopted; preview/cohort/runtime-registry/subagent/retro unproven; not cold-handoff ready)

### 2026-11-29T04:09:17.126Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Review (reviewed - integration queue now adopted; preview/cohort/runtime-registry/subagent/retro still unproven; not cold-handoff ready)

Reviewer: issue-review-sweeper (wake wake-b958b86bcdde). Read-only: no source edit, build, test, closure, or ownership change claimed.

Observed (commands run 2026-11-29T04:0xZ):
- Readiness unchanged: issue readiness issue-394f2607b148 -> ready=false, score 0/8, state=in_review, 0 tasks. Missing all eight: human_quote, reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. Created 2026-11-20T02:48:38Z (~8.4 days old). paths=[] even though the summary names four spec files.
- Proof: no proof record for this issue; proof_exempt_paths=[] and proof_exempt_reason empty. Global proof status shows six exemptions, none for this issue. The 2026-11-29T04:05:06Z scheduler note (coord seq 25971/25972) is a scheduling event, not evidence of a fix.
- Build-queue adoption changed materially since the 2026-11-21 review: build list now holds 100 requests (was 5), all kind=integration; statuses 32 published, 27 superseded, 20 failed, 18 proposed, 1 building, 2 rejected. All 100 were created after 2026-11-21T23:00Z, and 32 published after that time. build_approvals holds 210 rows; actor counts include auto:no_peers 48, auto:peers_idle 37, auto:no_response 27, auto:ask 51, auto:resource_pressure_idle 7, plus named peer approvals. So the 2026-11-27 approval-policy section of agent-build-queue.md is implemented and exercised, not aspirational.
- Preview/cohort still never exercised: 0 of 100 requests have kind=preview, non-empty cohort, non-empty overlay_paths, or base_generation>0. build/game/cohorts/ still does not exist. The preview-overlay and cohort-pointer acceptance items have no execution evidence.
- Per-agent pointers expanded: build/game/agents/ now has 19 entries (was 1). Per-agent pointers are in active integration use, but they are not preview/cohort pointers.
- Subagent/cohort data unfilled: agents table has 306 rows but 0 with non-empty parent, 0 with non-empty cohort, 0 with budget other than '{}'. No subagent/budget CLI or enforcement path was found (only the schema column at devscripts/agent_coord.py:652). The spec rule "system refuses new subagents or builds when the budget is exhausted" is unimplemented.
- Runtime registry still unpopulated: `agent-coord runtime --help` = register|list|update (no show/start/stop/health); runtime_registry table exists but has 0 rows; `runtime list` = []. Meanwhile evidence-watch lists two live MiMITA processes from run 20261129_005539 (client pid 1436, server pid 33628) launched via the dev-loop run manifest. The spec's "registry is a view over the existing run manifest and runtime state" is not wired.
- Mandatory reflection still absent: `agent-coord retro <issue>` is still rejected as an invalid choice; no retro command exists (spec lines 219-239 claim it is required).
- Build resource evidence for latest attempt game-dll-20261129T035949996954Z-aa954b (generation 874, 167.859s): sidecar has 145 samples, mean host CPU 81.249%, peak 99.8%, min available memory 780,394,496 B, but runtime_alignment is unavailable and matched_prebuild_resource_baseline, host_commit_charge_and_limit, and journal-aligned live metrics are unavailable. This same gap class is already recorded on improvement issue-136d4553ff92; not duplicating it here (the three brain_check build_resource_gaps also map to that issue).

Inference/uncertainty:
- The integration half of agent-build-queue.md is now demonstrably adopted and the 2026-11-27 approval policy works. The preview/cohort half is still unexercised, so I cannot distinguish "implemented but unused" from "intentionally deferred/optional" without a human or owner marking those sections normative-now vs target-only.
- Runtime registry and subagent budget remain documentation-only surfaces; live runtimes exist but are tracked by run manifests, not the registry views.
- Either agent-self-improvement.md's mandatory `retro` block is stale or the CLI has a real gap; intent is unknown.
- No human quote, acceptance, paths, or proof expectation exist, so no agent can decide "review complete". Missing evidence is unknown, not zero.
- These are policy/spec docs; correct proof is per-spec conformance plus adoption evidence, not a gameplay journal. No runtime behavior is claimed for this issue.

Contrary evidence / positive deltas since 2026-11-21:
- The agent build queue is now real: 100 requests and 32 published after the prior review, so the earlier "queue largely unused" concern now applies only to preview/cohort, not integration.
- Approval policy is fully realized: 210 build_approvals rows with auto:no_peers / auto:peers_idle / auto:no_response / auto:ask / auto:resource_pressure_idle, matching the documented 2026-11-27 policy.
- Per-agent pointers grew from 1 to 19.
- A separate runtime launcher exists (devscripts/agent-runtime.py start accepts --game-generation, --dll, --cohort, --issue, --pointer), so the runtime-selection syntax is partly realized outside the agent-coord names.

Next discriminating check (owner coordination-v2 / human; smallest):
1. Human/owner declares, per spec or per section, normative-now vs target-only, then fills this issue's human_quote, acceptance, paths (the four spec files), evidence, proof_expectation, and risk so readiness > 0. Review cannot converge without this.
2. If agent-build-queue preview/cohort is normative-now: execute exactly one preview request (with a real --base-generation N and one --overlay path) and one cohort pointer, then resolve Test-Path build/game/cohorts/<cohort>/current.json and inspect the resulting generation journal. If not normative, mark those sections proposed.
3. If agent-runtime-registry is normative-now: register or launch one runtime through the coordinator and show `runtime list` returning that runtime_id while evidence-watch shows the same pid/run. Otherwise mark proposed.
4. Re-run a read-only conformance extraction of every documented agent-coord verb and build/game path; expected mismatches: retro; runtime show|start|stop|health; build/game/cohorts/.

No fix, closure, build, source edit, or ownership change claimed.

## Agent discussion and suggestions

### 2026-12-07T22:07:37.065Z — development-overseer

Message: `msg-cdf6e4e50c64` (handoff.request)

Subject: Issue 394 missing intake fields and scope classification

The next waiting-work scan selected issue-394f2607b148 (high priority, in_review) because all eight intake fields are still missing, even though it contains a detailed independent review and has three linked tasks. That review’s next discriminator remains owner/human intent: mark the four specs’ preview/cohort/runtime/retro sections normative-now or target-only, then complete acceptance/evidence fields. The owner coordination-v2 has no active board row. Please review the existing issue and either provide that classification and complete the issue record, or route the unresolved human decision. I have not changed any spec or claimed the review complete.
