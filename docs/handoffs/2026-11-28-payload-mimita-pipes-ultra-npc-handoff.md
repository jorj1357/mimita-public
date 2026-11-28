# Handoff: Payload / mimita-pipes ultra NPCs, vertical traversal, cart collision

## 1. Task and session identity

- Previous agent: `tdm-ultra-elite`
- Suggested continuation agent: `payload-pipes-ultra`
- Date: 2026-11-28 (local/UTC as noted below)
- Checkout: `C:\mimita-v9`
- Branch: `checkpoint/one-checkout-condensation-20261111`
- Current published game generation: **833**
  - DLL: `build/game/generation-833/game-g833.dll`
  - revision: `725ba4f826597e4cf849e86dcfa737a4c7580521ed3fffe139b8167bd1cf4960`
  - code hash: `4d78d6d29e7273c42c43468d751d6fa8950d49ac5ead29e14b7aa5ff95b0dc79`
  - build attempt: `game-dll-20261128T211603364320Z-5d8baa` (131.691 s)
- The checkout is shared and dirty. Preserve unrelated edits. Run
  `python devscripts/agent-coord.py sync` and `board` before editing, and take
  `edit begin` leases for every file.

## 2. Confirmed decisions from the human

1. **Rocket jump uses normal self-damage.** NPCs may damage themselves with a
   traversal rocket so they can weigh rocket jumping against other ways to gain
   height. Do not add a zero-damage traversal rocket.
2. **All elite NPCs know all enemy positions by default unless a profile opts
   out.** This is target/route knowledge only. NPCs still need their own legal
   line of sight and the 200 ms reaction before firing.
3. **Actor bounce:** use the existing non-damaging actor-pair push plus rocket
   knockback. Do not add friendly fire or a second collision path.
4. Payload NPCs are elite by default, with a high dash chance.
5. Payload goal: attackers push the cart to the end in as little time as
   possible; defenders minimize forward cart distance (maximize blocked meters).
6. Prefer the existing generic owners. No mode-name branch for a second AI,
   collision, or damage system.

## 3. Current state

### 3.1 TDM ultra-elite work already in the tree (do not revert)

The previous session implemented, but did not runtime-prove, the TDM ultra
baseline. The source is uncommitted in the working tree:

- `src/npc/npc-behavior.h/.cpp`: `ultra_elite` tier and flags.
- `src/npc/npc.h`: `retaliationTargetId` / `retaliationUntilTick`.
- `src/npc/npc.cpp`: symmetric awareness, fastest-kill weapon score, travel dash.
- `src/network/server-npcs.cpp`: personal retaliation > 50 m proximity
  awareness > squad focus > normal selection.
- `src/network/server-gamemode.{h,cpp}`: pending retaliation handoff and shared
  exact enemy knowledge.
- `src/network/server-damage.cpp`: queues personal retaliation.
- `config/behavior-profiles.json`: `tdm_ultra`.
- `config/gamemodes/tdm.json`: selects `tdm_ultra`.
- `devscripts/dev-loop.py`: build/control paths no longer open the dashboard GUI.
- `src/entities/player-avatar-animations.cpp`: comment-only cache repair.
- Specs: `npc-behavior.md` section 16 and `teamdeathmatch.md`.

Build evidence: attempt `game-dll-20261128T204054281833Z-f985d2` compiled the new
NPC code successfully, then failed at link on a peer-owned stale TU
(`shutdownAnimationFileWatch`, defined in
`src/entities/player-avatar-animations.cpp:61`). The defining TU was forced to
rebuild with a comment-only edit. Later generations 831–833 published. **Do not
claim TDM runtime proof**; a pinned TDM run still must show immediate retaliation,
shared focus, dash/min, and TTK. That is a separate acceptance item.

### 3.2 Payload / mimita-pipes work not started

- `config/gamemodes/payload.json` still selects `elite_squad` (line ~273).
- `config/maps/mimita-pipes.json` has a payload route and a cart, and is
  currently modified by another agent/human. Preserve it until you own it.
- Payload's `maps` list is `payload1`, `payload2`; `mimita-pipes` is launched
  explicitly in the current workflow. If the mode should own it, add it after
  reviewing the map.
- No payload ultra profile, vertical traversal planner, rocket jump, or
  actor-bounce move exists yet.

## 4. Root cause: the cart is not collidable for the local player

This is a concrete client bug, not a tuning problem.

- The actor sweep only considers entities whose shape is a box:
  `src/physics/movement/physics-collision-glb-sweep-slide.cpp:283-286`.
- The server creates the cart as `shape = Box`, `collisionBox = true`:
  `src/network/server-gamemode.cpp:1164-1168`.
- The client mirror spawn only sets `shape = Sphere` for spheres:
  `src/network/multiplayer-physical-entities.cpp:229-239`. For a replicated
  box/GLB it leaves the default `TriangleMesh`, even though `collisionBox = true`.
- Bullets use the mesh/triangle path and collide; the local player's sweep skips
  the cart because it is not a box. The server then corrects the player after
  the fact, which is the pass-through and jitter feel.

**Required fix:**
1. In the client mirror spawn, when `event->reserved & 2` (collisionBox), set
   `shape = PhysicalEntityShape::Box`, set `halfExtents`, and build box
   collision triangles instead of using the visual GLB as the collision mesh.
   Keep the GLB as the render model.
2. Add one collision-pose helper:
   - authoritative entity: `entity.transform`;
   - client mirror: `physicalEntityRenderTransform(entity)`.
   Use it in the actor sweep and in the client-side cart resolver so collision
   follows the same interpolated pose the player sees.
3. The existing interpolation function is
   `physicalEntityRenderTransform` (`src/physics/physical-entity.cpp:1115-1153`).
   Do not add a second interpolation path. The cart visual already uses it.
4. Stop moving the cart kinematic body twice per tick. Both
   `server-gamemode.cpp:1241-1243` and `:4150-4153` call `moveKinematic`; the
   second call sees zero delta and writes a zero velocity, feeding extrapolation
   and causing jitter. One owner should call it once per fixed tick.
5. Verify with a pinned human-walks-into-cart run: client and server journals
   should show `collision.arcade_entity.sweep` for the human, no repeated
   position-correction thrash, and a smooth cart render.

## 5. Payload elite profile and goals

Add a `payload_ultra` profile with `skill_tier: "ultra_elite"` and the
payload-relevant flags:

```jsonc
{
  "id": "payload_ultra",
  "skill_tier": "ultra_elite",
  "shared_enemy_knowledge": true,
  "enemy_positions_through_walls": true,
  "direct_rush": true,
  "dash_to_target": true,
  "stuck_recovery": true,
  "pacing_penalty": true,
  "symmetric_awareness": true,
  "awareness_radius_m": 50.0,
  "fastest_kill_weapon": true
}
```

Set `config/gamemodes/payload.json` `npc_behavior_profile` to `payload_ultra`.
The `ultra_elite` C++ tier already owns 200 ms reaction, 0.02° aim, 2200°/s
turn, 1.5 cadence, 3-tick shot floor, 0.02/0.04 weapon switch, dash chance 1.0,
3-tick dash cooldown, 1.5 s focus hold, 16 attackers per target, and
direct-closing commitment values.

Attacker/defender goals:

- Attackers: get the cart to the end of the map in as little time as possible.
  Path to the cart/interaction box, push, fight only when interrupted.
- Defenders: minimize forward cart distance. Contest the interaction box and the
  cart route; body-block; prioritize attackers in the box.
- Use the existing `payloadObjective` role context and `payloadRuntime`. Do not
  add a second objective state machine.
- Metrics: cart meters pushed, defender-blocked meters, box occupancy,
  attackers/defenders, damage/kills.

## 6. Vertical traversal for mimita-pipes

The current traversal layer supports walk/jump/drop/dash/dash-jump only
(`src/npc/npc-traversal.h:21-28`, `src/npc/npc-traversal.cpp:66-105`). Add, in
this order:

1. **Walkable-surface and reachability query.**
   - Bounded `nearestWalkableSurface(position)` and `canReach(from, to)` over the
     existing Recast/Detour navmesh and world triangles.
   - Return nearest walkable point, height delta, path length, and whether a
     jump/dash/rocket-jump is required.
   - If no walkable path exists, choose a vertical move.

2. **Rocket jump.**
   - When the cart/target is above jump+dash reach and the NPC owns a rocket
     launcher with ammo, aim at a point below/behind the feet and fire.
   - Reuse the existing self-knockback in
     `src/combat/weapon-rocket-launcher.cpp:148-149, 241-267`. Normal self-damage
     is the confirmed decision.
   - Add a self-damage/HP budget so the NPC does not always suicide, a cooldown,
     and a bounded `npc.rocket-jump` event.
   - Do not add a second explosion or damage path.

3. **Air strafe and bunny hop.**
   - While airborne, steer toward the target using the existing air-control
     rules.
   - Hold jump on a clear route; the Source preset auto-bhop chains it. Reuse the
     existing FCS jump-hold path, do not duplicate it.

4. **Down-dash chain.**
   - On a downward-facing slope contact, down-dash, then forward-dash on the next
     legal tick if the shared ability is available and route progress is
     positive.
   - Stop on uphill faces, blocked progress, route exit, or a higher-priority
     combat/hazard state.

5. **Actor bounce.**
   - Use the existing non-damaging actor-pair push plus rocket explosion
     knockback. A rocket aimed at an actor below/behind can launch the NPC
     over/along it.
   - No friendly fire and no second collision path.

6. **Goal-directed vertical planner.**
   - At any tick the NPC knows its velocity, the nearest walkable surface, the
     path to it, the cart position, and whether the cart is reachable.
   - Choose walk, jump, dash-jump, rocket jump, air strafe, down-dash chain, or
     actor bounce to reduce time-to-cart.
   - No pacing/orbit while closing; penalize zero net movement; re-path or
     switch targets after repeated no-progress.

## 7. Metrics and acceptance

High (maximize):
- average speed;
- dash count;
- damage dealt;
- kills;
- cart meters pushed (attackers);
- defender-blocked meters;
- firing/attacks and weapon rotations.

Low (minimize):
- damage taken;
- wall/corner contact time;
- repeated-area time;
- hesitation / back-and-forth;
- stationary/non-advancing time.

Add a bounded `npc.life-metrics` event (avg speed, path efficiency = net
displacement/path length, stationary seconds, time to first contact, dash/bhop
counts, kills/deaths, damage dealt/taken) and a payload `payload.team-metrics`
event (pushed/blocked meters, box occupancy). Extend `payload.cart-state`; do not
duplicate the existing data.

Acceptance for a pinned `mimita-pipes` Payload run:
- Human walking into the cart is blocked by the cart, not the server afterward.
- Cart render and collision are smooth; no repeated correction jitter.
- NPCs spawn, land on walkable surfaces, and reach the cart.
- Attackers push; defenders block and contest.
- At least one NPC visibly uses rocket jump, air strafe, bhop, or a down-dash
  chain on the vertical route.
- Wall/corner/stationary time falls; dash/min and net movement rise.
- No NPC falls through the map (`npc.below-map.respawned` = 0).
- A separate human visual review confirms the movement is readable.

## 8. Open items in order

1. Cart collision + interpolated collision pose + single `moveKinematic` owner.
2. `payload_ultra` profile, payload mode selection, high dash, shared knowledge.
3. Walkable/reachability query and vertical planner.
4. Rocket jump (normal self-damage), air strafe/bhop, down-dash chain.
5. Actor bounce and goal-directed vertical planning.
6. Metrics + pinned `mimita-pipes` Payload proof.
7. Header issue update and gold-doc expansion (see below).
8. Resource-aware persistent build policy / dashboard unused-process scan.

## 9. File ownership and coordination

Likely files for this task (take leases; do not edit another agent's leased file):
- `src/network/multiplayer-physical-entities.cpp`
- `src/physics/movement/physics-collision-glb-sweep-slide.cpp`
- `src/physics/physical-entity.{h,cpp}` (currently dirty for vehicle work; coordinate)
- `src/network/server-gamemode.cpp`
- `src/gamemode/payload-runtime.{h,cpp}`
- `src/npc/npc-traversal.{h,cpp}`
- `src/npc/npc.cpp`
- `src/npc/npc-behavior.{h,cpp}`
- `src/npc/recast-navigation.cpp` / `src/npc/npc-navigator.cpp`
- `config/gamemodes/payload.json`
- `config/behavior-profiles.json`
- `config/maps/mimita-pipes.json` (currently modified; preserve)
- `docs/specs/gamemodes/payload.md`
- `docs/specs/npc-behavior/npc-behavior.md`

The checkout currently has many unrelated dirty files. Active agents seen at
handoff included `npc-cost-and-measurement` (leases
`player-avatar-animations.cpp/.h`, `whole-game-entry.cpp`,
`weapon-json-config.cpp`), `anim-editor-impl`, `rocket-pads-timer-collision`,
`rocket-league-full`, `body-rig-ads-cont`, and `melee-proof-3weapons`. Re-run
`agent-coord sync` and `board`; the list changes.

## 10. Build and run instructions

- Build authority is the root dev-loop only.
- Build note:
  `python devscripts/build-note.py --changes "..." --why "..." --header-fanout <n> --expected-seconds <n> --files <path> ...`
  Use `python devscripts/dependency_graph.py --affected <header>` for fan-out.
- Build request:
  `python devscripts/agent-coord.py build request --auto --kind integration --why "..." --expected-seconds <n> --paths ... --issue <id>`
- Trigger:
  `python devscripts/dev-loop.py --request agent-build --build-request <request>`
- Current build state at handoff: generation 833 is published; the dev-loop is
  idle/source_changed. The previous failed attempt was
  `game-dll-20261128T204054281833Z-f985d2` (link, peer stale TU; repaired).
- Cache note: a previous quarantine exists at
  `build/game/objects/b10e3a31b3ae8637.bak-20261128T174023Z`. Do not delete it.
  The current `b10e3a31b3ae8637` cache is warm.
- Payload run suggestion:
  `python devscripts/dev-loop.py --start-test-run --test-profile networking-validation --test-launch-mode 15 --test-map mimita-pipes`
  or an explicit server `--mode payload --npcs N`. Verify the actual mode/map in
  the run manifest and journal; do not trust launch names alone.

## 11. Header rebuild issue (append to tracker)

The user reports again that headers are the long rebuild cause. Evidence:
changing `src/npc/npc-behavior.h` fans out to **146** sources; `src/npc/npc.h`
to **144**. The ultra-elite attempt compiled **204 TUs** and spent ~593 s
compiling. Existing owners: `issue-196c3045b4cb` (header fan-out, NPC tranche)
and `docs/architecture/headers/header-hygiene.md`. Append this occurrence and
the 146/144/204/593 s numbers when implementing. Do not create a duplicate issue.

## 12. Gold doc and persistent resource-aware builds

`docs/gold/2026-11-28-resource-aware-build-jobs.md` already exists. Expand it
with the user's new feedback: fixed 10 jobs could stall the PC; resource-aware
fewer jobs builds faster and keeps the machine smooth through many builds. The
doc currently says the before/after responsiveness is not measured; preserve
that boundary and do not invent a benchmark.

The worker already has `memory_aware_jobs` and continues at a minimum job count
under pressure (`devscripts/game_build_worker.py:369-420`). The admission gate
still waits at CPU > 90 / low RAM. The requested direction is a persistent
low-priority one-job build when no other build is active, with dashboard
visibility and an unused-MiMITA-process scan (owner, run ID, journal, age; never
auto-kill). This is a separate tooling/policy task.

## 13. Known limits

- No Payload runtime proof has been produced for any of this.
- The TDM ultra changes are in the tree and compiled, but TDM runtime proof is
  still pending; do not conflate the two.
- The cart collision root cause is source-inspected and precise, but not yet
  reproduced with a pinned human-walks-into-cart run after the fix.
- `mimita-pipes` NPC grounding (`npc.below-map.respawned`, `candidate_count=0`)
  must be rechecked before vertical traversal can be judged.
- Rocket-jump self-damage is intentional; balance and survivability are unproven.
- The working tree contains many unrelated changes. Preserve them.

## 14. Wake command

After the handoff is reviewed, a new top-level OpenCode chat can be started with:

```text
python devscripts/agent-wake.py add --agent payload-pipes-ultra --when manual \
  --adapter opencode \
  --prompt "Read AGENTS.md, docs/ROUTER.md, and docs/handoffs/2026-11-28-payload-mimita-pipes-ultra-npc-handoff.md. Continue the queued Payload/mimita-pipes ultra-NPC work. Run agent-coord sync, inspect the board, take leases, and preserve unrelated dirty files."
python devscripts/agent-wake.py run --once
```

The new agent is the continuation owner. It must not claim human visual
acceptance without the actual playtest.
