# issue-d26c5dd08d8e: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-15T09:18:06.099Z — opencode

<!-- user-context:ctx-9a23b1c30aaa -->
Context: `ctx-9a23b1c30aaa`
Source reference: `ses_d8701542cffeAyqjjfKfRK3TR9:msg_278feabe8001hge3Ikm2Pko83g`

> MiMITA agent-wake wake-9bb545491bf3 | agent build-wait-reviewer | issue issue-d26c5dd08d8e | task: Review build/test wait issue issue-d26c5dd08d8e. The wait is game-dll-build at stage game_build, elapsed 60.332s, wait_id game-dll-build:2026-12-15T03:44:19.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-15T03-45-21.492Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-9bb545491bf3
> Coordination agent: build-wait-reviewer
> Issue: issue-d26c5dd08d8e
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-d26c5dd08d8e --agent build-wait-reviewer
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
> Review build/test wait issue issue-d26c5dd08d8e. The wait is game-dll-build at stage game_build, elapsed 60.332s, wait_id game-dll-build:2026-12-15T03:44:19.986Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-15T09:31:36.012Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Wake: wake-9bb545491bf3; session ses_d8701542cffeAyqjjfKfRK3TR9. Read-only review of wait occurrence game-dll-build:2026-12-15T03:44:19.986Z. Verdict: confirmed-with-open-defects. The wait was a real 60 s budget trigger (elapsed 60.332 s, only 0.332 s over) during a 94.925 s successful whole-game DLL build (generation 1274 published) that was actively compiling at trigger time, well within the attached build note's 180 s expectation (request expected_seconds 240), so this is not a stalled builder. The issue record and single queued reviewer wake exist, and the dev-loop wait journal events are present in the retained journal (journal half of proof_expectation MET). Open defects: stale/incomplete build identity in wait evidence, flat 60 s wait budget firing on a healthy expected build, and late/duplicate reviewer wake dispatch with daemon request-file errors plus a stray launch_error on an unrelated old wake. No source/config edit, no build, no test run, no claim, no behavior proof claimed.

1) Acceptance check (issue-d26c5dd08d8e)
- MET: wait_id game-dll-build:2026-12-15T03:44:19.986Z; kind game-dll-build; stage game_build; budget_seconds 60.0; elapsed_seconds 60.332; started_utc 2026-12-15T03:44:19.986Z; source_generation 19; request_ids [build-request-c5b13fe81dbf]; paths devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py. Issue readiness ready=true score=10 missing=[]; reproduction/expected_behavior/acceptance/paths/proof_expectation present. Estimated trigger 03:45:20.318Z (started + 60.332 s); coord.issue.opened seq 60182 at 03:45:20.605Z (+0.287 s); wake.queued 03:45:21.496Z (+1.178 s from trigger).
- MET: exactly one build-friction issue exists for this wait_id (brain.db issues query evidence LIKE wait_id => 1 match, issue-d26c5dd08d8e). No duplicate wait issue created.
- MET: exactly one reviewer wake queued for this wait occurrence: wake-9bb545491bf3, one wake.queued 03:45:21.496Z (agent build-wait-reviewer, issue issue-d26c5dd08d8e, condition manual); one request file .dev/agent-wake/requests/wake-9bb545491bf3.json (created 03:45:21.492Z, status launched, attempts 2, defer_seconds 19960, child_pid 16612, follower_pid 8568). Only one wake request references issue-d26c5dd08d8e.
- MET: dev-loop wait journal events are present in logs/2026-12-15/20261215_034100/dev-loop/events.jsonl: line 61 dev-loop.wait.reviewer-wake at 03:45:22.698Z (wait_id, issue, wake.queued true); line 62 dev-loop.wait.over_budget at 03:45:22.699Z (full wait fields, issue issue-d26c5dd08d8e, created true). This meets the journal half of proof_expectation; the journal-drop defect issue-6e2d7b91e7d9 did not recur. Anomaly in line 61: wake object has adapter "codex", queued true, launch_result "", and launch_error traceback ending PermissionError [WinError 5] Access is denied renaming requests/wake-f7afd112911c.json.tmp -> wake-f7afd112911c.json (agent-wake.py run_once line 1071 _record_deferral -> write_json os.replace). wake-f7afd112911c is the unrelated 2026-12-14T21:17:40Z wake for issue-1767801be637 (status delivered, attempts 2), so the synchronous run --once drain hit that old request's file lock; this wait's own wake was still queued once (wake-9bb545491bf3).
- PARTIAL: build/run identity in evidence is stale/incomplete. evidence.build_id 2026-12-15T03:40:54.990869Z matches the runtime EXE artifact_id/build_id in logs/2026-12-15/20261215_034100/run.json (2026-12-15T03:40:54.990869Z:bce1664e3573545f32a2f6b96f10b797d9c6902062ff38e8ba81b0ab567865a3) and dev-loop.launch.stage build_identity_match, not the DLL attempt. evidence.generation 1273 is the previous published generation (attempt game-dll-20261215T033201497754Z-13d233 published generation 1273 at 03:37:51Z) while the in-flight attempt was game-dll-20261215T034420465447Z-0b048e, which published generation 1274 at 03:45:55Z. The attempt id appears nowhere in evidence; no run_id applies to a build wait (runtime run 20261215_034100 is not linked in evidence). request_ids [build-request-c5b13fe81dbf] and source_generation 19 match. Cause unchanged: devscripts/dev-loop.py check_wait_budget game-dll branch sets build_id=self.latest_build and generation=self.game_build_generation (lines ~4601-4613), with game_build_generation assigned only after completion (~3750). Same defect tracked by issue-9a4503f6ed68.
- NOT RECURRING: evidence.reason is readable this time: "[GAME BUILD] revision=1538831e5332b51c70997d9548879ac04094eb86efb341f93f81ad1bd57adaa4 sources=748 jobs=1 priority=below_normal cache=build\game\objects\efd78c1734aaf4da seeded=0 policy=auto cpu=100.0 ram_mb=1564.1". It matches the worker's stdout [GAME BUILD] banner (devscripts/game_build_worker.py:2674-2678) emitted at 03:44:35.330Z (elapsed 14.856 s; progress line 119). The raw-truncated-tail defect issue-6e08d89b55e3 did not recur.
- NOT RECURRING: build note/why present. Postmortem notes has one entry (note_id d3b4d65ab208, expected_seconds 180.0, changes "Add authoritative client-mirror presentation cues and finalize debug ray samples/log throttle", why non-empty), why_missing=false, postmortem why non-empty. The why_missing defect issue-77aebc00bf8d did not recur.
- PARTIAL: reviewer wake dispatch was late and launched twice (details in section 3); tracked by issue-84c584957e65.

2) Waited-on build facts (.dev/build-timings/game-dll-20261215T034420465447Z-0b048e.json/.jsonl/.resource.json)
- Attempt game-dll-20261215T034420465447Z-0b048e succeeded: started 03:44:20.465Z (jsonl build.started 03:44:20.474Z), completed 03:45:55.390Z, ready_utc 03:45:55.367Z, total_seconds 94.925, worker_total_seconds 83.956, success=true, no_op=false; published generation 1274 DLL build\game\generation-1274\game-g1274.dll; revision 1538831e5332b51c70997d9548879ac04094eb86efb341f93f81ad1bd57adaa4; source_generation 19; changed_paths [src/vehicles/vehicle-system.cpp]; request build-request-c5b13fe81dbf (agent presentation, issue issue-30da01e20757, kind integration, why "Add client-mirror presentation cue reducer for connected client jump/flip/boost events", expected_seconds 240, created 03:44:13.001Z, approved 03:44:13.433Z actor auto:no_peers, queued 03:44:19.982Z, building 03:44:20.060Z, published 03:45:55.608Z). Journal dev-loop.game-build.result 03:45:54.208Z gen 1274; dev-loop.game-generation.ready 03:45:55.824Z.
- At the 03:45:20.318Z trigger (~59.853 s after attempt start; elapsed 60.332 s from wait start 03:44:19.986Z) the build was in changed_source_preflight/compile: worker banner at 03:44:35.330Z showed sources=748 jobs=1 priority=below_normal seed=0 policy=auto cpu=100.0 ram_mb=1564.1 and line 120 reported [BUILD PRESSURE] host saturated (host_saturated_aggressive_jobs); using aggressive memory-aware jobs=1. src/vehicles/vehicle-system.cpp started 03:44:35.610Z and was still compiling at trigger (~44.7 s into its run), completed 03:45:34.199Z after 58.534 s (queue_wait_ms 0.392); module-identity-provider.cpp completed 03:45:39.655Z after 1.13 s. Build was progressing, not stalled; ~34.6 s remained at trigger.
- Phase durations ms: changed_source_preflight 58832.599, compile 2988.015 (identity provider + overhead), link 11089.479, toolchain_setup 4715.473, object_cache_scan 4031.54, publish 1227.297, coherence_validation 619.306, vendor_compile 8.035, identity_and_cache 46.743. Compiled 2, skipped 747; cache compiled 2, skipped 747, invalidations []. Slowest compiles: vehicle-system.cpp 58.534 s, module-identity-provider.cpp 1.13 s.
- Postmortem: budget source note 180.0 s, class under, overrun -85.075 s, expected_overrun_seconds -85.075; why present; why_missing=false; notes 1 entry. Suggestions: compile dominates (60.2 s; inspect src/vehicles/vehicle-system.cpp and top 5 slowest TUs); resource pressure peak host CPU 100.0%, minimum free memory 502 MB.
- Resource sidecar .dev/build-timings/game-dll-20261215T034420465447Z-0b048e.resource.json: status captured, sample_count 95 @1 s over duration 94.916 s, errors=[]; mean host CPU 91.306%, peak 100.0%, minimum available memory 525,873,152 B (~501.5 MiB); unavailable_fields matched_prebuild_resource_baseline, host_commit_charge_and_limit, client_mode_independent_confirmation; runtime_alignment status mode_unverified / client_mode_unverified, reason fresh_authoritative_mode_missing_or_stale, run_id 20261215_034100, server_pid 28684 vehicle_freeplay (61 ticks, 0 NPCs, 1 player), client_pid 7372 FPS 152.06 (153 frames, 153 over budget, max 9.065 ms, p95 7.541 ms). Association only, not causation; missing sample is unknown, not zero.
- Policy note: the flat 60 s wait budget fired 0.332 s past threshold on a healthy whole-game DLL build that published at 94.925 s, 85.075 s under its attached 180 s note expectation (and 145.075 s under the request's 240 s expectation). This is wait-policy noise relative to expected duration and live progress, not a stalled builder; budget calibration and stale identity remain owned by issue-9a4503f6ed68.
- Journal context: watcher logged dev-loop.watcher.recovery-blocked at 03:45:33.274Z, 03:45:45.639Z, 03:45:51.746Z, 03:45:51.762Z (authenticated status request failed / unresponsive / active build preserved), then client exit nonzero 03:45:56.851Z and daemon exit code 1 03:45:56.877Z after the build had published (dev-loop.game-generation.ready 03:45:55.824Z); watcher restarted daemon pid 24464 at 03:45:59.522Z. The wait events (03:45:22Z) were already journaled before this. Causation with host pressure is unknown; observation only.

3) Wake dispatch facts (.dev/agent-wake/events.jsonl and requests/wake-9bb545491bf3.json)
- wake.queued 03:45:21.496Z (agent build-wait-reviewer, issue issue-d26c5dd08d8e, condition manual); exactly one wake.queued and one request file; request attempts=2, defer_seconds=19960, child_pid 16612, follower_pid 8568, adapter opencode, session_id ses_d8701542cffeAyqjjfKfRK3TR9, status launched, deferred_utc 09:17:20.050Z, claimed_utc 09:18:05.529Z, launched_utc 09:18:05.543Z.
- 238 wake events total for wake-9bb545491bf3: 1 wake.queued; 84 wake.deferred from 03:45:23.130Z to 09:17:20.054Z (45 build_in_progress:batch_build_pending, 18 wake_quota, 14 build_in_progress:game_dll_building, 7 build_in_progress:batch_build_active); 142 wake.daemon.error on requests/wake-9bb545491bf3.json.tmp/.json from 03:50:27.707Z to 09:15:23.279Z across 6 daemon PIDs (772:30, 2440:24, 5052:16, 26100:29, 18392:14, 29412:29): WinError 5 access denied 97, Errno 13 permission denied 28, WinError 32 in use 17; 2 wake.deferred.override; 2 wake.claimed; 2 wake.launched; 1 wake.retry; 1 wake.adapter; 2 wake.session; 1 wake.session.opened.
- First override 09:16:28.038Z pid 5052 (defer_override:resource_pressure:ram:1598mb, age 19866.5 s, active_wakes 1) -> wake.claimed(codex) 09:16:28.053Z pid 5052 -> wake.launched(codex) 09:16:28.091Z pid 25752 (below_normal, during_build false). wake.retry 09:17:18.921Z pid 18392 switched to opencode after 50.830 s.
- Second override 09:18:05.511Z pid 2440 (ram:1652mb, age 19964.0 s, active_wakes 1) -> wake.adapter(opencode) 09:18:05.529Z -> wake.claimed(opencode) 09:18:05.531Z -> wake.launched(opencode) 09:18:05.545Z pid 16612; wake.session 09:18:06.796Z pid 8568 and 09:18:07.129Z pid 18392; wake.session.opened 09:18:07.024Z pid 8568 (session ses_d8701542cffeAyqjjfKfRK3TR9, attempts 1).
- Queue-to-first-launch 19,866.595 s (~5 h 31 m 6.6 s); queue-to-final-launch 19,964.049 s (~5 h 32 m 44 s); wait-start-to-final-launch 19,965.559 s (~5 h 32 m 45.6 s); first-to-final launch 97.454 s. Two wake.launched events for one wait_id: queue-once held, launch-once failed. Same defect tracked by issue-84c584957e65; recurrence appended there along with the run --once old-request launch_error.

4) Evidence-gap check
- brain_check.build_resource_gaps listed the same three gap_keys: build-resource-sampling:game-dll-20261215T073921341220Z-a5333d, build-resource-sampling:game-dll-20261215T064734226571Z-ecaec0, build-resource-sampling:game-dll-20261215T064350555223Z-35b008. All three are already recorded on issue-b9edd402e658 (evidence-gap msg-8633524fb40b at 08:02:43Z) and were not duplicated here. The waited-on attempt game-dll-20261215T034420465447Z-0b048e shows the same unavailable-field pattern (matched_prebuild_resource_baseline, host_commit_charge_and_limit, client_mode_independent_confirmation) in its resource sidecar; missing samples are unknown, not zero, and no new gap_key was added for past attempts.
- User context: 1 linked message on this issue (ctx-9a23b1c30aaa, quote_hash f74404e5..., source ses_d8701542cffeAyqjjfKfRK3TR9:msg_278feabe8001hge3Ikm2Pko83g) is this reviewer wake prompt, not a separate user requirement to repeat.

5) Recurrences and dedup
- No occurrences appended on this issue (new wait_id, not a recurrence of an earlier issue).
- Appended recurrence to issue-84c584957e65 (late/duplicate reviewer wake dispatch; includes 142 daemon request-file errors, 2 launches, and the unrelated old-request PermissionError launch_error in dev-loop.wait.reviewer-wake).
- Appended recurrence to issue-9a4503f6ed68 (stale/incomplete wait build identity and flat 60 s wait budget policy on this healthy 94.925 s build; resource sidecar fields).
- No recurrence appended to issue-6e08d89b55e3 (reason readable), issue-6e2d7b91e7d9 (journal events present), or issue-77aebc00bf8d (why present, why_missing false).
- Sibling wait issues (e.g., issue-a62a7ec8e306, issue-5b200722f326, issue-1efc3d386678, issue-4611062ade7b) are separate wait_ids, not duplicates of issue-d26c5dd08d8e.

Assessment
- Genuine over-budget trigger (60.332 s vs 60.0 s) during a healthy, progressing 94.925 s whole-game DLL build that published generation 1274 and finished 85.075 s under its attached 180 s note expectation; not a stalled builder. Acceptance partially met: issue record and single queued reviewer wake exist and dev-loop wait journal events are present, but evidence build_id/generation are stale (previous EXE artifact/generation, no attempt id) and the reviewer wake was queued exactly once yet dispatched ~5 h 32 m late and launched twice with 142 daemon request-file errors. Reason text, build note/why, and journal events are correct for this occurrence. No source/config edit, no build, no test run, no claim, no fix, no behavior proof claimed.
- Unknowns: whether host pressure (mean 91.306% CPU, minimum 501.5 MiB available) lengthened the 58.534 s vehicle-system.cpp compile, since no matched prebuild baseline exists; attribution of the 142 daemon.request file errors across the 6 daemon PIDs; whether the daemon nonzero exit at 03:45:56.877Z (after publish) is related to host load or the client nonzero exit at 03:45:56.851Z.
