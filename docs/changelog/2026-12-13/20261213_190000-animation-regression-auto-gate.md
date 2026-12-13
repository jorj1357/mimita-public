# Animation regression auto-gate task

## Task

- Date: 2026-12-13 (UTC)
- Issue: issue-7c963343e9bf
- Status: Added an unowned child task for enforcing animation regressions on every animation-owner candidate.

## Decision record

- Problem: A regression suite only prevents future jitter from returning if each relevant candidate runs it and a failed, stale, or missing result blocks the candidate from being considered passing.
- Options considered: rely on an issue note telling agents to run tests manually (rejected because it can be skipped); treat the existing knowledge/regression task as proof that automatic enforcement exists (rejected because its method explicitly says the hook has not been demonstrated); add a dedicated implementation-and-mutation-proof task using the existing dev-loop authority (chosen).
- Rationale: The new task makes automatic execution and fail-closed candidate enforcement a required deliverable, while avoiding a new build authority.
- Falsifiable check: Known-good candidate passes; omitted run, stale report, and a controlled animation behavior regression each block; restored candidate passes using a report pinned to the exact source/build/run identity.
- Residual: This session created the requirement only. Automatic enforcement is not yet implemented, so future regression protection is not yet guaranteed.

## Changed work

- Added unowned task animation-regression-auto-gate to issue-7c963343e9bf.
- Ordered it after animation-proof-regressions and before animation-human-acceptance.
- Required the task to inspect and update the governing dev-loop spec, use existing test/build authority, and prove known-good pass plus missing/stale/behavior-regression blocking.

## Validation and limits

- Confirmed the child task was created, linked to the parent, and left unowned for claim.
- No source, spec, automation, build, or runtime behavior changed.
