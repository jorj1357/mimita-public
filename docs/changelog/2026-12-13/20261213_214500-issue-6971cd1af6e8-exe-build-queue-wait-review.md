# issue-6971cd1af6e8 Build-Wait Review

# Task

- Task ID: review build/test wait issue-6971cd1af6e8 (wake-a66c1e989e4e)
- Owner: build-wait-reviewer
- Focus: exe-build-queue wait at build_pending, elapsed 60.474 s, wait_id `exe-build-queue:17570.124`
- Summary: Verified the wait against run 20261213_171649 dev-loop journal, the wake queue, and the current dev-loop state. Appended a review (`verdict: reviewed`) to issue-6971cd1af6e8 and evidence notes to issue-7d3dcfd7433b, issue-6e08d89b55e3, issue-6907072bb155, and issue-84c584957e65. No source, build, runtime, or fix was performed.
- Status: REVIEW_RECORDED_OPEN
- Date, time, timezone: 2026-12-13T21:4xZ

# Pre-existing changes

- The shared checkout contained many other agents' uncommitted edits; this session edited no source and reverted nothing.
- Files created by this session: this changelog and the append-only issue records written through `agent-coord.py` (issue-6971cd1af6e8.md and the four owner issue docs updated by `issue suggest`).

# Requested behavior

Review the over-budget exe-build-queue wait, inspect the issue and dev-loop journal, complete any missing issue fields, and append the review and evidence. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it and claim it separately.

# Findings

- Record is complete: readiness 10/10, missing=[]; wait_id, stage, elapsed 60.474 s, budget 60.0 s, build_id `2026-12-13T18:49:22.592833Z`, generation=source_generation=96 all present; `dev-loop.wait.over_budget` 18:59:32.410Z in `logs/2026-12-13/20261213_171649/dev-loop/events.jsonl`, created=true.
- Reviewer wake queued exactly once: `wake.queued` 18:59:07.552Z; `wake.session.opened` 21:29:47.232Z (session ses_d8eb03fd2ffeHzS9fS6Di67lJ1), request attempts=2.
- Cause is structural, not a stuck loop: the single build slot was running game DLL attempt `game-dll-20261213T184928955535Z-8876c5` (source_generation 92, revision 663be72a, target gen 1208), started 18:49:39.010Z and failed on `worker_supervised` timeout at 19:49:34.799Z (elapsed_ms 3602431.724). The queued EXE/cold work came from control request `2026-12-13T18:58:05.272Z-c50cfbac`.
- Recorded elapsed understates the wait: 60.474 s is the first sample past the budget; pending_build_since ≈18:58:32Z and the owning run journal ends 19:49:39.822Z without starting an EXE build, so the blocked time is ≥3,067 s (≥51×).
- `reason` is a mid-JSON tail of the previous worker line (`8.551,"build_attempt_id":...,"record_overhead_ms":34.497}`); `started_utc` is "" and `request_ids` is [] for exe-build-queue waits. Source: `check_wait_budget` dev-loop.py:4140/4143/4147 and `_record_build_output` dev-loop.py:4332-4337.
- Noise measurement from the shared brain: 384 of 521 wait issues (73.7%) are ≤1.0 s over the 60 s budget and 506 (97.1%) are ≤5.0 s over.
- Wake latency 150.5 min came from 39 `wake.deferred` events under build-first admission (max_active_wakes_during_build=0, non-overridable). Separately the codex primary adapter failed again (18:59:34Z unknown variant `max`; model_not_found gpt-6-luna) before the opencode fallback.

# Specification alignment

- Followed AGENTS.md gates 0b/0c/4 and the wake review contract: read coordination state, made no source/build change, created no duplicate issue, and separated build evidence from behavior proof.
- Did not change `config/dev-loop/agent-wake-policy.json` or the 60 s `WAIT_ISSUE_SECONDS`; both are shared-authority decisions and were only measured.

# Exact implementation changes

- None. Append-only issue records only.

# Validation

- Build status: no build requested; no compiler, worker, dev-loop, or second loop invoked.
- Evidence read: issue brief/observe, `.dev/agent-wake/events.jsonl` + request `wake-a66c1e989e4e.json`, run journal 20261213_171649, `devscripts/dev-loop.py` check_wait_budget/_record_build_output, `devscripts/build_friction.py`, `devscripts/agent-wake.py` admission, `docs/specs/dev-loop/agent-wake.md`.
- Review artifact: issue-6971cd1af6e8 review (`verdict: reviewed`).

# Measured evidence

- Wait elapsed 60.474 s at budget 60.0 s (+0.474 s, +0.79%).
- Game DLL attempt 663be72a: 18:49:39.010Z → 19:49:34.799Z, 3602.4 s, terminal `timeout`.
- True queue blocked time ≥3,067 s (pending ≈18:58:32Z → journal end 19:49:39.822Z).
- Budget distribution: 521 records, 384 ≤1 s over, 506 ≤5 s over, max 91.855 s over.
- Wake: queued 18:59:07.552Z → launched 21:29:41.068Z (150.5 min), 39 deferrals.

# Decision record

- Problem and evidence: the issue is correct but its elapsed/reason fields mislead; the wait was ≥51× longer than recorded and the reason names an unrelated worker line.
- Options considered: (a) change the 60 s budget or the wake admission policy now — rejected, both are shared-authority/human decisions set by issue-2af0dca8021c and R-WAKE-ADMISSION-01; (b) patch dev-loop.py reason/elapsed fields in this review — rejected, review-only activation and another owner holds the wait-latency tracker; (c) append measured evidence to the existing owners and leave an explicit next check — chosen.
- Why chosen: preserves append-only review, avoids duplicate issues, and gives the owners exact numbers for a bounded fix.
- Falsifiable check: after the owner fix, a new exe-build-queue wait record should carry a non-empty queue `started_utc`, the triggering request id, a human-readable reason, and a resolution duration equal to the actual blocked seconds.

# Regression review

- Regression entry appended: no. No behavior or code change was made.

# Human acceptance

- Visual review: not performed.
- Gameplay review: not applicable.
- Still unverified: whether owners will record queue start/resolution, adjust the budget using the distribution, or allow a reviewer wake during a build.

# Agent handoff context

- Wait-policy/noise owner: issue-7d3dcfd7433b (appended distribution and first-sample evidence).
- Reason-quality owner: issue-6e08d89b55e3 (appended exe-build-queue variant).
- Wake dispatch: issue-84c584957e65 (codex adapter recurrence) and issue-6907072bb155 (request-store write race).
- Next exact step: add a queue-wait resolution event with real duration and the triggering request id, then decide the budget/policy numbers with the measured distribution.
- Do not redo: this occurrence's evidence collection.
- Do not close as a build defect without owner/human review.

# How to reverse

- No source or build to reverse. The review and suggestions are append-only; remove this changelog only through normal review if created in error.
