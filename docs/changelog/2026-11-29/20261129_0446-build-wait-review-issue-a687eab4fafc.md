# Issue-a687eab4fafc Build-Wait Review

# Task

- Task ID: review build/test wait issue-a687eab4fafc (wake-3cc843000007)
- Owner: build-wait-reviewer
- Focus: game-dll-build wait at game_build, elapsed 67.087s, wait_id game-dll-build:2026-11-29T04:30:29.913Z
- Summary: Reviewed the issue, run 20261129_005539 dev-loop journal, the pinned attempt timing/resource summary, and the agent-wake lifecycle. Appended review (verdict `pass`) to issue-a687eab4fafc, one reason/identity occurrence to issue-6e08d89b55e3, one build-resource-sampling gap to issue-b9edd402e658, and one build-stage evidence note to issue-136d4553ff92. No source, build, runtime, or fix was performed.
- Status: REVIEW_RECORDED_OPEN (issue state `in_review`)
- Date, time, timezone: 2026-11-29T04:46:00Z

# Pre-existing changes

- The shared checkout already contained other agents' uncommitted source and docs edits. This session edited no source and reverted nothing.
- Files created by this session: this changelog. The append-only review and occurrences were written through `agent-coord.py`.

# Requested behavior

Review the over-budget game-DLL wait, inspect the issue and dev-loop journal, complete any missing issue fields, and append the review and evidence. If the wait recurs, add the occurrence instead of creating a duplicate issue. Report a code fix with evidence and claim it separately rather than editing another agent's files.

# Findings

- Wait record complete: issue-a687eab4fafc, wait_id `game-dll-build:2026-11-29T04:30:29.913Z`, stage `game_build`, elapsed 67.087s vs budget 60.0s, request `2026-11-29T04:30:20.841Z-970e15f8:mode3:game`. Run 20261129_005539 `logs/2026-11-29/20261129_005539/dev-loop/events.jsonl`: `dev-loop.wait.reviewer-wake` line 907 and `dev-loop.wait.over_budget` line 908. Reproduction, expected behavior, acceptance, paths, and proof expectation all present; readiness missing=[].
- Reviewer wake queued exactly once: `.dev/agent-wake/events.jsonl` wake.queued wake-3cc843000007 04:31:38.321Z; wake.claimed adapter=codex 04:31:40.734Z; wake.launched codex pid 21368 04:31:40.790Z. The codex adapter exited without completing, so wake.retry selected opencode 04:36:33.408Z (~4m53s gap) and this session launched as opencode pid 27372 at 04:39:12.310Z. The fallback retry is legitimate resilience, so "queued exactly once" holds; the ~5 min gap is separate friction, not a duplicate wake.
- Ground-truth waited-on attempt (`.dev/build-timings/game-dll-20261129T043030143151Z-e1be59.json`): attempt e1be59, generation 880, completed 04:32:21.177Z, success=true. total_seconds 111.032 (worker_total 88.875; compile 77.265s, link 3.937s, object_scan 3.578s, publish 0.516s). compiled 5, skipped 650, jobs 3. Slowest TUs: vehicle-system.cpp 43.387s, weapon-commands.cpp 33.302s, player-animation.cpp 32.679s, animation-procedural-solver.cpp 16.416s. Phase wall: changed_source_preflight 43.453s, compile 33.828s, link 5.391s.
- Cause of the >60s wait (direct observation): changed_source_preflight used 43.4s before compile began, then 5 TUs compiled. Only 1 of 5 was the intended changed source (src/vehicles/vehicle-system.cpp); the other 4 were the generated module-identity-provider plus 3 cache invalidations — animation-procedural-solver.cpp and player-animation.cpp "missing or invalid dependency file", weapon-commands.cpp "dependency newer than object: src/entities/animation-procedural-solver.h". `changed_paths=[vehicle-system.cpp]`, `headers=[]`, so this was preflight plus dependency-file invalidation, not header fanout.
- Budget inconsistency: the build-note declared expected_seconds=120 and the postmortem shows overrun_seconds=-8.968 (class "under"); the build met its own declared expectation yet still produced a wait-friction issue because the wait budget is a flat 60s.
- Confirmed record defects (not fixed, already owned): (1) evidence.reason is a mid-JSON tail `64407.0,"build_attempt_id":...` — the last 240 chars of the seq-652 [GAME_FILE] module-identity-provider row at 04:31:34.748Z; issue-6e08d89b55e3, `dev-loop.py:3130 detail=line.rstrip()[-240:]`, set `:3160`, read `:3912`; (2) evidence.build_id=2026-11-29T00:39:01.809092Z (EXE artifact via self.latest_build) and generation=879 (previous publish) while the in-flight attempt was generation 880 — same tech-debt thread.
- Recurrence (run 20261129_005539): 11 distinct game-dll-build/game_build waits over 60s — 01:01:59, 01:15:53, 02:38:10, 02:57:10, 03:21:00, 03:35:51, 03:59:49, 04:04:39, 04:14:36, 04:30:29, 04:34:53. Each is a distinct wait_id and therefore a distinct issue by design (`build_friction._wait_issue` keys on wait_id); no duplicate issue created for this occurrence.
- Resource gap: `.dev/build-timings/game-dll-20261129T043030143151Z-e1be59.resource.json` status=captured, 89x1s samples, mean host CPU 77.647%, peak 100%, min available memory 58,621,952 B (55.9 MiB); unavailable matched_prebuild_resource_baseline, host_commit_charge_and_limit, and journal_aligned_live_mode_workload_and_frame_tick_metrics. No matched pre-build baseline, so host pressure is not claimed as the cause.

# Specification alignment

- Followed AGENTS.md gates 0b/0c/0d/4: read coordination state, appended evidence to the existing wait issue and its existing tech-debt/resource/stage owners instead of opening duplicates, kept build evidence separate from runtime proof, and made no source or build change. Did not start a build/compiler/dev-loop.
- No file leased by another agent was edited; `devscripts/dev-loop.py` budget/detail policy, `devscripts/build_friction.py` dedup policy, and the build sampler are shared authority and were not changed.

# Exact implementation changes

- None. Append-only issue review (verdict `pass`) on issue-a687eab4fafc; one occurrence on issue-6e08d89b55e3; one build-resource-sampling gap on issue-b9edd402e658; one build-stage evidence note on issue-136d4553ff92.
- No new issue was created: the reason/identity, fixed-60s-budget, preflight-stage, and resource-sampling classes already have owners in the existing issues above.

# Validation

- Build status: no build requested; no compiler, worker, dev-loop, or second loop invoked.
- Evidence read: `issue show`/`observe`/`readiness`/`sync brain_check`, run 20261129_005539 `events.jsonl` (game-build.started/file/result/ready, wait.reviewer-wake line 907, wait.over_budget line 908), `.dev/agent-wake/events.jsonl` (queued/claimed/launched/retry for wake-3cc843000007), `.dev/build-timings/game-dll-20261129T043030143151Z-e1be59.json` and `.resource.json`, and `.dev/state.json`.
- Review artifact: issue-a687eab4fafc state now `in_review`, verdict `pass` (review id 626).
- Cross-link: issue-6e08d89b55e3 (reason slice + stale identity), issue-b9edd402e658 (resource sampling ability), issue-136d4553ff92 (preflight/stage accounting), issue-c89d18d3b52b and issue-4ad4db42be02 (cache/freshness context).

# Measured evidence

- Wait: elapsed 67.087s, budget 60.0s, timed from 2026-11-29T04:30:29.913Z.
- Attempt: generation 880 (attempt e1be59), success=true, total 111.032s, compile 77.265s, link 3.937s, compiled 5, skipped 650, jobs 3, changed_source_preflight 43.453s.
- Resources: mean host CPU 77.647%, peak 100%, min available memory 58,621,952 B, 89 samples @1s.
- Wake: wake-3cc843000007 queued once 2026-11-29T04:31:38.321Z; codex launch pid 21368 then opencode fallback pid 27372 (this session).
- Recurrence: 11 over-budget game-dll-build waits in run 20261129_005539.

# Limits

- The reason-slice, stale-identity, preflight-stage, and resource-sampling items are reported to their existing issues and not fixed; `devscripts/dev-loop.py` is shared build infrastructure and a fix needs an explicit claim and the normal build-approval rules.
- No runtime or gameplay proof is claimed. The build published successfully; the review relies on the dev-loop build journal, timing sidecar, resource sidecar, and wake events.
- The 43.4s preflight is direct (phase duration + JSONL rows); why it is that long is unknown and left to issue-136d4553ff92. Host pressure is not claimed as the cause because there is no matched pre-build baseline.
