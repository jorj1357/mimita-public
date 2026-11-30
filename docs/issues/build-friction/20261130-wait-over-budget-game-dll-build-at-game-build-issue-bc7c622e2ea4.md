# issue-bc7c622e2ea4: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Context

### 2026-11-30T06:47:17.875Z — build-wait-reviewer

related_build: game-dll-20261130T062824239169Z-a61df0

## Review (review-probe)

### 2026-11-30T06:48:25.197Z — build-wait-reviewer

Reviewer: build-wait-reviewer

probe

## Review (true-positive-real-build; flat 60s budget below declared 240-300s and real 74-335s; attempt failed on world-shader.cpp compile error; reason/build_id/journal/wake-latency defects already tracked; no code fix at wait layer)

### 2026-11-30T06:49:34.022Z — build-wait-reviewer

Reviewer: build-wait-reviewer

﻿Bounded independent review of issue-bc7c622e2ea4 (wait occurrence game-dll-build:2026-11-30T06:28:24.230Z). Read-only: no source edited, no build/test/run started, no proof claimed. Reviewer wake-3c34aa289085. (The earlier "review-probe" row on this issue is a CLI wiring check, not a substantive verdict; this entry is the review.)

OBSERVED (durable artifacts)
- Issue record matches the waited event: kind=game-dll-build, stage=game_build, elapsed=60.003s, budget=60.0s, started_utc=2026-11-30T06:28:24.230Z, generation=931, source_generation=85, request_ids=[2026-11-30T06:16:25.764Z-302eaba9:mode3:game].
- The wait matched a real in-flight attempt game-dll-20261130T062824239169Z-a61df0 (gen 931, source_generation 85, revision 440f34b9...). Artifacts: .dev/build-timings/game-dll-20261130T062824239169Z-a61df0.json/.jsonl/.resource.json.
- Attempt started 06:28:24.239Z (9 ms after the wait clock), compile phase 114.227s, then build.failed at 06:30:25.031Z elapsed 120.776s, failed_phase=compile, exit_code=1, error="compile failed: 1 file(s) in 114.214s" with src/render/world-shader.cpp:15:5: error: 'r' has not been declared in applyNeutralUniforms. The 60s budget fired ~54s before the build reached its (failing) end; not a stalled worker and not a detector false positive.
- Attached build notes declared expected_seconds 240 (note 1a3c6b82b21d, anim-preview-actor) and 300 (note 21210d2aee4e, rocketsim-parity). The flat 60s wait budget is ~1/4-1/5 of the declared expected build time, so a normal build for these notes must cross it.
- Resource sample (direct observation, a61df0.resource.jsonl): 121 samples over 120.809s on a 12-logical-CPU host, mean host CPU 71.83%, peak 97.44%, min available memory 276,828,160 B (~264 MiB); worker banner jobs=5, cpu=33.33%, ram_mb=3066.1. Unavailable (unknown, not zero): matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal-aligned live-mode/workload metrics. Build-vs-concurrent-workload causation is inference only.
- The world-shader.cpp compile error was transient: the next attempt game-dll-20261130T063141916159Z-d8140e (gen 935) compiled src/render/world-shader.cpp and published at 06:32:55.944Z, so this was not a persistent build break.

ACCEPTANCE
- Present: wait_id, stage, reason, elapsed, budget, build_id, generation, source_generation, request_ids, evidence. Exactly one issue exists for this wait_id (record_wait_incident dedups by wait_id) and exactly one reviewer wake was queued for it (agent-wake wake-3c34aa289085 queued 06:29:24.621Z).
- Two record defects reproduced on this occurrence and already tracked elsewhere (not re-filed): (1) reason is a mid-JSON truncated tail of a [GAME_FILE] progress line ("91.474,\"build_attempt_id\":...") rather than a readable stage -> issue-6e08d89b55e3; (2) build_id=2026-11-30T06:28:22.944840Z is the prior published artifact, not the in-flight attempt, and the record generation 931 differs from generation 933 inside the reason fragment -> issue-7d3dcfd7433b.
- Proof gap: no dev-loop.wait.over_budget / wait.reviewer-wake journal row exists for this wait_id in any run journal under logs/2026-11-30. The logged daemon run 20261130_030312 ends 05:36:19.970Z and the next logged run starts at ~06:34; this wait falls in the inter-run gap. Missing sample is unknown, not zero -> issue-6e2d7b91e7d9. Durable evidence is the issue record, agent-wake events, and build-timings files.
- Wake dispatch: wake-3c34aa289085 was queued once at 06:29:24.621Z, claimed by the codex adapter 06:29:33.218Z (pid 9752), then retried to opencode at 06:32:43.479Z and 06:34:46.850Z and finally launched 06:34:48.141Z. Single queued wake, but ~5 min late dispatch -> tracked on issue-84c584957e65.

RECURRENCE
- This is one of several same-budget waits today: issue-e6f6fd819ff3 (05:30, build 334.5s), this one (06:28, attempt failed after 120.8s), issue-4e4b48de2dc4 (06:31, 74.0s successful build), plus issue-0e50c0a1a408 and others. All share the flat 60s budget below real (74-335s) and declared (240-300s) build times, confirming the issue's own "noisy wait policy could duplicate friction issues" risk. Canonical budget/dedupe work stays on issue-7d3dcfd7433b (owner launch-latency-investigation; currently inactive) and umbrella issue-d220df93f7cb; not duplicated here.

NOT DONE / SMALLEST NEXT CHECK
- No code change: the wait budget and reason/build_id capture live in devscripts/dev-loop.py and devscripts/build_friction.py, which are shared build/dev-loop authority. Raising/parameterizing the budget per stage, emitting at most one over-budget record per build_attempt_id, and fixing reason/build_id capture must be claimed separately.
- Smallest useful next check for the fix owner: derive the wait budget from the attached build note expected_seconds (or suppress the over-budget record while compile TUs are still completing and the attempt is under its declared expected_seconds), capture build_attempt_id plus a human reason, then run one multi-TU rebuild and confirm at most one over-budget record with the correct attempt id and a readable reason.

CONFIDENCE: high on the journal/timing lines above (direct file references); medium on "budget alone drives recurrence" because other daemon runs were not sampled.

Resource gap for this attempt is recorded once on issue-b9edd402e658 (gap_key build-resource-sampling:game-dll-20261130T062824239169Z-a61df0).
