# Handoff: Survive the Disasters — disaster primitives

Date: 2026-12-03.
Lane: **survive-disaster-primitives**.
Parallel lane: **survive-core**
(`docs/handoffs/2026-12-03-survive-core-handoff.md`).
Status: **implementation in progress (2026-12-03 20:50 UTC).** Runtime, packages,
packets, client presentation, and the single tick hook exist. Compile/proof is
pending; see issue `issue-18d36b1868bd` for build evidence. The core lane is
active in the same tree and owns the loop/roster/selection; this lane's single
call site is `simulateSharedNpcs`, which self-arms from the replicated disaster
active flag.

Read first:

- `AGENTS.md`
- `docs/ROUTER.md`
- `docs/specs/gamemodes/disaster-primitives.md`
- `docs/specs/gamemodes/mode-packs.md`
- `docs/specs/gamemodes/disaster-packages.md`
- `docs/specs/gamemodes/survive-the-disasters.md`
- `docs/specs/gamemodes/survive-arena.md`
- `docs/specs/effects/decals-and-beams.md`
- `docs/specs/effects/effects.md`
- `docs/specs/destructible-world/weldable-block-structures.md` (later)
- `docs/specs/vehicles/vehicles.md` (physics dependency only)

## Implementation state (2026-12-03 21:00 UTC)

- `src/gamemode/disaster-primitives.{h,cpp}` exists with the five hooks and the
  first compiled primitive set (`spawn_physics_body`, `spawn_npc`,
  `contact_damage`, `fog`, `cleanup`).
- `src/gamemode/disaster-package.{h,cpp}` loads and validates
  `config/disasters/<catalog>/<id>/config.json`; bad packages are skipped.
- `config/disasters/survive/avalanche/config.json` and
  `config/disasters/survive/jason_fog/config.json` are authored.
- Packets 84/85 (`PACKET_DISASTER_WORLD_EFFECT`,
  `PACKET_DISASTER_ENVIRONMENT`) and the client handlers exist.
- The client fog override lives in `gamemode/disaster-environment.*` and is
  applied by `render-world-mesh.cpp`.
- Core owns the `server-gamemode.cpp` call sites (Begin at GO, Tick in ACTIVE,
  one RESULTS cleanup tick, Validate in `prepareSurviveRound`). The runtime is
  also self-arming and idempotent.
- Compile/proof is pending. See `issue-18d36b1868bd` and
  `docs/changelog/2026-12-03/20261203_2100-survive-disaster-primitives-runtime.md`.

## Task

Make disasters expandable by implementing the compiled primitive runtime and the
first two disasters:

- **Avalanche** — physical spheres with mass/speed/bounce, contact damage and
  knockback, visible touch effect, cleanup.
- **Jason + fog** — spawn Jason, target nearest actor, black fog for all clients,
  hear attacks, despawn/restore.

The core lane owns the loop, roster, selection, result, points, and shop pad. Do
not implement those.

## Current state (facts)

- `PhysicalEntitySystem` exists in `src/physics/physical-entity.*`.
- Physical entity replication exists in
  `src/network/physical-entity-replication.cpp` and
  `multiplayer-physical-entities.cpp`.
- `applyActorDamage()` exists in `src/network/server-damage.cpp`.
- NPC spawn exists in `src/network/server-npcs.cpp` / `NpcSystem`.
- `vs_jason_chase` exists in `config/behavior-profiles.json`.
- Fog/weather flags exist in `GamemodeFeatures`, but per-disaster environment
  override is not implemented.
- Effects exist in `src/effects/*`.
- There is no `disaster-primitives.*` runtime.
- There is no generic visible contact event; current physical contact damage is
  tied to weapon/actor contact paths.
- There are no disaster package folders under `config/disasters/`.
- The specs are DRAFT; record decisions in the spec decision log.

## First-playable scope

Implement only these primitives first:

1. `spawn_physics_body`
2. `spawn_npc`
3. `contact_damage`
4. `fog`
5. `cleanup`
6. `timed_fuse` (for the later duck; can be after Avalanche/Jason)
7. `area_damage` (for duck/laser; can be after)

Beam/decal/shockwave are specified but can be a later slice. Do not block the
first playable on them.

## Shared handshake with the core lane

Core calls only these hooks:

```cpp
// Proposed header, owned by this lane.
namespace MimitaGamemode {

bool disasterPrimitivesValidate(const DisasterDefinition& disaster,
                                std::string& error);

void disasterPrimitivesBegin(ServerGamemodeState& state, uint32_t tick);

void disasterPrimitivesTick(ServerGamemodeState& state, uint32_t tick);

void disasterPrimitivesEnd(ServerGamemodeState& state, uint32_t tick);

DisasterPrimitiveReport disasterPrimitivesReport(
    const ServerGamemodeState& state);

} // namespace MimitaGamemode
```

Rules:

- Core calls `validate` at catalog load/selection, `begin` at GO, `tick` once per
  fixed tick while ACTIVE, `end` before RESULTS/intermission.
- This lane never calls `endRound()`, never changes the roster, never awards
  points, never sends the mode result.
- This lane must not edit the core loop except the minimal call sites agreed in
  the shared header integration.
- If the core is not integrated yet, build a no-op adapter and a local harness;
  do not fork the core state.
- Shared events: `survive.*` is the core loop; `disaster.*` is this lane.
- Shared region ids: `arena_center`, `arena_bounds`, `hazard_bounds`,
  `safe_zone`, `house_group`, `spawn_group`.
- Shared data: `config/disasters/<catalog>/<id>/config.json` with `primitives[]`
  per `mode-packs.md`/`disaster-packages.md`.
- Shared packet changes: one owner at a time. Core owns
  `DisasterStatePacket`; ask for environment/hazard fields instead of editing
  concurrently.

## Tasks, in order

1. **Start coordination.** `agent-coord begin`, `sync`, `board`; inspect the core
   lane's claim and the current physical entity/damage code.
2. **Header and no-op adapter.** Create
   `src/gamemode/disaster-primitives.{h,cpp}` with the five hooks above. Return a
   no-op/report for an empty disaster. Integrate with core when its M1 dummy
   disaster is ready.
3. **Contact event.** Implement the shared visible touch primitive:
   - fixed-tick body vs actor capsule query
   - `contact_episode` dedupe
   - `speed = max(0, dot(bodyVel - actorVel, normal))`
   - `momentum = mass * speed`
   - `damage = base + scale * momentum * contact_factor`
   - damage/knockback through `applyActorDamage()`
   - one broadcast effect at the contact point
   - damage interval and separation end
4. **Spawn physical body/model.** Use `PhysicalEntitySystem`; support shape,
   model, mass/density, friction, restitution, spawn region, velocity, lifetime,
   cleanup. Do not create a second physics world.
5. **Spawn NPC.** Reuse `NpcSystem`/`ServerNpc`; role, behavior, count, target,
   hostile team, despawn. Jason uses `vs_jason_jason` + `vs_jason_chase`.
6. **Fog.** Per-disaster environment override, all clients, restore at end. Ask
   core for the state/packet field; clients apply.
7. **Avalanche.** Author `config/disasters/survive/avalanche/config.json` with
   sphere spawn + contact damage. Tune the 5 m / 250 m/s / ~500 damage example.
8. **Jason + fog.** Author
   `config/disasters/survive/jason_fog/config.json` with NPC spawn + fog.
9. **Timed fuse / area damage (next slice).** Add for duck/laser; do not block
   Avalanche/Jason.
10. **Budget/cleanup.** Validate counts/sizes before start; remove every runtime
    body/NPC/effect at end; report orphans.
11. **Integrate and prove.** Run with core for 20 cycles; no orphan, no stall,
    visible contact every hit, fog on all clients.

## File ownership

This lane owns:

- new `src/gamemode/disaster-primitives.*`
- `config/disasters/survive/avalanche/*`
- `config/disasters/survive/jason_fog/*`
- contact/effect presentation helpers for hazards
- disaster package validation helpers (with core/mode-pack)

This lane may need to coordinate on:

- `src/physics/physical-entity.*` — shared with RL physics lane; do not edit
  without a lease and a bounded reason.
- `src/network/server-physical-contact.*` — shared contact path.
- `src/effects/*` — shared effects.
- `src/network/schema/packet-gamemode.h` — core owns `DisasterStatePacket`.
- `src/network/server-gamemode.cpp` — core owns the loop; minimal call-site
  integration only.

Do not edit:

- `src/vehicles/*`, `src/network/vehicle-networking.*` — vehicle lane
- `src/gui/inventory*`, `src/rpg/*` — inventory lane
- `src/npc/*` AI internals unless a bounded fix is required
- another agent's active lease

## Evidence required

Good events:

- `disaster.primitive.spawn` (`disaster_id`, `primitive`, `ids`, `count`)
- `disaster.contact.begin` (`body`, `actor`, `point`, `normal`, `speed`, `mass`,
  `damage`, `effect`)
- `disaster.contact.damage` (`body`, `actor`, `damage`, `knockback`)
- `disaster.contact.end`
- `disaster.environment.apply` (`fog`, `start`, `end`, `color`)
- `disaster.cleanup.done` (`removed`, `orphans`, `ms`)
- `disaster.fuse.tick` / `disaster.fuse.explode` when added

Bad events to prove absent outside the failure path:

- `disaster.contact.duplicate`
- `disaster.contact.no_effect`
- `disaster.primitive.orphan`
- `disaster.budget.exceeded`
- `disaster.tick_overrun`
- `disaster.fuse.orphan`

Acceptance:

1. Avalanche spheres spawn with mass/speed/bounce.
2. A fast heavy sphere damages/knocks back; a light object does ~0–1.
3. Every accepted contact shows one visible effect on all clients.
4. Contact damage dedupes; no double hit per tick interval.
5. Jason spawns, targets nearest human or NPC, and is removed at end.
6. Fog applies to all clients and restores.
7. Cleanup leaves zero runtime hazard/NPC objects.
8. Over-budget disaster is rejected before start; the loop continues.
9. No second physics world, no client-authoritative hit.
10. Core's 20-cycle run includes Avalanche and Jason without a stall.

## Commands

```text
python devscripts/agent-coord.py begin --agent survive-disaster-primitives --task "..."
python devscripts/agent-coord.py --agent survive-disaster-primitives sync
python devscripts/agent-coord.py board
python devscripts/dev-loop.py --status
```

Builds/test runs only through the root dev-loop after the approval protocol:

```text
python devscripts/build-note.py --changes "..." --why "..." --files ...
python devscripts/agent-coord.py build request --auto --kind integration \
  --why "..." --expected-seconds 300 --paths ... --issue <id>
python devscripts/dev-loop.py --request agent-build --build-request <id>
python devscripts/dev-loop.py --start-test-run ...
```

Never call `build.py`, a compiler, or a second dev-loop directly.

## Coordination with core

- Core owns the loop, roster, selection, result, points, shop pad.
- This lane owns hazards, contact, fog, NPC spawn, cleanup, and the disaster
  content files.
- Freeze the five-hook header before parallel implementation.
- Core can implement M1 with the no-op runtime; this lane can implement the
  primitives against the header. Integrate at M2.
- One build at a time. Do not edit `server-gamemode.cpp` while core is editing it;
  hand the exact call-site diff to core or take a lease.
- RL physics lane owns physical entity/contact quality; coordinate before
  changing solver/contact internals. This lane builds on that API.

## Known limits

- No runtime proof exists yet; all specs are DRAFT.
- Avalanche/Jason are the only required first disasters.
- Duck/laser/decal/beam/shockwave are later.
- Custom disaster asset download is later; first content uses built-in assets.
- Weldable blocks/destruction are later and must not block this lane.
- The moon/celestial impact is later.

## Handoff acceptance

A fresh primitive agent can read `AGENTS.md`, the router, this handoff, and the
specs, then implement the five hooks and Avalanche/Jason without re-discovering
the owner boundaries. The core agent can read the sibling handoff and use the
same hooks without editing this lane's files.
