# issue-c4a9d9b01e03: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-15T05:23:13.406Z — opencode

<!-- user-context:ctx-992cc52802a0 -->
Context: `ctx-992cc52802a0`
Source reference: `ses_d87d85f52ffeSiBsjTaQNpv0Vr:msg_27827a101001LdGG1q4oXFBAKE`

> MiMITA agent-wake wake-5aafd7adedaa | agent build-wait-reviewer | issue issue-c4a9d9b01e03 | task: Review build/test wait issue issue-c4a9d9b01e03. The wait is game-dll-build at stage game_build, elapsed 60.86s, wait_id game-dll-build:2026-12-14T22:05:41.3... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-14T22-06-43.502Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-5aafd7adedaa
> Coordination agent: build-wait-reviewer
> Issue: issue-c4a9d9b01e03
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-c4a9d9b01e03 --agent build-wait-reviewer
> 
> The sync result includes a brain_check with your current issue and claimable work. Review it before acting. When you send, ask, or reply, review the returned brain_check; if the message discusses an issue, pass --issue <id> so the discussion is appended to that issue. Use `python devscripts/agent-coord.py issue suggest <id> "<suggestion>" --agent build-wait-reviewer` to append a standalone idea. Avoid duplicate issues and unrelated status notes. Claim work only when you choose to own it, using `python devscripts/agent-coord.py next --claim --agent build-wait-reviewer`.
> 
> Prior-mention recognition (required before asking the user to repeat a requirement):
>   - Use the latest user context in sync/brain_check to identify the request. Find the canonical issue by explicit ID or careful issue search, then read `issue brief <id> --cold`.
>   - The brief's user_context_recurrence gives the total distinct user messages linked to that issue and recent quote excerpts. This total is issue-wide; count only excerpts that refer to the same requirement.
>   - Same stable source_ref retries count once. Separate user messages count separately. Do not claim semantic matches when uncertain.
>   - Before replying, tell the user the confirmed number of matching mentions, cite the issue/context IDs, and state what is implemented and what proof is still missing. If the match is uncertain, say what you found and label the count uncertain instead of asking the user to repeat the request.
> 
> Evidence-gap review and collaboration:
>   - Review `brain_check.build_resource_gaps` and compare the issue's acceptance criteria with the evidence actually available. A missing sample is unknown, never zero.
>   - For each new gap_key, append one evidence-backed suggestion to the best existing issue (create a complete issue only if none fits), then use an issue-linked coordination message to ask the relevant agent to review the evidence and agree on the smallest useful next check. Check the issue for that gap_key first to prevent duplicate reports.
>   - If the gap blocks your current goal and a safe in-scope fix is clear, claim and implement it under normal ownership/build rules. Otherwise leave an explicit owner, next step, and unknowns; do not infer causes, auto-close issues, or self-approve runtime proof.
> 
> Do not invoke a compiler, build.py, a module worker, or a second dev-loop. The root dev-loop is the only builder. Use isolated test runs and the normal game commands. Inspect the exact run's events.jsonl for required and forbidden events. Report the first divergence, evidence, and confidence back to the issue. Follow AGENTS.md; edit code under normal ownership and build-approval rules. Commit only when the task or user asks.
> 
> Proof-first completion:
>   - Review `proof status` and your task's proof record before claiming completion.
>   - A build is not behavior proof. Use the exact pinned run journal and required events.
>   - If issue context is missing, run `issue readiness` and add the missing reproduction, expected behavior, acceptance, paths, or proof expectation with `issue context`.
>   - If you are waiting for a build/test, use `next --mode waiting` to take a missing-field, missing-evidence, stale-proof, or review-only task. Never edit a file leased by another agent.
>   - Do not close a behavior issue without proven integration/unit evidence or a reasoned exemption.
> 
> Requested work:
> Review build/test wait issue issue-c4a9d9b01e03. The wait is game-dll-build at stage game_build, elapsed 60.86s, wait_id game-dll-build:2026-12-14T22:05:41.335Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-15T05:37:09.306Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer
Wake: wake-5aafd7adedaa; session ses_d87d85f52ffeSiBsjTaQNpv0Vr
Review of wait occurrence game-dll-build:2026-12-14T22:05:41.335Z
Verdict: confirmed-with-open-defects. The wait was a real 60 s budget trigger during an active whole-game DLL build attempt game-dll-20261214T220542343960Z-611d74 that later failed compile (generation 1247 not published), not a stalled builder or false issue record. The issue record and the single queued reviewer wake exist. Open defects: stale build_id in evidence (EXE artifact id instead of DLL attempt id), missing dev-loop wait journal events for this occurrence, late/duplicate reviewer wake dispatch ~7 h 16 m 29 s with 214 request-file lock errors, and a flat 60 s budget that fired below the build note's own expected_seconds 110 s. Read-only review: no source/config edit, no build, no test run, no claim, no behavior proof claimed.

1) Acceptance check (issue-c4a9d9b01e03)
- MET: wait_id game-dll-build:2026-12-14T22:05:41.335Z; kind game-dll-build; stage game_build; elapsed_seconds 60.86 vs budget_seconds 60.0; started_utc 2026-12-14T22:05:41.335Z; request_ids [build-request-06eeb7f53be7]; paths devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py. Readiness ready=true score=10 missing=[]; reproduction/expected_behavior/acceptance/paths/proof_expectation are all present. Trigger time was ~2026-12-14T22:06:42.2Z.
- MET: exactly one reviewer wake is queued for this wait occurrence: wake-5aafd7adedaa, wake.queued 2026-12-14T22:06:43.505Z (agent build-wait-reviewer, issue issue-c4a9d9b01e03, condition manual); one request file .dev/agent-wake/requests/wake-5aafd7adedaa.json. Read-only SQL on .dev/agent-coord/brain.db returns exactly 1 issue whose evidence.wait_id matches this wait_id (issue-c4a9d9b01e03); no duplicate issue.
- PARTIAL (already tracked in issue-9a4503f6ed68): build identity in evidence is stale. evidence.build_id 2026-12-14T02:38:11.339880Z is the runtime EXE artifact_id of run 20261214_192338 (logs/2026-12-14/20261214_192338/run.json build_id 2026-12-14T02:38:11.339880Z:fe207293...; artifact_id 2026-12-14T02:38:11.339880Z), not the in-flight DLL attempt game-dll-20261214T220542343960Z-611d74. The actual attempt id appears only in the build-timings files, not in the wait evidence. evidence.generation 1247 matches the attempt generation 1247 (which failed and was not published); source_generation 37 matches the attempt. No run_id applies (build wait).
- OK for this occurrence: evidence.reason is the clean string "building whole-game revision 070067bb3457", not a mid-JSON tail; the raw-truncated-reason defect in issue-6e08d89b55e3 did not reproduce here.
- MISSING for this occurrence (already tracked in issue-6e2d7b91e7d9): no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists for this wait_id in any retained journal. Scanned all 22 events.jsonl files under logs/: only 2 dev-loop.wait hits exist, both in logs/2026-12-15/20261215_034100/dev-loop/events.jsonl for the later wait game-dll-build:2026-12-15T03:44:19.986Z/issue-d26c5dd08d8e. logs/2026-12-14 contains only run dir 20261214_192338 (server runtime only, no dev-loop/ directory). .dev/dev-loop-console.log has only one matching control line in the window ([DEV CONTROL] request=2026-12-14T22:05:40.453Z-c90615fc action=agent-build, line 701203) and no wait-issue error line; no retained runtime journal proves the wait event. The journal half of proof_expectation is absent for this occurrence.
- PARTIAL (already tracked in issue-84c584957e65): wake dispatch was 26,188.694 s (~7 h 16 m 28.7 s) late and launched twice (codex, then opencode); queue-once held, but launch-once and prompt latency did not.

2) Waited-on build facts (.dev/build-timings/game-dll-20261214T220542343960Z-611d74.json/.jsonl/.resource.json)
- Attempt game-dll-20261214T220542343960Z-611d74: generation 1247, source_generation 37, revision 070067bb3457787c85738663f59bdb6610b87fc0914128fb298576c78057c609, request build-request-06eeb7f53be7, success=false, failed_phase=compile, failure_class=compile-failed. started 2026-12-14T22:05:42.344Z, build.started 22:05:42.425Z, compile phase ended 22:09:03.684Z, build.failed 22:09:03.969Z, completed_utc 22:09:04.066Z, total_seconds 201.722, worker_total_seconds 192.215. Request lifecycle: requested 22:05:24.568Z, approved auto:no_response 22:05:34.524Z, queued 22:05:41.321Z, building 22:05:41.550Z, attempt started 22:05:42.344Z, terminal failed 22:09:04.066Z. No DLL published.
- Build note: Atlas cbb2ff238f2e, changes "Fix RocketGPU simulation compat Car namespace; keep simulation facade and backend integration", files [src/rl_physics/rl_rocketgpu_simulation.cpp], expected_seconds 110.0. Postmortem budget class over, overrun_seconds 91.722 vs the note budget. The 60 s wait budget therefore fired 49.14 s before the note's own expected duration and 141.8 s before the build terminated.
- At the 60.86 s trigger (~22:06:42.2Z) the build was in toolchain_setup (phase 22:05:52.468Z -> 22:06:45.900Z, 53.432 s), ~3.7 s before toolchain_setup ended and ~12.4 s before compile phase work began at ~22:06:54.87Z. It was not stalled at a compile/link deadlock.
- Compile failure: src/vehicles/vehicle-system.cpp failed after 16.977 s with redefinition of struct rl_physics::Vec3 and struct rl_physics::Controls, included from src/vehicles/rocketsim-backend.h (4) -> src/rl_physics/rl_simulation.h vs src/vehicles/rocketsim-backend.h (3) -> src/rl_physics/rl_physics_core.h. Compile phase 128.814 s; 5 TUs compiled, 1 failed, 737 skipped; slowest TUs rl_lab_project.cpp 42.4 s, rl_lab.cpp 32.064 s, rl_lab_selftest.cpp 17.575 s, vehicle-system.cpp 16.977 s (failed), rl-lab-commands.cpp 15.619 s; max per-TU queue wait 107.693 s (jobs=1, jobs_peak=1). worker compile sum 128.07 s sequential. Compile dominates; toolchain_setup 53.432 s included dependency.rl_rocketgpu_simulation 43.124 s, dependency.rocketsim_static 6.688 s, dependency.rocketgpu_cpu 2.327 s; object_cache_scan 8.778 s; manifest_snapshot 1.063 s.
- Resource sidecar captured (no missing-sample gap_key for this attempt): 195 samples at 1 s, mean host CPU 97.845%, peak 100%, minimum available memory 1,626,640,384 B (1551.3 MB). Unavailable fields: matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics. Live mode/workload unknown; host-pressure association only, not causation. Postmortem suggestions: compile dominates (128.8 s), resource pressure (peak CPU 100%, min free 1551 MB), max per-TU queue wait 107.7 s.

3) Wake dispatch facts (.dev/agent-wake/events.jsonl, .dev/agent-wake/requests/wake-5aafd7adedaa.json)
- wake.queued 2026-12-14T22:06:43.505Z (one). 133 wake.deferred from the first at 22:06:45.062Z: 78 build_in_progress:batch_build_pending, 50 build_in_progress:game_dll_building, 5 wake_quota.
- 214 wake.daemon.error events on requests/wake-5aafd7adedaa.json.tmp/.json between 2026-12-14T22:07:56.593Z and 2026-12-15T05:22:41.743Z from 6 daemon PIDs (772:60, 2440:48, 29412:40, 26100:29, 18392:21, 5052:16): WinError 5 access denied 121, Errno 13 permission denied 48, WinError 32 in use 44, WinError 2 not found 1.
- First override 2026-12-15T05:08:29.973Z (defer_override:resource_pressure:ram:1794mb, age 25306.5 s) -> wake.claimed 05:08:29.987Z adapter codex, wake.launched 05:08:30.097Z pid 32124. wake.retry 05:09:17.646Z switched to opencode after ~47.65 s.
- Second override 2026-12-15T05:23:11.981Z (defer_override:resource_pressure:ram:1426mb, age 26188.5 s) -> wake.adapter opencode 05:23:12.030Z, wake.claimed 05:23:12.057Z pid 6416 (request claimed_utc 05:23:12.033Z, attempts=2, defer_seconds=26187, deferred_utc 05:19:20.872Z), wake.launched 05:23:12.199Z; wake.session 05:23:16.986Z session ses_d87d85f52ffeSiBsjTaQNpv0Vr; wake.session.opened 05:23:19.021Z.
- Queue-to-final-launch 26,188.694 s. Two wake.launched events for one wait_id (queue-once held; launch-once failed). Wait was genuine activity on a build that then failed compile at 201.722 s total; the 60 s budget was only 30% of the build's approved expected_seconds.

4) Evidence-gap review (brain_check.build_resource_gaps)
- Three gap_keys in this activation belong to later builds, not this waited-on attempt: build-resource-sampling:game-dll-20261215T034420465447Z-0b048e, build-resource-sampling:game-dll-20261215T033201497754Z-13d233, build-resource-sampling:game-dll-20261215T032406367221Z-471ebb; all state=completed with unavailable matched_prebuild_resource_baseline, host_commit_charge_and_limit, and journal-aligned live mode metrics. The sibling reviewer activation wake-f7afd112911c already appended these three gap_keys to issue-136d4553ff92 as a suggestion and messaged daily-review-20261214 (msg-530cac96a8af, 2026-12-15T04:08:20.014Z); verified, not duplicated here. The waited-on attempt itself has a captured resource sample and no missing gap_key. Missing sample is unknown, never zero.

5) Recurrences appended (no duplicate wait issue created)
- issue-84c584957e65: late/duplicate over-budget reviewer wake dispatch, 133 deferrals, two launches, 214 request-file lock errors.
- issue-6e2d7b91e7d9: missing dev-loop wait journal events for this occurrence (later daemon run 20261215_034100 records them, so the drop is specific to the 2026-12-14 daemon/journal state).
- issue-9a4503f6ed68: stale build_id identity, flat 60 s budget firing below approved note expected_seconds 110 s, and noise evidence: 558 total "Wait over budget" issues in brain.db (441 in_review, 116 new, 1 assigned).
- Not appended to issue-6e08d89b55e3: reason field was clean for this occurrence.

6) Assessment, ownership, and unknowns
- First divergence: the flat 60 s wait budget fired during an active whole-game DLL build still inside its own approved 110 s expected duration and before compile phase work even began; the build later failed compile for an unrelated header redefinition in vehicle-system.cpp at 201.722 s. Not a stalled-builder wait; the strongest defects are proof-record identity/journals and wake dispatch latency, all already tracked.
- Recommendations: keep issue-9a4503f6ed68 open for progress-aware/expected_seconds-based wait budget, structured attempt id/phase/generation in wait evidence, and consolidating repeated same-kind/stage wait issues (558 issues is heavy duplicate friction); keep issue-84c584957e65 open for wake dispatch latency and request-file lock races; keep issue-6e2d7b91e7d9 open for missing journal events on older daemon runs.
- Unknowns: exact events_path/append error for the wait-trigger daemon at ~22:06:42Z is not retained; whether the codex launch at 05:08:30Z created any visible session (no wake.session record for it); live mode/workload during the build was unavailable so host-pressure causation is not inferred. No source fix claimed by this review; no code file touched; no build or test run started.
