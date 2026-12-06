# issue-03aa8feba569: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed)

### 2026-12-06T20:34:50.438Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake-23ea9e4f99dd), 2026-12-06T20:34Z. Scope: this issue only.

OBSERVED (direct)
1. Wait recorded exactly once. logs/2026-12-06/20261206_190303/dev-loop/events.jsonl line 1300 `dev-loop.wait.over_budget` at 20:18:17.805Z: wait_id `game-dll-build:2026-12-06T20:16:57.033Z`, kind game-dll-build, stage game_build, elapsed 60.44s, budget 60.0s, started_utc 20:16:57.033Z, request_ids `[build-request-b2f3291af6f9]`, build_id `2026-12-06T19:03:00.569282Z`, generation 1076, source_generation 23, created=true. Issue created 20:17:57.775Z. (Journal since pruned; quoted rows captured at review time.)
2. Exactly one reviewer wake is queued for this wait occurrence: line 1299 `dev-loop.wait.reviewer-wake` at 20:18:17.805Z with wake-23ea9e4f99dd, queued=true. `.dev/agent-wake/requests/wake-23ea9e4f99dd.json` is the only wake request referencing this issue, and no other issue or wake references this wait_id.
3. Not a stalled build. Attempt `game-dll-20261206T201657362131Z-1882c2` (request b2f3291af6f9, revision ed88beb4) succeeded and published generation 1077 at 20:20:35.489Z: total 218.146s (compile 143.028s, link 22.231s, object_scan 27.208s, publish 2.795s, worker_total 205.321s, queue_wait_max 11.521s; 3 compiled / 728 skipped of 730). Slowest TUs: server-npcs.cpp 123.241s, physical-entity.cpp 68.44s, module-identity-provider.cpp 19.11s. Build note expected 240s; attempt was 21.854s under.
4. Resource-constrained, not idle. Postmortem resource: mean host CPU 98.15%, peak 100%, minimum available RAM 358.1MB (12 logical CPUs). Worker capacity oscillated 1->2 (20:18:12Z, 2746.6MB) ->1 (20:18:43Z, 1652.2MB) with reason `host_saturated_aggressive_jobs`. This build's resource-sampling gap key `build-resource-sampling:game-dll-20261206T201657362131Z-1882c2` is already recorded on issue-ca5eb16d9e21 and issue-9e89c73e5209; not duplicated here.
5. Wake dispatch was late. `.dev/agent-wake/events.jsonl`: wake.queued 20:17:58.491Z; codex claimed 20:18:17.662Z and launched 20:18:17.766Z (pid 17748); wake.retry to opencode 20:22:05.375Z ("stale launched request recovered by scheduler"); opencode adapter selected 20:25:37.870Z, claimed 20:25:37.873Z, launched 20:25:37.893Z (pid 3892); session identified 20:25:48.710Z. Request attempts=2. Queue-to-final-launch 459.4s (~7m39s), above the <=5 min target. Occurrence appended to issue-84c584957e65.
6. Acceptance is met: wait_id, stage, reason, elapsed, build_id, request_ids and evidence JSON are present; run_id is not part of the wait schema; one wake was queued exactly once. `issue readiness`: ready, missing [], score 10.
7. Identity defects (known class, not new): build_id is the prior EXE artifact (19:03), generation 1076 is the previously published generation while the waited-on attempt produced 1077, stage is the literal `game_build` rather than the active sub-stage, and the in-flight attempt id is absent from the evidence (reason carries only revision). This matches the existing findings on issue-7d3dcfd7433b.

INFERENCE / UNCERTAINTY
- The flat 60s budget is well below this workload's envelope: a successful build took 218.146s (expected 240s) on a saturated 12-CPU host. The 60.44s crossing happened during compile, so it is a structural false positive, not evidence of a stuck worker. The spec documents 60s (docs/specs/dev-loop/change-to-evidence-latency.md:122-127), so this is working as designed; the budget value remains an open question (docs/specs/dev-loop/agent-build-queue.md:363). Recurrence: 14 `Wait over budget: game-dll-build at game_build` issue docs created 2026-12-06; 87 open wait issues among the first 100 build-friction rows.
- I did not verify why the codex process produced no session; only that the request was retried to opencode and two wake.launched rows exist for one wake.queued.

CONTRARY EVIDENCE
- If the 60s budget is deliberately a "look at every long build" probe, this record is informational and no fix is warranted for the budget itself.

NEXT DISCRIMINATING CHECK
- On issue-7d3dcfd7433b, decide between a stage/progress-gated budget and class-issue consolidation. Metric target: game-dll-build wait issues per day from 14 to <=1, while a non-progressing build still files within 60s.
- On issue-84c584957e65: detect the codex adapter exit and launch the fallback immediately; target queue-to-session <=5 min.

PROOF STATE
- proof_expectation ("Dev-loop wait event plus the issue record and reviewer wake record") is met by items 1-2. No runtime/gameplay proof claimed. No source edited; no build started. Issue left open.
