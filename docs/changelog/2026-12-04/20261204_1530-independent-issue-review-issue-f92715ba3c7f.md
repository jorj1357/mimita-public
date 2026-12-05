# issue-f92715ba3c7f Independent Issue Review

# Task

- Task ID: bounded independent review issue-f92715ba3c7f (wake-e4c59a1757d1)
- Owner: issue-review-sweeper
- Focus: `Wait over budget: exe-build-queue at build_pending`, wait_id `exe-build-queue:50736.849`, recorded elapsed 60.649s.
- Summary: Verified issue readiness, proof/artifact state, and current source; appended one evidence-grounded review and one process proposal. No source, build, test, or runtime was started; nothing was closed and no fix was claimed.
- Status: REVIEW_RECORDED_OPEN
- Date, time, timezone: 2026-12-04T15:30Z

# Pre-existing changes

- The shared checkout contains many other agents' uncommitted edits. This session edited no source and reverted nothing.
- Files written by this session: this changelog and append-only issue records via the coordinator store. Temporary review/suggestion text lived under `C:\Users\guita\AppData\Local\Temp\opencode`, outside the repo.

# Requested behavior

- Complete one bounded independent review of issue-f92715ba3c7f, starting from brief/readiness, proof status, linked artifacts, and relevant journals. Append observed facts, inference/uncertainty, contrary evidence, and a next discriminating check. Do not edit source, build, close, or claim a fix, then add a short development-process proposal if evidence supports one.

# Findings

- Readiness/brief: ready=true (10/10, missing=[]), state `in_review`, unowned, priority high. No task/proof row applies to this observability/build-friction record. Acceptance = wait_id/stage/reason/elapsed/build-run IDs plus exactly one reviewer wake per occurrence.
- The prior review's pinned journal `logs/2026-11-22/20261122_011031/dev-loop/events.jsonl` no longer exists: logs are keyed `logs/11-22-2026/` and that folder holds only Gameterminal/Server logs, with no `20261122_011031` run dir and no dev-loop `events.jsonl` for the date. Its exact line refs (L520-L584) cannot be re-read now; a missing sample is unknown, not zero.
- Exactly-once reviewer wake for the original occurrence is independently confirmed from `.dev/agent-wake/requests/wake-8ce6b21fbc58.json` (issue=issue-f92715ba3c7f, created 2026-11-22T03:53:55.583Z, ~1.8s after issue creation, agent=build-wait-reviewer, prompt names this exact wait). `attempts=2` is one scheduler retry after "adapter process exited", not a second queued wake; it produced the single prior review (id 113). Only one original-occurrence wake request references this issue.
- Current source still reproduces both defects the prior review described, at drifted lines: `devscripts/dev-loop.py:114-115` flat `WAIT_ISSUE_SECONDS`; exe-build-queue branch at `dev-loop.py:3889-3906` uses the same 60s budget; dedupe at `dev-loop.py:3926-3927` skips any wait_id already in `reported_wait_ids` and never re-records.
- Spec divergence persists: `docs/specs/dev-loop/change-to-evidence-latency.md:125` requires the wait path to "append later observations"; the code's `continue` prevents it, so this issue's 60.649s is only the first over-budget sample, not the full wait.
- Recurrence is systemic: `issue-60f01796d952` and `issue-627a6399be06` reproduce the same flat-budget false alarm ~12 days later; the coordinator store holds 371 "Wait over budget: game-dll-build" issues and 9 "exe-build-queue" issues.
- Contrary evidence: the occurrence's own acceptance appears satisfied (fields present, wait_id matches, one durable wake); the waiting build succeeded. This is not an inert hook or a stalled build.

# Specification alignment

- Followed AGENTS.md gates 0b/0c/0e, `docs/specs/dev-loop/change-to-evidence-latency.md`, and the proof-first completion rules. Kept build/wait evidence separate from runtime proof, made no source/build change, did not close the issue, and reused the existing generic wait-policy owners.

# Exact implementation changes

- None. Append-only issue review and one issue suggestion, plus this changelog.

# Validation

- Build status: no build requested; no compiler, worker, dev-loop build request, or second loop invoked.
- Commands used: `agent-coord.py begin/sync/observe/issue brief/issue readiness/proof status`, read-only inspection of `devscripts/dev-loop.py`, `devscripts/build_friction.py`, `docs/specs/dev-loop/change-to-evidence-latency.md`, `logs/` and `.dev/agent-wake/requests/wake-8ce6b21fbc58.json`, `issue review` and `issue suggest` via the coordinator store.
- Review artifact: issue-f92715ba3c7f review id 823 (verdict `confirmed-recurrence-observability-gap`) at 2026-12-04T15:30:00.943Z.
- Process proposal: appended to issue-9a4503f6ed68 at 2026-12-04T15:30:00.970Z.

# Measured evidence

- Recorded wait elapsed 60.649s vs 60.0s budget; prior review's true request-accept -> compile-start interval ~610s (not re-proven now because the source journal is pruned).
- Coordinator DB counts at 2026-12-04: 451 build-friction issues, 416 "Wait over budget:*", 371 "game-dll-build", 9 "exe-build-queue".
- Issue-9a4503f6ed68 carried 92 "Agent suggestion" sections over ~13 days with 0 tasks added for the append/re-record defect.

# Regression review

- Regression entry appended: no. No behavior or code change was made.

# Human acceptance

- Visual review: not performed.
