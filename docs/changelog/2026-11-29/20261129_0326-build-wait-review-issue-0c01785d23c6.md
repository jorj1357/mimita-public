# Issue-0c01785d23c6 Build-Wait Review

# Task

- Task ID: review build/test wait issue-0c01785d23c6 (wake-53134fbc17e8)
- Owner: build-wait-reviewer
- Focus: game-dll-build wait at game_build, elapsed 60.189s, wait_id game-dll-build:2026-11-29T02:57:10.048Z
- Summary: Reviewed the issue, run 20261129_005539 dev-loop journal, the pinned attempt timing/resource summary, and the agent-wake lifecycle. Appended review (verdict `pass`) to issue-0c01785d23c6 and one reason/identity occurrence to issue-6e08d89b55e3. No source, build, runtime, or fix was performed.
- Status: REVIEW_RECORDED_OPEN (issue state `in_review`)
- Date, time, timezone: 2026-11-29T03:26:00Z

# Pre-existing changes

- The shared checkout already contained other agents' uncommitted source and docs edits. This session edited no source and reverted nothing.
- Files created by this session: this changelog. The append-only review and occurrence were written through `agent-coord.py`.

# Requested behavior

Review the over-budget game-DLL wait, inspect the issue and dev-loop journal, complete any missing issue fields, and append the review and evidence. If the wait recurs, add the occurrence instead of creating a duplicate issue. Report a code fix with evidence and claim it separately rather than editing another agent's files.

# Findings

- Wait record complete: issue-0c01785d23c6, wait_id `game-dll-build:2026-11-29T02:57:10.048Z`, stage `game_build`, elapsed 60.189s vs budget 60.0s, request `2026-11-29T02:57:09.842Z-05a26110:mode3:game`. Run 20261129_005539 `logs/2026-11-29/20261129_005539/dev-loop/events.jsonl`: `dev-loop.wait.reviewer-wake` line 387 and `dev-loop.wait.over_budget` line 388. Reproduction, expected behavior, acceptance, paths, and proof expectation are all present; no missing field.
- Reviewer wake queued exactly once: `.dev/agent-wake/events.jsonl` `wake.queued` 02:58:11.264Z; `wake.claimed` adapter=codex 02:58:17.433Z; `wake.launched` codex pid 26364 02:58:17.471Z. The codex adapter exited without completing, so `wake.retry` selected opencode at 03:20:35.791Z and `wake.launched` opencode pid 24592 at 03:22:03.975Z (this session). The fallback retry is legitimate resilience, so the "queued exactly once" acceptance holds; the ~24 min gap before fallback is separate friction, not a duplicate wake.
- Ground-truth waited-on attempt (`.dev/build-timings/game-dll-20261129T025710088569Z-b5aec8.json`): attempt b5aec8, generation 868, completed 02:58:57.206Z, success=true. total_seconds 107.109 (compile 95.61s, link 2.656s, object_scan 1.704s, publish 0.328s, worker_total 101.625s). compiled 23, skipped 630, jobs 3; max per-TU queue_wait 81.046s (mean 42.161s); slowest TUs map-editor.cpp 24.191s, engine-tick-net.cpp 18.634s, engine-tick-camera.cpp 17.574s.
- Cause of the >60s wait (direct observation): shared-header fanout — 22 cache invalidations "dependency newer than object: src/vehicles/vehicle-system.h" plus 3 "missing or invalid dependency file"; `changed_paths=[]`, so the trigger was that header, not a .cpp. With only 23 TUs the per-TU queue wait (81s) nearly equals the 95.6s compile phase, i.e. the 3-job worker pool was starved. `postmortem.why_missing=true` (no build-note `--why` for this attempt).
- Confirmed record defects (not fixed, already owned): (1) evidence.reason is a mid-JSON tail `59984.0,"build_attempt_id":...` rather than a readable stage — issue-6e08d89b55e3, `dev-loop.py:3130 detail=line.rstrip()[-240:]`, set `:3160`, read `:3912`; (2) evidence.build_id=2026-11-29T00:39:01.809092Z (== `.dev/state.json` latest_successful_build_id, ~2h18m stale) and generation=867 (previous publish) while the in-flight attempt was generation 868 — same tech-debt thread.
- Recurrence (run 20261129_005539): 5 game-dll-build/game_build waits over 60s — 01:01:59 60.895s, 01:15:53 61.128s, 02:38:10 60.979s, 02:57:10 60.189s, 03:21:00 60.438s. Each is a distinct wait_id and therefore a distinct issue by design (`build_friction._wait_issue` keys on wait_id); no duplicate issue created for this occurrence.
- Resource gap: `.dev/build-timings/game-dll-20261129T025710088569Z-b5aec8.resource.json` reports unavailable matched_prebuild_resource_baseline, host_commit_charge_and_limit, and journal_aligned_live_mode_workload_and_frame_tick_metrics — the exact class already appended to umbrella issue-136d4553ff92 (e.g. daily-review 2026-11-29T01:45:48Z plus the 01:07 build-wait-review ask). Not re-reported to avoid duplicate chatter.

# Specification alignment

- Followed AGENTS.md gates 0b/0c/0d/4: read coordination state, appended evidence to the existing wait issue and its existing tech-debt owner instead of opening a duplicate, kept build evidence separate from runtime proof, and made no source or build change. Did not start a build/compiler/dev-loop.
- No file leased by another agent was edited; `devscripts/dev-loop.py` budget/detail policy and `devscripts/build_friction.py` dedup policy are shared authority and were not changed.

# Exact implementation changes

- None. Append-only issue review (verdict `pass`) on issue-0c01785d23c6 and one occurrence suggestion on issue-6e08d89b55e3.
- No new umbrella suggestion was added: the fixed-60s-budget, per-occurrence-dedup, and reason/identity asks are already on issue-136d4553ff92 (notably issue-review-sweeper 2026-11-29T01:30:22Z and build-wait-reviewer 01:07:10Z), so another entry would be duplicate chatter.

# Validation

- Build status: no build requested; no compiler, worker, dev-loop, or second loop invoked.
- Evidence read: `issue show`/`observe`/`readiness`, run 20261129_005539 `events.jsonl` (wait.over_budget, wait.reviewer-wake, duplicate lines 387/508), `.dev/agent-wake/events.jsonl` (queued/claimed/launched/retry for wake-53134fbc17e8), `.dev/build-timings/game-dll-20261129T025710088569Z-b5aec8.json`, and `.dev/state.json`.
- Review artifact: issue-0c01785d23c6 state now `in_review`, verdict `pass`.
- Cross-link: issue-6e08d89b55e3 (reason slice + stale identity), issue-136d4553ff92 (umbrella, existing).

# Measured evidence

- Wait: elapsed 60.189s, budget 60.0s, timed from 2026-11-29T02:57:10.048Z.
- Attempt: generation 868 (attempt b5aec8), success=true, compile 95.61s, link 2.656s, total 107.109s, compiled 23, skipped 630, jobs 3, queue_wait_max 81.046s.
- Resources: mean host CPU 58.09%, peak 89.5%, min available memory 618.5 MiB, 98 samples @1s.
- Wake: wake-53134fbc17e8 queued once 2026-11-29T02:58:11.264Z; codex launch pid 26364 then opencode fallback pid 24592 (this session).
- Recurrence: 5 over-budget game-dll-build waits in run 20261129_005539.

# Limits

- The reason-slice and stale-identity defects are reported to issue-6e08d89b55e3 and not fixed; `devscripts/dev-loop.py` is shared build infrastructure and a fix needs an explicit claim and the normal build-approval rules.
- No runtime or gameplay proof is claimed. The build published successfully; the review relies on the dev-loop build journal, timing sidecar, resource sidecar, and wake events.
- Causal attribution of the 107s duration to header fanout is direct (cache invalidation reasons + compiled TU list); attribution of the 24 min fallback gap to a codex adapter exit is inferred from the `wake.retry` reason text, not independently timed.
