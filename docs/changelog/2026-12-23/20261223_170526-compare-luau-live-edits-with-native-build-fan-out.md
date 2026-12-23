# Compare Luau live edits with native build fan-out

## Task
Read-only comparison of one live Luau edit path and the native DLL build.

## Decision record
- Problem and observed evidence: Generation 1530 took 109.75 seconds; changed-source preflight took 89.14 seconds.
- Options considered: Native header changes require dependent recompilation. Luau edits can reuse the running native host.
- Chosen option: Recommend Luau for behavior supported by registered capabilities.
- Why this option: Avoids native compilation and linking for supported edits.
- Falsifiable check: Measure save-to-active and observe the new script hash in the runtime journal within 1000 ms.
- Rollback: Restore the previous script revision.

## Evidence
- .dev/build-timings/game-dll-20261223T051603218618Z-50c5fb.json
- docs/specs/hotreload/live-editing-and-hot-reload-architecture.md
- No source changes, build, or runtime test were performed. The Luau latency is a target.
