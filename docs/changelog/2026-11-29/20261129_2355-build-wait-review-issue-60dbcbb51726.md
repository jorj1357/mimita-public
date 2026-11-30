# Build-wait review: game-dll-build wait at game_build (issue-60dbcbb51726)

- Timestamp: `2026-11-29T23:55:00Z`
- Agent: `build-wait-reviewer`
- Wake: `wake-c6e572553cbb` (queued 23:41:41Z; codex launched 23:41:52Z then exited; retried and opencode launched 23:46:13Z, this activation)
- Issue: `issue-60dbcbb51726`
- Result: reviewed the over-budget wait, appended one evidence-backed review (verdict `valid-over-budget-not-stall`), and recorded the occurrence on the existing tracking issues. No source edit, no build, no test run, no process stopped.

The wait `game-dll-build:2026-11-29T23:40:40.850Z` (60.159s vs flat 60s) matched attempt `game-dll-20261129T234040862226Z-dae337`, which SUCCEEDED in 87.34s (generation 915, revision e9cec964..., request `build-request-4a9520645017`). Compile dominated at 72.95s: `src/mapeditor/map-editor.cpp` alone took 69.851s on the critical path, and `src/mapeditor/map-editor.h` being newer than the object invalidated 12 engine/game TUs (engine-tick*.cpp, game-input-module, map-editor-host-bridge, input-commands, main-init, map-editor-commands). 16 TUs compiled, max per-TU queue wait 49.622s, jobs=7. Author note (rocketsim-parity, `src/vehicles/vehicle-test-driver.cpp`) declared fanout 0 and expected 200s; postmortem class `under` (-112.66s). The batch actually absorbed another agent's map-editor.h edit, so the flat 60s total-stage budget is stricter than the note and the breach is header-fanout driven, not the note's own change.

Resource sidecar: host 12 logical CPUs, mean host CPU 78.32% / peak 99.11%, minimum free RAM 237.1 MiB while a live 23-NPC payload pair (run 20261129_233840) plus OpenCode/Taskmgr were active; client mimita.exe 10.78% and server 7.81% of whole-host CPU. No matched pre-build baseline, commit limit, or independent client-mode confirmation, so host-pressure causation is inference only.

Acceptance: wait_id/stage/elapsed/budget/source_generation/request_ids present; exactly one reviewer wake was queued (`wake-c6e572553cbb`), though it launched twice (codex 23:41:52Z -> opencode 23:46:13Z, +272.4s). Proof gap: the dev-loop `wait.over_budget`/`wait.reviewer-wake` rows are absent for this wait_id because `.dev/state.json` has `events_path=""`/`run_id=""` between runs and `record_runtime_event` returns early (`dev-loop.py:2351-2353`); the missing journal sample is unknown, not zero.

Evidence-record defects reproduced and recorded on their existing tracking issues rather than re-filed: flat 60s budget (`issue-9a4503f6ed68`), stale wait identity with pre-attempt `build_id`/`generation` (`issue-7d3dcfd7433b`), truncated `reason` (`issue-6e08d89b55e3`), missing journal rows (`issue-6e2d7b91e7d9`), late double-launch dispatch (`issue-84c584957e65`), resource `gap_key` (`issue-136d4553ff92`), and umbrella recurrence (`issue-e044a931c54b`). Volume at review: 100 build-friction issues, 86 of them "Wait over budget" (81 in_review).

This is build/tooling and coordination evidence only; no runtime or gameplay proof is claimed.
