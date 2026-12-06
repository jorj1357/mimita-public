# Juggernaut Horde performance continuation — 2026-12-05 20:37 UTC

## Priority and latest gate evidence

The active objective remains performance first: prove the visible rendered uncapped client at >=240 FPS (every frame <=4.167 ms) and authoritative server 59.9–60.1 Hz across the same >=60-second window. Collision/network regression remains required before release.

Pinned baseline `20261205_193453` on `dust2cyberiav4`, Juggernaut Horde, 99 NPCs + 1 player: client failed (0/3,370 frames <=4.167 ms); server failed (1,847 dropped steps; 11.6413–60.4027 Hz). Full report: `logs/2026-12-05/20261205_193453/perf-goal-gate.json`. No current game process was running. The render/decal instrumentation in `src/effects/effect-part-render.cpp` remains unpublished.

## Root dev-loop queue recovery attempt

Observed that peer request `build-request-d5f2df9f5147` remained queued/resource_pressure, root dev-loop status stayed at `starting` with `game_build=idle`, and pending batch targets included both cold and game inputs. Daemon PID 23928 was checkout-owned and predates the queue admission change; it had not rehydrated the durable request.

Followed `docs/skills/dev-loop-restart-v1.md`. The supported stop request returned accepted, but `--ensure-running` first spawned a duplicate watcher before PID 23928 exited. Removed only the verified task-started duplicate watcher PID 4232, preserving dashboard PID 21652. After the original daemon exited normally, replaced the remaining stale checkout watchdog/daemon after verifying no game run existed and the daemon's recorded loopback control port refused connections.

Fresh watcher PID 26064 started daemon PID 25244. It rehydrated the request and updated the coordination row to queued/resource_pressure at 20:35:22 UTC. The daemon state then stopped advancing; its recorded listener was unreachable via loopback, and the request remained queued with no build attempt. No compiler/build started. Detailed observations were appended to `issue-9e89c73e5209`; performance gate status was appended to `issue-8bfc1ca56222`.

## Outcome and next action

Build: NOT TESTED. Launch: NOT TESTED. Gameplay: FAIL against the pinned baseline. Performance: FAIL. Collision/network regression: NOT TESTED. Release-ready: BLOCKED.

Next: recover the unresponsive root dev-loop without starting a competing build, confirm its control endpoint and live state updates, allow the durable request to pass resource admission and reach one terminal build result, read its postmortem, then repeat the visible matched Horde capture on the published candidate. Do not report a performance or queue auto-dispatch pass until the worker starts and the candidate is pinned.