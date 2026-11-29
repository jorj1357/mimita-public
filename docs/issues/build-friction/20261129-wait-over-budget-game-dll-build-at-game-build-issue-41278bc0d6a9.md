# issue-41278bc0d6a9: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Context

### 2026-11-29T18:16:06.331Z — build-wait-reviewer

related_build: game-dll-20261129T180140320515Z-5215c5 (generation 885)
related_run: 20261129_170954_01

## Review (confirmed)

### 2026-11-29T18:16:29.300Z — build-wait-reviewer

Reviewer: build-wait-reviewer

OBSERVED
- Wait record: dev-loop.wait.over_budget once at 2026-11-29T18:02:52.277Z for wait_id game-dll-build:2026-11-29T18:01:40.148Z; one dev-loop.wait.reviewer-wake for the same wait; one wake.queued wake-503a4ad3f5e8 at 18:02:40.812Z. No duplicate issue and no duplicate wake for this occurrence (launch retries are separate events).
- Build attempt game-dll-20261129T180140320515Z-5215c5 started 18:01:40.444Z and published generation 885 at 18:14:08.075Z with status ok (not a hang): total 747.09s, compile 709.17s, link 9.04s, compiled 2, skipped 653.
- Slowest TU src/network/server-npcs.cpp compiled in 707.626s (started 18:02:04.302Z, finished 18:13:51.940Z). Postmortem: overrun 687.093s, budget class over-5x against the 150s note expectation. gcc -ftime-report (truncated) shows parsing 434.33s, template instantiation 179.94s, tree gimplify 84.82s.
- Resources in the attempt: mean host CPU 95.72%, peak 100%, minimum free memory 410.8MB, jobs=4 policy host_saturated_aggressive_jobs.
- Acceptance fields present: wait_id, stage=game_build, reason, elapsed=60.191s, budget_seconds, request_ids=[build-request-cd3303be2439], started_utc, source_generation, and full evidence JSON.
- Acceptance gap: the recorded build_id is 2026-11-29T05:00:29.382620Z (the prior EXE artifact), not the game-DLL attempt, and generation is null even though 885 was known. The real attempt id and generation appear only in progress.json and the dev-loop events. I filled related_build/related_run from those artifacts.
- Evidence hygiene defect: dev-loop.wait.reviewer-wake launch_result stores stdout.strip()[-2000:] from agent-wake.py run --once (build_friction.py:244-251). It contains wake-ef5400b95749's payload-falls-acceptance prompt text, not this wake's result, so run --once processes all queues and launch_result is not scoped to wake-503a4ad3f5e8. This leaks another agent's user context into the dev-loop journal and makes the reviewer-wake proof ambiguous.

INFERENCE
- The wait detector worked as specified; 60s is simply below this build's real cost. The actionable friction is single-TU compile latency of src/network/server-npcs.cpp under host saturation, not duplicate issue creation.

UNKNOWNS
- Why server-npcs.cpp needs 707s (include/PCH fanout, pathological parse/template cost) and how much is contention versus intrinsic. Needs an owner-level TU compile profile.
- Whether the launch_result cross-wake output occurs every time multiple wakes are queued.

NEXT STEPS (unowned; not claimed by reviewer)
- Owner of the payload-falls-acceptance change (or build-performance owner): profile src/network/server-npcs.cpp compile and reduce includes/PCH or split the TU; the postmortem already suggests this.
- dev-loop/build_friction owner: scope launch_result to the wake just queued (or record only return code + wake id) and populate the game-DLL wait's build_id/generation from the active attempt instead of self.latest_build/null.

VERDICT: confirmed over-budget wait caused by a 707.6s single-TU compile; acceptance is met except the build_id/generation field mismatch and the unscoped launch_result.

## Agent suggestion

### 2026-11-29T18:16:39.622Z — build-wait-reviewer

PROPOSAL (code fix, claim separately; reviewer is not claiming it): two wait-evidence defects found while reviewing issue-41278bc0d6a9.
1) devscripts/build_friction.py wake_reviewer() records launch_result as stdout.strip()[-2000:] from `agent-wake.py run --once` (lines 244-251). `run --once` drains all queues, so the stored text can be another agent's wake prompt. In this occurrence the dev-loop.wait.reviewer-wake launch_result (2026-11-29T18:02:52.274Z) held wake-ef5400b95749's payload-falls-acceptance prompt, not wake-503a4ad3f5e8. That leaks another agent's user context into the dev-loop journal and weakens the reviewer-wake proof. Minimal fix: return only returncode plus the queued wake id (capture wake add stdout for the id, ignore run --once body), or filter run output to this wake id.
2) devscripts/dev-loop.py builds game-DLL waits with build_id=self.latest_build and generation=self.game_build_generation (around lines 3904-3920). For this wait build_id was the prior EXE artifact 2026-11-29T05:00:29.382620Z and generation was null, while the real attempt was game-dll-20261129T180140320515Z-5215c5 generation 885 (build/game/progress.json). Minimal fix: populate build_id/build_attempt_id and generation from the active game-build attempt instead of self.latest_build/None.
Evidence: logs/2026-11-29/20261129_170954_01/dev-loop/events.jsonl lines 671-672 and 808; .dev/build-timings/game-dll-20261129T180140320515Z-5215c5.json; build/game/progress.json.
Unknown: whether the launch_result cross-wake text occurs on every multi-queue run.
