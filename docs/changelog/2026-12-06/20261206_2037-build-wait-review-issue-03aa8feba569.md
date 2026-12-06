# Build-Wait Review of issue-03aa8feba569 (game-dll-build wait)

## Task

- Agent: build-wait-reviewer
- Wake: wake-23ea9e4f99dd, review of wait issue issue-03aa8feba569
- Focus: Wait over budget: game-dll-build at game_build (wait_id game-dll-build:2026-12-06T20:16:57.033Z)
- Summary: Reviewed the issue record, the dev-loop journal rows, the terminal attempt summary and postmortem, the wake request timeline, and the build-resource gap state. Appended one evidence-grounded review (verdict `confirmed`, review id 984) to issue-03aa8feba569, one late-wake occurrence to issue-84c584957e65, and one budget false-positive occurrence to issue-7d3dcfd7433b. No source, build, runtime, or fix was performed.
- Status: REVIEW_RECORDED_OPEN
- Date, time, timezone: 2026-12-06T20:37Z

## Pre-existing changes

- The shared checkout already contained other agents' uncommitted work, active leases, and running builds. This session edited no source and reverted nothing.
- Files created by this session: this changelog. The review and occurrence notes were written append-only through `agent-coord.py` into the issue docs.

## Findings

- Wait record: `logs/2026-12-06/20261206_190303/dev-loop/events.jsonl` line 1300 `dev-loop.wait.over_budget` at 2026-12-06T20:18:17.805Z, elapsed 60.44 s vs 60 s budget, stage game_build, wait_id game-dll-build:2026-12-06T20:16:57.033Z, request build-request-b2f3291af6f9, build_id 2026-12-06T19:03:00.569282Z, generation 1076, source_generation 23, `created:true`. Line 1299 has exactly one matching `dev-loop.wait.reviewer-wake` (wake-23ea9e4f99dd, queued true). The journal was pruned after review; the quoted rows were captured at review time.
- Exactly one issue and one wake exist for this wait_id: `.dev/agent-wake/requests/wake-23ea9e4f99dd.json` is the only wake request for issue-03aa8feba569, and no other issue doc references this wait_id.
- The waited-on attempt was real work, not a stall: `game-dll-20261206T201657362131Z-1882c2` succeeded and published generation 1077 at 20:20:35.489Z, total 218.146 s (compile 143.028, link 22.231, object_scan 27.208, publish 2.795, worker_total 205.321, queue_wait_max 11.521; 3 compiled / 728 skipped of 730). Slowest TUs: server-npcs.cpp 123.241 s, physical-entity.cpp 68.44 s, module-identity-provider.cpp 19.11 s. The build note expected 240 s, so the attempt was 21.854 s under.
- Host was saturated: postmortem resource mean CPU 98.15%, peak 100%, minimum available RAM 358.1 MB on 12 logical CPUs; worker capacity moved 1->2->1 with reason `host_saturated_aggressive_jobs`. The `build-resource-sampling:game-dll-20261206T201657362131Z-1882c2` gap key was already recorded on issue-ca5eb16d9e21 and issue-9e89c73e5209 and was not duplicated.
- Wake dispatch was late: wake.queued 20:17:58.491Z; codex claimed/launched 20:18:17.662Z/20:18:17.766Z (pid 17748) but no session appeared; wake.retry to opencode 20:22:05.375Z ("stale launched request recovered by scheduler"); opencode claimed/launched 20:25:37.873Z/20:25:37.893Z (pid 3892); session identified 20:25:48.710Z. Request attempts=2; queue-to-final-launch 459.4 s (~7m39s), above the <=5 min target.
- Evidence-identity gaps reproduced (known class): build_id is the prior EXE artifact, generation 1076 is the previously published generation while the attempt produced 1077, stage is the literal `game_build`, and the in-flight attempt id is absent from the evidence (the reason carries only the revision).
- Acceptance is met: wait_id, stage, reason, elapsed, build_id, request_ids, and evidence JSON are present; run_id is not part of the wait schema; the reviewer wake was queued exactly once. `issue readiness`: ready, missing [], score 10.
- Recurrence: 14 `Wait over budget: game-dll-build at game_build` issue docs were created on 2026-12-06; 87 open wait issues appear among the first 100 build-friction rows.

## Specification alignment

- Followed AGENTS.md gates 0b/0c/0d/4: reviewed coordination state, appended to existing issues instead of creating duplicates, kept build evidence separate from behavior proof, and made no source or build change.
- No file leased by another agent was edited. No compiler, build.py, module worker, or second dev-loop was invoked. The 60 s wait budget is documented (docs/specs/dev-loop/change-to-evidence-latency.md:122-127) and its value remains an open question (docs/specs/dev-loop/agent-build-queue.md:363); it is shared authority and was not changed.

## Exact implementation changes

- None. One append-only issue review (issue-03aa8feba569, review id 984) and two append-only occurrence notes (issue-84c584957e65, issue-7d3dcfd7433b).

## Decision record

- Problem and observed evidence: the flat 60 s wait budget fired at 60.44 s on a build that succeeded in 218.146 s (expected 240 s) on a saturated host; the same title has 14 issues today. The reviewer wake for this wait took 459.4 s to launch because the codex primary adapter produced no session.
- Options considered: (a) treat the wait as a real stall and escalate the build - rejected because the attempt published successfully at 218.146 s with queue_wait_max 11.521 s; (b) edit the wait budget or dedupe code in dev-loop.py/build_friction.py - rejected as shared-authority scope not requested by this review task and not proven by one sample; (c) record a confirmed review plus occurrences on the existing budget and wake trackers - chosen.
- Chosen option and why: (c), because it preserves the append-only record, avoids duplicate tickets, and keeps causality claims honest given the missing resource baseline/workload alignment.
- Falsifiable check: after a stage/progress-gated budget decision, a progressing whole-game build should not file a wait issue while a non-progressing build still files within 60 s; the next over-budget wake should reach a session within 5 minutes if the codex exit is detected promptly.

## Validation

- Build status: no build requested; no compiler, worker, dev-loop, or second loop invoked.
- Evidence read: issue observe/readiness; dev-loop journal lines 1299/1300; attempt summary and postmortem `game-dll-20261206T201657362131Z-1882c2.json`; `build/game/current.json` and ready.json; `.dev/agent-wake/events.jsonl` rows for wake-23ea9e4f99dd; wake request record; `dev-loop.py --status --no-coord`; `agent-coord.py --json sync` brain_check.
- Review artifact: verdict `confirmed` on issue-03aa8feba569; occurrence notes on issue-84c584957e65 and issue-7d3dcfd7433b.

## Measured evidence

- Attempt 1882c2: success, generation 1077, total 218.146 s, compile 143.028 s, link 22.231 s, object_scan 27.208 s, queue_wait_max 11.521 s; note budget 240 s.
- Resource: 12 logical CPUs, mean host CPU 98.15%, peak 100%, minimum available RAM 358.1 MB.
- Wake: queued 20:17:58.491Z, codex launched 20:18:17.766Z, retry 20:22:05.375Z, opencode launched 20:25:37.893Z; 459.4 s queue-to-final-launch, 2 launches for 1 wake.

## Limits

- No runtime or behavior proof is claimed. Host saturation is associated with the long build but is not proven causal; matched prebuild baseline, host commit charge/limit, and journal-aligned workload/frame/tick metrics are unavailable.
- Why the codex adapter produced no session is unverified; only that the request was retried to opencode and two wake.launched rows exist for one wake.queued.
- The 60 s budget may be an intentional "look at every long build" probe; if so, this wait record is informational and no budget fix is warranted.
