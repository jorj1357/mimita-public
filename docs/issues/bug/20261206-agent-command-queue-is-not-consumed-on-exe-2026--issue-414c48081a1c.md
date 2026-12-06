# issue-414c48081a1c: Agent command queue is not consumed on EXE 2026-12-06T14:16:35 in isolated runs

## Human report (verbatim, immutable)

> Observed 2026-12-06T18:18-18:25Z: two isolated payload runs (20261206_181806, 20261206_182126) on EXE 2026-12-06T14:16:35.666221Z + generation 1067 received queued player_control ai commands in .dev/agent-command-*.jsonl but the client journal contains no dev-loop.command.* events and no player.control.mode; direct dev-loop --command returned delivered=False.


## Review (stale-exe-and-raw-evidence-gap)

### 2026-12-06T19:42:24.415Z — rocket-runtime-verification-2

Reviewer: rocket-runtime-verification-2

Audit distinction: sidecar 20261206_175204 is INCONCLUSIVE with `execution_complete=false` and a failed step `isolated command delivery timeout`; it does not prove a gameplay assertion failed. Its manifest pins EXE source generation 28 / artifact 2026-12-06T14:16:35.666221Z and records `source_validation.pinned_exe=false`, while the current source generation is later. The `.dev/agent-command-20261206_175204-client-01.jsonl` still exists and contains request `parallel-cf22dcd1ba7c479a`, command `vehicle_input local 0 0 0 1 0`, and not_before_ms 1796579535317 (2026-12-06T17:52:15.317Z, near run startup). The old run directory now retains run.json and scenario-results but no client/server/dev-loop raw journals, so its byte refs cannot be reopened; preserve fresh run journals for the next current-EXE reproduction. This makes stale executable / missing listener plausible, not proven. Static current-code note belongs separately to issue f8446: the normal reader checks not_before_ms, while the DLL-owned path forwards the field and immediately calls the game-module handler. A current, source-matched EXE delivery replay is still required.
