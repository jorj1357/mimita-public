# Performance program — master handoff (3 agents)

- Recorded: 2026-12-06 UTC
- Owner: performance program (human-directed)
- Read first: `AGENTS.md`, `docs/ROUTER.md`, this file, then your lane handoff.

## User decisions (2026-12-06, locked)
1. Follow objective = **the group objective (the payload cart)**.
2. Client actor = **full participant** (can die/respawn).
3. Camera = **third-person player**.
4. Scope = **generalized for normal play** (not test-only).

## Current state (honest)
- Phase 0 evidence is **done and verified**: real draw counters, `client.frame.gate` (cpu/page-fault/swap/hitch), `client.frame.hitch`, journal no-drop. See `docs/changelog/2026-12-06/20261206_0101-phase0-evidence-instrumentation.md`.
- Performance is **not good yet**. Real Payload 24-NPC run `20261205_235042`: client p50 ~10.5 ms (~95 fps, 100% over 4.167 ms), server median ~48 Hz, NPC ~18 ms/tick.
- **Proof blocker:** the automated test camera drew only 5 of 24 NPCs. The measurement harness (NPC-brain-driven client) is the first deliverable.

## The three agents

| Agent | Lane | Owns | Must not touch |
|---|---|---|---|
| **1 `client-perf`** | Measurement harness + client rendering + hitches/memory | `src/actor/player-ai.*`, `src/camera*`, `src/render/**`, `src/entities/player-render*`, `src/effects/**`, `shaders/**`, `src/engine/engine-tick-render.cpp`, `src/perf/perf-frame.cpp` | `src/npc/**`, `src/network/server-*`, `devscripts/**` |
| **2 `npc-server-perf`** | `NpcBrain` extraction + server 60 Hz | `src/npc/**`, `src/network/server-npcs.cpp`, `src/network/server.cpp` (coordinated), `config/behavior-profiles.json`, `config/npc-difficulty.json`, `config/gamemodes/payload*.json` | `src/render/**`, `src/actor/player-ai.*`, `devscripts/**` |
| **3 `infra-evidence`** | Logger hot-reload, agent-wake GUI tab, journal >100 MB, tooling | `src/debug/structured-log.*`, `src/debug/crash-handler.*`, `devscripts/**`, `docs/specs/dev-loop/**`, `docs/changelog/**`, `docs/handoffs/**` | `src/npc/**`, `src/render/**`, `src/actor/**` |

Shared header: Agent 2 **owns** `src/npc/npc-brain.h`; Agent 1 consumes it.

## Continuation lanes (2026-12-06, four handoffs)

The three owners above remain. Four continuation lanes carry the current Payload NPC and performance work as file-level leases inside those owners. They do not replace the owners and do not create a second program or dev-loop.

| Lane | Handoff | Owner lane | Leased files |
|---|---|---|---|
| **A `perf-gate`** | `docs/handoffs/2026-12-06-lane-a-perf-gate.md` | Agent 3 `infra-evidence` | `devscripts/perf-goal-gate.py`, `devscripts/performance-scenes.json`, `devscripts/scenarios/payload_npc_perf_gate_v1.json`, `devscripts/perf-attribution.py`, a minimal `devscripts/dev-loop.py` post-run hook, `config/invariants/performance.json` |
| **B `npc-arrival`** | `docs/handoffs/2026-12-06-lane-b-npc-arrival.md` | Agent 2 `npc-server-perf` | `src/npc/npc.cpp`, `npc-navigator.cpp`, `npc-traversal.cpp`, `npc-combat.cpp`, `src/network/server-gamemode.cpp`, `server-npcs.cpp`, `config/npc-difficulty.json`, NPC behavior spec rules |
| **C `server-tick`** | `docs/handoffs/2026-12-06-lane-c-server-tick.md` | Agent 2 `npc-server-perf` | `src/network/server.cpp`, `src/combat/projectile-simulation.cpp`, `server-projectiles.cpp`, `src/npc/recast-navigation.*`, `npc-nav-graph.*`, `src/debug/structured-log.cpp`, telemetry §19 |
| **D `client-ai`** | `docs/handoffs/2026-12-06-lane-d-client-ai.md` | Agent 1 `client-perf` | `src/actor/player-ai.cpp`, `player-ai.h` |

Lane rules:

- B and C are one owner with two file sets; neither edits the other's files.
- A and D are continuations of Agents 3 and 1; lease the named files and preserve the owners' work.
- The rule trace is mandatory: `R-NPC-SERVER-60HZ-01`, `R-PERF-CLIENT-240-01`, `R-PAYLOAD-NPC-01..05`, `R-NPC-BRAIN-01`, `R-NPC-NAV-01`, `R-NPC-TELEMETRY-01..05`.
- One shared build at a time still applies. Lane A produces the verdict; B/C/D fix only the owner the verdict names.
- A change without the representative scene is code only, not done.

## Critical path (one shared build at a time)
1. **Agent 2** extracts `NpcBrain::decide` behind `ActorIntent`; publishes the header; NPC behavior unchanged. Build #1.
2. **Agent 1** wires `PlayerAiController` to the brain with the group objective; adds the third-person follow camera + dev-loop flag. Build #2.
3. **Agent 1** produces one representative Payload run (`mimita-pipes`, 24 NPCs, `npcs_drawn > 0`); this is the shared baseline.
4. **Agent 1** (render/hitches) and **Agent 2** (server 60 Hz) work in parallel on disjoint files, serialized builds. **Agent 3** builds in the gaps.
5. Do not start a second build while one is approved/queued/building.

## Shared contracts
- `ActorIntent` (`src/actor/actor-intent.h`) is the one decision→execution boundary.
- `NpcBrain::decide(ActorView self, Perception, Objective) -> ActorIntent` is the single decision owner. `ActorView` abstracts `Npc` vs `Player` (pos, vel, facing, health, team, weapon, ground).
- `Objective` includes the **group objective (cart)**. The body still executes through shared physics/weapons/network; no second AI, no direct state writes.
- Evidence: `client.frame.gate`, `client.frame.hitch`, `performance.resource-window`, `client.actors.budget` (`remote_npcs`, `npcs_drawn`); server `server.tick.rate`, `performance.server-tick-window`, `npc.tick-cost`, `npc.budget.window`, `server.tick.catchup`; new `actor.brain.decide`.
- Representative scene: `mimita-pipes`, Payload, 24 NPCs, camera in the action. A change without it is **code only**, not done.

## Evidence identity (Phase 0)
- EXE artifact `2026-12-06T01:10:15.187977Z` (sha `b0129739...`): compiled `structured-log.cpp` no-drop.
- DLL gen **1054** (`game-dll-20261206T005645458024Z-0131d1`): draw counters + gate/hitch.
- DLL gen **1057** (`game-dll-20261206T014243224192Z-5e0a4e`): `swap_ms` fix.
- DLL gen **1059** (`game-dll-20261206T015457089527Z-6cabb7`): combined outline.
- Runs: `20261206_011856` (gen 1054 TDM), `20261206_014524` (gen 1057 TDM), `20261206_020021` (gen 1059 `mimita-pipes`, 24 server NPCs, client drew 5).
- Issues: `issue-8bfc1ca56222` (perf), `issue-dbe71fdad85c` (logger hot-reload), `issue-2e93921ac6dd` (wake GUI tab).

## Coordination rules
- Disjoint files only; cross-lane changes use `edit propose` + notify.
- One build at a time; batch a slice; read the postmortem and act on the largest cause before the next request.
- Each lane writes its handoff at each phase boundary.
- Don't stop/restart another agent's run. The live run `20261206_002739` is stale and human-owned; do not touch it.
- Done = runtime event on the representative scene, or a recorded proof exemption.

## Definition of done (program)
- Client: representative Payload holds 240 FPS gates (or the measured ceiling is recorded), stable memory, no hitch > 2x budget.
- Server: `server.tick.rate` >= 59 Hz, `npc_avg` < 8 ms, zero catch-up skips, no authoritative deferral.
- Infra: logger change hot-activates on the same PID; wake opens a visible tab; journal continues past 100 MB.

## Known limits
- The repo is a shared checkout with other agents' uncommitted changes; builds may carry them. Pin the generation you tested.
- The automated test scene does not reproduce the human camera until the measurement harness exists.
