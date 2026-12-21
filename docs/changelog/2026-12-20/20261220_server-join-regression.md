# Server creation and join regression

- Owner `server-join-regression`
- Issue `issue-84b3d602c5ba`
- Rule `R-NET-JOIN-STARTUP-01`
- Status regression added, engine failure remains open

## Decision record

The reported server stops during map configuration loading. A pinned live
run reproduced exit `0xC0000374` before the client launched. A journal-only
check was rejected because it could miss a server that never starts. A second
launcher was rejected because the dev-loop already owns process lifecycle.
The existing isolated run controller now requires server and client session
events for the new profile. This reuses pinned artifacts and process cleanup.
Removing a required event or exiting either process must prevent a pass.
The decision and command are recorded in the networking specification.

## Changes

- Added `server-join-regression` for vehicle match on `rl_arena`.
- Required server readiness, map receipt, spawn assignment, client join,
  map readiness, spawn application and snapshot application.
- Added process-exit and crash/rejection checks and recorded event references.
- Report startup exit codes in hexadecimal and retain failed run evidence.

## Verification

- Live run `20261220_195518`, EXE SHA-256
  `8a0293611889bc1e34e0a5418c0ccf9b00a3b4c402efdb6e255d2278e8c58f9d`,
  DLL generation 1434, failed with `0xC0000374`. Last startup output was
  map-config block `b1`. Evidence is in
  `logs/2026-12-20/20261220_195518/dev-loop/events.jsonl`.
- Four controller checks and ten existing network trace checks passed.
- The live join and spawn success path remains unproven until the engine
  startup failure is fixed. No engine build or fix was made in this session.
