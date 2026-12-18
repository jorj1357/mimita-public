# Dashboard recovery investigation

## Task

- Session: dashboard-launch-recovery
- Date: 2026-12-17
- Status: Launch recovered in check; published generation verification failed

## Evidence

The fresh check launched visible server/client processes in run
`20261217_191030_01`. The client restored generation 1354 after the recorded
1355 hot swap failed verification. The verifier saw two initial client PIDs
and one remaining PID. The reason the second disappeared is unproven.
See the regression record and post-build report linked there.

## Decision record

- Problem: Launch works with the fallback while the check expects the published candidate.
- Options: Delete the failure marker, rejected because 1355 lacks full verification. Preserve rollback and investigate per-client lifecycle, chosen to retain failure protection.
- Falsifiable check: Prove the intended clients activate the candidate and receive snapshots, then run the dashboard launch check against the verified generation.
- Specification: `docs/specs/hotreload/hotreload.md`, Cutover-1 runtime acceptance.

## Verification

`python devscripts/check-dashboard-launch.py` failed on generation mismatch after a successful visible launch. No source fix was made.
