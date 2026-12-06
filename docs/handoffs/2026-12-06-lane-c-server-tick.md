# Lane C — server tick cost and NPC telemetry

- Recorded: 2026-12-06 UTC
- Lane owner: `server-tick`
- Program umbrella: `docs/handoffs/2026-12-06-performance-program-master.md` (Agent 2, `npc-server-perf`)
- Primary issues: `issue-067bf728d818` (server rate), `issue-879697346dab` (telemetry)
- Read first: `AGENTS.md`, `docs/ROUTER.md`, the program master, then this file
- Repo: `C:\mimita-v9`, branch `codex/creative-studio`, HEAD `00d731575221effe0cfd1f3b83ca7d8367f6f69f`
- Published game DLL: generation **1065**; current EXE build `2026-12-06T14:16:35.666221Z:904e74fb...`

## 0. Position in the four lanes

- Lane A — `docs/handoffs/2026-12-06-lane-a-perf-gate.md`
- Lane B — `docs/handoffs/2026-12-06-lane-b-npc-arrival.md`
- **Lane C (this file)** — server tick cost + telemetry
- Lane D — `docs/handoffs/2026-12-06-lane-d-client-ai.md`

B and C are both continuations of `npc-server-perf`, split by file lease. Do not edit B's files; B does not edit yours.

## 1. Mission

1. **Make the server hold 60 Hz on the canonical 24-NPC payload scene, and when it does not, change the measured hot function** — not a constant, not a guess.
2. **Make NPC observation small and machine-readable**: 1 Hz `npc.window`, edge events, a 20 s ring buffer, an observer bundle, and a hard budget.

Measured baseline:

- Gen 1059: 43.3 Hz mean, 35.7 steady; world 27.7 ms; NPC 10.1 ms; projectiles 11.3 ms (244 live, 12-step cap, 232 skipped); contact 3.4 ms.
- Gen 1060: 54.2 Hz; world 16.13 ms; NPC 6.47; projectiles 7.2; contact 2.12.
- Gen 1061 (host 72–86 % CPU, headless client): 51.6 Hz mean, p50 50.9, p95 60.0; tick mean 15.9, p50 14.9, p95 23.0; ~56 % ticks over 16.667; NPC 5.2; projectiles 6.1 (83 live); contact 2.0; `npc.server-phase-window.reconciles=true`.
- Historic defects to re-check: navmesh mesh/chunk build inside the tick (`mesh_setup_ms` 1399 ms at tick 0; `chunk_build_ms` 30.21), projectile deathball flood, and low Hz with small phases (server loop pacing).

## 2. Reconciliation with the program

- Agent 2 owns `src/npc/**`, `server-npcs.cpp`, `server.cpp` (coordinated). This lane is a continuation: announce as `server-tick` under `npc-server-perf`, lease each file.
- **EXE vs DLL**: `src/network/server.cpp` compiles into the **EXE**, not the hot DLL. A DLL-only agent build does not update `server.tick.rate`, the raw tick window, or catch-up. A 60 Hz proof pins the **EXE build id**. Request the approved cold EXE path through the build owner; do not invent a second path.
- Lane B owns `npc.cpp`, `npc-navigator.cpp`, `npc-traversal.cpp`, `server-gamemode.cpp`, `server-npcs.cpp` selection logic. If a fix needs a line there, post the measured proposal and let B apply it.
- Lane D owns `src/actor/player-ai.*`. Do not edit it.

## 3. Boundary

Owns:

- `src/network/server.cpp` (fixed tick, catch-up, tick window, `server.tick.rate`)
- `src/combat/projectile-simulation.cpp`
- `src/network/server-projectiles.cpp`
- `src/npc/recast-navigation.*`
- `src/npc/npc-nav-graph.*`
- `src/debug/structured-log.cpp` and telemetry plumbing
- `npc.window` / ring buffer / observer bundle
- `docs/specs/npc-behavior/npc-behavior.md` section 19 only
- `docs/specs/performance/server-tick-budget.md`
- this lane's issue records and changelog

Must not edit: B's files, `src/actor/player-ai.*`, `devscripts/perf-goal-gate.py`, `devscripts/dev-loop.py`, client/render files.

## 4. Rule trace (mandatory)

- Tick acceptance is already owned by **`R-NPC-SERVER-60HZ-01`** (`docs/specs/npc-behavior/npc-brain.md:80`): ≥59 fixed ticks per wall second on the 24-actor payload scene, NPC phase inside the think budget, catch-up capped at one produced step, `server.tick.catchup` absent. Do not add a duplicate rate rule.
- Projectile fast path: `R-SERVER-PROJECTILE-01` (`npc-brain.md:167`).
- Navigation/relevance/collision/timing: `R-NPC-NAV-01`, `R-NPC-RELEVANCE-01`, `R-NPC-COLLISION-01`, `R-NPC-TICK-WINDOW-01`, `R-NPC-BRAIN-01`.
- Telemetry: `R-NPC-TELEMETRY-01..05` (`npc-behavior.md:1876-2018`), section 19 (`:1850`).
- One sampled source per visible quantity: server rate only from the raw tick window + `server.tick.rate`; NPC occupancy only from `npc.window`. Retire duplicates (`R-NPC-TELEMETRY-05`).

Every build note, changelog, and touched source header carries the rule id.

## 5. Work plan

### C1 — Telemetry first

Implement section 19 exactly:

- `npc.window`: 1 Hz, fixed `cols` header, one row per living NPC. Columns: id, team, role, x/y/z, level_delta, in_volume, returning, goal, target_id, target_dist, technique, route_index, stuck_s, hp.
- Edge events: `npc.path-progress` (1 Hz), `npc.reversal`, `npc.corner-stuck`, `npc.target-decision` (change), `npc.engage-summary` (episode), `npc.telemetry-window` (budget), `payload.cart-summary`.
- Fold `payload.npc-home` into `npc.window`; trim `payload.cart-trace` to cart totals + actor ids.
- 20 s ring buffer dumped only on stuck/reversal/crash.
- `devscripts/npc-observe.py`: table, top-down ASCII map, route profile, 10 s failure slice. Reuse `events-query.py`; do not create a second reader.
- Budget ≤ 1.5 MB/min for 24 NPCs.

Acceptance: 5-minute visible run under budget; row count equals living NPCs per second; bundle names a stuck actor with route/level context. Coordinate B on fields; one source per quantity.

Correction (2026-12-06, `server-tick`): the column list above is a paraphrase and
is not authoritative. The required columns are R-NPC-TELEMETRY-02:
`tick,id,team,x,y,z,vx,vy,vz,route,route_total,cart,dz,in_volume,goal,target,target_distance,path_nodes,path_index,blocked,replan,reversals_10s,net_2s,flags`
(`level_delta` = `dz`, `target_dist` = `target_distance`; there is no `role`,
`technique`, `stuck_s`, or `hp` column in the batch window). Implementation
status, the measured budget gap, and the remaining family owners are in
`docs/specs/npc-behavior/npc-behavior.md` §19 "Implementation status".

### C2 — Attribution before fixes

- No fix until Lane A's gate says FAIL and names a phase.
- Keep correct: `performance.server-tick-window` (phase means, 12 slowest, `other_ms`), `npc.server-phase-window` (reconciles), `npc.phase-window`, `npc.tick-cost`, `npc.nav.recast-query-breakdown`, `npc.nav.graph-query-cost`, `server.projectile.tick-cost`, `performance.server-loop-window`.
- A reads these; you own their correctness.

### C3 — Fix in measured order

Likely order, one fix per build:

1. **Navmesh/chunk build off the tick** (`recast-navigation.*`, `npc-nav-graph.cpp`): async or amortized build, keep the last published mesh, local planner during rebuild. This is the 1399 ms tick-0 spike and 30 ms queries.
2. **Projectile flood** (`projectile-simulation.cpp`, `server-projectiles.cpp`): gather early-out, broadphase, sleeping/dead skip, bounded steps, batch pass-through. The entity-narrowphase skip already landed and did not move the phase.
3. **NPC AI decision cost** (B's files): measure, propose, hand to B.
4. **Contact pairs**: broadphase cache, pair cap, defer only non-damaging NPC separation; never damaging pairs.
5. **Snapshot/ICE**: dirty flags, delta, priority.
6. **Loop pacing** if phases are small but Hz is low: accumulator/sleep/timer resolution in `server.cpp`; catch-up never hides slowness.

For each: gate → owner → one patch → build → gate. No improvement means revert, not stack.

### C4 — 60 Hz EXE proof

- Server instrumentation needs the approved cold EXE path (`--request build` / `batch-build` through the owner/human seal); a DLL-only build is not proof.
- Pin EXE build id, DLL generation, SHA.
- Quiet host, visible client, uncapped, focused; 3 × 60 s, require 2/3 PASS.

Acceptance: Lane A gate PASS on the payload scene, or a documented measured ceiling with the largest owner named.

## 6. Evidence contract

Good: `npc.window` 1 Hz one row per living NPC with stable columns; `npc.path-progress`/`npc.corner-stuck`/`npc.reversal` on change only; `server.tick.rate` with hz/dropped/drift; `performance.server-tick-window` raw samples + phase means; `npc.telemetry-window` bytes and top types.

Bad: journal > 1.5 MB/min for 24 NPCs; more than one event per quantity; PASS with dropped steps or missing samples; `other_ms` large; a fix changing two owners in one build.

## 7. Build / run protocol

- `agent-coord.py begin --agent server-tick --issue issue-067bf728d818`; append telemetry to `issue-879697346dab`.
- `sync` at phase boundaries; `activity set`.
- `edit begin` per file.
- `build-note.py` with the rule id before the first compiler-input save.
- Agent build: `agent-coord.py build request --auto ...`, then `dev-loop.py --request agent-build --build-request <id>`.
- EXE instrumentation: request through the owner/human seal; never `--request game-dll` or `build.py` yourself.
- One build at a time; no second dev-loop.
- Read the postmortem; act on the largest cause.
- Visible runs, pinned, reports persisted; journals are pruned.
- Stop only your own runs; keep journals/artifacts.

## 8. Coordination

- Telemetry `issue-879697346dab`; rate `issue-067bf728d818`; 240/Horde history `issue-8bfc1ca56222`.
- B owns the NPC files; send numbers and a proposed patch.
- A owns the gate; wait for its report path.
- `npc-server-perf`, `client-perf`, `infra-evidence` are active; check leases.
- Ask once with evidence, then liveness rule.

## 9. Do not

- No constant tuning to pass the gate.
- No DLL-only 60 Hz proof.
- No second rate/FPS/occupancy source.
- No catch-up, deferral of authoritative work, or lower NPC count as a pass.
- No editing B's, D's, A's, or client owners' files.
- No second journal reader; extend `events-query.py`.

## 10. Handback

Changelog with Decision record: measured problem, options and rejected alternatives, chosen option, falsifiable check, exact commands, run ids, EXE build id, DLL generation/SHA, persisted report, issue links. `changelog.py --validate` must pass. Separate build evidence, runtime evidence, human acceptance. If the gate fails, say so with owner and next measured step.
