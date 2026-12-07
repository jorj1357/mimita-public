# issue-9c77739954f9: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (false-positive-no-stall)

### 2026-11-22T07:36:39.028Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bound review of issue-9c77739954f9 (game-dll-build wait at game_build, elapsed 60.766s, wait_id game-dll-build:2026-11-22T06:52:24.599Z).

VERDICT: False-positive friction. The build was NOT stalled; it completed successfully 28.3s after the 60s alarm.

EVIDENCE
- Build attempt game-dll-20261122T065224709945Z-9a8cc6, generation 470, revision 0a705a43, changed source src/npc/npc-navigator.cpp. See .dev/build-timings/game-dll-20261122T065224709945Z-9a8cc6.json and .jsonl.
- success: true, total_seconds: 89.078, started 06:52:24.710Z, completed 06:53:53.797Z. Build resolved 28.7s after the wait was recorded (wake created 06:53:25.849Z).
- Measured phases: build start -> worker start ~22.0s setup/snapshot (unaccounted in phase sums); changed_source_preflight 29.1s (dominated by compiling npc-navigator.cpp at 28.578s); object_cache_scan 2.2s; compile(module_identity_provider) 3.3s; link 29.7s (gnu ld, 480,395,207 object-input bytes -> 242,705,300-byte DLL); coherence 0.43s; publish 0.76s.
- The wait fired at 60.766s, i.e. during the link phase (link began at ~58.0s elapsed). Every phase made forward progress; no stall/timeout/retry.
- Recent successful single-change candidate DLL builds routinely exceed 60s: gen472 191.9s, gen471 104.2s, gen469 118.7s, gen468 74.6s, gen467 61.7s, gen466 74.1s (no-op builds are 7-10s). The 60s WAIT_ISSUE_SECONDS threshold (devscripts/dev-loop.py:109) is below the normal cost of a real changed-source candidate build.

EXACTLY-ONCE WAKE: Confirmed. One wake request file .dev/agent-wake/requests/wake-4fb8ebd28b4f.json for this issue, created 06:53:25.849Z; no duplicate issue for this wait_id (build_friction.record_wait_incident dedups on wait_id).

INTAKE DATA-QUALITY DEFECTS (separate code fix, not edited here)
- evidence.build_id = "2026-11-22T02:37:06.972018Z" is the latest EXE build id, not the game-DLL attempt id; the real attempt id is only recoverable by parsing the next field.
- evidence.generation = 469 is stale (actual attempt generation is 470); self.game_build_generation lags the active attempt.
- evidence.reason is a truncated raw jsonl tail from self.game_build_detail, not a readable stage reason.

RECOMMENDED FIX (claim separately; not applied): either (a) raise/relax WAIT_ISSUE_SECONDS for the game-dll-build candidate path based on measured typical cost, or better (b) alarm on absence of timeline progress (no advance in .dev/build-timings/<attempt>.jsonl for N seconds) instead of absolute elapsed; and populate the wait payload with build_attempt_id, the active generation, and a human-readable stage detail. This is the exact noisy-wait-policy risk recorded on the issue.

SCOPE: Review/evidence only. No source edited, no other agent's lease touched.

## Scheduled independent review

### 2026-12-06T23:53:06.140Z — jason-mode-spec

A bounded independent review was queued as wake wake-3d6049b67335 after 1630 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (recurrence-confirms-policy-noise)

### 2026-12-06T23:57:51.103Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bound independent review by issue-review-sweeper (2026-12-06, read-only; no source edited, no build requested, no fix claimed). VERDICT: recurrence confirms policy noise; prior false-positive-no-stall verdict stands for the occurrence, but the underlying wait policy is unchanged.

OBSERVED FACTS
- Issue state in_review, unowned, priority high, readiness ready (10/10, no missing fields), age 14d 17h. One prior review: build-wait-reviewer, 2026-11-22T07:36:39Z, verdict false-positive-no-stall.
- Original occurrence: wait_id game-dll-build:2026-11-22T06:52:24.599Z, elapsed 60.766 s vs 60 s budget. The attempt's timing artifacts are no longer on disk (Test-Path .dev/build-timings/game-dll-20261122T065224709945Z-9a8cc6.json and .jsonl = False), so the prior review's 89.078 s successful-build measurement cannot be re-derived; it survives only in the issue record.
- Linked wake artifact still exists: .dev/agent-wake/requests/wake-4fb8ebd28b4f.json, created 2026-11-22T06:53:25.849Z with issue=issue-9c77739954f9, claimed/launched 2026-11-22T07:18:38Z, status=failed ("adapter process exited") at 07:45:43Z, even though the requested review was written at 07:36:39Z. Exactly-once wake holds; the terminal status is wrong for delivered work (already recorded on issue-84c584957e65, 2026-12-06T22:37:26Z).
- The dev-loop wait event for this wait_id is not retrievable: rg over logs/ and .dev/ finds the wait_id/attempt id only in the wake request and board dumps, not in any events.jsonl. Proof expectation is partially unmet: issue record + wake record exist, the journal row does not (dropped dev-loop.wait.* rows are tracked on issue-6e2d7b91e7d9).
- Current source policy is unchanged: devscripts/dev-loop.py:116-117 WAIT_ISSUE_SECONDS = max(10, MIMITA_WAIT_ISSUE_SECONDS or 60); check_wait_budget (dev-loop.py:4019-4099) fires on wall-clock age alone for the game-dll branch (game_build_started_utc, lines 4064-4080) with no stall/progress test; dedup is per wait_id (reported_wait_ids), and wait_id embeds the attempt start, so each over-60 s attempt mints a new issue.
- Recurrence: 395 "Wait over budget: game-dll-build at game_build" issues (364 in_review, 30 new, 1 assigned; 389 unowned) out of 485 build-friction issues; none closed. Independent sample of retained .dev/build-timings attempt JSONs (563 attempts): 235 ran >= 60 s, of which 171 succeeded (73%) and 64 failed; p50 45.3 s, p90 419.1 s, max 1086.6 s. The current generation 1092 build finished in 30.9 s, so not every build trips the alarm.

INFERENCE / UNCERTAINTY
- Inference: the 60 s alarm is a wall-clock watchdog below the normal cost of changed-source whole-game builds, so most firings are healthy builds; this matches the prior review of this occurrence.
- Uncertainty: I did not individually confirm all 395 siblings are false positives; the specific attempt is pruned; the running daemon's MIMITA_WAIT_ISSUE_SECONDS value was not inspected. A missing sample is unknown, not zero.

CONTRARY EVIDENCE
- 64/235 over-60 s attempts failed and some attempts exceed 1000 s (memory-throttled jobs=1, worker timeouts), so the alarm does catch real trouble. The fix should discriminate, not delete the signal. The build queue is serialized, so queue waits are expected rather than wedged.

NEXT DISCRIMINATING CHECK
- Replay the 563 retained attempt JSONs through (a) the current 60 s wall rule and (b) a progress-aware rule (fire only if no compile task completed in the last 60 s; plus a 120 s variant) and compare fired counts against eventual success. If (b) suppresses >=90% of successful over-60 s attempts while keeping all failures/stalls, implement behind MIMITA_WAIT_ISSUE_SECONDS. Zero-code alternative: one working day with MIMITA_WAIT_ISSUE_SECONDS=300 on the root dev-loop.
- For this issue's proof specifically: the journal half is unrecoverable, so it needs a re-proof on a fresh occurrence or a reasoned exemption; no exemption is claimed here.

PROCESS REVIEW
- Repeated delay and missing evidence are demonstrated, but no new proposal was appended: issue-9a4503f6ed68 already holds the 300 s trial (2026-12-06T20:37) and the progress-aware + aggregate proposal (21:57, 21:59), issue-84c584957e65 holds the wake-status reconciliation proposal, and the duplicate-proposal-append idempotency proposal is already on issue-91e3384b219b. Appending again would be duplicate noise.

SCOPE: read-only; issue left in_review.
