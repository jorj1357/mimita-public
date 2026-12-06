# Lane B — Payload NPCs reach the cart, on level, while fighting

- Recorded: 2026-12-06 UTC
- Lane owner: `npc-arrival`
- Program umbrella: `docs/handoffs/2026-12-06-performance-program-master.md` (Agent 2, `npc-server-perf`)
- Primary issue: `issue-676d43d88c5a`
- Related: `issue-5fb78b510bba` (vertical arrival), `issue-b18e63894585` (corner traps)
- Read first: `AGENTS.md`, `docs/ROUTER.md`, the program master, then this file
- Repo: `C:\mimita-v9`, branch `codex/creative-studio`, HEAD `00d731575221effe0cfd1f3b83ca7d8367f6f69f`
- Published game DLL: generation **1065**

## 0. Position in the four lanes

- Lane A — `docs/handoffs/2026-12-06-lane-a-perf-gate.md` (gate/report).
- **Lane B (this file)** — NPC arrival.
- Lane C — `docs/handoffs/2026-12-06-lane-c-server-tick.md` (tick cost + telemetry).
- Lane D — `docs/handoffs/2026-12-06-lane-d-client-ai.md` (client AI).

B and C are both continuations of program Agent 2 (`npc-server-perf`). They split by file lease, not by creating two owners. Do not edit C's files; C does not edit yours.

## 1. Mission and user intent

All 24 payload NPCs on `mimita-pipes` must:

1. run from their map spawn (never respawn or redeploy at the cart),
2. reach the cart quickly,
3. keep trying to make their position equal the cart position (a persistent attractor, not a one-time arrival),
4. stay on the cart level,
5. fight near the cart while doing 3 and 4.

Verbatim user intent (`issue-676d43d88c5a`, immutable):

> i kind of want to try npcs want to make their position = cart pos like 0.0001m difference so it attempts to get there and then physics naturally bounces them all off of it and off of each other etc so like their position should be near the cart but the can still shoot at enemies and move etc to dodge

Locked decisions: general rules, not map hacks; no cart-side spawn or teleport; normal physics resolves the crowd; cart position is the home target with a tiny epsilon.

## 2. Reconciliation with the program

Program Agent 2 owns `src/npc/**`, `src/network/server-npcs.cpp`, and coordinates `src/network/server.cpp`. This lane is a continuation, not a competitor:

- Announce as `npc-arrival` under owner `npc-server-perf`.
- Lease every file with `edit begin` before writing.
- `src/network/server-gamemode.cpp` is outside Agent 2's listed ownership but is the payload route/home owner; take an explicit lease and record it in the issue.
- C (`server-tick`) owns `recast-navigation.*`, `npc-nav-graph.*`, `server.cpp`, projectile files. Do not edit those; if B needs a graph/interface change, post the measured proposal and let C make it.
- The program master's critical path still applies: one shared build at a time; batch a slice.

## 3. Current state (measured)

Shipped:

- **Gen 1057** — cart home target, 3D engage gate on the goal, route-spine target, level-aware `atObjective`, `payload.npc-home`, `payload.npc-return`, `payload.npc-engage-denied`.
- **Gen 1060** — authoritative fire gate in `NpcCombat::tryFire`; Return latched. Visible run `20261206_050735`: 5 shots, 0 from below the cart; Return 149 starts / 126 arrived vs 378/379 before.
- **Gen 1061** — slice C target filter in `src/network/server-npcs.cpp`; reconciled NPC tick windows.
- **Gen 1062** — client AI follows the cart objective; journal rotation.

Still failing (gen 1062, run `20261206_141602`, 24 NPCs; journals since pruned):

- ~10 % of 1 Hz home samples inside the cart volume (607/6099); median level delta −16 to −20 m.
- Last cart trace: 1–4 of 24 in volume, 20–23 still returning, cart at 428.9 m, `advancing=false`, 0 attackers.
- 8 shots in 4 minutes, all on level; fire gate works.
- Historical: 351 `npc.stuck-episode` in the gen-1060 run; the route brings NPCs beside the cart but the final vertical approach never completes.

Interpretation: A/B/C are proven; the blocker is D/E — arrival, route progress, unstick.

## 4. Boundary

Owns:

- `src/npc/npc.cpp`, `src/npc/npc-navigator.cpp`, `src/npc/npc-traversal.cpp`
- `src/npc/npc-combat.cpp` (payload fire path only)
- `src/network/server-gamemode.cpp` (payload route/home/return)
- `src/network/server-npcs.cpp`
- `config/npc-difficulty.json`
- behavior rules and Decision log in `docs/specs/npc-behavior/npc-behavior.md`
- `docs/specs/gamemodes/payload.md` section 0.14 only
- this lane's issue records and changelog

Must not edit:

- `src/npc/recast-navigation.*`, `src/npc/npc-nav-graph.*` (C)
- `src/network/server.cpp`, `src/combat/projectile-simulation.cpp`, `src/network/server-projectiles.cpp` (C)
- `src/debug/structured-log.cpp` and telemetry batch plumbing (C)
- `src/actor/player-ai.*` (D)
- `devscripts/perf-goal-gate.py`, `devscripts/dev-loop.py` (A)
- client/render/physics owners

## 5. Rule trace (mandatory)

- `R-PAYLOAD-NPC-01` cart is home (`npc-behavior.md:197`)
- `R-PAYLOAD-NPC-02` combat is local to the cart (`:220`)
- `R-PAYLOAD-NPC-03` return mode (`:243`)
- `R-PAYLOAD-NPC-04` all defenders contest (`:271`)
- `R-PAYLOAD-NPC-05` arrival is 3D (`:291`)
- `R-NPC-OBJECTIVE-01` movement objective outranks focus travel (`:176`)
- `R-NPC-NAV-01` event-driven, bounded navigation (`npc-brain.md:128`)
- Section 18 level-aware navigation (`:1745`)
- `payload.md` section 0.14 (`:385`)

If a behavior has no rule (e.g. "persistent press after physics ejects the actor"), amend the rule first with `Status`, `Applies`, `Owner`, `Numbers`, `Good events`, `Bad events`, `Falsifier`. Every build note, changelog, and touched source header carries the rule id. One visible quantity has one sampled source.

## 6. Work plan

### B0 — Diagnostic run (first)

Add or reuse the smallest per-actor evidence to find the first failing stage, then run one visible 24-NPC `mimita-pipes` payload session:

- last reached route point index and route distance,
- destination given to the navigator (`travelSlot` / objective),
- `npc.nav.result` (success/partial/failed, path length, `hasGap`),
- `npc.climb-step` and traversal type/fail reason,
- vertical gap to the cart floor, horizontal distance,
- seconds since 3D progress.

Persist a compact 24-actor table in the issue. Do not tune before it exists. Expected discriminator: (a) no nav link to the cart floor, (b) no climb anchor, (c) rise exceeds capability, (d) technique fires but the landing fails.

### B1 — Persistent home attractor

- Objective publishes a home volume (center, half-extents, floor Z), not only a point.
- Outside volume: navigate to the nearest reachable navmesh point inside it.
- Inside volume: stop pathfinding, press toward the center so physics resolves the crowd; resume navigation after ejection past about 0.75–1.0 m hysteresis.
- `atObjective` is for contest/progress checks only; never freezes movement.
- No press force, ring slots, or teleport.

Acceptance: out-of-volume samples show intent toward home; in-volume samples show press, not idle.

### B2 — 3D anchor

- Search navmesh inside the home volume in rings (2 m, 5 m, 10 m) for a point within the cart-floor level band.
- If none, emit `npc.nav-gap` and fall back to the route connector.

Acceptance: no plan to a point inside the cart mesh; no silent stop beside the cart.

### B3 — Route as traversal links

- Consecutive payload route points become links tagged with the required technique (`walk`, `jump`, `dash-jump`, `rocket-jump`, `drop`, `slope`) and max rise/drop.
- Pathfinding includes the climb; actors filter links by capability.
- Define the link data in `server-gamemode.cpp`; C owns graph insertion/A*.

Acceptance: plan to the cart floor succeeds through links or emits `npc.nav-gap`; no plan ends at a non-traversable waypoint.

### B4 — Fastest legal traversal

Extend `NpcTraversalExecutor::select` (`npc-traversal.cpp`):

- score by estimated time (distance/speed + cooldown + landing risk),
- add Bhop and SlopeLaunch to Walk/Jump/Drop/Dash/DashJump/RocketJump,
- receive anchor Z and vertical gap from `NpcNavResult`,
- commit for about 0.5 s.

No new physics; use `npc-technique-tuning.h` and `config/npc-difficulty.json`.

Acceptance: per-segment technique evidence; long runs use dash/bhop; rises use jump/dash-jump/rocket; drops use down-dash.

### B5 — Intercept and watchdog

- Target `cartPos + cartVel * clamp(distance/speed, 0, 3 s)`, projected onto the route; cart position when stalled.
- Progress = reduction in 3D nav distance to the anchor. No progress for 1.5–2 s → `npc.corner-stuck`, next anchor ring, technique ladder, 1 s reverse, re-plan; cap attempts.
- No teleport, no respawn.

Acceptance: near-zero stuck episodes per actor-minute; every reversal has a recovery.

### B6 — Measure

Visible 24-NPC payload run; persist:

- share of 1 Hz samples in volume (target ≥ 90 %), median/max level delta,
- spawn-to-first-in-volume p50/p90 per actor,
- shots from below (target 0), on-level shots/damage,
- cart `advancing` true when attackers are in range,
- stuck/reversal/corner-stuck counts,
- tick p50/p95 (report only; C owns the fix).

## 7. Evidence contract

Good: `payload.npc-home` / future `npc.window` row (in volume, level delta, horizontal distance); `payload.npc-return` one start/end per episode; `npc.path-progress` 1 Hz; `npc.climb-step`, `npc.nav.result`, traversal events with goal and level; `npc.corner-stuck`/`npc.reversal` edge events with recovery.

Bad: Return end > 50 m from the cart (unless death/timeout); `npc.nav-gap` with no fallback; fire-gate allow with `in_volume=false`; `KillTarget`/`FocusTarget` before the payload objective is known.

Numbers: arrival epsilon 0.05–0.1 m; level band `goalArrivalVerticalM`; leash `verticalStepSearchRadiusM`; stuck timeout 1.5–2 s; commit 0.5 s; all config-owned.

## 8. Build / run protocol

- `agent-coord.py begin --agent npc-arrival --issue issue-676d43d88c5a`; `sync` at activation and phase boundaries; `activity set` with task/paths/build/run/next.
- `edit begin` per file.
- `build-note.py --changes "... R-PAYLOAD-NPC-0x ..." --why ... --files ... --header-fanout ...` before the first compiler-input save.
- `agent-coord.py build request --auto --kind integration --why ... --expected-seconds ... --paths ... --issue issue-676d43d88c5a`, then `dev-loop.py --request agent-build --build-request <id>`.
- One build at a time; no `build.py`, compiler, or second dev-loop; never `MIMITA_BUILD_OVERRIDE`.
- `npc.h` fanout is about 99 sources; `python devscripts/dependency_graph.py --affected <header>` before editing a shared header.
- Read the postmortem after every build; append the measured cause; fix the largest cause first.
- Visible runs only; pin generation and EXE build; persist reports.

## 9. Coordination

- Append every attempt and measurement to `issue-676d43d88c5a`; link `issue-5fb78b510bba` and `issue-b18e63894585`.
- `payload-cart-contact-probe` and `plan-payload-npc-vertical` touch nearby work; check the board and leases before `server-gamemode.cpp`.
- C owns the navmesh/graph and telemetry; ask for a change with numbers rather than editing.
- D consumes the shared traversal; tell D when a technique interface is stable.
- Ask once with evidence if blocked; then liveness rule.

## 10. Do not

- No cart-side spawn, teleport, press force, ring, or map-name branch.
- No `mimita-pipes` special case; prove the same rules on a second scene.
- Do not lower occupancy/level thresholds to pass.
- Do not edit C's or D's files.
- Do not claim completion from a build or `in_volume` alone.

## 11. Handback

Changelog with Decision record: problem/evidence, options and rejected alternatives, chosen option, falsifiable check, exact commands, run ids, generation/SHA, persisted report paths, issue links. `changelog.py --validate` must pass. State proven vs not proven and the next measured step.
