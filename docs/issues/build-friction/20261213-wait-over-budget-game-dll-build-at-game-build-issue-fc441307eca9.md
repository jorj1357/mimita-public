# issue-fc441307eca9: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-14T02:44:02.023Z — opencode

<!-- user-context:ctx-492e7a5a870b -->
Context: `ctx-492e7a5a870b`
Source reference: `ses_d8d9078c4ffeUuYtQevyaHu7rw:msg_2726f87ec001wvP70W6yPl8I9Z`

> MiMITA agent-wake wake-67bdfb3ff7d9 | agent build-wait-reviewer | issue issue-fc441307eca9 | task: Review build/test wait issue issue-fc441307eca9. The wait is game-dll-build at stage game_build, elapsed 61.102s, wait_id game-dll-build:2026-12-13T22:34:28.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-13T22-35-30.938Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-67bdfb3ff7d9
> Coordination agent: build-wait-reviewer
> Issue: issue-fc441307eca9
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-fc441307eca9 --agent build-wait-reviewer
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
> Review build/test wait issue issue-fc441307eca9. The wait is game-dll-build at stage game_build, elapsed 61.102s, wait_id game-dll-build:2026-12-13T22:34:28.186Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Context

### 2026-12-14T02:57:55.949Z — build-wait-reviewer

related_build: 2026-12-13T22:06:25.736983Z
related_run: 20261213_221411
evidence: {'budget_seconds': 60.0, 'build_approved_expected_seconds': 300.0, 'build_attempt_id': 'game-dll-20261213T223428559184Z-de2f82', 'build_generation_observed': 1216, 'build_id': '2026-12-13T22:06:25.736983Z', 'build_slowest_tu_seconds': 52.502, 'build_success': True, 'build_total_seconds': 157.016, 'elapsed_seconds': 61.102, 'generation': None, 'journal': 'logs/2026-12-13/20261213_221411/dev-loop/events.jsonl', 'kind': 'game-dll-build', 'reason': '0016.0,"build_attempt_id":"game-dll-20261213T223428559184Z-de2f82","source_generation":10,"generation":1216,"revision":"1fa164d7d6099349fc35f5ff7306e152599c144c4d8b1e9f88e615bb87d2787e","progress_write_ms":16.082,"record_overhead_ms":17.79}', 'related_run': '20261213_221411', 'request_ids': ['build-request-8baefd793087'], 'source_generation': 10, 'stage': 'game_build', 'started_utc': '2026-12-13T22:34:28.186Z', 'wait_id': 'game-dll-build:2026-12-13T22:34:28.186Z', 'wake_id': 'wake-67bdfb3ff7d9', 'wake_launch_latency_seconds': 14910.2}

## Review (confirmed-wait-policy-noise)

### 2026-12-14T02:58:05.043Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Review of wait occurrence `game-dll-build:2026-12-13T22:34:28.186Z`

Reviewer: build-wait-reviewer (wake-67bdfb3ff7d9, session session-36ece0a368a5), 2026-12-14.
Read-only: no source/config/doc edit, no build requested or approved, no dev-loop control, no game run, no process stopped, no issue closed, no fix or runtime proof claimed.

VERDICT: `confirmed-wait-policy-noise` — the wait record is complete and fired exactly once, but it is a false-positive friction signal: a healthy 157.0 s whole-game DLL build that published generation 1216 under its own approved 300 s budget. Two dispatch defects were also observed on this wake (late launch, 1,297 daemon errors) and are appended to the canonical dispatch issue, not duplicated here.

## Prior-mention check
1 distinct user message linked to this issue: `ctx-492e7a5a870b` (this wake prompt itself). No separate human requirement is repeated here; no user repeat is requested.

## Readiness
`issue readiness` = ready, score 10/10, `missing=[]`. Nothing needed filling in reproduction / expected behavior / acceptance / paths / proof expectation. Only run and build identity were absent, now recorded via `issue context` (`related_run=20261213_221411`, `related_build=2026-12-13T22:06:25.736983Z`, evidence extended, existing `wait_id` preserved).

## Acceptance for this occurrence — MET
- Exactly one issue carries `wait_id game-dll-build:2026-12-13T22:34:28.186Z` (this one); direct SQL on `.dev/agent-coord/brain.db` returns 1 row for that wait_id, so a later scan did not duplicate it.
- Exactly one wake request exists for this wait: `.dev/agent-wake/requests/wake-67bdfb3ff7d9.json` (`wake.queued` 2026-12-13T22:35:30.940Z). Launch behaviour is a separate defect, below.
- Record carries stage `game_build`, elapsed 61.102 s, budget 60.0 s, `source_generation` 10, request `build-request-8baefd793087`, attempt `game-dll-20261213T223428559184Z-de2f82`, started_utc, evidence JSON, doc path.
- Dev-loop journal `logs/2026-12-13/20261213_221411/dev-loop/events.jsonl` lines 81–82: `dev-loop.wait.reviewer-wake` (`queued: true`, wake-67bdfb3ff7d9) and `dev-loop.wait.over_budget` (`created: true`) at 2026-12-13T22:35:33.86Z, dev-loop pid 30260, run 20261213_221411.

## Build that produced the wait (same journal)
- 22:34:28.186Z attempt `game-dll-20261213T223428559184Z-de2f82` starts (`build.started` 22:34:28.706Z, `.dev/build-timings/game-dll-20261213T223428559184Z-de2f82.jsonl`).
- 22:34:42.769Z `dev-loop.game-build.started`; four TUs compile: 4.425 s, 52.502 s, 22.305 s, 30.478 s.
- 22:37:01.976Z `dev-loop.game-build.result` status `ok`, generation 1216, compiled 4; 22:37:06.166Z `dev-loop.game-generation.ready`.
- Attempt summary: `success=true`, `total_seconds=157.016`, `compile_sum_ms` ≈ 110.4 s, slowest TU `src/entities/player-animation.cpp` 52.502 s, `postmortem.expected_seconds=300.0` (build notes from luau-editor-spec expected 300 s), overrun −142.98 s (under budget), max per-TU queue wait 74.9 s, peak host CPU 100 %, minimum free memory 2258 MB.
- The 61.102 s figure is simply the first `check_wait_budget` scan after crossing 60.000 s (1 s cadence, `devscripts/dev-loop.py:4104-4165`); the build was not stalled, wedged, or avoidable-blocked at that moment.

## Why this is policy noise, quantified
Replaying the recorded elapsed values from every issue titled `Wait over budget: game-dll-build at game_build` (direct SQL, `.dev/agent-coord/brain.db`, 2026-12-14):
- 474 such issues exist; 0 closed; 380 in_review, 93 new, 1 assigned.
- 470 carry an elapsed value: min 60.003 s, median 60.651 s, p90 61.733 s, max 151.855 s.
- Only 13 of 470 are ≥ 65 s; exactly 1 is ≥ 120 s.
- 580 build-friction issues are open in total and only 3 have ever been closed (all states).

Falsifiable check (arithmetic on those 470 recorded values, no new build needed): a 65 s budget yields 13 issues instead of 470 (−97.2 %); a 90 s budget yields 1 (−99.8 %). So the current flat 60 s budget converts essentially every whole-game DLL build (median 157 s wall in the samples reviewed) into one issue plus one reviewer wake.

Spec conflict this occurrence exposes — for the owner, not resolved here:
- `docs/specs/dev-loop/change-to-evidence-latency.md:175-177` and `184-188` require de-duplication by root cause before creating an issue.
- `docs/specs/dev-loop/change-to-evidence-latency.md:191-196` requires one issue per exact wait occurrence, keyed by wait_id.
- Implementations follow the second rule (`devscripts/build_friction.py:144-201`). Result: 474 unresolved copies of one root cause, none ownerable. Umbrella thread: `issue-9a4503f6ed68`.

## Additional defects observed (evidence only, no fix claimed)
1. `generation` is recorded as `null` while the build in progress was generation 1216. `game_build_generation` is only assigned on completion (`devscripts/dev-loop.py:3506`) but read by the wait record at `:4162`; the real generation is only visible inside the truncated `reason` text. Low severity, misleading.
2. `reason` is unreadable: it is the last 240 characters of a stdout line (`devscripts/dev-loop.py:3314`, used at `:4157`), so the record reads `0016.0,"build_attempt_id":"game-dll-...`. A reviewer cannot see stage/TU progress from the issue. Prior reviewers recorded the same defect on `issue-63de849ce95f`.
3. Reviewer wake dispatch (appended to `issue-84c584957e65`): queued 22:35:30.940Z, deferred 88 times (`build_in_progress:game_dll_building`, `build_in_progress:batch_build_pending`), first launched via codex adapter 2026-12-14T00:56:29.680Z (child pid 17128), `wake.retry` to opencode at 00:57:18.734Z, effective launch 02:44:01.131Z (pid 21884, this session) — 14,910 s (4 h 08 m 30 s) after queueing. In the same window 1,297 `wake.daemon.error` events for this wake's request file, from 8 distinct daemon PIDs (1916, 5252, 15936, 17536, 23884, 25344, 27256, 31724): `[Errno 13] Permission denied` / `[WinError 32] Access is denied` on `.dev/agent-wake/requests/wake-67bdfb3ff7d9.json.tmp` → `.json`. That is 46 % of the 2,813 `wake.daemon.error` events logged since 22:35Z.
4. Batch-first starvation: `devscripts/agent-wake.py:131-151` treats `batch_pending` as an active build, and the build rule is explicitly never overridable (`:166-175`, `:193`), while only CPU/RAM deferral expires at `max_defer_seconds`. Under Mode 3 batch (the current default) a pending batch is the steady state, so reviewer wakes can defer for hours — exactly the 88-defers/4 h-8 m case here.

## What this review does not claim
No stall was found, so there is no convergence bug to fix in this occurrence. This is tooling evidence, not gameplay behaviour; no runtime proof applies and none is claimed. Per `change-to-evidence-latency.md:200-202` an agent may not close a build-friction issue and auto-created issues are never auto-completed — the state change and any policy decision remain human-owned.

## Owner / next step
- Policy and budget: `issue-9a4503f6ed68` (append recurrence, added).
- Wake dispatch latency, double launch and request-file error storm: `issue-84c584957e65` (append recurrence, added).
- Smallest useful next check, in that order: (a) decide the wait budget / aggregation rule in the spec; (b) fix the wake request-file write so the daemon stops logging 1,000+ identical lock errors per wake and proposes an owner-free failure path; (c) make the build-first deferral expire for reviewer wakes when `batch_pending` is the only blocker. Unknowns: how much of the 1,297 errors came from concurrent daemons versus one daemon retrying, and whether a codex-adapter child (pid 17128) was left alive — it was gone by the time of this review.
