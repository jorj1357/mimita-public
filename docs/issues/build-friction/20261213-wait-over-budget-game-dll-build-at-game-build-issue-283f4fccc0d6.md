# issue-283f4fccc0d6: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-14T17:30:26.581Z — opencode

<!-- user-context:ctx-04788fd8add7 -->
Context: `ctx-04788fd8add7`
Source reference: `ses_d8a64f1f9ffebgdlp7Ywf87y6x:msg_2759b0f6300138xkQEplEQOLZj`

> MiMITA agent-wake wake-1be00bb178c4 | agent build-wait-reviewer | issue issue-283f4fccc0d6 | task: Review build/test wait issue issue-283f4fccc0d6. The wait is game-dll-build at stage game_build, elapsed 60.896s, wait_id game-dll-build:2026-12-13T23:36:16.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-13T23-37-17.903Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-1be00bb178c4
> Coordination agent: build-wait-reviewer
> Issue: issue-283f4fccc0d6
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-283f4fccc0d6 --agent build-wait-reviewer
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
> Review build/test wait issue issue-283f4fccc0d6. The wait is game-dll-build at stage game_build, elapsed 60.896s, wait_id game-dll-build:2026-12-13T23:36:16.085Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Context

### 2026-12-14T17:43:27.600Z — build-wait-reviewer

related_build: game-dll-20261213T233616460185Z-c7d827
related_run: 20261213_221411
evidence: {'budget_seconds': 60.0, 'build_id': '2026-12-13T22:06:25.736983Z', 'elapsed_seconds': 60.896, 'generation': 1220, 'kind': 'game-dll-build', 'reason': 'SA rewrite","raw":"tree SSA rewrite                   :   0.08 (  0%)  6003k (  1%)","wall_seconds":0.08,"wall_percent":0,"ggc":{"value":6003.0,"unit":"k","percent":1}}],"truncated":true},"progress_write_ms":2.68,"record_overhead_ms":3.308}', 'request_ids': ['build-request-d31a631d393e'], 'review_actual_build_attempt_id': 'game-dll-20261213T233616460185Z-c7d827', 'review_actual_expected_seconds': 120.0, 'review_actual_generation': 1221, 'review_actual_overrun_seconds': -35.605, 'review_actual_total_seconds': 84.395, 'review_journal': 'logs/2026-12-13/20261213_221411/dev-loop/events.jsonl', 'review_journal_lines': [345, 346], 'review_wake_daemon_errors': 626, 'review_wake_deferrals': 191, 'review_wake_id': 'wake-1be00bb178c4', 'review_wake_launched_utc': '2026-12-14T17:30:25.037Z', 'review_wake_queue_to_launch_seconds': 64387.1, 'review_wake_queued_utc': '2026-12-13T23:37:17.905Z', 'source_generation': 12, 'stage': 'game_build', 'started_utc': '2026-12-13T23:36:16.085Z', 'wait_id': 'game-dll-build:2026-12-13T23:36:16.085Z'}

## Review (confirmed-wait-policy-noise)

### 2026-12-14T17:43:27.985Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Review of wait occurrence `game-dll-build:2026-12-13T23:36:16.085Z`

Reviewer: `build-wait-reviewer` (wake-1be00bb178c4, session session-108fdab68db5, work-06f6265d08f9), 2026-12-14.
Read-only: no source/config/doc edit, no build requested or approved, no dev-loop control, no game run, no process stopped, no issue closed, no fix or runtime proof claimed.

VERDICT: `confirmed-wait-policy-noise` — the wait event, issue record, and single reviewer wake all exist, but this is a false-positive friction signal from the flat 60 s wait budget: a healthy 84.4 s whole-game DLL build that published generation 1221 under its own approved 120 s build-note budget. Two additional defects were observed on the same occurrence (wrong/stale wait identity and 17 h 53 m late wake delivery) and are appended to their canonical issues, not duplicated here.

## Prior-mention check
1 distinct user message is linked to this issue: `ctx-04788fd8add7` (this wake prompt itself; issue-level count 1). It repeats no separate human requirement; no user repeat is requested.

## Readiness
`issue readiness` = ready, score 10/10, `missing=[]`. Reproduction, expected behavior, acceptance, paths, risk, and proof expectation were already present, so none were changed. Only missing run/build identity and evidence annotations were added via `issue context`: `related_run=20261213_221411`, `related_build=game-dll-20261213T233616460185Z-c7d827` (the actual in-flight attempt; the wait evidence's `build_id` is stale, see below), existing `wait_id` preserved.

## Acceptance for this occurrence
- Dev-loop wait event: journal `logs/2026-12-13/20261213_221411/dev-loop/events.jsonl` lines 345-346 contain `dev-loop.wait.reviewer-wake` (event_id `DEV_RUNTIME_1af0a78776de42229ca1180520fe8392`) and `dev-loop.wait.over_budget` (event_id `DEV_RUNTIME_b5bb43e00f2d41acbc93233061a96002`) at `2026-12-13T23:37:19.013Z`, dev-loop pid 26164, run `20261213_221411`. The wait record carries wait_id `game-dll-build:2026-12-13T23:36:16.085Z`, kind `game-dll-build`, stage `game_build`, elapsed_seconds 60.896, budget_seconds 60.0, started_utc `2026-12-13T23:36:16.085Z`, source_generation 12, request_ids `["build-request-d31a631d393e"]`, issue `issue-283f4fccc0d6`, created true.
- Exactly one issue for this wait_id: direct read-only SQL on `.dev/agent-coord/brain.db` returns 1 row whose evidence carries this wait_id (this issue). No duplicate was created for this occurrence.
- Reviewer wake queued exactly once: 1 `wake.queued` event at `2026-12-13T23:37:17.905Z` and one request file `.dev/agent-wake/requests/wake-1be00bb178c4.json` (agent `build-wait-reviewer`, issue `issue-283f4fccc0d6`). The literal queue-once criterion is MET.
- Record carries wait_id, stage, elapsed, reason, evidence, and request ID, but the acceptance requirement that it carry **build/run IDs** is NOT fully met: `evidence.build_id` is `2026-12-13T22:06:25.736983Z` (the previous EXE artifact, `self.latest_build`), not the game-DLL attempt; `evidence.generation` is 1220 (previous published generation) while the in-flight attempt published generation 1221; no attempt ID field exists; `reason` is an unreadable mid-JSON stdout tail. Details below.

## Build behind the wait (direct observation, same journal and .dev/build-timings)
- Request `build-request-d31a631d393e`: requested `23:36:04.499Z`, approved `auto:no_peers` `23:36:04.865Z`, queued `23:36:16.082Z`, building `23:36:16.167Z`, attempt started `23:36:16.460Z`, terminal `published` `23:37:40.838Z`.
- Attempt `game-dll-20261213T233616460185Z-c7d827` (summary `.dev/build-timings/game-dll-20261213T233616460185Z-c7d827.json`): `dev-loop.game-build.started` 23:36:22.821Z; one changed source `src/entities/player-animation.cpp`; compiled 2, skipped 739; the changed TU compiled `40.839 s` (submitted 23:36:31.709Z, completed 23:37:12.567Z; compiler timing parse 19.53 s, preprocessing 12.82 s, opt/generate 12.12 s); `dev-loop.game-build.result` status `ok` at 23:37:40.446Z, generation 1221 published 23:37:41.226Z.
- Timings: total 84.395 s (result total 83.678 s), worker 76.721 s, compile_seconds 42.599 s (changed_source_preflight 41.089 s wrapping that one TU compile), link 10.814 s, object scan 3.218 s, publish 0.839 s, validation 0.568 s. Postmortem `expected_seconds=120.0` (build note from animation-smoothness-impl), `expected_overrun_seconds=-35.605` (under its own approved budget), `success=true`, `failed_phase=""`, `worker_errors=[]`.
- Resource pressure in the same attempt: mean host CPU 92.52 %, peak 100 %, minimum free memory 1167.7 MB; postmortem suggestion: "Resource pressure: peak host CPU 100.0%, minimum free memory 1168 MB. Move concurrent builds/tests off the critical path or schedule off-peak." For the build-resource sample thread see `issue-97eab3566b98`.
- The 60.896 s value is simply the first 1 s `check_wait_budget` scan after crossing the flat 60 s threshold (`devscripts/dev-loop.py:4104-4165`, `WAIT_ISSUE_SECONDS`), not evidence of a stall; the build succeeded 23.4 s later under its own 120 s budget.

## Defects observed (evidence only; separate owners)
1. Wait identity is wrong/stale: `evidence.build_id=2026-12-13T22:06:25.736983Z` is the previous EXE artifact and `evidence.generation=1220` is the previous published generation, because `game_build_generation` is assigned only on completion (`devscripts/dev-loop.py:3506`) but read by the wait record at `:4162`; the real attempt/generation are `game-dll-20261213T233616460185Z-c7d827` / 1221. Appended to `issue-9a4503f6ed68`.
2. `reason` is the last 240 chars of a stdout progress line (`devscripts/dev-loop.py:3314` used at `:4157`), here `SA rewrite","raw":"tree SSA rewrite ... progress_write_ms...`. Appended to `issue-6e08d89b55e3`.
3. Wake dispatch was 17 h 53 m 07 s late: `.dev/agent-wake/events.jsonl` shows `wake-1be00bb178c4` queued 2026-12-13T23:37:17.905Z, 191 `wake.deferred` (155 `build_in_progress:batch_build_pending`, 33 `build_in_progress:game_dll_building`, 3 `wake_quota`) through 17:26:47.585Z, and 626 `wake.daemon.error` events from 11 daemon PIDs (23:37:43.572Z to 17:24:08.073Z) on `wake-1be00bb178c4.json.tmp -> .json` rename (WinError 5/32, Errno 13). Two `wake.deferred.override` events at 15:45:48.300Z (age 58110.4 s) and 17:30:24.990Z (age 64387.1 s) were required; the codex launch at 15:45:48.373Z failed model check (`The 'gpt-6-luna' model is not supported when using Codex with a ChatGPT account`), `wake.retry` switched to opencode at 15:46:48.359Z, effective opencode launch was 17:30:25.037Z, session matched 17:30:27Z. Appended to `issue-84c584957e65`.

## Policy noise quantified
- Direct read-only SQL on `.dev/agent-coord/brain.db`: 475 issues titled `Wait over budget: game-dll-build at game_build` (383 in_review, 91 new, 1 assigned; 0 closed), and 535 `Wait over budget:*` issues in total. Ten game-dll wait issues were created between 2026-12-13T22:00Z and 2026-12-14T16:00Z: `issue-fc441307eca9`, `issue-06c62019ee00`, `issue-f5bc06a07c0e`, `issue-a795acab839e`, `issue-283f4fccc0d6`, `issue-2a98208545a5`, `issue-79294bdf119a`, `issue-d97129d4cc70`, `issue-6ccbd0188b5e`, `issue-2fe4dd3ed46a`.
- Dedupe is only by exact `wait_id` (`devscripts/build_friction.py:132-201`), and `wait_id` embeds each attempt start time, so every attempt mints a new issue + wake. The issue's own risk ("A noisy wait policy could create duplicate friction issues") has materialized.
- Spec conflict for the owner: `docs/specs/dev-loop/change-to-evidence-latency.md:175-177,184-188` requires dedupe by root cause/append, while `:191-196` requires one issue per exact wait occurrence. A flat 60 s budget also sits inside the normal whole-game build distribution; the sibling review on `issue-f5bc06a07c0e` recorded p50 54.5 s / p90 231.8 s attempt totals and 97 % of wait issues tripping within 65 s.

## Recommended next check (for owners, not self-approved)
1. Policy owner `issue-9a4503f6ed68`: decide the budget/aggregation rule in the spec (derive budget from approved `expected_seconds` or progress-based stall detection; aggregate repeated waits of the same kind/stage into one issue + occurrence instead of hundreds of high-priority copies), and add attempt ID + at-start generation to wait evidence.
2. Dispatch owner `issue-84c584957e65`: fix the wake request-file write so concurrent daemons stop emitting hundreds of rename lock errors per wake, and let reviewer wakes run when `batch_pending` is the only blocker (or stop deferring the wake on the build it exists to observe).
3. Reason-field owner `issue-6e08d89b55e3`: derive `reason` from the parsed stage/event rather than raw stdout tail.

No gameplay/runtime behavior proof applies; this is tooling evidence only. The issue is not closed and no fix is claimed.
