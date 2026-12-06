# issue-696255068248: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed)

### 2026-12-06T18:42:37.177Z — build-wait-reviewer

Reviewer: build-wait-reviewer

REVIEW (build-wait-reviewer) - over-budget wait CONFIRMED; the wait was genuine (488s attempt), but its evidence carries a stale build identity and no run id, and the 60s budget also fires on routine builds. No source edit, no fix claimed.

VERIFIED THIS OCCURRENCE
- Journal logs/2026-12-06/20261206_170635/dev-loop/events.jsonl lines 717-718: dev-loop.wait.reviewer-wake (DEV_RUNTIME_4d44175522b24d349857afaeb259e428) at 2026-12-06T18:05:21.441Z and dev-loop.wait.over_budget (DEV_RUNTIME_b454ee9358cc4e0ebd09baeb2d361dd7) at 18:05:21.442Z.
- Wait: wait_id game-dll-build:2026-12-06T18:04:09.789Z, kind game-dll-build, stage game_build, elapsed 60.084s, budget 60.0s, source_generation 30, request_ids [build-request-b3b169ac52d3], created=true -> issue-696255068248. Exactly one reviewer wake was queued for this wait_id (wake-93c81cfc9795; adapter codex at queue time, queued=true, launch_error empty).
- Correlated waited-on attempt (by start time, not by the evidence fields): game-dll-20261206T180410055904Z-492d1a, started 2026-12-06T18:04:10.055Z, completed 18:12:18.548Z, total 488.493s, success=false, failed_phase coherence_validation. Evidence: .dev/build-timings/game-dll-20261206T180410055904Z-492d1a.json (postmortem embedded; no game-generation.ready.postmortem because the attempt did not publish).
- Attempt cost: compile 430.957s, link 15.632s, object scan 23.696s, validation 1.767s, queue_wait_max 263.508s, queue_wait_mean 145.755s. Slowest TUs: music-manager.cpp 125.571s, vehicle-system.cpp 115.645s, projectile-simulation.cpp 97.58s, physical-entity.cpp 70.625s, server-projectiles.cpp 62.845s. Resource: mean host CPU 98.67%, peak 100%, min free memory 658.2MB.
- Failure: worker_error "source_changed_during_build: live source changed during build: src/engine/whole-game-entry.cpp (expected 17dedf8b6749 got 5b4dae4c9325)", plus server-projectiles.cpp, npc-navigation.cpp, npc-navigator.cpp, npc-navigator.h. The request (client-perf, issue-8bfc1ca56222) carried expected_seconds 180 from note b32118a0707f, so the attempt overran its own expectation by 308.493s (over-2x).

FIRST DIVERGENCE - wait evidence identity
- evidence.build_id = 2026-12-06T14:16:35.666221Z (the latest EXE artifact, dev-loop.py:3942 self.latest_build) and evidence.generation = 1067 (last published; the in-flight journal row at 18:05:39 records generation 1068), with no run_id. The attempt id game-dll-20261206T180410055904Z-492d1a appears nowhere in the wait record, so the wait cannot be attributed from its own fields. Same defect already recorded on issue-6e08d89b55e3 / issue-d2466e463a18 / issue-a1d83ebf2d8e; new occurrence, not a new issue.
- Unlike earlier occurrences, evidence.reason was readable here: "[GAME BUILD] revision=7126... sources=730 jobs=3 priority=below_normal cache=... seeded=0 policy=auto cpu=96.15 ram_mb=2417.5". The reason-tail defect did not recur.

BUDGET CALIBRATION (already tracked, not duplicated)
- The 60s WAIT_ISSUE_SECONDS (dev-loop.py:115-116) is below routine whole-game build cost: generation 1067 succeeded in 98.441s at 17:48:42 and its wait created issue-17c8dccd97f9 at 17:48:04. 91 wait-over-budget issues exist in the first 100 build-friction rows. For this occurrence the wait was genuine (488s attempt), but the hook cannot distinguish routine from pathological builds. This remains issue-9a4503f6ed68 (in_review, owner wake-proof-wait; proposed one-day MIMITA_WAIT_ISSUE_SECONDS=300 trial); no duplicate issue filed.

WAKE DELIVERY
- The wake request was created at 18:05:11 (log 2026-12-06T18-05-11.242Z-build-wait-reviewer.log) but claimed/launched at 18:35:03 (.dev/agent-wake/requests/wake-93c81cfc9795.json, attempts=2), about 29.9 minutes later. "Queued exactly once" holds; prompt delivery did not. Cross-link issue-6907072bb155.

INFERENCE AND UNCERTAINTY
- Direct: wait fired at 60.084s; the attempt ran 488.493s and failed coherence_validation with source_changed_during_build; one issue and one wake were created.
- Inference: the wait was not a false positive; it was a long, contended build invalidated by concurrent edits (CPU 100% / 658MB free supports contention). I cannot tell whether the coherence failure was caused by the long build or merely detected at its end, nor whether the stale daemon script hash seen in the same window (old 5beaea..., disk 8bbe...) affected the wait check. Unknown.
- A later attempt (18:14:58Z, 963.791s) also failed coherence_validation with source_changed_during_build, so the pattern recurs; that belongs to build/coordination follow-up, not this wait issue.

NEXT DISCRIMINATING CHECK
- After the identity fix, assert on the next over-budget wait that evidence.build_id starts with "game-dll-" and equals the in-flight attempt id, and that a run_id is present.
- Run the issue-9a4503f6ed68 300s trial for one day and count wait issues/day (target <=1 vs 5-6/day).
- For the 488s failed attempt, continue in issue-8bfc1ca56222 / issue-136d4553ff92 with the postmortem numbers above.
