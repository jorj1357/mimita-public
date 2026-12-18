# issue-0a220f46aba6: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-18T01:03:09.538Z — opencode

<!-- user-context:ctx-a89d92485124 -->
Context: `ctx-a89d92485124`
Source reference: `ses_d79536be9ffexuZIoZPsfY4WZl:msg_286ac966400112MnNx5tHbXHuu`

> MiMITA agent-wake wake-2f985804b202 | agent build-wait-reviewer | issue issue-0a220f46aba6 | task: Review build/test wait issue issue-0a220f46aba6. The wait is game-dll-build at stage game_build, elapsed 60.867s, wait_id game-dll-build:2026-12-15T16:01:44.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-15T16-02-46.084Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-2f985804b202
> Coordination agent: build-wait-reviewer
> Issue: issue-0a220f46aba6
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-0a220f46aba6 --agent build-wait-reviewer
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
> Review build/test wait issue issue-0a220f46aba6. The wait is game-dll-build at stage game_build, elapsed 60.867s, wait_id game-dll-build:2026-12-15T16:01:44.354Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-18T01:20:21.668Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Wake: wake-2f985804b202; session ses_d79536be9ffexuZIoZPsfY4WZl. Read-only review of wait occurrence game-dll-build:2026-12-15T16:01:44.354Z. Verdict: confirmed-with-open-defects. The wait was a real 60 s budget trigger during an active whole-game DLL build attempt game-dll-20261215T160144808698Z-3c4fa7 that later failed compile after 477.662 s from building to finished, not a stalled builder or false issue record. The issue record, the single reviewer wake request, and the single queued wake exist. Open defects: stale/incomplete build identity and raw-truncated reason in evidence, dev-loop wait journal no longer available due to pruning (verification unknown), and reviewer wake dispatched ~22.5 h late, launched twice, with 204 daemon request-file errors and ~57 h to final launch. No source/config edit, no build, no test run, no claim, no behavior proof claimed.

1) Acceptance check (issue-0a220f46aba6)
- MET: wait_id game-dll-build:2026-12-15T16:01:44.354Z; kind game-dll-build; stage game_build; elapsed_seconds 60.867 vs budget_seconds 60.0; started_utc 2026-12-15T16:01:44.354Z; source_generation 64; request_ids [build-request-b7685c529cd4]; paths devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py. Issue readiness ready=true score=10 missing=[]; reproduction/expected_behavior/acceptance/paths/proof_expectation are present. Trigger = started_utc + elapsed_seconds = 2026-12-15T16:02:45.221Z; issue created_utc 16:02:45.397Z (+0.176 s); coord.issue.opened seq 61225 at 16:02:45.398Z (+0.177 s). Wake queued 16:02:46.087Z (+0.866 s after trigger, +0.690 s after issue creation); wake request file created_utc 16:02:46.084Z.
- MET: exactly one build-friction issue exists for this wait_id. Only one coord.issue.opened for "Wait over budget: game-dll-build at game_build" at 16:02:45.398Z (issue-0a220f46aba6); the next such issue issue-46f20b7c7d71 opened at 16:17:46.792Z for a different wait_id (game-dll-build:2026-12-15T16:16:46.522Z). No duplicate wait issue created for this wait_id.
- MET: exactly one reviewer wake was queued for this wait occurrence: wake-2f985804b202, one request file .dev/agent-wake/requests/wake-2f985804b202.json (created_utc 2026-12-15T16:02:46.084Z), one wake.queued at 16:02:46.087Z (agent build-wait-reviewer, issue issue-0a220f46aba6, condition manual). Only one wake.queued references issue-0a220f46aba6; queue-once held.
- PARTIAL: build/run identity in evidence is stale/incomplete. evidence.build_id 2026-12-15T15:49:16.422206Z is the published EXE artifact id (runtime build 2026-12-15T15:49:16.422206Z:b72fd6d5a6a0490b12cf06fe8ea82bebd9874d7e9c2f0f15465f08549c040b22, running run 20261215_154921), not the DLL attempt. The in-flight attempt was game-dll-20261215T160144808698Z-3c4fa7 (generation 1285, worker progress records generation 1287, revision 8082c5378ad36f220e7f7f65986a780494cf1af15a4bac7464f482c800ef7cc9, source_generation 64, request build-request-b7685c529cd4); the attempt id is absent from evidence and related_build/related_run are empty; no run_id applies (build wait). request_ids and source_generation match build.started. Cause: devscripts/dev-loop.py check_wait_budget reads self.latest_build and self.game_build_generation. Same defect tracked by issue-9a4503f6ed68.
- DEFECT: evidence.reason is an unreadable 240-character mid-JSON tail: `rand scan","raw":"tree operand scan                  :   0.04 (  0%)  7220k (  1%)","wall_seconds":0.04,"wall_percent":0,"ggc":{"value":7220.0,"unit":"k","percent":1}}],"truncated":true},"progress_write_ms":4.994,"record_overhead_ms":5.709}`. It starts mid-key and is byte-identical to the raw progress detail shown repeatedly in .dev/dev-loop-console.log lines 1137994-1138344 (GAME BUILD phase=building, generation 1285). Cause: devscripts/dev-loop.py _record_game_build_output sets detail = line.rstrip()[-240:], and check_wait_budget reads self.game_build_detail as reason. Same defect tracked by issue-6e08d89b55e3.
- UNKNOWN (pruned journal): the dev-loop wait journal events dev-loop.wait.reviewer-wake and dev-loop.wait.over_budget could not be verified directly. logs/2026-12-15/20261215_154921/dev-loop/events.jsonl (the run directory for this wait, also cited by the sibling review of issue-49896f4102c8) is no longer present; logs/2026-12-15 contains only 20261215_154124/run.json. Indirect corroboration only: issue opened 0.176 s and wake queued 0.866 s after the trigger, matching the expected issue+wake path. Recurrence of issue-6e2d7b91e7d9 cannot be confirmed or denied from this journal; no recurrence entry appended.
- DEFECT: wake dispatch was late and launched twice. 417 wake.deferred events from 2026-12-15T16:02:47.177Z to 2026-12-18T00:57:53.983Z (268 build_in_progress:batch_build_pending, 147 build_in_progress:game_dll_building, 2 wake_quota). 204 wake.daemon.error events from 2026-12-15T22:42:15.056Z to 2026-12-18T01:02:26.434Z on requests/wake-2f985804b202.json.tmp/.json across 3 daemon PIDs (28288:102, 27708:98, 15696:4): Errno 13 permission denied 104, WinError 32 in use 82, WinError 5 access denied 14. First override 2026-12-16T14:30:36.789Z (defer_override:resource_pressure:ram:749mb, age_seconds 80870.7) -> wake.claimed(codex) 14:30:36.814Z -> wake.launched(codex) 14:30:36.903Z pid 31068; wake.retry to opencode 14:31:48.080Z (no codex session recorded). Second override 2026-12-18T01:03:05.414Z (defer_override:resource_pressure:ram:2454mb, age_seconds 205219.3) -> wake.adapter(opencode) 01:03:05.453Z -> wake.claimed(opencode) 01:03:05.458Z -> wake.launched(opencode) 01:03:05.496Z pid 27396 -> wake.session 01:03:10.388Z-01:03:10.469Z -> wake.session.opened 01:03:12.404Z session_id ses_d79536be9ffexuZIoZPsfY4WZl. Request file attempts=2, defer_seconds=205216, status launched, child_pid 27396, follower_pid 31700. Queue-to-first-launch 80870.816 s (~22 h 27 m 50.8 s); queue-to-final-launch 205219.409 s (~57 h 0 m 19.4 s); wait-start-to-final-launch 205281.142 s (~57 h 1 m 21.1 s). Queue-once held; launch-once and prompt dispatch failed. Same defect tracked by issue-84c584957e65.

2) Waited-on build facts (request build-request-b7685c529cd4, attempt game-dll-20261215T160144808698Z-3c4fa7)
- Request build-request-b7685c529cd4 (agent rl-presentation-config, issue issue-76c1a6c2ff82, kind integration, priority normal, why "Retry RL presentation batch after Vec3 compile fix", expected_seconds 180, 15 paths, snapshot_fingerprint 8082c5378ad36f220e7f7f65986a780494cf1af15a4bac7464f482c800ef7cc9): requested 2026-12-15T16:01:04.988Z; approval requested for peer_active (RL-CAMERA-GAMEPLAY) at 16:01:08.745Z and 16:01:32.077Z (2 asks); auto-approved auto:no_response 16:01:39.036Z (latency 34.063 s); queued 16:01:44.352Z; building 16:01:44.426Z; failed 16:09:42.087Z/.088Z with wait_reason "compile failed: 1 file(s) in 456.718s". building_to_finished 477.662 s vs expected 180 s (~2.65x); request lifecycle 517.115 s. Source: .dev/agent-coord/events.jsonl seq 61207-61232 and docs/handoffs/build-request-failure-forensics.jsonl line 796 / .csv line 797. Why is present (why_missing=false); issue-77aebc00bf8d did not recur.
- Attempt game-dll-20261215T160144808698Z-3c4fa7: generation 1285 (worker progress records generation 1287), revision 8082c5378ad36f220e7f7f65986a780494cf1af15a4bac7464f482c800ef7cc9, jobs=3, cache build\game\objects\efd78c1734aaf4da, sources=753; snapshot strategy junction_overlay, source_count 1378, header_count 1378, external_header_count 92. Source: .dev/dev-loop-console.log lines 1137485-1137504, 1137518, 1137532, 1137728, 1143006, 1143016, 1143021. Failed at src/vehicles/vehicle-render.cpp:408 (rl_physics::Vec3 to glm::vec3 direct conversion missed in second file; per issue-76c1a6c2ff82 entry 2026-12-15T16:12:53.295Z). At the 60.867 s trigger (16:02:45.221Z; wait started 0.072 s before attempt id timestamp and 0.454 s before building event 16:01:44.426Z) the build was in compile stage with genuine progress; it continued and later failed compile at 16:09:42, not a stall.
- Timing files .dev/build-timings/game-dll-20261215T160144808698Z-3c4fa7.{json,jsonl,resource.json} are no longer present (no 2026-12-15 build-timings remain; 142 files start 2026-12-16). Secondary record from issue-76c1a6c2ff82 entry 2026-12-15T16:12:53.295Z cites the postmortem: total 477.2 s, compile 456.7 s, slowest vehicle-system.cpp 54.4 s, max per-TU queue wait 398.5 s, host CPU mean 84.2%/peak 100%; largest actionable cause repeated compile failures plus queue starvation. Primary timing and resource sidecar are unavailable; missing sample is unknown, not zero, and no host-pressure cause is inferred.

3) build_resource_gaps
- brain_check.build_resource_gaps listed 3 gap_keys, 0 hits in docs/issues before this review: build-resource-sampling:game-dll-20261218T003611611234Z-7469bc, build-resource-sampling:game-dll-20261218T002543757989Z-8b772f, build-resource-sampling:game-dll-20261218T002255781660Z-61bbed. All three have captured resource sidecars; unavailable fields are matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics; runtime_alignment unavailable/unverified; errors=[]:
  - 7469bc: gen 1381, success true, completed 2026-12-18T00:37:39.303Z, total 87.703 s; 80 samples @1 s, mean host CPU 83.019%, peak 97.8%, min available memory 1,911,918,592 B (~1823.4 MiB).
  - 8b772f: gen 1380, success true, completed 2026-12-18T00:26:40.608Z, total 56.844 s; 53 samples @1 s, mean host CPU 80.925%, peak 90.6%, min available memory 2,120,126,464 B (~2021.9 MiB).
  - 61bbed: gen 1378, success false failed_phase changed_source_preflight, completed 2026-12-18T00:24:09.877Z, total 74.093 s; 69 samples @1 s, mean host CPU 78.894%, peak 89.9%, min available memory 2,639,290,368 B (~2517.0 MiB).
- One combined suggestion appended to issue-136d4553ff92 and an issue-linked message sent to daily-review-20261216. Missing samples are unknown, never zero; no host-pressure inference drawn.
- The waited-on attempt resource sidecar is pruned, so its resource sample is unknown.

4) User context
- 1 linked user message (ctx-a89d92485124) is this wake prompt itself; no user requirement is being asked to repeat.

Assessment
- Genuine over-budget wait during an active 477.662 s failing whole-game DLL build (attempt game-dll-20261215T160144808698Z-3c4fa7, generation 1285, failed compile at src/vehicles/vehicle-render.cpp:408), not a stalled builder. Acceptance partially met: issue record fields present, exactly one issue and one queued reviewer wake, but build identity is the published EXE artifact rather than the in-flight attempt, reason is a raw-truncated 240-char tail, dev-loop wait journal is pruned (direct verification unknown), and reviewer wake was dispatched ~22.5 h late, launched twice, with 204 daemon errors and ~57 h to final launch. No source/config edit, no build request, no test run, no claim, no behavior proof claimed.
- Open-defect links: issue-9a4503f6ed68 (wait build identity and flat 60 s budget), issue-6e08d89b55e3 (raw-truncated reason), issue-84c584957e65 (late/duplicate reviewer wake dispatch), issue-136d4553ff92 (resource sampling gaps). No recurrence entry for issue-6e2d7b91e7d9 (journal pruned, unknown) or issue-77aebc00bf8d (why_missing=false).
- Unknowns: dev-loop wait journal contents due to log pruning; whether issue-6e2d7b91e7d9 recurred; waited-on attempt timing/resource sidecars and exact postmortem budget class due to build-timings pruning; attribution of 204 daemon rename/open errors across 3 daemon PIDs; whether host pressure (secondary postmortem mean 84.2% CPU, peak 100%) lengthened compile since no matched prebuild baseline or primary resource sidecar exists.
