# Luau disaster definitions (annex to disaster packages)

**Status:** draft (proposal; only `active` is normative)
**Purpose:** define how a disaster is authored as one Luau definition beside
its package assets, how the mode discovers and selects it, how live and forced
selection behave, and which events prove it.
**Audience:** disaster-mode, Luau runtime, world-project/package, networking,
and proof contributors.
**Does not:** replace `disaster-packages.md` (folder layout, manifest, hashes,
assets) or `disaster-primitives.md` (the compiled primitive vocabulary); it
specializes them with a Luau runtime definition. It does not authorize a
download service or automatic execution of untrusted scripts.

Implementation and proof status are tracked in `issue-f671d8d149fd` and the
disaster-mode issue; this document is the target behavior, not a status report.

## Existing owners and reuse map

| Need | Existing owner |
|---|---|
| Disaster round/state, phases, selection | `src/gamemode/disaster-runtime.*`, `server-gamemode.cpp` |
| Primitive vocabulary and fixed-tick execution | `docs/specs/gamemodes/disaster-primitives.md`, `src/gamemode/disaster-primitives.cpp` |
| Package folder, manifest, hashes, assets | `docs/specs/gamemodes/disaster-packages.md`, `src/worldproject/*` |
| Script source, manifest, sandbox, hot reload | `src/luau/luau-script-host.cpp`, `WorldProjectStore` |
| NPC spawn, damage, physics, effects | existing native owners, exposed as capabilities |
| Project/package distribution and approval | `docs/specs/world-projects/world-projects.md`, `docs/specs/distribution/*` |

The native disaster runtime remains the scheduler and authority for **when** a
disaster starts, runs, and ends. Luau owns **what** the disaster does and its
phase content. There is no second disaster runtime and no second damage path.

## Folder and definition

Canonical folder form (the folder wins when both exist, as in
`disaster-packages.md`):

```text
config/disasters/<catalog-id>/<disaster-id>/
    disaster.luau          # the runtime definition (this annex)
    manifest.json          # package + script hashes and versions
    config.json            # package metadata (name, description, assets)
    models/…  audio/…  textures/…  decals/…
```

A disaster with no assets may use a single `config/disasters/<catalog-id>/<disaster-id>.luau`
plus an auto-generated manifest entry. Absolute paths are forbidden. The
manifest hashes `disaster.luau` exactly like any other package file; a hash
mismatch is a rejected package, never a silent run.

## Runtime definition

A definition is one server-side Luau document that calls
`mimita.disaster.define` once at load:

```lua
mimita.disaster.define({
  id = "meteor_shower",              -- stable, unique within the catalog
  name = "Meteor Shower",
  weight = 20,                        -- pool selection weight
  min_players = 1,
  max_players = 999,
  duration_seconds = 60,
  environment = { fog = true, fog_color = {r=0.5,g=0.1,b=0.05} },
  phases = {
    { at = 0,  run = function(ctx) … end },
    { at = 15, run = function(ctx) … end },
  },
  on_start = function(ctx) … end,
  on_tick  = function(ctx, dt) … end,
  on_end   = function(ctx, reason) … end,
  cleanup  = function(ctx) … end,
})
```

`mimita.disaster` capabilities (server-only, project/catalog scoped):

| API | Purpose | Authority |
|---|---|---|
| `disaster.define(def)` | register one definition by stable id | server-only; duplicate id rejects |
| `disaster.list()` | metadata of registered definitions | read-only |
| `disaster.start(id)` | request a start through the disaster runtime | server-only; one active by default |
| `disaster.stop(id, reason)` | request an end and cleanup | server-only |
| `disaster.force(id)` | director override for a specific run | server-only; admin/test |
| `disaster.pool(weights?)` | override the selection pool for a run | server-only |
| `disaster.status()` | active id, phase, elapsed, seed, hash | read-only |

The definition callbacks use the reviewed capabilities: `actor.spawn/remove`,
`entity.spawn_part`/`item.*`, `part.set_physics`/`impulse`, `trigger.*`,
`interaction.*`, `environment.set`, `effect.spawn`, `sound.play`,
`ui.notify`, `world.set_spawn/return_to_spawn`, and the shared damage owner.
A disaster never writes profile, physics, or damage state directly.

## Director and selection

The director picks the next disaster from the enabled catalog:

- **pool** — weighted random over `weight` (default mode);
- **sequence** — a configured order;
- **forced** — one id, for testing or a scripted round;
- **off** — no automatic selection.

Selection is per round, deterministic from a pinned seed, and observable.
`disaster.force(id)` and `disaster.pool(...)` are the live/test surface; a
normal server uses the configured mode and weights.

## Lifecycle, live edits, and cleanup

- Start: validate the definition, resolve the package hash, emit
  `disaster.started`, apply environment overrides, run phases on the fixed
  60 Hz tick.
- Tick: phases fire at their `at` tick; `on_tick` runs each tick under the
  script phase budget; all changes go through native owners.
- End: `on_end` then `cleanup`; the cleanup removes actors/parts/effects the
  disaster created and restores the environment; the runtime emits
  `disaster.ended` and `disaster.cleanup`.
- Live edit: a changed `disaster.luau` is validated and replaces the
  definition at a safe boundary. A disaster that is not running uses the new
  revision on its next start. A running disaster keeps the revision it started
  with until it ends; an admin/test restart may stop it and start the new
  revision. A compile error rejects the edit and leaves the last good
  definition active.
- Failure: a runtime error ends only that disaster, runs cleanup, emits
  `disaster.failed`, and leaves the world and other disasters usable.

## Rules

### R-DISASTER-LUAU-01 — one definition file per disaster

- Status: draft
- Applies: disaster catalog, world project
- Owner: `src/gamemode/disaster-runtime.*` (scheduler) + `src/luau/luau-script-host.cpp` (registry)
- Supersedes: -
- Last reviewed: 2026-12-10
- Numbers: `config/disasters/<catalog>/<id>/manifest.json` hash; `weight`,
  `duration_seconds`, `min_players`, `max_players` in the definition or
  package config.
- Good: `disaster.registered` with `id`, `source_hash`, `package_hash`,
  `weight`; adding one `.luau` file makes it selectable with no C++ build.
- Bad: two definitions with the same id; a definition whose hash does not
  match the manifest; a definition that runs while the package is rejected.

### R-DISASTER-LUAU-02 — pool and forced selection are one director

- Status: draft
- Applies: disaster mode round start
- Owner: disaster runtime director; `mimita.disaster.force/pool` are the test
  surface
- Supersedes: -
- Last reviewed: 2026-12-10
- Numbers: `selection_mode` (`pool|sequence|forced|off`), `weight` per
  definition, pinned `seed`.
- Good: `disaster.started` with the selected id and seed; a forced id starts
  exactly that id; a pool run never picks a disabled id.
- Bad: a forced run starts a different id; a pool run picks an id with zero
  weight; a start occurs with no `disaster.registered` entry.

### R-DISASTER-LUAU-03 — safe live edit and mandatory cleanup

- Status: draft
- Applies: disaster catalog reload, disaster end
- Owner: Luau registry + disaster runtime cleanup
- Supersedes: -
- Last reviewed: 2026-12-10
- Numbers: script phase budget 4 ms; per-disaster actor/part/spawn caps;
  `cleanup_timeout_seconds`.
- Good: a live edit emits `disaster.registered` for the new hash; a running
  instance keeps its start hash; `disaster.cleanup` reports removed
  actors/parts and restored environment on every end, failure, or stop.
- Bad: an edit changes a running instance mid-phase without a restart;
  actors/parts remain after `disaster.ended`; a rejected edit stops the last
  good definition.

### R-DISASTER-LUAU-04 — server authority and fixed-tick execution

- Status: draft
- Applies: every disaster definition
- Owner: existing native owners; Luau only composes capabilities
- Supersedes: -
- Last reviewed: 2026-12-10
- Numbers: 60 Hz tick; 4 ms script phase; 0 client-authority writes.
- Good: spawns/damage/effects appear through the same native owners and events
  as a native disaster; `impact.body_contact.applied`/`server.damage.applied`
  carry the same numbers.
- Bad: `luau.authority.attempt`, `luau.client.state_write`, a duplicate damage
  formula, or a client-triggered disaster state change.

## Events and acceptance

Good events (expected):

- `disaster.registered` — id, source_hash, package_hash, weight.
- `disaster.started` — id, seed, players, definition_hash.
- `disaster.phase` — id, phase index, tick.
- `disaster.ended` — id, reason, duration_ticks.
- `disaster.cleanup` — id, removed_actors, removed_parts,
  restored_environment.
- The capability events used by the disaster (spawn, damage, effect, sound).

Bad events (wrong, stale, or expensive):

- `disaster.failed` — id, phase, error.
- Duplicate id or hash mismatch.
- Spawn/actor/part budget exceeded without an event.
- Orphaned actors/parts after `disaster.ended`.
- `luau.authority.attempt` or a client-authored disaster state change.

Numeric indicators: start latency, phase tick accuracy, active actor/part
counts versus caps, script phase ms, cleanup completeness, pool weight
distribution over N rounds, and 1/2/10/100/999 player survival timing.

Acceptance:

1. Adding one `disaster.luau` file makes it selectable and forceable with no
   C++ build.
2. A pool run and a forced run both produce the expected `disaster.started` id
   and seed.
3. A live edit changes the next start and leaves a running instance on its
   start hash.
4. A failure runs cleanup and leaves the world usable.
5. 1/2/10/100/999 population runs report the numbers above.
6. A native disaster and the Luau disaster using the same primitives produce
   the same damage/effect events (1:1 template).

## Native round-phase context (2026-12-13)

The native director stays the owner of **when** a round phase starts. A server
script can read the current phase and register one callback per transition:

```lua
local round = mimita.game.round()          -- phase, round, disaster_id, tick, duration_ticks, seed
mimita.game.on_round_phase(function(ctx)   -- intermission | countdown | active | results
  if ctx.phase == "active" then
    -- compose the disaster through existing capabilities
  elseif ctx.phase == "results" then
    -- clean up script-owned effects
  end
end)
```

The callback runs in the fixed-tick server script phase after the native
transition was recorded by the gamemode, before replication. A phase is
delivered at most once per round; native results has more than one edge
(timeout, zero survivors, last alive) and the host dedupes them. A script
loaded mid-round can call `game.round()` for the current state but is not given
a replay of earlier phases. Capability: `game.round` (read-only),
`game.on_round_phase` (server callback registration). Evidence:
`luau.round.phase` for the native transition and
`luau.round.phase.dispatch` for the script-phase delivery.

## Decision log

- **2026-12-13 — native owns phase timing; Luau reads one phase callback per
  transition.** Decision: add `game.round` and `game.on_round_phase` to the
  existing server script phase instead of moving the round timer or selection
  into Luau. Rationale: the native timer/selection/result/points owners are
  already proven; the smallest capability that enables Luau-authored disaster
  composition is read-only phase context plus one callback. The full
  Luau-owned director (ROUND-01..08) remains a separate decision. Reference:
  `issue-e3703b9886e9`, `issue-e5c43cd079e3`, context `ctx-460e4a4be66e`.

- **2026-12-10 — one Luau file per disaster; native runtime stays the
  scheduler.** Decision: a disaster's behavior is one `disaster.luau`
  definition registered by stable id; the native disaster runtime owns round
  start/end and selection; Luau owns the phases and composition. Rationale:
  the creator wants “a new `.lua` file = a new disaster” with live and forced
  runs, while the existing runtime, primitives, and package hashes remain the
  single authority. Reference: `issue-f671d8d149fd`, contexts
  `ctx-e540e557577f` and `ctx-4d885fa5429e`; package/primitive specs above.
- **2026-12-10 — live edits apply at a safe boundary.** Decision: a changed
  definition applies to the next start; a running disaster keeps its start
  hash unless an explicit test restart is requested. Rationale: a mid-phase
  swap would change phase semantics and could orphan spawned actors. Reference:
  same contexts.

## Open decisions

- Whether the first director policy is Luau or native config (pool/weights).
- Default per-disaster actor/part/spawn caps and the concurrent-disaster
  budget.
- Whether a running disaster may hot-swap at a phase boundary instead of only
  on restart.
- Package approval/distribution for shared/downloaded disasters.
- The single-file no-asset form versus always requiring a folder/manifest.
