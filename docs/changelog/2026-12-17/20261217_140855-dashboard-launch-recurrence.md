# Dashboard launch recurrence investigation

## Task

- Session: dashboard-launch-investigation
- Date: 2026-12-17
- Status: Launch check failed; recovery unproven
- Issue: issue-601b415c9ecc

## Changes

Recorded the dashboard action failures, earlier disk-full daemon crash and failed recovery check in `docs/regressions/dev-loop/dashboard-control-rpc-REG-2026-12-06.md`. No game or dev-loop source changed.

## Decision record

- Problem: Dashboard launch requests failed before a new launch was admitted.
- Options considered: Treat the old successful launch report as proof, rejected because it predates the failure. Record the new evidence and leave the failure open, chosen because the recovery check failed.
- Falsifiable check: Run `python devscripts/check-dashboard-launch.py` and require a fresh successful launch, matching live processes and visible window.
- Specification: `docs/specs/dev-loop/launch-feedback.md`, GUI launch regression check.

## Verification

The launch check failed with WinError 10061 for daemon PID 24408. The exact cause of the later dashboard `live` response remains unproven. No successful fresh GUI launch was observed.
