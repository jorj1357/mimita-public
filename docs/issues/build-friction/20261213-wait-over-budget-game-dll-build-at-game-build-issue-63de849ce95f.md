# issue-63de849ce95f: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-13T16:45:21.909Z — opencode

<!-- user-context:ctx-0e08f5c72e44 -->
Context: `ctx-0e08f5c72e44`
Source reference: `ses_d8fb49154ffeVrQQH4KS0AVlw0:msg_2704b6ece001brxhA0GSdfVYuR`

> MiMITA agent-wake wake-9cd27106a5a4 | agent build-wait-reviewer | issue issue-63de849ce95f | task: Review build/test wait issue issue-63de849ce95f. The wait is game-dll-build at stage game_build, elapsed 60.216s, wait_id game-dll-build:2026-12-13T16:30:55.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-13T16-31-56.580Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-9cd27106a5a4
> Coordination agent: build-wait-reviewer
> Issue: issue-63de849ce95f
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-63de849ce95f --agent build-wait-reviewer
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
> Review build/test wait issue issue-63de849ce95f. The wait is game-dll-build at stage game_build, elapsed 60.216s, wait_id game-dll-build:2026-12-13T16:30:55.864Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Context

### 2026-12-13T17:00:40.763Z — build-wait-reviewer

related_build: game-dll-20261213T163056367651Z-b98dfc
related_run: 20261213_160221_01

## Review (confirmed-wait-policy-noise)

### 2026-12-13T17:00:46.431Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review by build-wait-reviewer (wake-9cd27106a5a4, session session-07d3af9b46e6), 2026-12-13. Read-only: no source/config/docs edit, no build, no test run, no fix or closure claimed, no file under another agent's lease touched.

VERDICT: confirmed-wait-policy-noise. The wait is a normal in-flight whole-game DLL build crossing a flat 60 s budget, not a stall and not the build failure that happened later. Acceptance for this occurrence PASSES after one missing field is recorded (run ID was absent from the record; added via issue context). The wait reason field is a diagnostics defect and is unreadable.

VERIFIED OCCURRENCE (direct observations)
- wait_id game-dll-build:2026-12-13T16:30:55.864Z; kind game-dll-build; stage game_build; elapsed 60.216 s vs budget 60.0 s (0.216 s / 0.36% over); request build-request-2f6fde77ce25; source_generation 24.
- Journal logs/2026-12-13/20261213_160221_01/dev-loop/events.jsonl, run 20261213_160221_01:
  - line 286 dev-loop.wait.over_budget at 16:31:58.432Z created issue-63de849ce95f;
  - line 285 dev-loop.wait.reviewer-wake at 16:31:58.431Z queued exactly one wake (wake-9cd27106a5a4).
- Pinned attempt game-dll-20261213T163056367651Z-b98dfc (generation 1204, revision 0303669e, .dev/build-timings/game-dll-20261213T163056367651Z-b98dfc.json): ended 16:32:56.779Z, success false, failed_phase compile, total 120.805 s (compile 111.852 s), changed sources include src/engine/engine-tick-camera.cpp.

WHAT THE WAIT ACTUALLY MEASURED
- The builder was making progress when the wait fired. The last progress event before the wait was journal line 281 at 16:31:48.339Z: src/combat/weapon-rocket-launcher.cpp compiled in 8.866 s, elapsed_ms 51963.973, per-TU queue_wait_ms 24541. The 60 s check fired 10.1 s later.
- The attempt then continued for another 58 s and failed on a compile error in src/engine/engine-tick-camera.cpp (journal line 363, 16:32:56.654Z), i.e. the wait neither detected a wedge nor the real failure.
- The two sibling attempts in the same 14 minutes behave the same way: generation 1205 (game-dll-20261213T163448220996Z-8985e3) failed at 16:40:42 on src/luau/luau-script-host.cpp after 354.3 s; generation 1206 (game-dll-20261213T164417993819Z-758e98) published after 77.9 s. Each crossed 60 s during normal compile and each produced its own issue (issue-1dae27e819ec 16:35:50, issue-42bebac010a8 16:45:21). Under docs/specs/dev-loop/change-to-evidence-latency.md:191-196 those are distinct wait_ids, so they are spec-compliant occurrences, not duplicates; the noise comes from the budget, not from deduplication.

FIRST DIVERGENCE / EVIDENCE GAP (diagnostics)
- The stored reason is not readable: "963.973,\"build_attempt_id\":\"game-dll-20261213T163056367651Z-b98dfc\",...". It is the last 240 characters of the raw worker stdout line, produced by devscripts/dev-loop.py:3314 (detail = line.rstrip()[-240:]) and copied into game_build_detail at line 3344. The exact tail matches journal line 281 ("elapsed_ms":51963.973). So an operator reading the issue cannot see the build stage, active TU, or phase. Suggested smallest fix: keep the semantic phase/path ("compiling src/... (22/22, 51.9 s)") from the parsed event payload instead of the raw tail. Reported, not edited: devscripts/dev-loop.py is leased by survive-luau-loop until 20:19Z.

SYSTEMIC POLICY EVIDENCE (direct observations)
- Corpus: 458 open/closed issues titled "Wait over budget: game-dll-build at game_build" exist since 2026-11-20; 0 have an owner; 375 are in_review, 82 new, 1 assigned. 332 of 458 (72.5%) recorded elapsed between 60 and 61 s, i.e. they were created 0-1 s after crossing the threshold.
- Last 10 whole-game attempts in .dev/build-timings: totals 50.5, 616.2, 2372.5, 1572.1, 147.0, 143.8, 36.9, 120.8, 354.3, 77.9 s. 8 of 10 exceed 60 s; median 146.0 s. The builder's own postmortem budgets for the same attempts are 600-1200 s (from build notes), 10-20x the wait budget.
- The specification itself lists "What is the default wait budget before auto-creating a build-friction issue?" as an open review question (docs/specs/dev-loop/agent-build-queue.md:465-470). Prior reviewers reached the same verdict (e.g. confirmed-wait-policy-noise on issue-e7b2635a5d05, issue-37dde12f63ff, issue-5cf4bb471896; not-wedged-policy-miscalibrated on issue-6d795125c36f, issue-86b3b2ce1e73).
- Next discriminating check (proposal, unowned, not a claim of improvement): base the budget on expected_seconds from the build note, or on absence of progress events, rather than wall-clock alone; verify that the 8/10 normal builds stop producing issues while a build with no file/stage progress for 60 s still does. Measurable target: game-dll wait issues per 10 attempts <=1 with zero missed stalls across a 20-attempt window. Requires a spec amendment first (multi-pass, cross-owner path), so no code fix is claimed here.

BUILD RESOURCE GAPS (recorded once; gap_keys were not previously present in any issue)
- build-resource-sampling:game-dll-20261213T163056367651Z-b98dfc
- build-resource-sampling:game-dll-20261213T163448220996Z-8985e3
- build-resource-sampling:game-dll-20261213T164417993819Z-758e98
- Direct: the three postmortems record peak host CPU 97.2% / 100.0% / 99.6%, minimum free memory 2589 / 1906 / 2459 MB, and max per-TU queue waits 98.8 / 325.4 / 15.6 s. Unavailable: matched pre-build resource baseline, host commit charge and limit, and journal-aligned live mode/workload/frame-tick metrics. Inference (not proven): resource contention plausibly lengthened these builds; it does not by itself explain a 60 s rule that also fires on 50 s-of-work builds. Unknown: exact contribution of host pressure to each wait.

REVIEWER WAKE DELIVERY (recurrence of an existing issue, not a new defect)
- wake-9cd27106a5a4: queued 16:31:56.583Z, primary adapter codex launched 16:31:58.396Z, codex exited (its log shows a models-catalog decode error at 16:32:00.952Z, unknown variant 'max'), wake.retry to opencode 16:35:50.865Z, opencode claimed/launched 16:45:20.990/16:45:21.018Z. Total 13 min 24 s. The fallback was drained only when the next over-budget wait (wake-5c6ae346c01a, 16:45:19) ran agent-wake run --once; no wake daemon process was running. This is the mechanism and acceptance already tracked in issue-84c584957e65 (target <=5 min); today's occurrence is appended there instead of creating a duplicate issue. The wake was still queued exactly once for this wait_id, so this does not break the acceptance of this issue.

FIELDS
- Readiness was already ready (score 10, missing none). related_run was empty, so 20261213_160221_01 and the attempt ID were added with issue context. Reproduction, expected behavior, acceptance, paths, and proof expectation are otherwise adequate and unchanged.

UNKNOWNS
- Whether the 1204 compile error was authored during the same edit burst (no source ownership inspection, out of scope).
- Whether any of the 458 wait issues has ever led to a measured budget change; no such change is present in the reviewed record.

NEXT STEP: keep this issue in_review as one more occurrence of the confirmed policy-noise signal; leave the budget change unowned and spec-first; do not touch devscripts/dev-loop.py while the lease is held.
