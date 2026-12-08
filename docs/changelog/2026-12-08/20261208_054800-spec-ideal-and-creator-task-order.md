# Ideal spec and creator issue ordering

# Task

- Task ID: session-644aa31f4428
- Session ID: session-644aa31f4428
- Owner: codex-spec-ideal
- Focus: record the ideal-spec rule and order creator implementation work
- Status: documentation and issue planning recorded; all implementation tasks remain open
- Date: 2026-12-08

## Decision record

**Problem.** The user clarified that specifications must state the complete
ideal behavior and that dated implementation gaps, dependencies, and remaining
steps belong in issues. The repository already had a magic-wand rule, but it
did not explicitly prohibit deferral language in the target behavior. The
creator-workflow issue reports structurally ready while its seven implementation
tasks are still open.

**Options considered.** Leave the general wording unchanged (rejected because
"future work" and "after X" can be misread as permission to shrink the target);
move implementation status into the spec (rejected because the spec must remain
the ideal); clarify the normative rule and maintain progress/dependencies in
the issue (chosen).

**Chosen action.** Clarified `docs/specs/README.md`; added the user decision to
the creator-workflow issue; linked the exact user report as context
`ctx-2e7c3ff4ec43`; and ordered the existing seven creator tasks by dependency.
The Map Editor numbered gizmo requirement remains in the entity-editor target
spec and is called out in the issue's editor-controls task.

**Falsifiable check.** The target spec says the complete 1-4 gizmo behavior
without a deferral. The issue must continue to show incomplete tasks until each
has implementation evidence and the final live end-to-end proof. Current
readiness is schema completeness only; it is not implementation or proof.

## Files and records changed

- `docs/specs/README.md` — added the explicit rule that desired behavior has no
  implementation deferrals, with current gaps and dependencies in issues.
- `docs/issues/feature/20261120-creator-workflow-end-to-end-implementation-issue-565902eed8a7.md`
  — appended the user's decision, current task status, proposed implementation
  order, and the 1-4 editor-controls requirement.
- Coordination task graph — added dependencies among the seven existing
  `creator-*` tasks; no task was marked complete and no proof was claimed.

## Validation

- `python devscripts/spec-lint.py --changed --json`: 0 errors, 0 warnings, 0
  pending.
- `git diff --check -- docs/specs/README.md`: passed.
- `issue readiness issue-565902eed8a7`: ready=true, 10/10, 7 tasks. All seven
  remain open; this is not a completion claim.
- No game code changed; no build or runtime test was run.
