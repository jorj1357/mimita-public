# Queue admission regression and build attempt — 2026-12-05 20:52 UTC

## Findings

The current objective remains unchanged: priority 1 is a visible rendered uncapped Horde client at >=240 FPS and authoritative 59.9–60.1 Hz across the matched >=60-second window; the player/NPC geometry and networking regression remains required before release.

Pinned Horde baseline `20261205_193453` still fails both timing gates. The render/decal profiler change is not yet built into a candidate.

## Queue deadlock regression

The real daemon uses `threading.Lock`. Before the shared source lock-boundary change, `start_game_build_worker()` saved the resource-pressure state while holding that lock; `save_state()` re-entered `state()` and could not acquire it. The new test failed at the non-blocking lock assertion before the source update. The current shared source now moves queue updates/state persistence outside the lock; I did not edit `devscripts/dev-loop.py` because another agent held its lease.

I changed the existing coordinator test fixture to use the production non-reentrant lock and added two tests: one rejects state persistence under the lock; one simulates resource pressure clearing and asserts exactly one worker start. `python -m unittest devscripts.quality.test_build_coordinator` passes 8/8.

## Live queue and runtime state

The existing watcher restarted the stale daemon after the unresponsive orphan was removed. Current observed stack: watcher PID 26064, daemon PID 25920, visible dashboard PID 21652. The new daemon answers an authenticated status request and updates `.dev/state.json`.

The peer request `build-request-d5f2df9f5147` moved to `building` and created attempt `game-dll-20261205T204527069291Z-5fa824`. Its timing log stopped at `source_snapshot` started (20:45:36 UTC); no live compiler/module worker was found, `last-attempt.json` remains the older generation 1048 record, and no terminal postmortem exists. Coordination still marks the request `building` with no attempt ID. I asked its owner for status and will not stop or release the request without owner confirmation or coordination proof of abandonment. No second build was started.

## Gate state and next action

Build: NOT TESTED for the Horde profiler candidate. Launch: NOT TESTED. Gameplay: baseline observed but timing fails. Performance: FAIL. Geometry/network regression: NOT TESTED. Release-ready: BLOCKED.

Resolve the in-progress coordination request and verify the root dev-loop can finish a build. Then read the postmortem, launch the pinned candidate visibly, and repeat the same Horde workload and common 60-second frame/tick capture. Keep software throughput separate from 144-Hz display presentation.