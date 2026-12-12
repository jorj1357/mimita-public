# Luau RPG capability gap (2026-12-10)

Status: **planning annex** to [Luau scripting](luau-scripting.md) and
[RPG mode](../gamemodes/rpg.md). It maps the RPG acceptance to the
native/Luau split and names the missing generic capabilities and their owners.
It is not a runtime proof and does not change the target.

## Decision

RPG behavior is authored in Luau over reviewed native mechanisms. C++ keeps
authority, simulation, persistence, and transport; Luau owns rules, decisions,
content composition, UI flow, and presentation. A behavior is only "in Luau"
when the decision/state machine is Luau and the C++ side is an atomic mechanism.

The VM is swappable behind the capability registry: names, args, results,
owner, authority, failure, and proof events stay stable if Luau is later
replaced by another hot-layer runtime.

## Mapping

Legend: **N** = native mechanism stays C++; **L** = Luau behavior; **N+L** =
native owner with Luau policy/value input.

| RPG acceptance | Split | Current owner / capability | Gap |
|---|---|---|---|
| Select/join persistent grasslands | N+L | server session, map load, `server-gamemode.cpp`; world project | Luau world config + join rules; no capability yet |
| Starter kit 100 XP/100 gold/wooden sword | N+L | `RpgProfileStore` starter/seed; `rpg-profile-store.cpp` | `profile.get`/seed hooks; Luau starter rule |
| Fight goblins/thieves/monsters | N+L | NPC sim, `npc.cpp`, `server-npcs.cpp`; `npc.request_goal`/`clear_goal` | `actor.spawn/remove`, `npc.set_behavior`, `npc.set_loadout`, `npc.on_event` |
| Server-confirmed damage | N | `applyActorDamage`, hit validation, contact; existing | Keep native; expose `combat.on_hit`/`on_damage` events |
| Damage-share kill rewards | N+L | reward ledger `server-gamemode.cpp` (`kill.reward.share`), `R-REWARD-SHARE-01` | `reward.get_share`, `reward.on_kill`, `reward.audit`; author reward values in world data |
| Reward visual for everyone | N+L | `rpg.reward.effect`, EffectPartSystem | `effect.spawn` client capability; reward event consumer in Luau |
| Shop purchase/upgrades | N+L | `RpgProfileStore` transaction, `server-rpg-shop.cpp`, `R-UPGRADE-*` | `shop.offers`, `shop.purchase`, `profile.grant`; Luau offer composition/identity |
| Save/load/rejoin profile | N+L | `RpgProfileStore`, `rpg-world-profile-sync.md`; `data_save/load/info` | `profile.get/save/load`; server accepted namespace; Luau rejoin/death rule |
| Death/respawn | N+L | server lifecycle/respawn; `R-RPG-RESPAWN-01` | `player.on_death`, `world.respawn`; Luau hardcore rule (optional) |
| World content (trees, river, shop, zones, healing pool) | N+L | map/project, `map-editor-projects.cpp`, `monster_zone` | Luau world scripts for pool effect/heal tick, shop placement, zone rules |
| Healing pool 1%/tick | N+L | server tick, profile/damage owners | `actor.heal` capability; world script on touch/inside |
| Combat feedback (hitbox, phases, numbers, effects) | N+L | hit/phase owners; `weapon-*`, `animation-*` | `combat.on_hit`, `effect.spawn`, `ui.damage_number`, `camera.shake`, `sound.play` |
| Player recovery UI (X/Escape/console/return-to-spawn) | N+L | `GuiWindowManager`, terminal, pause menu | `ui.on_close`, `world.return_to_spawn`; Luau flow |
| Luau live authoring | N | `luau-script-host.cpp`, project store, watcher | native watcher (`ReadDirectoryChangesW`), group damage |
| Map/weapon authoring | N+L | map/weapon editors, project store | editor-automation capabilities; Luau editor commands |
| Monster library | N+L | actor presets, animation, `npc.cpp` | `actor.define`, `animation.set`, `npc.set_behavior` |
| Model library/export | N+L | asset import/export, world project | `asset.import/export/validate`; Luau automation |
| End-to-end proof | N | dev-loop scenarios + `events.jsonl` | 1:1 A/B template; scripted-world proof |
| 1/2/10/100/999 load | N+L | networking/performance owners | Luau per-tick budget at scale; group operations |

## Missing capabilities (first pass)

Server:
- `profile.get(player_id)` -> `{gold, xp, playtime_ticks, revision, items}`.
- `profile.save(player_id)`, `profile.load(player_id)` (queue the existing store ops).
- `profile.grant(player_id, gold, xp, reason, source_event_id)` (audited; reward owner only).
- `reward.get_share(kill_id, player_id)`, `reward.on_kill` callback.
- `reward.audit_fail(kill_id, reason)` -> server alert + `rpg.reward.audit.failed`.
- `shop.offers(world_id)`, `shop.purchase(player_id, offer_id)`.
- `actor.spawn(spec)`, `actor.remove(id)`, `actor.heal(id, amount)`.
- `npc.set_behavior(id, preset)`, `npc.set_loadout(id, weapon_ids)`.
- `interaction.add(spec)`, `interaction.on_activate` callback.
- `environment.set({fog, rain, ambient, day_night})`.
- `world.set_spawn`, `world.return_to_spawn(player_id)`.
- `trigger.on_touch` / `trigger.on_leave`.

Client:
- `effect.spawn(spec)` (uses EffectPartSystem).
- `ui.damage_number(...)`, `camera.shake(...)`, `sound.play` (exists).
- `ui.on_close(window_id)`.

Shared:
- `on_world_load`, `on_world_unload`, `on_stop`.
- `wait(seconds)` (exists).

## First Lua-first slice: profile rejoin

Native: profile store/save/load, server accepted namespace, atomic revision.
Luau: rejoin flow, starter rule, death-preservation/hardcore rule.
Capabilities: `profile.get`, `profile.save`, `profile.load` (this slice);
`profile.grant` arrives with rewards.
Proof: leave/rejoin restores XP, gold, inventory, weapons, upgrades; death
preserves; `events.jsonl` shows the profile revision and operation ids.

### Implementation contract (2026-12-10, `issue-f671d8d149fd`)

Rule owner: `R-PROFILE-SYNC-01` (see
[rpg-world-profile-sync.md](../data-saving/rpg-world-profile-sync.md)).

- `profile.save(player_id)` and `profile.load(player_id)` are server-only,
  capability-gated, and return the store operation id (`0` = rejected).
  They queue work on the existing `RpgProfileStore` worker; file I/O never
  runs on the 60 Hz tick. Queueing emits `luau.profile.save.queued` /
  `luau.profile.load.queued` (`player_id`, `operation_id`, `revision`,
  `queue_depth`); completion is drained by the script host and emits
  `luau.profile.save.complete` / `luau.profile.load.complete` or
  `.failed` (`operation_id`, `revision`, `path`, `applied`).
  Rejection emits `luau.profile.save.rejected` / `luau.profile.load.rejected`
  with reason `invalid-player`, `profile-not-loaded` (save only),
  `identity-not-bound`, or `queue-full`.
- Persistent identity: the server accepted file is
  `profiles-server/<account-key>.json` under the same world-project root as
  the local `profiles/<account>.json`. The account key is never the
  temporary session player id. At call time the script host resolves the
  session player from the authoritative server player record:
  `account-<accountId>` when an authenticated account id exists, otherwise
  the sanitized persistent player name. The store re-validates the key.
  A player with no server record or no usable identity is rejected loudly
  (`identity-not-bound`); there is no fallback filename.
- Save writes the current server-accepted session snapshot atomically
  (existing temp-file + replace protocol). Load reads the accepted file
  and applies it as one complete revision: if the session profile changed
  since the load was queued, the load is superseded and fails loudly; the
  applied revision is `max(current, loaded) + 1` so it is always monotonic
  and can never regress the accepted revision. Load with no existing
  session entry (a rejoin before any upload) creates the session profile
  from the accepted file.
- The local test profile (`profiles/…`, `data_save`/`data_load`) is
  unchanged and never silently replaces the accepted file; the two
  namespaces share only the worker queue and atomic-write helper.
- `profile.grant` additionally requires `source_event_id > 0`: a grant
  with no source event is `invalid-arguments`, matching the capability
  registry text and the reward-audit trigger list below.
- Proof (pinned isolated run, one generation):
  1. Seed gold 1000 via the shared test profile, run the probe:
     `luau.profile.read` (gold 1000) then `luau.profile.grant` +10/+5.
  2. Negative: `profile.grant(1, -1, 0, "", 0)` and
     `profile.grant(1, 10, 0, "x", 0)` both emit
     `luau.profile.grant.rejected`/`invalid-arguments`.
  3. `profile.save(1)` completes; the accepted file exists under
     `profiles-server/` with gold 1010 at the granted revision.
  4. Clear/restart the session profile (rejoin): `profile.load(1)`
     completes `applied=true` at a higher revision; `profile.get(1)`
     shows gold 1010. Death/respawn preserves gold and revision
     monotonicity (no profile reset on respawn).

## Second slice: rewards/shop

Native: reward ledger and math, shop transaction, damage authority.
Luau: authored reward values/curves, shop offers, upgrade composition/identity,
reward presentation.
Capabilities: `reward.on_kill`, `reward.get_share`, `shop.offers`,
`shop.purchase`, `profile.grant`, `effect.spawn`.
Proof: two contributors 50/50; 100/0; duplicate kill not paid; upgrade
purchase applies and persists; reward visual on every client.

## Third slice: combat feedback

Native: hit detection, authored hitbox, per-tick attack phases, damage.
Luau: feedback composition, damage numbers, impact/sound/effect, tuning.
Capabilities: `combat.on_hit`, `effect.spawn`, `ui.damage_number`,
`camera.shake`.
Proof: server-confirmed hit produces the same damage/number/effect on every
client; no client-only hit changes state.

## Reward audit and red server-disagree alert

Native: reward ledger, profile revision, audit check, server broadcast.
Luau: authored threshold/reason text.
Alert: reuse `DisagreementEvent` + `config/serverdisagree.json`; new reason
`DISAGREEMENT_SUSPICIOUS_REWARD`, red `[1,0,0]`, black smoke, one-second
dissipate, loud cue, server-broadcast to all, rate-limited.
Trigger: kill/reward event chain does not add up (duplicate, zero-damage
contributor, share sum mismatch, missing ledger, revision regression).
Action: hold/deny the reward, emit `rpg.reward.audit.failed`, broadcast the
alert. It is a visibility signal, not a ban and not cryptographic proof.

## 1:1 migration proof template

For each mode:
1. Pin the native reference run (map, inputs, seed, build, generation).
2. Pin a Luau run with the same conditions.
3. Compare the required `events.jsonl` names, fields, and numbers.
4. Require no new `luau.authority.attempt`, `luau.client.state_write`,
   `luau.tick.budget_exceeded`, or unexplained disagreement.
5. Record both journals, the build/generation, and the first divergence.
6. Delete the native policy path only after the Luau path passes.

## Implementation status (2026-12-10)

Slices 1-4 were delivered as reviewed capabilities. "Bound" means the callable
and its native owner path exist; "proven" means a pinned isolated run shows the
proof event. The human creator authors the world content (healing pool, zones,
shop placement, monster rules) afterwards.

| Capability | Native owner | Proof event | State |
|---|---|---|---|
| `profile.get` | `RpgProfileStore::sessionProfiles` | `luau.profile.read` | proven (gen 1179) |
| `profile.grant` | `RpgProfileStore::storeSessionProfile` | `luau.profile.grant` / `.rejected` | proven (gen 1179) |
| `profile.save` / `profile.load` | store worker, `profiles-server/<account>.json` | `luau.profile.save.complete` / `.load.complete` | proven (gen 1191) |
| `reward.on_kill` | `serverGamemodeRecordKill` bounded feed | `luau.reward.kill` | proven (gen 1191) |
| `reward.get_share` | `serverNpcRewardShare` over `npcDamageShare` | `luau.reward.share` | proven (gen 1191) |
| `shop.offers` | `RpgShop` catalog | `luau.shop.offers` | proven (gen 1191) |
| `shop.purchase` | `handleShopRequest` transaction | `luau.shop.purchase` + `rpg.shop.purchase.*` | proven (gen 1191) |
| `combat.on_hit` | `applyActorDamage` bounded feed | `luau.combat.hit` | proven (gen 1191) |
| `effect.spawn` | `EffectPartSystem::spawn` | `luau.effect.spawn` | proven (gen 1191) |
| `ui.damage_number` | `EffectPartSystem::spawnDamage` | `luau.client.presentation` | proven (gen 1191) |
| `camera.shake` | `Camera::addPunch` | `luau.client.presentation` | proven (gen 1191) |
| `actor.spawn` / `remove` / `heal` | `NpcSystem`, actor health | `luau.actor.spawn` / `.remove` / `.heal` | proven (gen 1191) |
| `npc.set_behavior` / `set_loadout` | `resolveNpcBehavior`, `npcApplyLoadout` | `luau.npc.behavior` / `.loadout` | proven (gen 1191) |
| `interaction.add` / `on_activate` | host-owned target + shared interact edge | `luau.interaction.add` / `.activate` | proven (gen 1191) |
| `trigger.add` / `on_touch` / `on_leave` | host-owned fixed-tick volume | `luau.trigger.add` / `.touch` / `.leave` | proven (gen 1191) |
| `environment.set` | `MapConfigRegistry::environmentMutable` + snapshot broadcast | `luau.environment.set` | proven (gen 1191) |
| `world.set_spawn` / `return_to_spawn` | `serverGameOverrides`, `serverPickSafeSpawn`, `beginAuthoritativeTeleport` | `luau.world.spawn` / `.return_to_spawn` | proven (gen 1191) |

Known gap: interaction prompts and environment presentation are local
presentation today; script-registered interaction targets and trigger volumes
are server-owned and are proven by their host events, not by a replicated
prompt. A replicated interaction/trigger owner is a follow-up issue.

Sandbox follow-on (2026-12-10, `issue-f671d8d149fd`): contract in
[luau-scripting.md](luau-scripting.md) §Sandbox capabilities —
`entity.spawn_item`/`item.pickup`/`item.drop`/`profile.has_item` over the
native drops owner, `player.grant_weapon`/`equip_weapon`/`unequip_weapon`
over the weapon runtime owner, `actor.grab`/`release`/`throw` over the
constraint + host-pin owners, replicated interaction prompts, and
`--luau-project` client-script distribution. Proven 2026-12-11: slices 1-2
on generation 1196 (run `20261211_005955`), slices 3-5 on generation 1200
(runs `20261211_031819`, `20261211_030041`). Thrown-actor landing damage
and weapon rejoin survival remain recorded gaps, not claims.
