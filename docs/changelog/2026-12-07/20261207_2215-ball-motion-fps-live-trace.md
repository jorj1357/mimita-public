# Live Rocket League ball-motion FPS trace

## Task

- Session ID: session-2e8cd87139d5
- Owner: development-overseer
- Focus: user context ctx-736d0e42e61b; issue-f7be57b463a0
- Status: partial; causal attribution remains unproven
- Date: 2026-12-07
- Branch: codex/creative-studio

## Work performed

Linked the user's exact request to the all-mode performance / Rocket League regression issue and related RL physics issue. Inspected the currently live Rocket League Free Play client and server journals read-only. Parsed the two retained client segments and compared frame-slice windows to the nearest prior ball-state sample within 0.5 seconds.

## Exact change

[All-mode performance issue](C:/mimita-v9/docs/issues/capability/20261207-all-mode-performance-and-rocket-league-regressio-issue-f7be57b463a0.md) now includes the verbatim user context link, live run identity, measured client frame-slice and ball-state evidence, bounded stationary/moving comparison, uncertainty, and the matched A/B needed to establish causality.

Before: issue had no evidence for the user's specific ball-motion FPS report.

After: it records run 20261207_220431 and the observation that severe frame hitches correlate with ball motion in this single uncontrolled session, while explicitly stating that correlation does not prove the ball caused them.

No source, configuration, build, or runtime-control changes were made.

## Evidence and validation

- Live run: 20261207_220431, map rl_arena, server mode Vehicle Arena - Rocket League Free Play; client PID 27808, server PID 19756.
- Both processes reported EXE identity 2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f. Client and server matched. Current source is newer than that EXE; the run's game-DLL identity remains unknown.
- Client journal: logs/2026-12-07/20261207_220431/client-01/events-0002.jsonl and events.jsonl. A 22:08:01.825Z slice recorded 22 frames, mean 8.60 ms, p95 29.43 ms, max 53.75 ms, with 15/22 over 4.167 ms. The nearby ball-state sample was moving at about 1.18 m/s. A separate severe slice at 22:07:20.889Z recorded 206.64 ms average over two frames and 243.82 ms maximum, with EngineTick::Simulate at 235.62 ms; the nearest ball sample was about 7.83 m/s.
- Bounded comparison: stationary (<=0.01 m/s), 762 windows / 47,105 frames, 10.62% over 4.167 ms; moving (>1 m/s), 554 windows / 14,284 frames, 19.27% over budget. These windows overlap in time only within one live session and are confounded by user input, camera, focus, and background load.
- Server near 22:08:04Z: 60-tick window average 6.05 ms, p95 12.75 ms, max 14.72 ms. This sample did not exceed the 16.67 ms tick budget.
- Runtime readout and journal parsing were observational; no test or build was run. The live run was not controlled because run.json did not identify an owner.

## Decision

Problem and evidence: the user reports very low FPS when the Rocket League ball moves. The live client journal contains severe frame hitches during higher ball speeds, including a 243.82 ms frame, but the session does not isolate ball motion from other simultaneous state.

Options considered:
1. Attribute the hitch to ball simulation and change ball code now. Rejected because no ball-specific CPU cost is recorded, one session cannot establish causality, and the running EXE is stale relative to the source tree.
2. Dismiss the report because some sampled windows remain near 240 FPS. Rejected because the same live run contains extreme measured hitches and frequent over-budget frames.
3. Preserve the exact runtime evidence and run a matched stationary-versus-moving A/B with pinned EXE/DLL identity and explicit per-phase timing before assigning a code owner. Chosen because it separates ball cost from camera/input, focus, and unrelated simulation work.

Falsifiable check: repeat the same client workload and camera on one pinned EXE and game-DLL identity with the ball stationary, then at recorded speed bands. Capture per-frame ball-update/contact cost, EngineTick::Simulate subphases, focus state, and CPU/GPU load. The ball-cause hypothesis passes only if repeatable high-speed runs show the ball-owned phase rising with the frame hitches and the matched stationary baseline does not; otherwise continue attribution through the phase with the measured spike.
