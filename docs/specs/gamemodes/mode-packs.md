// 10 05 2026, 01 13 UTC
/* purpose
* specify the generic JSON-defined gamemode runtime: mode packs, capabilities,
* the fixed-tick action graph, deterministic disasters, and the migration path
* for existing modes
* describe desired behavior; code implements it
* this file DOES NOT replace docs/specs/gamemodes/gamemodes.md or bombtag.md
* this file DOES NOT permit mode-name branches in shared runtime code
*/

# Mode Packs and Disaster Runtime (Milestone 1)

## Goal

Replace mode-name dispatch with a registry-driven runtime:

```text
mode manifest
→ declared capabilities
→ fixed-tick action graph
→ shared engine primitives
```

"Generic" means shared server logic contains no `if mode == "ffa"` /
`else if mode == "tdm"` style branch that identifies an individual mode.
Conditionals may still exist inside reusable capability implementations; they
must never identify a mode name. Capability and win-policy ids
(`inventory.random_per_actor`, `win.last_actor_alive`) are reusable vocabulary,
not mode names.

## Mode packs

A community mode pack is a validated JSON manifest discovered under
`config/mode-packs/`. The registry:

- scans only configured local roots;
- rejects malformed JSON, unsupported schema versions, duplicate ids, unknown
  capabilities, and missing required fields;
- replaces the catalog atomically;
- retains the last valid catalog on failure;
- reports the exact pack, field, and capability that failed.

A pack's stable `id` comes from the manifest, never from its filename or
display name. Catalog order is deterministic (sorted by id) and independent of
filesystem iteration order.

Schema (`schema_version: 1`):

| Field | Meaning |
|---|---|
| `schema_version` | must equal the supported version |
| `id` | stable mode-pack id |
| `name`, `description` | display metadata |
| `gamemode_id` | bridge to `config/gamemodes/<id>.json` lifecycle values |
| `capabilities[]` | stable capability ids (see below) |
| `disasters[]` | disaster definitions (see below) |
| `hud_layout`, `banner_audio` | presentation references |
| `maps`, `weapons`, `actors`, `assets` | declared references |

Disaster definition:

| Field | Meaning |
|---|---|
| `id`, `name`, `description` | stable id + display |
| `duration_seconds` | bounded duration (5–120); must be > 0 |
| `weapon_pool[]` | optional logical weapon ids for per-actor assignment |
| `win_policy` | legacy win policy id; the mode win condition is authoritative |
| `tags[]` | selection/chat/music/presentation tags |
| `primitives[]` | compiled primitive descriptors (`hazards[]` is a legacy alias) |
| `reward.survive_points` | survival points per human survivor (default 100) |
| `budget` | max primitives / physical bodies / NPCs / particles |
| `disaster_catalog` (pack) | folder catalog under `config/disasters/<catalog>/` |

## Capabilities

Stable capability ids (allowlist owned by `CapabilityRegistry`):

```text
lifecycle.intermission_countdown
participants.all_actors
inventory.random_per_actor
win.last_actor_alive
hazard.spawn
damage.area
objective.finish_volume
presentation.disaster_banner
```

A manifest may only declare ids the compiled server can execute. Unknown ids
fail the load.

## Fixed-tick action graph

The server resolves a manifest into an ordered `ActionGraph` before the match
starts. Actions are scheduled by phase entry, match start, interval, elapsed
time, completion, or failure. The active match executes the matching compiled
capability handlers without checking the mode name.

## Determinism

- The server owns one authoritative `matchSeed`, replicated with the disaster.
- Disaster selection, per-actor weapon assignment, and timeout-winner selection
  are pure functions of `(seed, stable ids)`.
- Selection is order-independent: reordering the manifest, the weapon pool, or
  the actor list cannot change the outcome for a fixed seed.
- The server and every client agree on disaster identity, seed, start tick, and
  duration through `DisasterStatePacket`.
- Selection must never depend on `std::random_device`, `std::rand`, wall-clock
  time, or filesystem iteration order.

## Replication

`DisasterStatePacket` carries mode/disaster id, display name + description,
seed, start tick, duration ticks, active flag, and the resolved winner. It rides
the existing state cadence (sent alongside `DuelStatePacket`). The client only
displays replicated disaster state; it never decides outcomes. Stale packets are
rejected by `(duelId, stateVersion)`.

## First disaster: `random_weapon_last_alive`

- Reuses participant registration, FFA-style combat, weapon definitions/sets,
  damage/death events, one-life respawn suppression, results/intermission,
  leaderboard, and killfeed.
- Adds only: deterministic per-actor weapon assignment from the replicated
  round seed, teamless last-survivor evaluation, a bounded duration, and a
  deterministic timeout resolution.
- No disaster-specific C++ class and no mode-name branch.

## Presentation

The generic HUD token system supplies `{mode_name}`, `{disaster_name}`,
`{disaster_description}`, `{seconds}`, `{round}`, and `{objective}`. A mode's
layout is selected by its replicated mode id from `config/gui/gamemode-meta-gui.json`.
No `renderTornadoHud()` / `renderDuckHud()` style per-disaster renderer exists.

## Compatibility and migration

During migration, `config/onlinemodes.json` and `config/gamemodes/*.json`
remain compatibility inputs, and existing mode-name branches stay until their
mode is migrated. Milestone 1 requires only the new mode to be branch-free.

Migration order (one family of branches removed per validated step):

1. FFA
2. TDM
3. NPC Waves
4. Elimination
5. Counterstrike
6. Bomb Tag (expose carrier assignment, transfer-on-contact, timer expiration,
   elimination/respawn policy as capabilities first)
7. Duel / legacy paths

## Deferred (not milestone 1)

- Embedded scripts (sandboxing, budgets, deterministic APIs, versioning).
- Remote distribution/signing/caching/moderation; packs ship as local folders.
- Persistent destructible-map damage; destruction resets at the match boundary.

## Open decisions carried from milestone 1

- The hot-audio recipe system described by
  `docs/architecture/live-development/hot-audio-contract.md` is not present on
  the `afad20a-rebuild` branch. Milestone 1 uses existing `playEventSound`
  primitives; adopting recipe ids is a later milestone.
- `GamemodeRegistry::loadDirectory` clears before loading (not atomic). New
  registries must use the atomic pattern; the existing registry may be migrated
  later.

2026 10 06 1609 jorj tjis is combining the other doc
cuz there was 2
so 
whatevrrrrrr 
todo make  it loko nice and better

2026-10-05T01:13:00Z

# Mode Packs and Disaster Runtime

## Purpose

Let a validated JSON mode pack define a game mode and its disasters so shared
server code does not branch on mode names. The first user-visible result is a
selectable `survive_disasters` mode running `random_weapon_last_alive`.

## Desired behavior

- A mode pack under `config/mode-packs/` is discovered, validated, and loaded
  atomically; a bad pack keeps the last valid catalog.
- `survive_disasters` appears in the existing mode dropdown and runs the shared
  lifecycle: 15s intermission, 3-2-1 countdown, GO, active, results.
- Each participant receives a deterministic random weapon from the replicated
  round seed. No respawns. Last actor alive wins; a bounded duration resolves a
  deterministic timeout winner.
- Clients display the disaster name/description from replicated state.

## Current behavior

See the changelog for the milestone-1 evidence. The mode is selectable and the
server/branch-free runtime is implemented; live multiplayer and visual
acceptance are still pending human review.

## Current status

implemented (milestone 1) as of 2026-10-05T01:13:00Z.

## Decisions

- Only the new mode must be branch-free in M1; legacy modes keep their branches.
- Disaster audio uses existing `playEventSound` primitives; the hot-audio recipe
  layer is deferred.
- Disaster state uses a dedicated `DisasterStatePacket`, not `DuelStatePacket`.
- Packs live in `config/mode-packs/`; `onlinemodes.json` + `config/gamemodes/`
  remain compatibility inputs.
- Win policy is a generic `win_condition` string (`last_actor_alive`), not a
  mode name.

## Ownership

- Primary code owner: `src/gamemode/mode-pack-registry.*`,
  `src/gamemode/action-graph.*`, `src/gamemode/capability-registry.*`,
  `src/gamemode/disaster-runtime.*`
- Runtime/event owner: `src/network/server-gamemode.cpp` (`serverCommunityStartMatch`,
  the shared state machine, `broadcastDuelState`)
- Configuration owner: `config/mode-packs/`, `config/gamemodes/`,
  `config/onlinemodes.json`, `config/gui/gamemode-meta-gui.json`
- Network owner: `src/network/packets.h`, `src/network/community-match-client.*`,
  `src/network/multiplayer-tick.cpp`
- Animation/physics owner: none (reuses shared systems)

## Related authoritative documents

- Specification: `docs/specs/gamemodes/mode-packs.md`,
  `docs/specs/gamemodes/gamemodes.md`
- Architecture: `docs/architecture/json-configuration/json-configuration.md`
- Workflow: `docs/RUTER` chain via `AGENTS.md`
- Focused review skill: `docs/skills/spec-behavior-review-v1.md`
- Regression record: none yet

## Relevant files

- `src/gamemode/mode-pack.h`, `mode-pack-registry.*`, `capability-registry.*`,
  `action-graph.*`, `disaster-runtime.*`, `deterministic-rng.h`
- `config/mode-packs/survive_disasters.json`,
  `config/gamemodes/survive_disasters.json`
- `tests/mode-pack-registry-test.cpp`, `tests/disaster-determinism-test.cpp`

## Tests and evidence

- Automated tests: `tests/mode-pack-registry-test.cpp` (21 checks),
  `tests/disaster-determinism-test.cpp` (16 checks).
- Runtime commands: `mimita.exe --mode-pack-selftest`,
  `mimita.exe --survive-disasters-selftest`,
  `mimita.exe --server --timeout 6 --no-coordinator`.
- Logs: `[MODEPACK] loaded=1`, `[DISASTER] configured/begin`, `[ELIMINATION]`.
- Human playtest: still needed (select mode, observe intermission/banner/GO,
  no-respawn last-alive, results loop, second disaster without restart).

## Acceptance criteria

- Registry: one/many packs load; malformed JSON, duplicate ids, unknown
  capabilities, and unsupported schema versions are rejected atomically;
  previous catalog retained.
- Determinism: same manifest+seed → same disaster; same seed → same per-actor
  weapon; survivor/actor/entry order does not change results.
- Runtime: mode selectable, server-authoritative, HUD shows disaster name,
  no-respawn last-alive resolves, results return to intermission.
- No mode-name branch exists in the `survive_disasters` execution path.

## Changelog and regression links

- `docs/changelog/2026-10-05/20261005_011300-mode-packs-disaster-runtime.md`

---

# Disaster catalog v2 — expandable content

**Status:** DRAFT — desired behavior for the Survive the Disasters redesign.
This section supersedes the inline `disasters[]` shape for new work. The
milestone-1 schema remains readable for compatibility.

## Why v2

One inline `disasters[]` array is fine for one prototype disaster and unusable
for hundreds of disasters. v2 makes each disaster a package, keeps the mode pack
as the mode identity, and lets a bad disaster fail alone without taking down the
mode.

## Catalog location

```text
config/mode-packs/<pack-id>.json                       mode identity + lifecycle
config/disasters/<pack-id>/<disaster-id>/config.json   disaster definition
config/disasters/<pack-id>/<disaster-id>/manifest.json content identity/files
config/disasters/<pack-id>/<disaster-id>/...           models/audio/textures/decals
config/disasters/<pack-id>/<disaster-id>.json          simple JSON-only legacy form
```

The folder form is canonical for disasters with assets. The single-file form is
allowed for JSON-only disasters. The folder wins when both exist. Asset
manifests, hashes, versions, backups, and client sync are owned by
[`disaster-packages.md`](disaster-packages.md).

The mode pack declares:

```json
"disaster_catalog": "survive"
```

An empty `disaster_catalog` keeps the legacy inline `disasters[]` behavior.

## Disaster package

```json
{
  "schema_version": 2,
  "id": "lava_rain",
  "name": "Falling Lava Blocks",
  "description": "Lava blocks fall from the sky and burn on contact.",
  "duration_seconds": 45,
  "tags": ["fire", "falling", "physical"],
  "weight": 10,
  "cooldown_rounds": 8,
  "primitives": [
    {
      "type": "spawn_physics_body",
      "shape": "box",
      "count": 24,
      "start_seconds": 0.5,
      "interval_seconds": 0.4,
      "size_m": [1.5, 1.5, 1.5],
      "mass_kg": 800,
      "lifetime_seconds": 8,
      "cleanup": "despawn"
    },
    {
      "type": "contact_damage",
      "source": "spawned_bodies",
      "damage_scale": 0.01,
      "effect": "impact_spark"
    }
  ],
  "environment": {
    "banner_audio": "ui/click",
    "music": "",
    "fog": false
  },
  "reward": {
    "survive_points": 100
  },
  "budget": {
    "max_physical_bodies": 64,
    "max_npcs": 16,
    "max_particles": 2000
  }
}
```

Required fields: `schema_version`, `id`, `name`, `duration_seconds`,
`primitives` (non-empty), `reward.survive_points`.

`hazards[]` is accepted as a legacy alias for `primitives[]` during migration,
but new content uses `primitives[]`.

`duration_seconds` is bounded (initially 5–120) and the mode may narrow it. A
disaster without a `weapon_pool` is valid; the old non-empty `weapon_pool`
requirement is removed for survival disasters.

## Primitive descriptor

The primitive vocabulary and execution model are owned by
[`disaster-primitives.md`](disaster-primitives.md). This section only defines the
catalog-level wrapper.

All primitives share:

| Field | Meaning |
|---|---|
| `type` | compiled primitive id |
| `tags` | optional presentation/chat tags |
| `count` | maximum simultaneous instances |
| `start_seconds` | delay from GO |
| `interval_seconds` | spawn/trigger cadence |
| `duration_seconds` | lifetime or active window |
| `region` | authored region id, or `arena` |
| `budget` | per-primitive caps |
| `cleanup` | `despawn`, `reset_group`, or `map_reset` |
| `params` | type-specific values |

Initial compiled types:

```text
spawn_model
spawn_physics_body
spawn_npc
timed_fuse
contact_damage
area_damage
projectile_volley
infection
moving_wall
safe_zone
fog
beam
decal
shockwave
sound
cleanup
```

Unknown types reject that disaster entry with a diagnostic. They do not fail the
whole catalog. The full parameters, ordering, and evidence are owned by
[`disaster-primitives.md`](disaster-primitives.md).

## Selection and repetition

- The server owns one `disaster_number`.
- Selection uses a deterministic shuffle bag of valid disaster ids for the
  server/catalog revision.
- The previous disaster id is excluded from the next draw even across a bag
  boundary.
- `weight` biases the bag; `cooldown_rounds` prevents an early return.
- Invalid entries are removed from the bag for that draw.
- If the bag is empty, refill after excluding the previous id; if still empty,
  use the built-in fallback and report it.
- `(server_id, disaster_number, seed)` is the deterministic identity. Clients
  display the replicated id/name; they do not select.

## Capabilities

Add to the capability allowlist:

```text
actors.fill
win.survive_duration
reward.survive
map.reset
presentation.announce
music.playlist
primitive.spawn_model
primitive.spawn_physics_body
primitive.spawn_npc
primitive.timed_fuse
primitive.contact_damage
primitive.area_damage
primitive.projectile_volley
primitive.infection
primitive.moving_wall
primitive.safe_zone
primitive.fog
primitive.beam
primitive.decal
primitive.shockwave
primitive.sound
primitive.cleanup
```

A manifest may declare only ids the compiled server can execute. Unknown ids
fail the pack load. A disaster file may reference a primitive type only if the
compiled server has that handler.

## Validation and failure

- Parse every disaster file/folder in sorted order.
- A malformed package is skipped and reported with path/id/reason.
- Duplicate disaster ids across a catalog are rejected.
- Unknown primitive types, missing required fields, over-budget counts, bad
  manifests, and unsupported schema versions reject that entry.
- The catalog and the mode pack are separate atomic units. A bad catalog keeps
  the last valid catalog; a bad pack keeps the last valid pack.
- Hot reload applies at a safe boundary; do not swap a disaster mid-round.
- Package hashes/versions/backups follow
  [`disaster-packages.md`](disaster-packages.md).

## Evidence

Good events:

- `mode.deposit.loaded` (`pack`, `catalog`, `disasters`, `revision`)
- `disaster.catalog.reloaded` (`catalog`, `disasters`, `rejected`, `tick`)
- `disaster.selected` (`number`, `id`, `seed`, `weight`, `bag_remaining`)

Bad events:

- `disaster.catalog.invalid` (`path`, `id`, `reason`)
- `disaster.catalog.duplicate` (`id`, `paths`)
- `disaster.catalog.over_budget` (`id`, `budget`, `actual`)
- `disaster.catalog.reloaded_stale` (`catalog`, `tick`)

Accuracy:

- The same `(server_id, disaster_number, seed, catalog revision)` selects the
  same disaster.
- No immediate repeat.
- A bad file reduces the valid count by exactly one and does not stall.
- Reload never changes an active round.

## Acceptance

1. Add three valid disaster files/packages; all load and can be selected.
2. Add one malformed package; it is skipped, the rest load, and the loop
   continues.
3. Add an unknown primitive type; only that disaster is rejected.
4. Same seed and number selects the same disaster.
5. The previous disaster never repeats immediately.
6. A disaster without `weapon_pool` loads and runs.
7. Over-budget content is rejected with the exact budget.
8. Hot reload does not mutate an active round.
9. No mode-name branch exists in selection or primitive dispatch.
10. A package with a bad manifest/hash rejects only that version; the previous
    valid version remains.

## Related specifications

- [Survive the Disasters](survive-the-disasters.md)
- [Survive arena](survive-arena.md)
- [Disaster primitives](disaster-primitives.md)
- [Disaster packages](disaster-packages.md)
- [Celestial impact](disaster-celestial-impact.md)
- [Decals and beams](../effects/decals-and-beams.md)
- [Server notifications](../networking/server-notifications.md)

## Decision log

- 2026-12-03 — New disasters are package folders under
  `config/disasters/<pack-id>/<disaster-id>/` with `config.json` and optional
  `manifest.json`/assets; simple JSON-only disasters may use one file. Inline
  `disasters[]` remains legacy. `primitives[]` replaces `hazards[]` as the
  canonical list; invalid entries fail alone; selection is a deterministic
  no-repeat bag. Context `ctx-6914372d2adf`.
