# issue-906fe6728b77: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Occurrence

### 2026-12-03T19:23:12.556Z — dev-loop-wait

game-dll-build wait at game_build exceeded the wait budget

Evidence: {"budget_seconds": 60.0, "build_id": "2026-12-02T11:50:21.385428Z", "elapsed_seconds": 61.182, "generation": null, "kind": "game-dll-build", "reason": "514.33,\"build_attempt_id\":\"game-dll-20261203T192211306592Z-44e276\",\"source_generation\":24,\"generation\":989,\"revision\":\"6f8435998dc6b3920986dd9640df64864942485d045875409845b0fa5a4b10e4\",\"progress_write_ms\":27.061,\"record_overhead_ms\":28.118}", "request_ids": ["build-request-7e4da01ed47d"], "source_generation": 24, "stage": "game_build", "started_utc": "2026-12-03T19:22:11.288Z", "wait_id": "game-dll-build:2026-12-03T19:22:11.288Z"}
