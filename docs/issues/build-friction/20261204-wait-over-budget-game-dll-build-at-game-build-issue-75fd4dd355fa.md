# issue-75fd4dd355fa: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Context

### 2026-12-04T05:12:00.209Z — build-wait-reviewer

related_build: game-dll-20261204T045159958856Z-aa9249
related_run: 20261204_030120

## Review (confirmed-genuine-wait;not-stall;budget-below-declared-expectation;stale-identity;late-wake;duplicate-wait-class)

### 2026-12-04T05:13:38.090Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (bounded wake-2a398894f3c3). Read-only; no source/build/test/runtime change; nothing closed; no fix claimed.

VERDICT: confirmed-genuine-wait / healthy-progressing-build-not-a-stall / flat-60s-budget-below-declared-expectation / stale-wait-identity / late-reviewer-wake / duplicate-wait-class.

WAIT PROOF (present)
- logs/2026-12-04/20261204_030120/dev-loop/events.jsonl line 308: dev-loop.wait.reviewer-wake at 2026-12-04T04:53:02.759Z (queued=true, adapter=codex, wait_id game-dll-build:2026-12-04T04:51:59.872Z, issue-75fd4dd355fa).
- line 309: dev-loop.wait.over_budget at 04:53:02.761Z (created=true, elapsed 60.529s / budget 60.0s).
- Issue created 04:53:00.477Z, ~1.1s after the 60s crossing (~04:52:59.87Z). Both halves of the acceptance proof exist.

BUILD WAS REAL WORK, NOT A STALL
- In-flight attempt game-dll-20261204T045159958856Z-aa9249 (source_generation 56, request build-request-ad48c6190f41). Stages: manifest_snapshot 04:52:02.31-04:52:05.72; manifest_validation 04:52:06; source_snapshot 04:52:06.23-04:52:07.35; codegen 04:52:08-04:52:10.84; game-build.started 04:52:11.334; worker_started 04:52:12.598.
- At the crossing the two changed TUs were still compiling and then completed normally: vehicle-commands.cpp 131.502s (done 04:54:31.774Z) and vehicle-system.cpp 152.883s (done 04:54:53.414Z).
- Result: status ok, generation 1024, compiled 3 / skipped 663, total 180.637s (compile 155.303s, link 3.325s, object_scan 0.157s), published 04:55:01.321Z. Not hung; no failure.
- The build note itself set expected_seconds=240 (note 49691d7b6dc5, agent rl-freeplay-1to1); actual 180.637s was 58.6s UNDER the declared expectation. A flat 60s wait budget is therefore below the declared/normal duration for this workload and fires on healthy builds.

RESOURCE CONTEXT (observation vs inference)
- Postmortem resource for aa9249: mean host CPU 93.93%, peak 100%, minimum available memory 492 MB; worker capacity downscaled 3->2 at 04:52:20, 2->1 at 04:52:57, 1->2 at 04:54:12, 2->1 at 04:54:49 (reason host_saturated_aggressive_jobs).
- Direct observation: host was CPU-saturated during the build and the worker pool shrank. Inference only: this likely inflated the two TU compile times; no matched prebuild baseline is available (build_resource_gaps gap_key build-resource-sampling:game-dll-20261204T045159958856Z-aa9249 lists matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics as unavailable), so I do not claim host pressure caused the crossing.

IDENTITY DEFECT (recurred)
- Issue evidence: build_id=2026-12-03T23:03:43.407242Z, generation=1023 (last published build at wait time); no run_id. Actual in-flight attempt game-dll-20261204T045159958856Z-aa9249 published generation 1024. Root: dev-loop.check_wait_budget game-dll branch stores self.latest_build and self.game_build_generation, which are assigned only on completion. Set related_build/related_run on this issue to the real attempt/run as partial correction. Occurrence appended to issue-6e08d89b55e3.

WAKE DISPATCH (late; exactly-once queue held)
- wake-2a398894f3c3 queued 04:53:01.374Z (codex); claimed/launched 04:53:02.505/.562Z (pid 28648); then wake.retry 05:04:02.122Z ("stale launched request recovered by scheduler") adapter opencode; claimed/launched 05:04:04.032/.078Z (pid 27636). Queue-to-final-launch 662.70s (~11m02.7s) vs the <=300s target in issue-84c584957e65, and ~543s after the build was already ready at 04:55:01.321Z, so this review could not observe the wait live.
- Note: the dev-loop.wait.reviewer-wake launch_result string embeds the prior wake wake-a01f71716365 / issue-1b993fc06b5b and its 2026-12-04T04-36-34 log, so that field alone does not identify this wait's wake; the .dev/agent-wake journal does. Occurrence appended to issue-84c584957e65.

DUPLICATE-WAIT CLASS
- docs/issues/build-friction now holds 369 identical-title "Wait over budget: game-dll-build at game_build" files (8 created on 2026-12-04), because record_wait_incident dedupes only by per-attempt wait_id. This occurrence is one more in that class. The 60s flat budget plus per-attempt issue/wake policy is already tracked with a measurable target on issue-9a4503f6ed68 (2026-12-04T00:24:36Z proposal); not duplicated here; no new issue created.

ACCEPTANCE CHECK
- wait_id/stage/reason/elapsed/build/run IDs + evidence: present (build/run identity was stale, corrected via related_build/related_run). Exactly one reviewer wake queued for this wait occurrence: yes (wake-2a398894f3c3). Reviewer wake usable within a bounded time: no (662.7s).
- The issue's literal acceptance (issue created + reviewer wake queued) is met; the underlying friction (flat budget, stale identity, late wake, duplicate class) remains open and is tracked on the linked owners.

NEXT DISCRIMINATING CHECK
- On the next game-dll-build wait: confirm the evidence carries the in-flight build_attempt_id/generation and run_id, and that one reviewer wake launches to a usable adapter within <=300s. Do not close as fixed without owner/human review.
