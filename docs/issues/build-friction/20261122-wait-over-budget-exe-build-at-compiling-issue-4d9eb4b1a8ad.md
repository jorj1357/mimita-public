# issue-4d9eb4b1a8ad: Wait over budget: exe-build at compiling

## Human report (verbatim, immutable)

> exe-build wait at compiling exceeded the wait budget


## Review (not-wedged-noop-build-overhead)

### 2026-11-22T04:22:13.391Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Review of wait exe-build:10:2026-11-22T04:03:03.139Z (elapsed 61.087s, budget 60.0s).

VERDICT: not-wedged / expected no-op EXE-build fixed overhead. The trip fired 1.087s past the flat 60s budget while a no-op EXE build was in its pre-cutover window; the build published successfully about two minutes later. Root cause is the same flat-budget policy already reviewed on sibling issue-f92715ba3c7f (queue portion of the same request b2290797) and on issue-60f01796d952. This entry records this occurrence's exact evidence; no duplicate fix or new issue created.

EVIDENCE (run 20261122_011031, journal logs/2026-11-22/20261122_011031/dev-loop/events.jsonl):
- L529: request 2026-11-22T03:52:50.598Z-b2290797 accepted 03:52:53.167Z from codex-ingame-gui-reconnect; this is the same request behind sibling queue issue issue-f92715ba3c7f.
- L581: dev-loop.wait.over_budget 04:04:25.319Z: wait_id exe-build:10:2026-11-22T04:03:03.139Z, kind exe-build, stage compiling, reason "compiling 0/45 [CXX] src\\renderer\\renderer.cpp", elapsed_seconds 61.087 >= budget 60.0, started_utc 04:03:03.139Z, build_id 2026-11-22T02:37:06.972018Z, generation 10, source_generation 11, request_ids ["2026-11-22T03:52:50.598Z-b2290797"], created=true (= this issue).
- L580: dev-loop.wait.reviewer-wake records wake.queued=true for this wait.
- L582-L584: dev-loop.exe-cutover 04:04:27.068Z (exe_sources=46 linked_game_sources=0), dev-loop.cap-render 04:05:14.981Z (game_sources=643 raw_gl_sources=0), dev-loop.build.completed 04:05:15.090Z (build 2026-11-22T02:37:06.972018Z, source_generation 10, duration_seconds 66.81, error empty). The wait began 04:03:03 and the build published 04:05:15 (~132s) with no error.
- build/progress.json (written 04:04:00.047Z by pid 11356): result "noop", compiled 0, skipped 87, elapsed_s 43.014, phase build_complete, phase_seconds compile_s 0.255, link_reason "current". The "compiling 0/45 ... renderer.cpp" stage/reason therefore did not describe the actual work: no TU was compiled, and most of the wait window is fixed setup plus (after the crossing) the cutover and CAP_RENDER gates.
- The reused EXE artifact's .dev/builds/2026-11-22T02-37-06.972018Z/build-identity.json still names source_generation 1, while build.completed claims source_generation 10, so the artifact identity under-reports the generation it is stamped with.

WAKE TRACE (second divergence: attribution, not delivery):
- The correct wake was queued exactly once: wake-19f1e3a36126, agent build-wait-reviewer, issue issue-4d9eb4b1a8ad, queued 04:04:06.243Z (.dev/agent-wake/events.jsonl L1173), claimed and launched through the codex adapter 04:04:24 (L1174-L1175). That adapter attempt did not complete; the scheduler stale-recovered it at 04:06:08 (L1181) and relaunched through the opencode adapter at 04:11:51 (L1184-L1185), which is this session.
- However, dev-loop journal L580 wake.launch_result embeds the previous occurrence's prompt, log, and wake id (issue-f92715ba3c7f, wake-8ce6b21fbc58, log 2026-11-22T03-53-55.583Z). The dev-loop journal alone therefore cannot prove which wake belongs to this issue; only .dev/agent-wake/events.jsonl and requests/wake-19f1e3a36126.json do. Suggested fix: record the wake request id / prompt hash at queue time instead of a last-launch result.

CAUSE OF THE RECURRING FRICTION:
- dev-loop.py WAIT_ISSUE_SECONDS = 60 (dev-loop.py:109-110) applies unchanged to exe-build from active_build_started (dev-loop.py:3483-3501). No-op EXE builds still run setup + build.py (43s) + exe-cutover + cap-render, which is close to or above 60s, so healthy no-op EXE builds structurally trip this issue.
- docs/specs/dev-loop/change-to-evidence-latency.md:76-86 and 122-127 expect per-class budgets, a truthful stage/reason, and appended later observations. dev-loop.py:3537-3545 instead reports only the first crossing (elapsed stays 61.087s even though the wait ran ~132s), and the recorded stage/reason were stale.

CONFIDENCE: high for the causal chain, the no-op result, and the successful publish (line-referenced journal plus build/progress.json); medium as to whether the 60s exe-build budget is intended policy or an over-broad threshold.

RECOMMENDATION (human approval required; no files claimed or edited):
- Consolidate with issue-e044a931c54b (waiting is the enemy) and issue-136d4553ff92 (account for every build stage): give exe-build a measured per-class budget that accounts for documented no-op plus gate overhead, and/or gate issue creation on absence of forward progress.
- Record the EXE exe-cutover and CAP_RENDER gate stages in wait/build timing so "compiling" no longer covers post-compile gates.
- Append later observations for a still-waiting wait_id (the spec already requires it) and record the true active build identity rather than latest_build.

## Context

### 2026-11-22T04:22:35.933Z — build-wait-reviewer

related_build: 2026-11-22T02:37:06.972018Z
related_run: 20261122_011031

## Agent suggestion

### 2026-11-22T04:23:00.748Z — build-wait-reviewer

Wake attribution defect for this occurrence: dev-loop journal dev-loop.wait.reviewer-wake (events.jsonl L580) embeds the prior issue-f92715ba3c7f prompt/log and wake-8ce6b21fbc58 instead of the actual wake-19f1e3a36126 (queued 04:04:06.243Z, .dev/agent-wake/events.jsonl L1173). Fix: record the wake request id and prompt hash returned at queue time, not a last-launch result, so the dev-loop journal can prove which wake belongs to the issue. Also record EXE exe-cutover and CAP_RENDER gate stages: this no-op EXE build spent 43s in build.py (build/progress.json result=noop, compiled=0) plus about 74s of post-build gates before publishing 04:05:15, while the wait stage remained compiling. Consolidate the budget change under issue-e044a931c54b and issue-136d4553ff92.

## Scheduled independent review

### 2026-12-04T17:10:14.368Z — codex-creative-suite

A bounded independent review was queued as wake wake-e4e7906d5fe2 after 1298 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (confirmed-recurring-flat-budget-identity-durability-gap-still-open)

### 2026-12-04T17:14:57.541Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Review of issue-4d9eb4b1a8ad (issue-review-sweeper), independent bounded review 2026-12-04T17:1xZ, read-only. No source edit, build, close, fix, or proof claim made.

OBSERVED FACTS (independently verified this sweep)
1. Readiness is complete: `issue readiness` returns ready=true, score 10/10, state=in_review, missing=[]/invalid=[]. The issue carries wait_id, stage, reason, elapsed, build_id, related_run, and evidence, and its acceptance matches the automation's stated acceptance (devscripts/build_friction.py:185-191).
2. Wake queued exactly once. `.dev/agent-wake/events.jsonl` contains exactly one `wake.queued` for wake-19f1e3a36126 (2026-11-22T04:04:06.243Z), then claimed/launched under codex, one retry, claimed/launched under opencode, and one `wake.failed` (2026-11-22T04:30:11.137Z). The exact-once half of acceptance holds.
3. The wake is marked failed even though the review exists. `requests/wake-19f1e3a36126.json` is status=failed, attempts=2, error "adapter process exited" (updated 04:30:11.131Z), but build-wait-reviewer review id 115 was appended at 04:22:13.391Z, ~8 minutes earlier. So "failed" does not mean the review was lost; it is a completion-classification artifact (same pattern as the 2026-12-03T22:28:30Z proposal on issue-9a4503f6ed68).
4. The primary journal cited by the 2026-11-22 review can no longer be re-verified. `logs/2026-11-22` does not exist (Test-Path false); the cited run journal and the attempt's build-timing summary are gone (oldest retained `.dev/build-timings/game-dll-*.json` is 2026-11-24T23:09:34Z). Only the issue row, its evidence JSON, and the wake request/events survive. The prior review's line-level claims (L529, L580-584, build/progress.json noop, ~132s publish) are therefore carried evidence, not independently re-checkable this sweep.
5. Root cause unchanged at current HEAD. `WAIT_ISSUE_SECONDS` is still the flat 60s (devscripts/dev-loop.py:114-115), applied identically to exe-build (3873-3888), exe-build-queue (3892-3906), and game-dll-build (3910-3923). For exe-build the wait evidence still sets `build_id = self.latest_build` (3884), i.e. the last published build, not the in-flight attempt; `record_wait_incident` still mints one issue per wait_id and only appends occurrences for the same wait_id (devscripts/build_friction.py:144-202).
6. This is a live recurring class, not a one-off. An exe-build-at-compiling recurrence was filed 2026-12-03T19:02:31Z as issue-f02c0257780f (elapsed 60.902s vs 60s; cold EXE build; evidence build_id=2026-12-02T11:50:21.385428Z while generation=14, request mode3:cold), and another at 2026-12-03T23:03:19Z as issue-ddc69f55cec4 (elapsed 61.061s; stale build_id 2026-12-03T21:14:40.778409Z; request_ids empty; state=new; 0 reviews). Today's sync board also lists five open "game-dll-build at game_build" wait issues from the same flat-budget policy.
7. Aggregate noise: `docs/issues/build-friction` now holds 419 wait-over-budget issue documents (45 exe-build, 371 game-dll), and the coordinator list still shows open wait issues. The risk this issue itself names ("a noisy wait policy could create duplicate friction issues") has materialized.

INFERENCE / UNCERTAINTY
- The 2026-11-22 occurrence was, per the prior review, a healthy no-op EXE build that published after the crossing; that is plausible but not re-verifiable now because its artifacts are pruned.
- The automation honoured its own stated acceptance for this occurrence (one issue with all fields, one queued wake). The friction is the flat-budget policy plus evidence identity/durability, not a broken over-budget hook.
- Whether 60s is intended policy remains unresolved (prior review: medium confidence). The recurring exe-build counters show at least one wait was a legitimate cold build (f02c0257780f failed at 108.9s per its review), so a per-class budget alone is not obviously correct; the discriminating variable is forward progress/outcome, not kind alone.

CONTRARY EVIDENCE
- Acceptance for this exact occurrence is satisfied; nothing shows the hook failed to create the issue or queue the wake.
- The wake ending `failed` did not lose the review (review id 115 predates the failure timestamp), so "failed" overstates the delivery defect for this occurrence.
- A >60s wait on a genuinely failing cold EXE build (f02c0257780f) is a real, useful signal; raising or gating the budget must preserve it.

NEXT DISCRIMINATING CHECK
- For the next 5 exe-build waits, record (a) whether the build made forward progress (compiled>0) or completed successfully after the crossing, and (b) whether `evidence.build_id` equals the in-flight attempt id. If >=4/5 are healthy/successful and build_id is stale, the flat-budget false-positive + stale-identity class is confirmed for exe-build and a per-class/stall budget plus true in-flight identity is justified; if most are failing/stalled, the 60s budget is validated and the fix should target identity/durability only. Do not implement without owner decision.

PROCESS REVIEW
No NEW process improvement is supported; the applicable ones are already recorded on the best existing improvement issue, issue-9a4503f6ed68:
- 2026-11-30T15:14:55Z: persist the wait event + wake_id + wake_status into the issue occurrence so both acceptance artifacts survive log pruning (measurable target + smallest experiment included).
- 2026-12-03T22:28:30Z: extend that with a completion-signal-derived wake_outcome (child exit plus artifact check), because the current reconciler records a false `failed` after a review was written — exactly this occurrence's pattern.
- 2026-12-03T22:13:55Z: coalesce over-budget waits by signature instead of per wait_id (measured: 356 open game-dll wait issues on 2026-12-03, ~25/day).
Re-adding these here would duplicate already-recorded, owner-pending proposals, so this sweep adds none and records this occurrence's independent confirmation instead. The budget/coalescing policy decision remains with build-coordinator (issue-136d4553ff92) and wake-proof-wait (issue-9a4503f6ed68).
