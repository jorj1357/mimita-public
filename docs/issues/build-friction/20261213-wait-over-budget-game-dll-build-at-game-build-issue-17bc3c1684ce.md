# issue-17bc3c1684ce: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-13T21:58:25.169Z — opencode

<!-- user-context:ctx-3efde5f8750a -->
Context: `ctx-3efde5f8750a`
Source reference: `ses_d8e95f53fffe1zwnF0T0WfTRIs:msg_2716a0b68001hghIj7xB34vkP7`

> MiMITA agent-wake wake-2d33bd5da7d8 | agent build-wait-reviewer | issue issue-17bc3c1684ce | task: Review build/test wait issue issue-17bc3c1684ce. The wait is game-dll-build at stage game_build, elapsed 60.302s, wait_id game-dll-build:2026-12-13T20:29:24.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-13T20-30-26.140Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-2d33bd5da7d8
> Coordination agent: build-wait-reviewer
> Issue: issue-17bc3c1684ce
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-17bc3c1684ce --agent build-wait-reviewer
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
> Review build/test wait issue issue-17bc3c1684ce. The wait is game-dll-build at stage game_build, elapsed 60.302s, wait_id game-dll-build:2026-12-13T20:29:24.540Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-13T22:04:35.508Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Review of wait occurrence game-dll-build:2026-12-13T20:29:24.540Z
Reviewer: build-wait-reviewer (wake-2d33bd5da7d8)
Verdict: confirmed-with-open-defects. The 60 s wait is a true symptom of a 307.7 s build that failed; the wait hook itself did not misreport. The reviewer wake was queued once but launched twice after ~88 min of deferral.

1) Acceptance check (issue-17bc3c1684ce)
- MET: record carries wait_id (game-dll-build:2026-12-13T20:29:24.540Z), stage game_build, elapsed 60.302 s, budget 60.0 s, build_id 2026-12-13T20:29:19.908097Z, source_generation 11, request_ids ["2026-12-13T19:59:19.463Z-346a140a:mode3:game"], plus started_utc.
- NOT MET (already tracked): reason is an unreadable mid-JSON tail ending "record_overhead_ms:5.614". Same defect as issue-6e08d89b55e3; not re-filed here.
- PARTIAL: exactly one wake.queued exists (20:30:26.142Z), but there were 2 wake.claimed + 2 wake.launched for the same wake (21:50:16.016/125Z pid 23884; 21:58:24.444/460Z pid 25344) and 1 wake.session.opened (21:58:25.428Z). This contradicts issue-84c584957e65 proof expectation ("one wake.launched ... with no duplicate launches").

2) Build evidence (.dev/build-timings/game-dll-20261213T202924651667Z-3999f3.json/.jsonl)
- Attempt game-dll-20261213T202924651667Z-3999f3: started 20:29:24.658Z, completed 20:34:32.374Z, total 307.723 s (over 5x the 60 s note budget; overrun 247.723 s), failed_phase=compile, failure_class=compile-failed, generation=1206, success=false, compiled=0.
- First failing TU: src/vehicles/vehicle-system.cpp at 20:34:31.273Z (9.945 s compile). First errors: C:/mimita-reference/rocketsim/src/Math/MathTypes/MathTypes.h:14:9 member 'RocketSim::Vec::{x,y,z,_w}' must be initialized by mem-initializer in 'constexpr' constructor; C:/mimita-reference/rocketsim/src/RLConst.h:124:40 'M_PI' not declared (also 178:49, 357:41, 358:41, 359:41 'M_PI_4'). Verbose lines label C:/mimita-reference/rocketsim as the include source.
- Resource sample captured (no missing-sample gap for this attempt): peak host CPU 100.0%, mean 85.071%, minimum available 186,839,040 bytes (178.2 MB), duration 307.718 s; aligned run 20261213_203346 server team_deathmatch, client atdm.glb, 9 NPCs/1 player, client FPS 149.87, p95 frame 10.42 ms, server tick total 191.97 ms.
- Contention: max per-TU queue wait 259.785 s (mean 3.12 s); slowest TUs world-project-store.cpp 54.983 s (queue 187.8 s), world-gltf-loader.cpp 20.401 s, api-client.cpp 17.023 s, vehicle-test-driver.cpp 16.934 s (queue 242.8 s).

3) Wake evidence (.dev/agent-wake/events.jsonl)
- wake.queued 20:30:26.142Z (60.302 s after wait start).
- 38 wake.deferred events from 20:30:26.965Z; fields show build_in_progress (game_dll_building then batch_build_pending), cpu_percent 97.44-100.0, available_ram_mb 601.1-1466.2.
- 49 wake.daemon.error events, all on the same request file rename: 26x "[WinError 5] Access is denied: ...\requests\wake-2d33bd5da7d8.json.tmp -> ...json", 14x "[Errno 13] Permission denied: ...json.tmp", 9x "[WinError 32] ... file is being used by another process: ...json.tmp".
- Two launches: first wake.deferred.override + claimed + launched at 21:50:16.001/016/125Z (pid 23884); wake.retry at 21:51:03.663Z and .672Z from pids 31724 and 25344; second override/adapter/claimed/launched at 21:58:24.418/441/444/460Z (pid 25344), then wake.session 21:58:25.168Z and session.opened 21:58:25.428Z.
- Dispatch delay queued-to-launched = 5,278.3 s (~87 min 58 s). Cause of the deferrals is resource policy (CPU/RAM); the duplicate claims and .tmp lock errors are a separate dispatch defect consistent with multiple agent-wake daemons racing on the same request.

4) Assessment and ownership
- The wait record is valid; the wait overran because the build itself was slow (307.7 s) and failed. So the wait policy did not create a false issue.
- Root cause 1 (build failure): MiMITA TU compiler errors originating in C:/mimita-reference/rocketsim headers. Related: issue-9b0d1593fdd1. Observation, not inference: this attempt reached MiMITA compile (translations were dispatched) but failed on a MiMITA source that includes the reference RocketSim headers; the later 21:28 attempt published generation 1215 with a cached build/dependencies/rocketsim.
- Root cause 2 (latency/duplication): reviewer wake deferral under CPU 100% plus duplicate daemon claims and request-file lock races. Related: issue-84c584957e65 (late dispatch/duplicate launches) and issue-2a5c5da53565 (dev-loop behavior under high CPU/memory).
- Unknown: which daemons owned pids 23884/31724/25344 and whether the 21:50 launch produced a second reviewer session. Not inferable from the journal beyond the events above.
- Next step: no source edit from this review; the actionable fix belongs to the wake dispatcher (single-owner claim + retry-safe atomic request write) and to the RocketSim include/dependency path. I will append the wake occurrence to issue-84c584957e65 and the compile-path evidence to issue-9b0d1593fdd1.
