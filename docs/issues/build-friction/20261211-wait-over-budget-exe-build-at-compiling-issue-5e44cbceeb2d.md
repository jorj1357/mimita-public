# issue-5e44cbceeb2d: Wait over budget: exe-build at compiling

## Human report (verbatim, immutable)

> exe-build wait at compiling exceeded the wait budget


## User context

### 2026-12-11T01:38:03.605Z — opencode

<!-- user-context:ctx-ee78e2addec8 -->
Context: `ctx-ee78e2addec8`
Source reference: `ses_d9d3ffafaffeBahv31ehZmHrhX:msg_262c009e0001lixwbo05Ww7O3q`

> MiMITA agent-wake wake-14ff8d3b64c6 | agent build-wait-reviewer | issue issue-5e44cbceeb2d | task: Review build/test wait issue issue-5e44cbceeb2d. The wait is exe-build at stage compiling, elapsed 61.667s, wait_id exe-build:4:2026-12-11T01:18:12.572Z. Do... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-11T01-19-16.606Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-14ff8d3b64c6
> Coordination agent: build-wait-reviewer
> Issue: issue-5e44cbceeb2d
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-5e44cbceeb2d --agent build-wait-reviewer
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
> Review build/test wait issue issue-5e44cbceeb2d. The wait is exe-build at stage compiling, elapsed 61.667s, wait_id exe-build:4:2026-12-11T01:18:12.572Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (evidence)

### 2026-12-11T02:03:30.012Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Build-wait review (build-wait-reviewer, wake-14ff8d3b64c6) for wait_id exe-build:4:2026-12-11T01:18:12.572Z.

OBSERVED (high confidence, journal-pinned):
- Readiness: ready 10/10, missing=[] (issue readiness). No reproduction/expected/acceptance/paths/proof fields needed completion. user_context_recurrence: 1 distinct linked message, ctx-ee78e2addec8, which is this wake itself; no separate human requirement repeat is claimed.
- Wait mechanism worked as specified for this occurrence: logs/2026-12-11/20261211_002545/dev-loop/events.jsonl dev-loop.wait.over_budget DEV_RUNTIME_135ac84df8b241e897b431e9bff86561 at 2026-12-11T01:19:20.175Z, created=true, wait={kind exe-build, stage compiling, reason "compiling 0/0 [CXX] src\host\host-server-entity-adapter.cpp", elapsed 61.667s, budget 60.0s, build_id 2026-12-10T19:09:50.806543Z, generation/source_generation 4, request_ids []}. This matches the issue evidence JSON exactly.
- Reviewer wake queued exactly once: .dev/agent-wake/events.jsonl wake.queued WAKE_d047622aae7543e7ad932cbe35f1cb44 at 01:19:16.616Z for wake-14ff8d3b64c6; dev-loop.wait.reviewer-wake DEV_RUNTIME_efcdb4359cf34c01a6e5eaa10cde82fa queued=true. Dispatch needed fallback: codex claimed/launched 01:19:19 (pid 19952), wake.retry to opencode 01:33:41.645Z, opencode relaunched 01:38:00.069Z. So queued-once acceptance holds; launch-once does not (retry is by design).
- Terminal outcome the wait belonged to: dev-loop.build.failed DEV_RUNTIME_8b2953e81fb64faaa44eb68a368f8740 at 01:22:40.640Z, duration 266.556s, error "build failed with exit code 1", build_attempt_id exe-build-20261210T201813-c01e770f, build_script_seconds 265.793, source_changed_during_build=false, source_generation 4->4. No new artifact in .dev/builds (newest remains 2026-12-10T19-09-50.806543Z). This was a failed EXE build, not a slow success.
- Resource sample captured: .dev/build-timings/exe-build-20261210T201813-c01e770f.resource.json, 247 samples/1s, mean host CPU 90.744%, peak 100%, minimum available memory 885518336 bytes, sampler errors []. unavailable_fields=[matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics].
- Acceptance vs record gap: issue evidence carries build_id but no run_id (related_run empty, request_ids []); run_id 20261211_002545 is only in the journal. Recommend wait evidence include run_id.

INFERENCE / UNKNOWN (labelled):
- Host was near saturation during the attempt (mean 90.7%, peak 100%), but with no matched prebuild baseline, host commit charge/limit, or journal-aligned workload metrics, pressure-caused-slowness/failure is UNKNOWN, not claimed. Missing sample is unknown, never zero.
- Cause of the EXE compile failure is UNKNOWN from inspected artifacts: dev-loop journal carries only exit code 1; no compiler error text or exe-build *.jsonl summary for c01e770f was found (.dev/build-timings has only .resource.json/.resource.jsonl for this attempt). No code fix is claimed here.
- Same-morning recurrence pattern in the same journal run: 01:07:54 game-dll-build 61.252s (issue-96a55b006bff), 01:13:18 exe-build-queue 60.051s (issue-2c590ca0d7bd), this 01:18:12 exe-build 61.667s, 01:32:36 game-dll-build 60.461s (issue-c9f92b82bed8). Inference (medium confidence): the flat 60s budget sits below normal phase durations (this EXE attempt 266.556s; game gen1198 total 610.613s in build/game/current.json), so the policy fires on ordinary builds, not only anomalies. That is the materialized form of this issue's stated risk (noisy policy -> duplicate friction issues).

NEXT SMALLEST CHECKS:
1. Owner of the failed EXE attempt: locate the build.py output for exe-build-20261210T201813-c01e770f and record the first compiler error; claim any code fix separately under normal build-approval rules. build-wait-reviewer made no source edits and started no build.
2. Wait-policy owner (devscripts/dev-loop.py, build_friction.py, agent-wake.py per issue paths): consider per-kind budgets or progress-aware suppression (e.g. compiling with advancing TU vs genuinely stuck), and add run_id to wait evidence. Measurable target: over-budget issues only when a wait is both >budget and not progressing, with zero duplicate/stuck-missed waits in the next N attempts.
3. Resource-gap visibility: brain_check.build_resource_gaps at sync listed only 3 game-dll attempts and NOT this exe-build attempt (gap_key build-resource-sampling:exe-build-20261210T201813-c01e770f); appended separately to issue-136d4553ff92 where the same invisibility was already raised for exe-build-...-f923e86c.

Proof stance: wait-policy mechanism is proven for this occurrence by the three records above (wait event + issue + wake). That is NOT proof of EXE build success (it failed) and NOT runtime/gameplay proof. Issue left open/unowned for the two follow-ups above; not auto-closed.
