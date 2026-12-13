# issue-82ee75556a6f exe-build-queue wait review

# Task

- Task ID: session-20261213-2200 (wake-60536d0a0d8e, work session work-afbcb55a59e2)
- Owner: build-wait-reviewer
- Focus: over-budget `exe-build-queue` wait at stage `build_pending`, elapsed 60.1s, wait_id `exe-build-queue:21240.966`
- Summary: Verified this wait against the issue record, the wake queue, the dev-loop journal, the post-restart daemon lineage, and the queued build request. Appended a review (`verdict: evidenced`) plus a count correction to issue-82ee75556a6f, one occurrence to issue-6e2d7b91e7d9 (missing post-restart journal), one occurrence to issue-84c584957e65 (wake dispatched 6594s late), and two proposal entries to issue-9a4503f6ed68 (episode-keyed duplication + spec citation). No source edit, build, run, or fix claimed.
- Status: REVIEW_RECORDED_OPEN
- Date, time, timezone: 2026-12-13T22:05Z

# Pre-existing changes

- The shared checkout already contained other agents' uncommitted edits; this session edited no source and reverted nothing.
- Files created by this session: this changelog and append-only coordination records through `agent-coord.py` (issue-82ee75556a6f, issue-6e2d7b91e7d9, issue-84c584957e65, issue-9a4503f6ed68). Temp analysis scripts and review bodies were written under `C:\Users\guita\AppData\Local\Temp\opencode\` only.

# Requested behavior

Review the over-budget exe-build-queue wait, inspect the issue and dev-loop journal, complete any missing issue fields, and append the review and evidence. Add an occurrence instead of a duplicate issue if the wait recurs. Report, do not implement, any code fix.

# Findings

- Record is complete: `issue readiness` ready=true, missing=[], score 10. Evidence carries wait_id `exe-build-queue:21240.966`, kind `exe-build-queue`, stage `build_pending`, elapsed 60.1s, budget 60.0s, generation=source_generation=16, request_ids `["2026-12-13T19:59:19.463Z-346a140a:mode3:cold"]`, `started_utc` empty.
- Reviewer wake queued exactly once: 1 `wake.queued` 20:00:21.586Z (wake-60536d0a0d8e), 1 `wake.session.opened` 21:50:17.681Z, session `ses_d8e9d68d4ffed4ArBHTDBFVtP9`, no second wake for this wait_id.
- The wait was a real queued build, not a missing batch seal. Recorded reason says "Mode 3 batch pending: generation 16, game DLL; run --request batch-build when edits are ready", but request `346a140a` was already sealed and later produced the cold EXE artifact `.dev/builds/2026-12-13T20-29-19.908097Z` (source_generation 26, sha256 `490d7a9c…`, request_ids `[…-346a140a:mode3:cold]`) at 20:29:19.908Z, i.e. 1800.4s after the request was queued.
- Reason defect: `check_wait_budget` uses `active_build_detail or last_message` (`devscripts/dev-loop.py:4140`); for a pending queue that yields either a truncated worker-JSON tail (previous occurrence, issue-6971cd1af6e8) or stale status advice (this occurrence). The queue's own `pending_build_request_ids`/`pending_build_request_modes` are not quoted.
- Daemon context (observed, not proven causal): daemon pid 20300 logged `dev-loop.watcher.recovery-blocked` 257→351 consecutive `authenticated status request failed` between 19:40:00.702Z and 19:49:35.714Z while reporting `active game run or build; preserved`; game-DLL attempt `game-dll-20261213T184928955535Z-8876c5` then failed `reason=timeout` (elapsed_ms 3602431.724) at 19:49:34.799Z; `dev-loop.watcher.restarted` at 19:49:39.807Z moved pid 20300→7804 with a changed script hash (`e57e2291…`→`f03a1fa3…`).
- Persistence gap: `logs/2026-12-13/20261213_171649/dev-loop/events.jsonl` ends 19:49:39.822Z and no `dev-loop/events.jsonl` exists under `logs/2026-12-13/` for 19:49:39–20:58 (checked all 588 `events.jsonl` files under `logs/2026-12-13/` and `.dev/`). The `dev-loop.wait.over_budget` record for this wait_id is therefore not retrievable. Labeled unknown, not zero.
- Queue latency: queue→publish is 1800.4s; queue→build-start is unknown, bounded ≥60.1s and ≤1800.4s, because the EXE path persists no attempt timing (`.dev/build-timings/` for that hour holds only `game-dll-*` records) and the post-restart journal is missing.
- Wake latency: queued 20:00:21.586Z, launched 21:50:16.024Z = 6594.4s (109.9 min), with 39 `wake.deferred`, 4 `deferred.override` reason `defer_override:resource_pressure:ram:2918mb`, 47 `wake.daemon.error` on `wake-60536d0a0d8e.json.tmp` (Errno 13 / WinError 32 / WinError 5), 1 `wake.failed`, and 2 `wake.claimed`/2 `wake.launched` for the same wake.
- Recurrence: 15 issue records titled `Wait over budget: exe-build-queue at build_pending` (12 `in_review`, 3 `new`) from 2026-11-20T15:41:39Z to 2026-12-13T20:00:19Z; 3 created today. An earlier figure of 11 in my first review entry was wrong (truncated list query) and was corrected append-only on the issue.

# Specification alignment

- `docs/specs/dev-loop/change-to-evidence-latency.md:191-196` mandates one issue per exact over-budget wait occurrence, with the wait ID as the dedup key, and one reviewer wake. The implementation matches this mechanism.
- `docs/specs/dev-loop/change-to-evidence-latency.md:186-188` also forbids duplicate issues and requires appending to the existing issue unless the cause is distinct. Episode-keyed `exe-build-queue` wait IDs cannot express cause identity, so this rule is violated in practice (15 records). Reported as a proposal, not implemented.
- Followed AGENTS.md gates 0b/0c/4: read coordination state, made no source/build change, created no duplicate issue, kept build evidence separate from behavior proof, and did not stop or adopt another agent's processes.

# Exact implementation changes

- None. Append-only issue records only; no compiler, build.py, module worker, or second dev-loop invoked.

# Validation

- `python devscripts/agent-coord.py issue readiness issue-82ee75556a6f` -> ready=true, missing=[], score 10.
- Wake dedup: one `wake.queued` and one `wake.session.opened` for wake-60536d0a0d8e in `.dev/agent-wake/events.jsonl`.
- Request correlation: read `.dev/builds/2026-12-13T20-29-19.908097Z/build-identity.json` and `.dev/build-timings/game-dll-20261213T202924651667Z-3999f3.json`.
- Journal search: scanned all 588 `events.jsonl` files under `logs/2026-12-13/` and `.dev/` for `dev-loop.wait.over_budget`; only 18:22:02.305Z and 18:59:32.410Z exe-build-queue records exist, both from the pre-restart daemon.
- Build status: no build requested; generation 1215 published 21:28:53.920Z untouched.
- Changelog: `python devscripts/changelog.py --validate` (this file).

# Measured evidence

- Wait: elapsed 60.1s, budget 60.0s (+0.1s).
- Request 346a140a: queued 19:59:19.463Z; EXE published 20:29:19.908Z (1800.4s later, includes cold compile); same base request also queued a game build whose attempt `game-dll-20261213T202924651667Z-3999f3` started 20:29:24.651Z and failed in compile after 307.7s.
- Prior game-DLL attempt: `game-dll-20261213T184928955535Z-8876c5` failed `timeout` after 3602.4s at 19:49:34.799Z; daemon restart 4.6s later.
- Wake: 6594.4s queued→launched; 39 deferrals; 47 rename errors; 315 wake daemon errors today.
- Wait-issue rate: 15 exe-build-queue records since 2026-11-20; 17 "Wait over budget" issues created on 2026-12-13 alone.

# Decision record

## Change: record and escalate the wait review without changing shared wait policy
- Problem and observed evidence (run/issue link): issue-82ee75556a6f fired at 60.1s while a sealed request (`346a140a`) was queued, yet its reason told reviewers to request a batch build; the dev-loop wait event for this occurrence is absent; the wake arrived 109.9 min late.
- Options considered:
  1. Change `WAIT_ISSUE_SECONDS` or add a kind-specific exe-build-queue budget now - rejected: shared wait policy specified in change-to-evidence-latency.md, human decision, adjacent wake-admission work in flight.
  2. Patch the reason field and the wait_id keying in `dev-loop.py` now - rejected: review-only activation, file has concurrent editors, and the change must go through a build request plus the owning spec decision.
  3. Patch only the issue records (rewrite the wrong reason) - rejected: issue docs are append-only; a correction entry is the allowed form and was used.
  4. Append measured evidence, cross-link existing owners, and leave explicit next checks - chosen.
- Why this option: preserves append-only review, avoids duplicate issues, and hands the owners exact numbers for a bounded fix.
- Falsifiable check (event or metric that proves it worked): after an owner fix, three pending episodes with the same request id yield 1 issue with 3 occurrences and at most 1 reviewer wake; the wait reason quotes the queued request ids; and a `dev-loop.wait.over_budget` line exists for the occurrence in the replacement daemon's journal.
- Rollback: revert the appended issue-review entries; no source or config was changed.

# Regression review

- Regression entry appended: no. No behavior or code change was made; this is evidence review of an existing wait policy.

# Human acceptance

- Visual review: not performed (not applicable).
- Gameplay review: not performed (not applicable).
- Still unverified: whether an owner will retain the post-restart journal, add EXE attempt timing, and change the reason/keying.

# Agent handoff context

- Owner: build-wait-reviewer (review only); condition-level owner unclaimed.
- Wait-policy/keying owner: issue-9a4503f6ed68 (two proposals appended today with the 15-record count and the spec citation).
- Journal-drop owner: issue-6e2d7b91e7d9 (this occurrence appended).
- Late-dispatch owner: issue-84c584957e65 (this occurrence appended; issue-2af0dca8021c and issue-f8939f05cad2 remain adjacent).
- Next exact step: retain the replacement daemon's journal, add `exe-*` attempt timing with queue→start and start→publish phases, and quote queued request ids as the pending-queue reason.
- Do not close as a build defect without owner/human review.

# How to reverse

- Append-only records: no code to reverse. Revert this changelog file if the session record is not wanted; do not rewrite the issue docs.
- Preserve unrelated working-tree changes from other agents.
