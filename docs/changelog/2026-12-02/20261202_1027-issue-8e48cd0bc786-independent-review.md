# 2026-12-02T10:27Z — issue-8e48cd0bc786 independent review

Agent: issue-review-sweeper (wake-07d5f30e5534)
Task: one bounded, read-only independent review of issue-8e48cd0bc786.

## What changed

- Appended review 734 to `issue-8e48cd0bc786` (verdict `inconclusive`).
- Appended one trace-enablement process proposal to `issue-91e3384b219b`.

No source, build, test run, issue close, or fix was performed.

## Evidence used

- Readiness: ready=true, score=8, missing=[], state=in_review, 1 active task `rocket-impact-placement-proof`. Proof record `task-proof-9d05ae9ca4ff` is still self-contradictory (`status=runtime_proven`, `result=unproven`, empty `verified_utc`, `game_generation=0`, nonexistent `logs/2026-11-21` journal).
- Current build generation 959 is `ok`; its snapshot contains the world-only gate at `server-projectiles.cpp:747` and `hasWorldImpactAnchor` at `multiplayer-projectiles.cpp:2510-2514`.
- New current-generation rocket base: run `20261202_101344` (gen 959, DLL sha256 `1e215810...` matching current.json, mode `juggernaut horde`, networking-validation) with 222 world + 115 player + 2 lifetime rocket terminals on the server and 212 rocket client shockwaves, yet 0 `impact_decal.spawn`, 0 `impact_decal.render_submitted`, 0 `hitfx_trace`, 0 `rocket.impact-mark.resolved`.
- Across all logs there are still zero `hitfx_trace`, `impact_decal.spawn`, and `impact_decal.render_submitted` rows. Tracing still defaults off (`src/effects/hit-effects.cpp:34`).
- Retention has emptied `logs/2026-11-28/20261128_061051` and `logs/2026-11-29/20261129_184600`; only 5 `rocket.impact-mark.resolved` events (all `world_triangle`) survive, in `logs/2026-11-30/20261130_072103/client-01/events-0009.jsonl`.
- `config/impact_decals.json` has `enabled=true` and `explosionMarks.enabled=true`. No relevant process is live.

## Next step

Owner re-runs the surviving `20261202_101344` profile with `hitfx_trace 1` and copies the client journal out of `logs/`, requiring `impact_decal.spawn` + matching `impact_decal.render_submitted` for world hits and no explosion-mark decal for player/lifetime, plus a local actor/open-air shot.
