# Handoff — Luau sandbox: items, tools, grab, prompts, project join (2026-12-10)

From: `rpg-luau-migration` (session `session-8c7b2fb37ab1`)
Issue: `issue-f671d8d149fd` (RPG), related `issue-5534074d9309` (Luau)
Contexts: `ctx-e540e557577f` (this handoff request), `ctx-4d885fa5429e`
(handoff + disaster annex), `ctx-7420c056c648` (capability-only slices 1-4).
Tree: shared checkout, uncommitted working changes. Preserve every other
agent's edits; do not reset, clean, or discard untracked files.

Status: **slices 1-4 are implemented and runtime-proven on generation 1191.**
This handoff covers the next five capabilities for the "grav gun sandbox"
product loop. World deformation is deliberately deferred (item 6).

## Read first

`AGENTS.md`, `docs/ROUTER.md`, `docs/specs/mods/luau-scripting.md`,
`docs/specs/mods/luau-rpg-capability-gap.md`,
`docs/specs/gamemodes/rpg.md`,
`docs/specs/world-projects/world-projects.md`,
`docs/specs/networking/presentation-authority-boundary.md`,
`docs/specs/data-saving/rpg-world-profile-sync.md`,
`docs/specs/architecture/metric-units.md`,
`docs/specs/dev-loop/agent-build-queue.md`,
`docs/specs/dev-loop/edit-conflicts-and-history.md`, and,
before touching disasters, `docs/specs/gamemodes/disaster-packages.md`,
`docs/specs/gamemodes/disaster-primitives.md`, and the new
`docs/specs/gamemodes/disaster-luau-packages.md`.

## What is already proven — do not redo

- Generation **1191**, DLL `build/game/generation-1191/game-g1191.dll`,
  sha256 `ee7715a5b66c02961eb8b52360a04bf46d6e8f40363bba1550792d74a26874f3`.
- Profile proof, run `20261210_190143`, server journal
  `logs/2026-12-10/20261210_190143/server-01/events.jsonl`:
  `luau.profile.read` gold 1000 / rev 1008; `luau.profile.grant` +10 gold,
  +5 xp, `source_event_id=1`, rev 1009; two `invalid-arguments` rejections;
  `luau.profile.save.complete` op 1 to `profiles-server/…json`;
  `luau.profile.load.complete` op 2 applied rev 1010. Scenario PASS 11/11.
- Capability proof, run `20261210_190516`, server and client journals:
  `shop.offers=9` and native purchase decision; `actor.spawn id=100 hp=50`,
  `actor.heal` player 1, `actor.remove id=100`; `npc.behavior=default`,
  `npc.loadout` revolver; `combat.hit` damage 999; `reward.share`;
  `interaction.add target=1` and `interaction.activate player=1`;
  `trigger.touch` for player and NPC; `environment.set`; `world.set_spawn`
  (0,0,3) and `world.return_to_spawn applied=true`; client `effect.spawn`,
  `ui.damage_number` damage 7, `camera.shake` 0.4/0.2. No `luau.api.denied`,
  no `luau.authority.attempt`, no crash. Scenario PASS 22/22.
- Task proofs verified: `rpg-luau-slice1-profile-rejoin`,
  `rpg-luau-slice2-rewards-shop`, `rpg-luau-slice3-combat-feedback`,
  `rpg-luau-slice4-world-capabilities`.
- The native body-contact owner already computes
  `damage = mass × speed × 1.5 × contact-feature` with no cap and emits
  `impact.body_contact.applied` (`src/network/server-body-contact.cpp`). A fast,
  dense spawned part can one-shot a player or NPC.
- The gravity-gun demo (`kGravityScript`, project `luau-gravity-demo`) already
  does interact-spawn crate, attack-grab nearest part, scroll distance, throw.
- `entity.spawn_part` supports shape, half extents, density, friction,
  restitution, damping, gravity, material, model, and initial `vx/vy/vz`.
- Project creation: `creator_template` / `agent.project.create` in
  `src/mapeditor/map-editor-commands.cpp`; script edits hot-reload without a
  C++ build.

## Honest gaps (from the proven state)

- Client scripts are **not distributed to joiners**. `clientTick` loads
  `currentWorldProjectId()` (the client's locally opened project), so
  `effect.spawn`, `ui.damage_number`, and `camera.shake` only run for a client
  that already opened the project. The capability proof used a scenario
  `worldproject open` workaround.
- No world item/tool identity, no drop/pickup transaction, no player weapon
  grant/equip, `part.grab` is parts-only, interaction prompts are local-only,
  and there is no project-hosted world join.
- Reward-audit triggers beyond duplicate-kill are **not implemented**; the
  red/black alert is unproven. True rejoin/death and 999-player scale are
  unproven. World deformation is native but not exposed to Luau.

## Scope, in order

1. World item/tool owner (spawn, drop, pickup, inventory, tool identity).
2. Player weapon grant/equip/unequip through the existing weapon owner.
3. Generic grab for parts **and** actors.
4. Interaction prompt replication.
5. Project-hosted world + client script distribution.
6. Deferred: world deformation.

---

## 1. World item/tool owner

**Goal:** a dropped tool or item is a real world entity with a stable item id.
Walking over it, looking near + interact, or clicking it performs one
server-authoritative pickup that removes the entity and grants the item to the
accepted profile inventory. Dropping removes it from the inventory and spawns
the world entity.

**Reuse (no parallel state):**
- `RpgProfileStore::addSessionItem` / `removeSessionItem`
  (`src/rpg/rpg-profile-store.h`) for the inventory transaction.
- `PhysicalEntitySystem::spawnPart` / remove and `entity.spawn_part`
  (`src/luau/luau-script-host.cpp`, `src/physics/physical-entity.*`) for the
  world object.
- `WeaponRegistry` for tool identity; `ServerPlayer.weaponRuntimes` and
  `equippedWeaponId` for weapons.
- Existing `trigger.add`/`on_touch`, `interaction.add`/`on_activate`, and
  `world.raycast`/`part.find_nearest` for the three pickup paths.

**Proposed capabilities (server):**
- `entity.spawn_item({item_id, kind="weapon"|"item"|"upgrade", position|player, model, lifetime_seconds})` → entity id.
- `entity.remove_item(entity_id)`.
- `item.pickup(player, entity_id)` → boolean; atomic remove-entity +
  add-inventory; idempotent per entity/player.
- `item.drop(player, item_id, {position, velocity})` → entity id; removes from
  inventory and spawns the world entity.
- `profile.has_item(player, item_id)` / `profile.items(player)` (read-only).

**Behaviour:**
- Walk-over: `trigger.add`/`on_touch` (or body contact) calls `item.pickup`.
- Look-near + interact: `interaction.add`/`on_activate` + `world.raycast` /
  `part.find_nearest` calls `item.pickup`.
- Click: `on_attack` + `world.raycast` calls `item.pickup`.
- Backspace/drop: add a `drop` action to `player.input` / the shared input
  action surface, or a `player.action("drop")` capability; the client sends the
  shared input bit, the server calls `item.drop`.
- A tool item carries `item_id`; pickup grants it and optionally equips it.

**Proof events:** `luau.item.spawned`, `luau.item.pickup`,
`luau.item.pickup.rejected` (reason), `luau.item.dropped`,
`rpg.inventory.granted` (or the existing profile/inventory event),
`rpg.inventory.removed`. Bad: pickup twice charges once, entity remains after
pickup, item leaves inventory without a world entity.

**Proof scenario:** spawn a sword item in front of the player; walk over it;
assert inventory + `luau.item.pickup`; drop it with Backspace; assert a physical
entity carries the item id; pick it up by clicking; assert the same inventory
count and no duplicate.

**Risks:** item identity/duplication, pickup while dead/disconnected, entity
lifetime/despawn, model presentation, and adding a second inventory owner.

---

## 2. Player weapon grant/equip/unequip

**Goal:** a picked-up rocket launcher or mace can be equipped by the player and
swung/fired through the **native weapon owner**, producing the same damage as a
native holder.

**Reuse (no second damage path):**
- `ServerPlayer.weaponRuntimes` + `equippedWeaponId`
  (`src/network/server.h`).
- Runtime initialization at `src/network/server-players.cpp:907-921` and the
  fresh-runtime path at `src/network/server-attack.cpp:718-746`.
- Server equip resolution at `src/network/server-packets.cpp:468-499`.
- `WeaponSystem::equip(Player&, int)` (`src/combat/weapon-system.h`) is client
  presentation; the server fields are the authority.
- Normal attack input + `server-attack.cpp` already use `equippedWeaponId`; do
  not add a `weapon.swing` damage capability.

**Proposed capabilities (server):**
- `player.grant_weapon(player, weapon_id, {ammo})` → boolean; insert/initialize
  `weaponRuntimes`, enforce profile ownership if the item is profile-backed.
- `player.equip_weapon(player, weapon_id|slot)` → boolean; set
  `equippedWeaponId`/`equippedSlot`, preserve across respawn.
- `player.unequip_weapon(player)`.
- Optional `player.weapon_state(player)` read-only.

**Proof:** grant + equip mace and rocket launcher; fire/swing through real
input; assert `weapon.action.start` and `server.damage.applied` match a native
control run (A/B, same target/hit). Assert the client viewmodel updates and the
weapon survives respawn/rejoin.

**Risks:** ammo/slot initialization, ownership checks, client viewmodel
replication, and using a second equip path.

---

## 3. Generic grab for parts and actors

**Goal:** pick up a crate, a world object, or an NPC/player and throw it;
release damage comes from the native body-contact owner.

**Reuse:** `ConstraintSystem` spring (`part.grab`), `PhysicalEntitySystem`,
`ServerPlayer`/`ServerNpc`, `beginAuthoritativeTransform` /
`beginAuthoritativeTeleport`, `server-body-contact`.

**Proposed capability:**
`constraint.grab({target_kind="part"|"actor", target_id, distance, strength, damping, max_force})`,
plus `constraint.release` / `constraint.throw({velocity})`. Or
`actor.grab/throw` on top of the same constraint owner.

**Authority:** actors stay server-authoritative; a client cannot drive the
grabbed actor. The server tick updates the constraint/hold; release applies
velocity; damage on impact uses the native contact path. Specify limits (mass,
distance, players vs NPCs, break force, death/disconnect release).

**Proof:** grab and throw a crate at an NPC (assert
`impact.body_contact.applied`), grab an NPC and throw it, release on
disconnect/death, no `luau.authority.attempt`.

**Risks:** moving an authoritative actor, collision/containment, stale holds,
duplicate movement owners.

---

## 4. Interaction prompt replication

**Goal:** a script-added interaction target (button, pickup, shop) shows a
prompt for **remote** clients and activates through the shared interact input.

**Today:** `interaction.add` is server-side; prompts are local
`InteractionSystem` only.

**Design:** replicate the target list (id, position, radius, label, kind,
enabled) to clients with one chunked, revisioned snapshot (reuse the map-config
pattern), paced per peer. The client registers a presentation-only local target;
activating it sends the existing interact input; the server remains the
activation authority and emits `luau.interaction.activate`.

**Proof:** remote client sees `interaction.prompt.shown` near the target,
presses F, server emits `luau.interaction.activate`; no prompt at the world
origin for an unresolved anchor; removal on script reload unregisters the
prompt.

**Risks:** target id stability, reload churn, prompt spam, snapshot budget.

---

## 5. Project-hosted world + client script distribution

**Goal:** an AI-created project ("grav gun sandbox") is a joinable world; a
joined client receives and runs the approved **client** scripts, so
`effect.spawn`, `ui.damage_number`, and `camera.shake` work for everyone.

**MVP design:**
- Server launch arg `--luau-project <id>` (or a hosted-mode field) sets
  `LuauScriptHost::setProject` at startup and advertises `project_id` +
  revision in the join/welcome data.
- Client requests a snapshot; server sends **client-context scripts only** in a
  chunked reliable packet (proposal: 4 KiB chunks, 4 MiB cap, manifest hash +
  revision; host client excluded because it owns the local project).
- Client validates every doc (size, hash, UTF-8, sorted/unique capabilities,
  `context=client`), checks the world/map lineage, then calls
  `LuauScriptHost::applyRemoteClientProject(projectId, docs, manifestHash, revision)`
  → `reloadRuntime`.
- Live edit: the server working-script poll detects a change, rebuilds the
  server runtime, broadcasts a new snapshot; clients hot-swap per script.
- Later: server-browser project identity, explicit approval of the pinned hash
  set, signed/shared world scripts.

**Reuse:** `serverSendMapConfigSnapshotToPlayer` chunking/reliable queue;
`WorldProjectStore::readWorkingScripts`; `WorldProjectScriptDocument`;
`reloadRuntime`; the existing 100 ms script poll.

**Proof:** host + remote client; remote journal shows
`luau.remote_project.received` + `luau.script.loaded`, then
`luau.effect.spawn` / `ui.damage_number` / `camera.shake`; tampered chunk
rejected; live edit reloads; a client-only script cannot call server
capabilities; no crash.

**Risks:** script size/backpressure, approval UX, world lineage, host-client
local authority, packet fanout.

---

## 6. Deferred: world deformation

Native destructible geometry/impact exists (`src/impact/*`,
`src/physics/physical-entity.cpp`) but is not exposed to Luau. A
`world.deform`/`impact.carve` capability needs its own spec (authority,
budgets, replication, cleanup). Do not do this in the same train as
items/tools.

---

## Build and coordination (read this)

- **Build trains (2026-12-10):** integration builds are one shared train per N
  agents. Join with your paths, mark ready; the train seals one immutable
  manifest when all joined agents are ready and conflicts are resolved. Edits
  during a build go to the next train. The per-agent `agent-build` path is
  preview/pinned only. See `docs/specs/dev-loop/agent-build-queue.md` and
  `docs/specs/dev-loop/edit-conflicts-and-history.md`.
- **Do not invoke a compiler, `build.py`, a module worker, or a second loop.**
  The root dev-loop is the only builder.
- **Build note before the first DLL compiler-input save**:
  `python devscripts/build-note.py --changes … --why … --files … --expected-seconds …`.
- **Packets:** update the packet schema and run
  `python devscripts/packet_registry_codegen.py --check` before sealing.
- **Headers:** run `dependency_graph.py --affected <header>` and keep fanout
  under 50; batch header changes into one train.
- **Leases are advisory intent**, not locks; overlapping edits are journaled
  and resolved by dialogue. Announce and adopt current content.
- **Build budget:** 3600 s cap (user-approved). Cache regression
  `REG-2026-11-27` is open; empty 288-byte objects are repaired by preserving
  them as `.o.corrupt-*`, not deleting.
- **Shared checkout:** one tree, one dev-loop. Preserve unrelated dirty files
  and other agents' work.

## Evidence template

- Pin one generation and an isolated run; record the server and client
  journals (`logs/<date>/<run>/.../events.jsonl`).
- Assert the exact good/bad events above; use `measure-events.py` for numbers.
- Record `agent-coord proof task-add` + `task-verify`; a build is not behavior
  proof.
- Human review for feel, audio, and UI is separate.

## Open decisions before coding

1. Item identity model and whether pickup is entity-based or inventory-based.
2. The drop key/input path (Backspace) — new shared action bit vs chat/action
   command.
3. Actor grab authority and limits (players vs NPCs, mass, break force).
4. Prompt replication: revisioned target snapshot vs per-target packet.
5. Project identity/approval: MVP launch arg vs server-browser field; script
   size/chunk/backpressure.
6. Accepted profile identity for rejoin (stable account/world lineage, not the
   truncated map-scoped key).

## First actions for the new agent

1. `python devscripts/agent-coord.py begin --agent <name> --issue issue-f671d8d149fd`
   and `sync`.
2. Read this handoff and the routed specs; inspect the proven runs above.
3. Claim the capability tasks (item/tool, weapon equip, grab, prompts, project
   join) and write the spec deltas before code.
4. Implement in the order above, one build train per coherent batch; do not
   defer the proof.
5. Update the issue with evidence and leave world deformation for a separate
   spec/train.

## Reproduction commands

- Profile proof: `python devscripts/dev-loop.py --scenario-file devscripts/scenarios/luau_profile_capability_v1.json`
- Capability proof: `python devscripts/dev-loop.py --scenario-file devscripts/scenarios/luau_rpg_capabilities_v1.json`
- Status: `python devscripts/dev-loop.py --status`
- Build train/request: `python devscripts/agent-coord.py build …`
- Probe projects: `%LOCALAPPDATA%/Mimita/WorldProjects/luau-gravity-demo`
  (slice 1) and `luau-rpg-capabilities` (slices 2-4).
