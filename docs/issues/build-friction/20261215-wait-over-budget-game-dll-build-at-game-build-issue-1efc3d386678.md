# issue-1efc3d386678: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-15T09:06:17.390Z — opencode

<!-- user-context:ctx-9ca5d13249fa -->
Context: `ctx-9ca5d13249fa`
Source reference: `ses_d870c24d9ffeG5VDYTiO5j1hRf:msg_278f3dbbb001llt9v1CrtEFLmI`

> MiMITA agent-wake wake-3f42070ebe4a | agent build-wait-reviewer | issue issue-1efc3d386678 | task: Review build/test wait issue issue-1efc3d386678. The wait is game-dll-build at stage game_build, elapsed 61.049s, wait_id game-dll-build:2026-12-15T03:32:01.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-15T03-33-03.371Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-3f42070ebe4a
> Coordination agent: build-wait-reviewer
> Issue: issue-1efc3d386678
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-1efc3d386678 --agent build-wait-reviewer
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
> Review build/test wait issue issue-1efc3d386678. The wait is game-dll-build at stage game_build, elapsed 61.049s, wait_id game-dll-build:2026-12-15T03:32:01.155Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-15T09:16:11.755Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Wake: wake-3f42070ebe4a; session ses_d870c24d9ffeG5VDYTiO5j1hRf. Read-only review of wait occurrence game-dll-build:2026-12-15T03:32:01.155Z. Verdict: confirmed-with-open-defects. The wait was a real 60 s budget trigger during an active whole-game DLL build attempt game-dll-20261215T033201497754Z-13d233 that succeeded and published generation 1273 after 349.898 s, not a stalled builder or false issue record. The issue record and the single queued reviewer wake exist. Open defects: stale/incomplete build identity and raw-truncated reason in evidence, missing dev-loop wait journal events, and reviewer wake dispatched ~5 h 33 m late and launched twice with 264 daemon request-file errors. No source/config edit, no build, no test run, no claim, no behavior proof claimed.

1) Acceptance check (issue-1efc3d386678)
- MET: wait_id game-dll-build:2026-12-15T03:32:01.155Z; kind game-dll-build; stage game_build; elapsed_seconds 61.049 vs budget_seconds 60.0; started_utc 2026-12-15T03:32:01.155Z; source_generation 17; request_ids [build-request-8acd808b4278]; paths devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py. Issue readiness ready=true score=10 missing=[]; reproduction/expected_behavior/acceptance/paths/proof_expectation are present. Trigger = started_utc + elapsed_seconds = 2026-12-15T03:33:02.204Z; coord.issue.opened 03:33:02.329Z (+0.125 s); wake request file created 03:33:03.371Z; wake.queued 03:33:03.374Z (+1.170 s after trigger).
- MET: exactly one build-friction issue exists for this wait_id (coordination DB issue query, 1 match: issue-1efc3d386678). No duplicate wait issue created for this wait_id.
- MET: exactly one reviewer wake was queued for this wait occurrence: wake-3f42070ebe4a, one request file .dev/agent-wake/requests/wake-3f42070ebe4a.json (created 03:33:03.371Z), wake.queued 03:33:03.374Z (agent build-wait-reviewer, issue issue-1efc3d386678, condition manual). Only one wake request references issue-1efc3d386678.
- PARTIAL: build/run identity in evidence is stale/incomplete. evidence.build_id is 2026-12-14T02:38:11.339880Z, matching the runtime EXE artifact_id/build_id in logs/2026-12-14/20261214_192338/run.json, not the DLL attempt. evidence.generation is null while the in-flight attempt targeted generation 1273 (published). evidence.source_generation 17 matches the attempt and request_ids matches build.started. The attempt id game-dll-20261215T033201497754Z-13d233 appears nowhere in evidence and is reachable only by resolving request_ids against .dev/build-timings/. There is no run_id (build wait). devscripts/dev-loop.py check_wait_budget (lines 4597-4613) reads self.latest_build and self.game_build_generation. Same defect tracked by issue-9a4503f6ed68.
- DEFECT: evidence.reason is an unreadable 240-character mid-JSON tail: `480.733,"build_attempt_id":"game-dll-20261215T033201497754Z-13d233","source_generation":17,"generation":1273,"revision":"d134c714954b3b87bd46178f96ab110421adf14522d4e571932ec27806dce839","progress_write_ms":4.375,"record_overhead_ms":5.118}`. It is byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261215T033201497754Z-13d233.jsonl line 905 (event translation_unit.completed, sequence 728, path src/engine/engine-tick-replay.cpp, wall_time 2026-12-15T03:32:43.990Z, status compiled, seconds 13.39, elapsed_ms 42480.733, queue_wait_ms 11477.902). It starts mid-number and was captured 18.214 s before the trigger. Cause: devscripts/dev-loop.py _record_game_build_output line 3542 sets detail = line.rstrip()[-240:], and check_wait_budget line 4605 reads self.game_build_detail as reason. Same defect tracked by issue-6e08d89b55e3.
- MISSING: no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists for this wait_id or issue id in any retained journal. Scanned all 117 events*.jsonl files under logs/: 0 hits for either id. logs/2026-12-15 has 32 run dirs starting 20261215_011315_lab-human; there is no run dir around 03:32-03:33 (nearest before/after are 20261215_021708 and 20261215_034100). Positive control: logs/2026-12-15/20261215_034100/dev-loop/events.jsonl line 62 has dev-loop.wait.over_budget for later wait game-dll-build:2026-12-15T03:44:19.986Z (issue-d26c5dd08d8e). Same defect tracked by issue-6e2d7b91e7d9.
- PARTIAL: wake dispatch was late and launched twice. wake.queued 03:33:03.374Z; 96 wake.deferred from 03:33:04.499Z to 09:05:35.249Z (52 build_in_progress:batch_build_pending, 19 wake_quota, 18 build_in_progress:game_dll_building, 7 build_in_progress:batch_build_active); 264 wake.daemon.error events from 03:33:54.781Z to 09:05:46.534Z across 6 daemon PIDs (29412:58, 2440:56, 772:52, 26100:49, 5052:26, 18392:23): WinError 5 access denied 180, Errno 13 permission denied 45, WinError 32 in use 37, WinError 2 file not found 2. First override 09:04:45.123Z pid 18392 (defer_override:resource_pressure:ram:2268mb, age 19901.8 s) -> wake.claimed(codex) 09:04:45.137Z -> wake.launched(codex) 09:04:45.193Z pid 5056. wake.retry to opencode 09:05:33.883Z pid 18392 after 48.690 s. Second override 09:06:16.723Z pid 18392 (ram:1482mb, age 19993.4 s) -> wake.adapter(opencode) 09:06:16.745Z -> wake.claimed(opencode) 09:06:16.748Z -> wake.launched(opencode) 09:06:16.773Z pid 35712; request attempts=2, defer_seconds=19991, child_pid 35712, follower_pid 6820, session_id ses_d870c24d9ffeG5VDYTiO5j1hRf, status launched. wake.session 09:06:17.940Z pid 6820; wake.session.opened 09:06:18.459Z pid 6820. Queue-to-first-launch 19,901.819 s (~5 h 31 m 42 s); queue-to-final-launch 19,993.399 s (~5 h 33 m 13 s); wait-start-to-final-launch 20,055.618 s (~5 h 34 m 16 s). Queue-once held; launch-once failed (two wake.launched events for one wait). Same defect tracked by issue-84c584957e65.

2) Waited-on build facts (.dev/build-timings/game-dll-20261215T033201497754Z-13d233.json/.jsonl/.resource.json)
- Attempt game-dll-20261215T033201497754Z-13d233: success=true, failed_phase="", generation 1273, source_generation 17, revision d134c714954b3b87bd46178f96ab110421adf14522d4e571932ec27806dce839, code_hash 3118c0ce359036014fc7e754a7030b2e5be5c2262b644fb63481bb81ad6f4baa, started 2026-12-15T03:32:01.497Z, build.started 03:32:01.510Z, completed_utc 03:37:51.396Z, total_seconds 349.898, worker_total_seconds 343.172. Request build-request-8acd808b4278 (agent rl-gameplay-impl, kind integration, paths src/vehicles/rocketsim-backend.h, src/vehicles/rocketsim-backend.cpp, src/network/server-packet-chat.cpp, why "Fix backend header compile", expected_seconds 240): created 03:31:54.381Z, auto-approved auto:no_peers 03:31:54.642Z (approval evidence resource over_limit true at 03:31:55.272Z but approval actor auto:no_peers), queued 03:32:01.151Z, building 03:32:01.248Z, terminal published 03:37:51.372Z. Current build/game/current.json and ready.json show later generation 1284 (published 07:40:28.006Z); generation-1273 directory has since been pruned.
- Attached build note (1, why_missing=false, why="Fix rocketsim-backend.h compile"): 4121cf42752b (created 03:31:53.867Z, expected_seconds 180.0, files [src/vehicles/rocketsim-backend.h], header_fanout 80). Postmortem budget: source note, seconds 180.0, class over, overrun_seconds 169.898. Postmortem suggestions: compile dominates (318.8 s; inspect vehicle-system.cpp and top slowest TUs), resource pressure (peak host CPU 100.0%, min free memory 1025 MB), max per-TU queue wait 306.2 s. why_missing=true defect on issue-77aebc00bf8d did not reproduce here.
- At the 61.049 s trigger (03:33:02.204Z; 60.694 s after build.started) the compile phase (03:32:18.319Z-03:37:45.183Z) was in progress with genuine progress: 3 TUs had completed (module-identity-provider.cpp 03:32:18.886Z 0.338 s; src/gamemode/arena-ball.cpp 03:32:30.595Z 11.473 s; src/engine/engine-tick-replay.cpp 03:32:43.990Z 13.390 s) and engine-tick-state.cpp finished 03:33:04.616Z (20.617 s). Not a stalled builder.
- Build finished with 24 TUs compiled, 725 skipped, jobs=1; phase durations ms: compile 326863.975, link 4504.964, publish 724.539, coherence_validation 265.305, toolchain_setup 6083.487, object_cache_scan 4115.702; slowest TUs vehicle-system.cpp 32.730 s, engine-tick-state.cpp 20.617 s, engine-tick-net.cpp 19.340 s, server-packet-chat.cpp 17.907 s, vehicle-hud.cpp 16.178 s; queue_wait_max 306.239 s, mean 4.568 s. 23 cache invalidations (dependency newer than object: map-config.h/rocketsim-backend.h/vehicle-system.h/vehicle-types.h; missing or invalid dependency file). Changed path src/vehicles/rocketsim-backend.h.
- Resource sidecar: status captured, 346 samples @1 s over 349.893 s, errors=[]; mean host CPU 81.159%, peak 100.0%, minimum available memory 1,074,667,520 B (~1024.9 MiB); unavailable_fields matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics; runtime_alignment status unavailable/unverified (fresh_server_and_client_journal_evidence_not_matched). Direct observations only; association not causation; unavailable fields are unknown, not zero. This attempt's gap_key build-resource-sampling:game-dll-20261215T033201497754Z-13d233 was already documented on issue-136d4553ff92 and sibling occurrence docs; not duplicated here.

3) build_resource_gaps and recurrences
- brain_check.build_resource_gaps lists 3 gap_keys: build-resource-sampling:game-dll-20261215T073921341220Z-a5333d, :game-dll-20261215T064734226571Z-ecaec0, :game-dll-20261215T064350555223Z-35b008. All three were already recorded on issue-b9edd402e658 (audit 2026-12-15T08:02:31Z) and cross-referenced on issue-136d4553ff92; verified present and not duplicated here.
- Defect occurrence appends made to existing issues (no duplicate wait issue created): issue-84c584957e65 (late/duplicate over-budget reviewer wake dispatch), issue-6e08d89b55e3 (raw-truncated wait-issue reason field), issue-6e2d7b91e7d9 (missing dev-loop wait journal events), issue-9a4503f6ed68 (stale/incomplete wait build identity, flat 60 s budget policy, and resource sampling). No occurrence appended for issue-77aebc00bf8d because why_missing=false here.
- No occurrences appended for this issue: this wait_id is a new wait occurrence, and sibling wait issues are separate wait_ids, not duplicates of issue-1efc3d386678.
- User context: 1 linked message (ctx-9ca5d13249fa) is this wake prompt itself; no user requirement is being asked to repeat.

Assessment
- Genuine over-budget wait during a real 349.898 s successful whole-game DLL build (generation 1273 published), not a stalled builder. Acceptance partially met: issue record fields present and one wake queued once, but build_id/generation are stale identity with no attempt id, reason is unreadable, dev-loop wait journal events are absent; reviewer wake was dispatched ~5 h 33 m late and launched twice. No source/config edit, no build request, no test run, no claim, no behavior proof claimed.
- Open-defect links: issue-9a4503f6ed68 (wait build identity and flat 60 s budget), issue-6e08d89b55e3 (raw-truncated reason), issue-6e2d7b91e7d9 (missing dev-loop wait journal events), issue-84c584957e65 (late/duplicate reviewer wake dispatch), issue-b9edd402e658 (resource sampling gaps), issue-136d4553ff92 (resource gap_key already recorded).
- Unknowns: attribution of the 264 daemon rename/open errors across daemon PIDs; whether host pressure (mean 81.159% CPU, min ~1024.9 MiB free) lengthened compile since no matched prebuild baseline exists.
