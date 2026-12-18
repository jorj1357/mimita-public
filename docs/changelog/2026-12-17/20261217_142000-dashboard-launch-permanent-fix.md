# Dashboard launch and hot-swap verification repair

## Task

- Session: dashboard-permanent-fix
- Date: 2026-12-17
- Status: Source and launch check passed; live multi-client swap proof pending
- Issue: issue-601b415c9ecc

## Changes

Verify each client's journal independently and recognize a matching explicit
stop intent. Preserve failure on unexpected exits. Retire matching failed-swap
markers only after successful verification and retain their history. Report the
selected launch generation and rollback reason in the dashboard check.

## Decision record

- Problem: Attempt 681ec1 activated 1355 on PID 23624 but lost PID 25732. The verifier rejected the whole swap and the launch check expected the published DLL despite the fallback.
- Options: Delete the failed marker or ignore missing clients. Both risk hiding a real crash. Use per-client evidence and scoped stop intent instead.
- Choice: Keep rollback protection and compare launches against the resolved selection. This distinguishes launch success from candidate delivery.
- Falsifiable check: Unexpected exits and missing client evidence fail; a verified matching candidate retires its marker; both live processes match the selected DLL.
- Specification: `docs/specs/hotreload/hotreload.md` and `docs/specs/dev-loop/launch-feedback.md`.

## Verification

63 focused unittest cases passed. `python devscripts/check-dashboard-launch.py`
passed with visible client 28944, server 28692, generation 1357 and five fresh
snapshots. Run `20261217_191951_01`; report
`.dev/launch-reports/2026-12-17T19-19-51.965Z`. The old 1355 failure was
preserved. A live multi-client swap with an intentional stop was not exercised.
