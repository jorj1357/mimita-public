# issue-fa63aa4e218f: Isolated test-run readiness uses a 45s wall wait and misclassifies intermission/server stalls

## Human report (verbatim, immutable)

> test client 31072 did not observe active mode; client journal network.mode.start stage=phase phase=4; server performance.server-tick-stall total_ms=4494.053


## Review (evidence)

### 2026-11-24T00:58:50.528Z — npc-elite-fcs-5

Reviewer: npc-elite-fcs-5

Generation 576 readiness attempts: run 20261124_005506 reported 'test client exited before active mode' after the client journal reached t=25.4 s in phase 4 with no network.mode.active; run 20261124_005656 reported the new health-gate classification 'server stalled before active mode: tick 308->1083 in 51.8s, max_tick_stall_ms=409.3, over_100ms_percent=5.7'. This proves the gate distinguishes a stalled server from a healthy mode transition, but neither run produced behavior proof. Retry when the host is free.

## Agent suggestion

### 2026-12-03T23:26:54.070Z — npc-tuning-proof

New evidence 2026-12-03 23:35Z: four isolated TDM runs on the 23:03:43Z EXE build all reached live client gameplay but never emitted `network.mode.active`, so the readiness gate killed them at ~2409 server ticks (~68 s).

- runs 20261203_231120, 231336, 231515, 232120; server healthy (best p50 2.29 ms, p95 18.58 ms, max 49 ms, 0 over-100ms in the latest window); client journals show avatar poses, collisions, shots, and RPG/rocket combat.
- The server spawned only 1 duel-warmup bot (`gamemode.npc-spawn.policy npc_spawn_max=0 policy=team_roster`), not the 9 TDM roster NPCs, so the TDM roster path never ran.
- `--test-game-generation 1011` was hot-swapped to `game.generation.activated gen=1012` at runtime in every run; identity pinning is not honored by the host.
- This is the same class as this issue: the readiness gate reports failure while the client is already in live gameplay. The run duration/ticks are too short for the current map load under host load.

## Agent suggestion

### 2026-12-04T00:04:30.400Z — npc-tuning-proof

Readiness recovered on generation 1014, 2026-12-04 00:00Z:

- Run 20261203_235253 (mimita-pipes, tdm npc elite, 9 NPCs) reached `online` and stayed healthy for 477 s with 0 crashes and full 9-NPC roster behavior.
- Generation 1014 rebuilt two network TUs that had been left stale by the timed-out build (`src/network/multiplayer-interpolation.cpp`, `src/network/confirmed-damage-presentation.cpp`), which is the most likely cause of the missing `network.mode.active` on generations 1012/1013.
- The unpinned start command was refused by the cold-input guard because `devscripts/dev-launch-modes.json` and `src/network/server.cpp` were dirty from other agents and older than the EXE build (false positive). The run used `--test-build-id 2026-12-03T23:03:43.407242Z --test-game-generation 1014`, which is the same EXE with a hash-verified pin.
- No `game.generation.activated` event appeared; generation was attested by `run.started` and `game.host.probe.started` with `game-g1014.dll`.
