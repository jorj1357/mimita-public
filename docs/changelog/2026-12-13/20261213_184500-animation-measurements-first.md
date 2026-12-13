# Animation diagnostics-first task update

## Task

- Date: 2026-12-13 (UTC)
- Issue: issue-7c963343e9bf
- Status: Measurement gaps recorded and the existing diagnostics child task refined as the prerequisite to behavior tuning.

## Decision record

- Problem: Animation behavior cannot be proven smooth while healthy per-frame interpolation, tick-pair validity, pose snaps/steps, and arm oscillation/staleness are unmeasured. Existing scenarios do not cover walking-and-aiming smoothness across local, NPC, and remote actors.
- Options considered: begin pose tuning from user observation alone (rejected because it cannot identify which owner first diverges or preserve a valid baseline); create a duplicate instrumentation task (rejected because animation-pose-diagnostics already exists); refine that task to require instrumentation coverage and measurement proof before any tuning (chosen).
- Rationale: A dedicated diagnostics-first stage prevents blind changes and makes missing signals fail closed as NOT TESTED/FAIL instead of passing due to absent events.
- Falsifiable check: On a current pinned candidate, each applicable actor/action row produces valid correlated samples, diagnostic predicates pass positive fixtures and fail mutated fixtures, and a missing/disabled sample or detector fails the gate. Behavior tuning remains downstream until this check passes.
- Residual: No diagnostics code, runtime behavior, or executable tests were implemented in this session.

## Changed work

- Appended specific measurement gaps and Gate 1 acceptance to issue-7c963343e9bf.
- Updated the existing animation-pose-diagnostics task method to cover local prediction, local NPC, remote pose interpolation, arm/aim detectors, sample readiness, evaluator mutation checks, and pinned live measurement. Kept the existing dependency on animation-owner-evidence-map.

## Validation and limits

- Confirmed the issue record contains the diagnostics-first plan and task method update succeeded.
- No build or gameplay run was performed. Gate 1 remains BLOCKED / NOT TESTED.
