# Scenario runner capability audit

Date: 2026-12-12

## Decision

- Problem/evidence: the current scenario evaluator can check common event predicates and numeric bounds, but the requested flow contracts also need ordering, cross-event identity joins, explicit causal links, reliable setup exclusion, durable assertion IDs/tolerances, and suite-level regression execution.
- Options considered: build a parallel test runner (rejected because the existing dev-loop already owns scenario validation, evaluation, and journal emission); claim full runtime capability from direct evaluator fixtures (rejected because synthetic inputs do not establish runtime behavior); document exact current boundaries and append a focused proposal to existing issue `issue-3100aa7b5807` (chosen).
- Chosen option: create a machine-readable 16-capability matrix, paired synthetic fixtures for every supported operator, and a human-readable report; leave production source unchanged.
- Falsifiable check: JSON artifacts parse; all paired fixtures report expected pass/fail; the scenario evaluator unit suite and performance-gate mutation self-test pass; no result is described as live runtime verification.

## Evidence

- Commit: `0a323033c75859ac50b73a7f9282f7a4371ac076`.
- `python devscripts/quality/test_dev_loop_scenario_contract.py`: 14 tests passed.
- `python devscripts/perf-goal-gate.py --self-test --json`: 26 failure mutations rejected.
- `python devscripts/dev-loop.py --scenario-explain --scenario-file devscripts/scenarios/command_proof_smoke_v1.json`: scenario parsed/explained; no runtime execution.
- Synthetic evaluator fixtures passed all expected outcomes. No executable build or Survive runtime was used; runtime verification is UNTESTED.
- Existing issue proposal: `issue-3100aa7b5807`.

## Artifacts

- `docs/investigations/2026-12-12-scenario-runner-capability-matrix.json`
- `docs/investigations/2026-12-12-scenario-runner-capability-report.md`
- `docs/investigations/2026-12-12-scenario-runner-fixtures.json`
