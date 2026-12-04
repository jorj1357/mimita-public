# issue-2bc00fc90db5: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (pass)

### 2026-11-22T03:37:39.757Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Verdict: pass for this issue's acceptance. The over-budget game-DLL wait was detected, recorded exactly once, and woke exactly one reviewer. No source edit was made.

Verified facts
- Wait: game-dll-build:2026-11-22T02:49:52.361Z, stage game_build, elapsed 60.165s, budget 60.0s, request_ids ['auto-3'], source_generation 3.
- Dev-loop journal (logs/2026-11-22/20261122_011031/dev-loop/events.jsonl) line 350 has dev-loop.wait.reviewer-wake and line 351 has dev-loop.wait.over_budget for this wait_id; both reference issue-2bc00fc90db5, wake-c6c110fc5468, created=true. Exactly one pair exists for this wait_id.
- Issue readiness reports ready=true, missing=[]. Evidence carries wait_id, stage, reason, elapsed, budget, build_id 2026-11-22T02:37:06.972018Z, generation 442, source_generation 3, request_ids. Reproduction, expected behavior, acceptance, paths, and proof expectation are present.
- Wake: .dev/agent-wake/requests/wake-c6c110fc5468.json is the only request for this issue (created 02:50:53.459Z, attempts 2, final claim/launch 03:04:04). .dev/agent-wake/events.jsonl has one wake.queued for this issue.
- Build outcome: the waited-on build completed successfully. .dev/build-timings/game-dll-20261122T024952546213Z-9d33d3.json reports success=true, generation 443, total_seconds 361.455, worker_total_seconds 276.799, changed_paths ['src/npc/npc.cpp'], with build note bb717928341e from fun-cs-npc-objective. The wait was genuine build time, not a hang.

Findings and limitations (not grounds to fail this occurrence)
1. The 60s budget is far below real build time. This one-source build took 361s, dominated by changed_source_preflight 104.6s, link.gnu_linker 135.9s, publish.external_dependency_manifest 57.8s, and the src/npc/npc.cpp compile at 104.2s. In run 20261122_011031 alone, 12 over-budget waits created 12 separate high-priority build-friction issues between 01:25 and 03:17. That is the 'noisy wait policy' risk stated on each issue. This systemic theme is already owned by issue-e044a931c54b ('waiting is the enemy'); a consolidated per-run/per-build-cause issue or a budget scaled to expected build time would avoid one new issue per wait. Do not open another duplicate issue for it.
2. Reviewer wake delivery was retried and delayed: queued 02:50:53, first claimed/launched 02:51:02, failed and retried 03:02:24, re-claimed/launched 03:04:04; reviewer activation began around 03:07. Evidence: .dev/agent-wake/events.jsonl wake.queued 02:50:53.464Z, wake.claimed/launched 02:51:02, wake.retry 03:02:24.986Z, wake.claimed/launched 03:04:04, and attempts=2 in the request file. This is change-to-evidence latency separate from the build itself.
3. Minor identity note: the wait evidence records generation 442 at detection, while the same build attempt published generation 443. Neither is wrong, but consumers should not treat the wait's generation as the published one.

Confidence: high. Evidence is the exact dev-loop journal, wake queue record, build timing summary, and the issue record itself.

## Scheduled independent review

### 2026-12-03T22:22:45.873Z — build-explainability

A bounded independent review was queued as wake wake-f7565267ee5c after 1227 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (pass)

### 2026-12-03T22:28:24.086Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review (wake-f7565267ee5c, 2026-12-03). Read-only: no source edit, no build, no run, no close, no fix claim. Prior review id 102 is preserved unchanged.

Verdict: pass on this issue's stated acceptance, with an evidence-durability caveat and one wake-bookkeeping contradiction recorded below. This is not a claim that the systemic 60 s wait policy or the wake lifecycle is fixed.

Observed facts (fresh, this sweep)
- Issue record `issue-2bc00fc90db5`: state=in_review; `issue readiness` -> ready=true, score 8/8, missing=[]; `proof list --issue issue-2bc00fc90db5` -> `[]` (no proof record; `proof status` itself returned "database is locked" on two attempts while other agents were active, so I rely on `proof list` for this issue).
- Surviving primary evidence in the issue row (`issue show`) carries every acceptance field: wait_id=game-dll-build:2026-11-22T02:49:52.361Z, stage=game_build, elapsed_seconds=60.165, budget_seconds=60.0, build_id=2026-11-22T02:37:06.972018Z, generation=442, source_generation=3, request_ids=['auto-3'], started_utc=2026-11-22T02:49:52.361Z, plus the raw `reason`.
- `.dev/agent-wake/events.jsonl` (5620 lines) shows exactly one `wake.queued` for this wait occurrence: wake-c6c110fc5468 / issue-2bc00fc90db5 at 2026-11-22T02:50:53.464Z. That satisfies "a reviewer wake is queued exactly once for this wait occurrence."
- `.dev/agent-wake/requests/` contains exactly one request for this issue at that time (`wake-c6c110fc5468.json`, created 02:50:53.459Z). The only other request for the issue is this sweep's `wake-f7565267ee5c` (2026-12-03T22:22:45.828Z). No duplicate issue exists for this wait_id (`rg` for the literal wait_id in the repo hits only this issue doc and two stale `work/*.json` mirrors; no second `docs/issues` record).
- Wake delivery, from the same ledger: claimed/launched under `codex` at 02:51:02.773/02:51:02.844Z; `wake.retry` to `opencode` at 03:02:24.986Z; claimed/launched under `opencode` at 03:04:04.245/03:04:04.348Z; `wake.failed` at 03:42:30.998Z with error "adapter process exited; reconciled by scheduler". The request JSON terminal status is `failed` (attempts=2, child_pid=29444, updated 03:42:30.990Z).
- The reviewer work did complete: review id 102 was appended at 2026-11-22T03:37:39.756Z, ~2m51s BEFORE the 03:42:30Z `wake.failed`. So the durable wake record says `failed` for an activation that actually delivered its review.

Inference / uncertainty
- High confidence: the occurrence was detected and recorded once, and exactly one reviewer wake was queued for it. Acceptance is met on the surviving artifacts.
- High confidence: the wake request's terminal `failed` status is a bookkeeping false negative, not a failed review, because the review text predates the reconciliation and `reconcile_launched` (devscripts/agent-wake.py:489-517) marks any exited child `failed` without reading an exit code or checking the adapter's artifact. Any consumer trusting wake.status would wrongly conclude this issue was never reviewed.
- Unknown: whether the first `codex` launch attempted a turn at all before the retry; the per-wake log is no longer on disk, so the codex-vs-opencode failure attribution for this occurrence cannot be re-derived. This is an evidence gap, not a behavior claim.

Contrary evidence / limitations (important)
- The prior review's cited runtime artifacts are not re-verifiable today. `logs/2026-11-22/20261122_011031/dev-loop/events.jsonl` does not exist: this repo's dated log roots are `logs/MM-DD-YYYY/`, not `logs/YYYY-MM-DD/`, and a recursive search finds no directory named `20261122_011031` under `logs/` at all. The cited `.dev/build-timings/game-dll-20261122T024952546213Z-9d33d3.json` is also absent (oldest retained `game-dll-*` timing is `game-dll-20261124T230934953855Z-9ace92`). Dated logs/build timings are pruned by design, so the wait event and the build outcome cannot be independently re-derived now; only the issue row and the agent-wake ledger survive.
- Per the current source, the mechanism still mints one issue per wait_id: `build_friction._wait_issue` matches only `evidence.wait_id` (devscripts/build_friction.py:132-141), and `dev-loop.check_wait_budget` builds `game-dll-build:{game_build_started_utc}` (devscripts/dev-loop.py:3912) then records `dev-loop.wait.reviewer-wake`/`dev-loop.wait.over_budget` (devscripts/dev-loop.py:3936-3948). So the "noisy wait policy" risk on this issue is unchanged; that systemic work belongs to issue-e044a931c54b / issue-9a4503f6ed68, not to this per-occurrence issue.
- I could not run `proof status` (two "database is locked" errors) and did not retry past that because `proof list --issue` was empty and it does not change this review's acceptance finding.

Next discriminating check (owner: agent-wake / wait-proof path; not executed here)
1. Reproduce the false-negative deterministically with the existing no-AI probe on issue-6907072bb155: enqueue a `generic` adapter wake with `--command "cmd /c exit 0"`, `run --once`, then `run --once` again; the expected defect is terminal `failed`/no `exit_code`. If confirmed, that is the same root cause that mislabels this completed review.
2. For wait-issue proof durability, on the next over-budget wait, persist into the issue occurrence the wake request id plus a terminal status derived from the review artifact (or an exit code), so a reviewer can verify `wait_id + wake_id + completed` from the issue alone after log pruning. Target: 1/1 next wait issue verifiable from its own row after the retention window.

Confidence: high for the acceptance/one-wake facts (agent-wake events + request + issue row); high for the `failed`-after-completed contradiction; medium for the duplicate-issue count (search-based, pruned history).
