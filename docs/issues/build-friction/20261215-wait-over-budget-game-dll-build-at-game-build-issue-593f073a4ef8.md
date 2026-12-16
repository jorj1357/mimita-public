# issue-593f073a4ef8: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-16T02:36:30.940Z — opencode

<!-- user-context:ctx-d536917af203 -->
Context: `ctx-d536917af203`
Source reference: `ses_d834aa348ffeSiza7peXY6DoJ5:msg_27cb55daf001wIpsDyrndkN0zl`

> MiMITA agent-wake wake-0247f5287a04 | agent build-wait-reviewer | issue issue-593f073a4ef8 | task: Review build/test wait issue issue-593f073a4ef8. The wait is game-dll-build at stage game_build, elapsed 60.663s, wait_id game-dll-build:2026-12-15T15:42:55.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-15T15-44-03.862Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-0247f5287a04
> Coordination agent: build-wait-reviewer
> Issue: issue-593f073a4ef8
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-593f073a4ef8 --agent build-wait-reviewer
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
> Review build/test wait issue issue-593f073a4ef8. The wait is game-dll-build at stage game_build, elapsed 60.663s, wait_id game-dll-build:2026-12-15T15:42:55.776Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (pass)

### 2026-12-16T02:48:42.295Z — build-wait-reviewer

Reviewer: build-wait-reviewer

REVIEW (build-wait-reviewer, wake-0247f5287a04)

## Review (confirmed-with-open-defects)

### 2026-12-16T02:55:44.859Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer
Wake: wake-0247f5287a04; session ses_d834aa348ffeSiza7peXY6DoJ5
Review of wait occurrence game-dll-build:2026-12-15T15:42:55.776Z
Verdict: confirmed-with-open-defects. The wait was a real 60.663 s budget trigger during a 283.915 s successful whole-game DLL build (generation 1285 published), not a stalled builder or false timeout. The issue record and one queued reviewer wake exist, and the dev-loop wait journal events are present for this occurrence. Open defects: raw-truncated mid-JSON reason, stale/incomplete build identity in evidence (attempt id only inside reason), and reviewer dispatch ~10 h 52 m late with two launches (codex then opencode). Read-only review: no source/config edit, no build, no test run, no claim, no behavior proof claimed.

1) Acceptance check (issue-593f073a4ef8)
- MET: wait_id game-dll-build:2026-12-15T15:42:55.776Z; kind game-dll-build; stage game_build; elapsed_seconds 60.663 vs budget_seconds 60.0; started_utc 2026-12-15T15:42:55.776Z; request_ids [build-request-d9feb1eb7a16]; source_generation 16; paths devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py. Readiness ready=true score=10 missing=[]; reproduction/expected_behavior/acceptance/paths/proof_expectation all present.
- MET: dev-loop wait events exist for this occurrence: logs/2026-12-15/20261215_154124/dev-loop/events.jsonl line 77 dev-loop.wait.reviewer-wake and line 78 dev-loop.wait.over_budget, both wall_time 2026-12-15T15:44:04.877Z; over_budget carries created=true, issue issue-593f073a4ef8. Issue coord.issue.opened 2026-12-15T15:43:56.569Z (.dev/agent-coord/events.jsonl seq 61159).
- MET: exactly one reviewer wake queued for this occurrence: wake-0247f5287a04, wake.queued 2026-12-15T15:44:03.866Z, one request file .dev/agent-wake/requests/wake-0247f5287a04.json. Note the dev-loop.wait.reviewer-wake launch_result lists two deferred wakes (wake-a19da59f03b8 issue-55bd775c8026 for issue-review-sweeper, plus wake-0247f5287a04); the first is a pre-existing unrelated wake retried by the same run --once drain, not a duplicate for this issue. Read-only DB query: only issue-593f073a4ef8 has this wait_id in evidence.
- PARTIAL: build/run identity in evidence is stale/incomplete. evidence.build_id is 2026-12-15T07:55:37.809763Z (not the 2026-12-15T15:42:56 attempt), evidence.generation is null while the attempt published generation 1285, and related_build/related_run are empty. The actual build_attempt_id game-dll-20261215T154256088612Z-83c101 appears only inside the truncated reason text.
- DEFECT (tracked in issue-6e08d89b55e3): evidence.reason is a 240-char mid-JSON tail: `9.316,"build_attempt_id":"game-dll-20261215T154256088612Z-83c101","source_generation":16,"generation":1285,"revision":"3cd66cfb6918adde4933ddbd18ec0a2acadfc5f1a69e07b4ffec109d7892a7ad","progress_write_ms":16.438,"record_overhead_ms":17.572}`. It is byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261215T154256088612Z-83c101.jsonl line 958 (translation_unit.completed build/game/generation-1285/module-identity-provider.cpp, compiled 2.651 s, wall_time 15:43:29.876Z), caused by dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] and read at check_wait_budget reason=self.game_build_detail. Not a readable stage summary.
- PARTIAL: wake dispatch queue-once held but launch-once and prompt delivery failed. wake.claimed 2, wake.launched 2, wake.retry 1 (details in section 3).

2) Waited-on build facts (.dev/build-timings/game-dll-20261215T154256088612Z-83c101.json/.jsonl/.resource.json)
- Attempt game-dll-20261215T154256088612Z-83c101 succeeded: started 2026-12-15T15:42:56.088Z, completed 2026-12-15T15:47:40.003Z, total_seconds 283.915; published generation 1285 (worker_total_seconds 273.296); revision 3cd66cfb6918adde4933ddbd18ec0a2acadfc5f1a69e07b4ffec109d7892a7ad; request build-request-d9feb1eb7a16; build note agent Atlas expected_seconds 120.0, class over-2x, overrun 163.915 s; why "Fix EXE compile error from host-runtime.cpp wide-string path assignment before retrying P0 resident host-runtime build (issue-4192009048e0)".
- Changed inputs: 8 changed_paths incl. src/vehicles/vehicle-types.h (header fanout 26) plus src/engine/engine-tick-camera.cpp, src/host/host-runtime.cpp, src/mapeditor/map-editor.cpp, src/network/vehicle-networking.cpp, src/render/render-world-mesh.cpp, src/vehicles/vehicle-system.cpp, src/render/camera-world-occlusion.cpp. Cache: compiled 33, skipped 721, 32 cache invalidations (dependency newer than object: src/vehicles/vehicle-types.h).
- Phases (ms): compile 240877 (compile phase 247495.666), toolchain_setup 17315.42, link 3820.343 (link_seconds 3.781), object_cache_scan 3275.019, publish 447.987, coherence_validation 156.967. Slowest TUs: src/mapeditor/map-editor.cpp 50.909 s (queue 0.24 ms), src/engine/engine-tick-camera.cpp 36.183 s, src/vehicles/vehicle-system.cpp 28.844 s (queue 194480.051 ms), src/main-systems.cpp 21.169 s (queue 83744.083 ms), src/network/server-packet-chat.cpp 17.241 s (queue 169012.609 ms). Max per-TU queue wait 224.856 ms*1000 = 224.856 s (mean 5.357 s), so worker slots were contended during this build.
- Resource sidecar: status captured, 279 samples @1 s, mean host CPU 77.151%, peak 100.0%, minimum available memory 2,354,851,840 B (~2.19 GiB); unavailable fields matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics (unknown, not zero; observation only, no pressure cause inferred).

3) Wake dispatch facts (.dev/agent-wake/events.jsonl, requests/wake-0247f5287a04.json)
- wake.queued 2026-12-15T15:44:03.866Z (7.3 s after issue open, 68.09 s after wait start). 118 wake.deferred events 2026-12-15T15:44:04.827Z -> 2026-12-16T02:31:40.955Z: 78 build_in_progress:batch_build_pending, 40 build_in_progress:game_dll_building, 0 wake_quota; deferred non-overridable per agent-wake.py admission() max_active_wakes_during_build=0. 0 wake.daemon.error events on the request path.
- Total deferral age before final launch 39,145.1 s. First launch attempt: wake.claimed 2026-12-15T23:54:57.630Z codex, wake.launched 23:54:57.684Z pid 23228, wake.retry 23:55:48.878Z adapter opencode after ~51.2 s without session delivery. Then 42 more deferrals 23:55:54.660Z -> 2026-12-16T02:31:40.955Z.
- Final launch: wake.deferred.override 2026-12-16T02:36:28.946Z (reason defer_override:resource_pressure:ram:2183mb, age_seconds 39145.1), wake.adapter opencode 02:36:28.963Z, wake.claimed 02:36:28.968Z, wake.launched 02:36:29.128Z pid 25780; wake.session 02:36:36.743Z ses_d834aa348ffeSiza7peXY6DoJ5; wake.session.opened 02:36:46.471Z attempts=3.
- Queue-to-final-launch 39,145.262 s (~10 h 52 m 25.3 s); queue-to-tab-open 39,162.605 s; wait-start-to-final-launch 39,213.352 s. The waited-on build had already succeeded ~10 h 39 m before delivery (wait-to-build-end 284.208 s), so the reviewer cannot observe the wait live. Queue-once held; launch-once failed (2 claims, 2 launches, 1 retry); well beyond the <=5 min bound.

4) Recurrences appended (no duplicate wait issue created)
- issue-6e08d89b55e3: raw-truncated wait-issue reason field (occurrence evidence above).
- issue-84c584957e65: late/duplicate over-budget reviewer wake dispatch (occurrence evidence above).
- issue-136d4553ff92: 3 current brain_check.build_resource_gaps keys appended (builds 20261216T022715333540Z-849363, 20261216T021954401013Z-3d2fce, 20261216T015837444320Z-1097d9).
- Wait-policy note: 60 s budget fires on a real successful whole-game build whose measured total is 283.9 s (budget 60 s, note 120 s); whether to use a stage/workload-aware budget or one rolling issue per kind/stage is a policy decision for the wait-policy/build owners. No code fix is claimed by this review.
