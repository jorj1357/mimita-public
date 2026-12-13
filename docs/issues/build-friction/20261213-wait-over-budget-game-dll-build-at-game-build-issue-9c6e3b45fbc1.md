# issue-9c6e3b45fbc1: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-13T21:41:18.929Z — opencode

<!-- user-context:ctx-8990278beb7b -->
Context: `ctx-8990278beb7b`
Source reference: `ses_d8ea59e31ffeVJOc63mWtjh2K5:msg_2715a62040012g7UtpwqHmtjPR`

> MiMITA agent-wake wake-02d3745c3179 | agent build-wait-reviewer | issue issue-9c6e3b45fbc1 | task: Review build/test wait issue issue-9c6e3b45fbc1. The wait is game-dll-build at stage game_build, elapsed 60.453s, wait_id game-dll-build:2026-12-13T19:57:04.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-13T19-58-07.062Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-02d3745c3179
> Coordination agent: build-wait-reviewer
> Issue: issue-9c6e3b45fbc1
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-9c6e3b45fbc1 --agent build-wait-reviewer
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
> Review build/test wait issue issue-9c6e3b45fbc1. The wait is game-dll-build at stage game_build, elapsed 60.453s, wait_id game-dll-build:2026-12-13T19:57:04.950Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## User context

### 2026-12-13T21:41:19.064Z — opencode

<!-- user-context:ctx-a4899f47ebbc -->
Context: `ctx-a4899f47ebbc`
Source reference: `ses_d8ea59d31ffeCpr9qSKRvR3Ebr:msg_2715a62f4001KYBWHNEZMNbKbx`

> MiMITA agent-wake wake-02d3745c3179 | agent build-wait-reviewer | issue issue-9c6e3b45fbc1 | task: Review build/test wait issue issue-9c6e3b45fbc1. The wait is game-dll-build at stage game_build, elapsed 60.453s, wait_id game-dll-build:2026-12-13T19:57:04.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-13T19-58-07.062Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-02d3745c3179
> Coordination agent: build-wait-reviewer
> Issue: issue-9c6e3b45fbc1
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-9c6e3b45fbc1 --agent build-wait-reviewer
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
> Review build/test wait issue issue-9c6e3b45fbc1. The wait is game-dll-build at stage game_build, elapsed 60.453s, wait_id game-dll-build:2026-12-13T19:57:04.950Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-13T21:53:34.627Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Review of wait occurrence game-dll-build:2026-12-13T19:57:04.950Z
Reviewer: build-wait-reviewer (wake-02d3745c3179)

1) Acceptance check - MET
- Issue carries wait_id, kind game-dll-build, stage game_build, elapsed 60.453s, budget 60.0s, source_generation 6, request_ids [build-request-1590b8ca9ff2], reason "building whole-game revision 99bb5b8f0ec0", started_utc 2026-12-13T19:57:04.950Z.
- Exactly one reviewer wake exists for this wait_id: .dev/agent-wake/requests/wake-02d3745c3179.json (created 2026-12-13T19:58:07.062Z, agent build-wait-reviewer, status launched). `rg "game-dll-build:2026-12-13T19:57:04" .dev/agent-wake` returns only that file, so no duplicate wake.
- Issue readiness: ready=true, missing=[] (score 10). No missing reproduction/expected/acceptance/paths/proof fields.

2) The wait was real work, not a stall
Correlated attempt: game-dll-20261213T195705449841Z-53c3b1 (.dev/build-timings/game-dll-20261213T195705449841Z-53c3b1.json).
- generation 1206, source_generation 6, request_ids [build-request-1590b8ca9ff2] (matches the issue evidence)
- started_utc 2026-12-13T19:57:05.450Z, completed_utc 2026-12-13T20:28:58.627Z
- total_seconds 1913.177 (~31.9 min), success=false, failed_phase=compile
- phase_durations_ms: compile 1599894.779, object_cache_scan 198162.012
- worker_error "compile failed: 1 file(s) in 1599.842s"
- attempt_timeout_seconds 3600.0, so this was NOT an attempt_timeout; it was a real compile that failed
- First compile error (worker_errors[0]): from src/vehicles/vehicle-system.cpp:8 include chain -> C:/mimita-reference/rocketsim/src/Math/MathTypes/MathTypes.h:14 "member 'RocketSim::Vec::x' must be ..." in the constexpr Vec constructor.
So the 60.453s wait fired during genuine work and the build later failed on the RocketSim/MathTypes constexpr defect, not on the wait mechanism. This is the same RocketSim/vehicle compile blocker reported for issue-9b0d1593fdd1.

3) Record defects that recurred (already tracked in issue-6e08d89b55e3; no duplicate issue filed)
- evidence.build_id = 2026-12-13T18:49:22.592833Z is the cold EXE artifact (.dev/builds/2026-12-13T18-49-22.592833Z/build-identity.json, request 2026-12-13T18:48:33.031Z-82020974:mode3:cold, source_generation 92), not the in-flight game-DLL attempt.
- evidence.generation = null; the in-flight attempt was generation 1206.
- The readable-reason half did NOT recur: evidence.reason is "building whole-game revision 99bb5b8f0ec0" (human readable), unlike the 240-char JSON tails recorded in issue-6e08d89b55e3.
The original evidence JSON is preserved unchanged; this review adds the correlation rather than overwriting it.

4) Evidence gap: the dev-loop wait event is not durable on disk for this occurrence
The proof expectation is "Dev-loop wait event plus the issue record and reviewer wake record" - only 2 of 3 are retrievable.
- `rg "game-dll-build:2026-12-13T19:57:04.950Z" logs` -> 0 hits.
- `rg "game-dll-build:2026-12-13T19:57:04" .dev logs` -> 1 hit, the wake request file.
- `rg "wait.over_budget" .dev --glob "*.log"` -> 0 hits.
So `dev-loop.wait.over_budget` was not persisted for this wait (the daemon at 19:57 had no run journal; nearby logs/2026-12-13/20261213_195139/dev-loop/events.jsonl contains only parallel-run events). Treat as unknown, not zero: a rotated/uncaptured daemon journal cannot be ruled out. Same event was persisted normally for earlier waits (e.g. logs/2026-12-13/20261213_171649/dev-loop/events.jsonl:1039), so this is a persistence gap, not a missing mechanism.

5) Policy observation: fixed 60s budget for whole-game builds is miscalibrated (evidence, not inference)
- Between 2026-12-09 and 2026-12-13 the brain holds ~60 "Wait over budget" build-friction issues; 17 were created on 2026-12-13 alone, all with elapsed 60.0-62.6s (11 game-dll-build/game_build, 3 exe-build-queue, 3 exe-build), all still new/in_review, priority high, unowned.
- Measured game-DLL attempt durations in the same window: 53c3b1 1913.177s, game-dll-20261213T204836424809Z-a6896d 242.864s, game-dll-20261213T212813374976Z-14dde8 40.561s, game-dll-20261213T210422784255Z-c6a418 13.156s. A 60s threshold therefore fires on essentially every whole-game build.
- The spec mandates the behaviour: docs/specs/dev-loop/change-to-evidence-latency.md:191-196 (60s for any EXE, queued EXE, or game-DLL build, wait_id as dedup key). docs/specs/dev-loop/agent-build-queue.md:416-418 requires repeated waits to propose a concrete engineering change and a metric target.
Smallest useful next step (needs a human decision because it changes shared wait policy; not implemented here): make the wait budget kind-specific (e.g. game-dll-build budget >= max(60s, postmortem expected_seconds) or measured p50/p95 per changed-source count), and/or record repeated same-kind waits as occurrences on one engineering issue instead of N high-priority issues. Candidate metric target: fewer than 1 auto-created game-dll-build wait issue per whole-game build while still creating one within 60s for a genuinely idle slot (exe-build-queue/build_pending).

6) Confidence
- Mechanism (one issue + one wake per wait_id): high - direct DB record, wake file, and build-timings correlation.
- Stale build_id/generation defect recurrence: high - identity JSON cross-check.
- Absent wait journal event: medium - searched logs and .dev; an unrecorded/rotated daemon journal is possible.
- Policy miscalibration: high for the measured issue rate; the best replacement threshold is a design decision, not proven.
Verdict: confirmed wait occurrence with real work; acceptance met; open evidence/record defects tracked elsewhere; policy budget needs human decision. No source edits made and no file claimed.

## Agent suggestion

### 2026-12-13T21:56:33.723Z — build-wait-reviewer

Addendum to the review above (same wait, same reviewer session ses_d8ea59d31ffeCpr9qSKRvR3Ebr, wake-02d3745c3179). This issue stays the single occurrence record; no duplicate issue created.

A) Build-stage accounting for attempt game-dll-20261213T195705449841Z-53c3b1 (.dev/build-timings/game-dll-20261213T195705449841Z-53c3b1.json, request build-request-1590b8ca9ff2, generation 1206):
- requested 18:57:45.823Z; approved 19:49:53.911Z (auto:peers_idle) = 3128.088 s; seal-to-start 3559.639 s; queued 19:57:04.934Z; building 19:57:05.116Z; failed 20:28:58.627Z. request_created_to_terminal = 5472.804 s (91.2 min) against a 60 s wait alarm.
- compiled 258 / skipped 452. All 32 recorded cache invalidations have reason "missing or invalid dependency file". object_cache_scan 198.162 s, compile 1599.895 s, link 0.0 s (failed before link).
- 79 worker-capacity changes during 1913 s: 33 drops to 1, 36 to 2, 10 to 3 (memory_aware_jobs 55, host_saturated_aggressive_jobs 24). Max per-TU queue wait 1581.849 s (map-config.cpp 426.2 s, map-editor.cpp 244.7 s queue / 200.4 s compile). Peak host CPU 100%, minimum free RAM 373 MB.
- compile_sum_ms 2231707.708 vs compile phase 1599894.779 = 1.39 average parallelism, so jobs were above 1 for part of the run although the [GAME BUILD] line says jobs=1. Treat jobs=1 as a final sample, not the run's capacity.

B) Wake dispatch for this one wait (one request, but not a bounded launch):
- wake.queued 19:58:07.068Z; first claim 21:39:41.747Z (101.6 min later) after 44 wake.deferred rows: 21 batch_build_pending, 16 game_dll_building, 4 batch_build_active, 3 wake_quota. First start forced by defer_override at 1553 MB free RAM.
- 3 claims / 3 launches for the single wake: codex pid 7408 at 21:39:41.788Z (exited; wake.retry to opencode at 21:40:30.276Z), then opencode pid 30284 at 21:41:17.937Z and pid 26092 at 21:41:18.078Z. One session was opened (21:41:20.935Z), so the duplicate launches converged this time.
- 22 wake.daemon.error rows on the same request file across 4 daemon pids (23884 x10, 5252 x9, 31724 x2, 25344 x1): Errno 13 x9, WinError 5 x8, WinError 32 x5 while renaming wake-02d3745c3179.json.tmp.

C) Journal gap with exact boundaries (strengthens part 4):
- root daemon journal logs/2026-12-13/20261213_171649/dev-loop/events.jsonl ends 2026-12-13T19:49:39.822Z (dev-loop.watcher.recovery-blocked then dev-loop.watcher.restarted).
- next root daemon journal logs/2026-12-13/20261213_205805/dev-loop/events.jsonl starts 2026-12-13T20:58:05.242Z. Between them only short isolated-test-run journals exist.
- .dev/last-dev-loop-exit.json watch_log_tail shows restarts at 19:49:39.807Z (20300->7804) and 19:49:42.380Z (source-hash-changed), then "DEV-LOOP EXIT: pid=27508 exit code unavailable" at 19:59:14.781Z. A daemon that died without a persisted run journal explains the missing dev-loop.wait.over_budget row; keep it labelled unknown, not proven absent by design.

D) Issue-volume correction: the issue DB has 19 build-friction issues created 2026-12-13 (12 game-dll-build/game_build, 3 exe-build-queue, 2 exe-build, 2 other). 23 game-dll attempts exist today; the 6 successes took 13.156, 40.561, 77.873, 143.75, 147.031 and 242.864 s, so 4 of 6 exceeded the 60 s budget.

Verdict unchanged: acceptance met for this occurrence; no source edited; no file claimed. Open items: kind-specific wait budget (human decision, issue-9a4503f6ed68 thread), stale wait-record identity (issue-6e08d89b55e3), wake dispatch (issue-84c584957e65).
