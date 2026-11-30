# issue-60dbcbb51726: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (valid-over-budget-not-stall)

### 2026-11-29T23:54:24.845Z — build-wait-reviewer

Reviewer: build-wait-reviewer

REVIEW by build-wait-reviewer (wake-c6e572553cbb) — verdict: VALID over-budget elapsed; legitimate heavy build, NOT a stall. No duplicate issue created (recurrence recorded on umbrella issue-e044a931c54b).

OBSERVED (facts)
- Wait: wait_id game-dll-build:2026-11-29T23:40:40.850Z, stage game_build, elapsed 60.159s vs budget 60.0s.
- In-flight attempt: game-dll-20261129T234040862226Z-dae337 -> generation 915, revision e9cec964..., request build-request-4a9520645017; started 23:40:40.877Z, build.completed 23:42:08.150Z, exit_code 0, total 87.34s (.dev/build-timings/game-dll-20261129T234040862226Z-dae337.json).
- Phase seconds: compile 72.95 (critical path), link 2.947, object_scan 2.715, publish 0.626, manifest_snapshot 3.798, source_snapshot 0.505. The 60s budget was crossed by the compile phase alone.
- Slowest TUs: src/mapeditor/map-editor.cpp 69.851s (single TU occupied nearly the whole compile phase), engine-tick-camera 38.992, engine-tick-render 36.615, engine-tick-replay 34.784, engine-tick-state 31.363. 16 TUs compiled / 642 skipped; max per-TU queue wait 49.622s (mean 17.847s); jobs=7.
- Cache invalidation: src/mapeditor/map-editor.h newer than object invalidated 12 engine/game TUs (engine-tick*.cpp, game-input-module, map-editor-host-bridge, input-commands, main-init, map-editor-commands) plus map-editor.cpp, aim-commands.cpp, vehicle-test-driver.cpp.
- Resource during build (.resource.json): host 12 logical CPUs, mean host CPU 78.32%, peak 99.11%, minimum available memory 237.1 MiB (pagefile ~27.6/33.6 GB at publish). Live 23-NPC payload pair run 20261129_233840 alive: client mimita.exe 129.4% of one CPU (10.78% whole host), server 93.7% (7.81%), plus OpenCode 27.96% (2.33%), Taskmgr, pwsh. Admission at start passed (ram_available_mb 3908.5, host_cpu 67%).
- Build note: rocketsim-parity, files [src/vehicles/vehicle-test-driver.cpp], header_fanout 0, expected_seconds 200, why present. Postmortem budget class "under" (-112.66s vs note), but the flat 60s wait budget is stricter than the author's estimate.
- BATCH NOTE MISMATCH: the executed attempt also compiled src/entities/aim-commands.cpp, src/mapeditor/map-editor.cpp and picked up src/mapeditor/map-editor.h (postmortem changed_paths = 4). The note's declared header_fanout 0 / 200s estimate does not cover that absorbed header fanout; postmortem also reports header_fanout 0 while 12 TUs were invalidated by map-editor.h. The 60s breach is the fingerprint of another agent's shared-header edit joining the batch, not the note's own test-driver change.
- Not stalled: published generation 915 ~27s after the 60s crossing, exit 0.

WAKE
- wake-c6e572553cbb queued exactly once 23:41:41.456Z (issue-60dbcbb51726).
- Launched twice: codex claimed 23:41:52.383 / launched 23:41:52.431 (pid 17152); wake.retry "stale launched request recovered by scheduler" 23:46:11.647; opencode claimed 23:46:13.859 / launched 23:46:13.897 (pid 22512). Queue-to-final-launch 272.4s (~4m32s), attempts=2. Same codex-primary-then-opencode-fallback pattern as issue-84c584957e65 (milder late dispatch here).

EVIDENCE-RECORD DEFECTS (same signature as issue-97a8e7f3491a)
- evidence.build_id=2026-11-29T23:30:59.272025Z and generation=null lag the in-flight attempt game-dll-...dae337 (generation 915). dev-loop.py:3919-3922 stores self.latest_build/self.game_build_generation instead of the active game attempt.
- evidence.reason is a 240-char truncated JSON tail ("4124.317,\"build_attempt_id\":\"game-dll-...\",...") not a readable stage; the real attempt id is recoverable only from that tail (dev-loop.py:3915 detail=line.rstrip()[-240:]).
- dev-loop.wait.over_budget and dev-loop.wait.reviewer-wake runtime events are ABSENT for this wait_id in every retained logs/2026-11-29 journal; .dev/state.json has events_path="" and run_id="" at review time, so record_runtime_event returns early (dev-loop.py:2351-2353). Proof expectation is 2/3 met (issue record + wake record present; dev-loop wait event missing) — same as issue-6e2d7b91e7d9.

SYSTEMIC VOLUME
- kind=build-friction now holds 100 issues; 86 are "Wait over budget" (81 in_review, 5 new). The flat 60.0s policy mints one issue per wait, so this exact over-budget is recurrence #N and adds reviewer/wake load rather than resolving anything. Counted from agent-coord issue list at 2026-11-29T23:47Z.

RESOURCE GAPS (unknown, not zero)
- gap_key build-resource-sampling:game-dll-20261129T234040862226Z-dae337: unavailable matched_prebuild_resource_baseline, host_commit_charge_and_limit, client_mode_independent_confirmation.

CROSS-LINK / NO DUPLICATE
- Recurrence of the flat-60s game_build wait budget; occurrence recorded on umbrella issue-e044a931c54b. Journal drop on issue-6e2d7b91e7d9; wake double-launch on issue-84c584957e65. Prior identical analysis on issue-97a8e7f3491a. No new issue created.

CONCLUSION
- VALID over-budget: the build legitimately took 87.3s because one 69.9s map-editor.cpp TU sat on the critical path and map-editor.h invalidated 12 heavy engine TUs, under a live 23-NPC run at 78% mean / 99% peak host CPU and 237 MiB free RAM. Fix direction remains the umbrella work (stage/expected-time-aware budget, dedupe, header-closure invalidation, resource gating), not a code change to this issue. No source edited; no files claimed.
