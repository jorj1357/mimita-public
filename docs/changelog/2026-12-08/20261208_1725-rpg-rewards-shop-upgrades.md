# RPG rewards, damage share, reward visual, shop interaction, and weapon upgrades

## Decision record

**Problem.** The 2026-12-08 handoff reported that authored per-zone monster
rewards did not resolve (`kill.reward.victim_zone` empty), only the credited
killer was paid, there was no replicated collection effect, the shop had no
authored interaction, and the three purchased upgrades changed no weapon
behavior. Runtime evidence also showed no damage-share ledger and no homing or
explosive weapon behavior anywhere in the tree.

**Options considered.** (1) Resolve the zone by copying `spawnZoneId` from the
kill path's NPC copy (rejected: the kill path already read the same map; the
field was being dropped by the per-tick snapshot rebuild). (2) Keep client
reward authority and let each client compute its own share (rejected: server
must decide one reward per kill and the client must not be the reward source).
(3) Add a second UI system or a second effect owner for the shop and reward
visual (rejected: the interaction registry, HUD panel, and `EffectPartSystem`
already own those surfaces). (4) Implement homing only in local prediction
(rejected: the owner's copy is authoritative for its own view, so the server
and the shooter would diverge). (5) Change the global revolver definition to
automatic (rejected: it would change every player, not just the item owner).

**Chosen action.** Rule ids and good/bad events were added to
`docs/specs/gamemodes/rpg.md` (`R-REWARD-ZONE-01`, `R-REWARD-SHARE-01`,
`R-REWARD-VISUAL-01`, `R-SHOP-OPEN-01`, `R-UPGRADE-FULLAUTO-01`,
`R-UPGRADE-EXPLOSIVE-01`, `R-UPGRADE-HOMING-01`). The zone field is carried
through the snapshot rebuild. A server ledger keyed by victim
`transformEpoch` records player damage at every existing NPC damage sink; on
kill the server splits integer shares, gives the remainder to the largest
contributor, and sends one reliable `PACKET_RPG_REWARD` per contributor with
its own event id. `KillEventPacket` carries the victim position and every
client spawns the same presentation-only reward beam. The shop is authored as
a `shop_keeper` interaction in the grasslands hub with a built-in `shop.open`
action that opens the existing panel; `X` and Close both close it. Full-auto
is a client input rule gated on the owned item. Explosive pellets are a server
radial blast gated on the server-accepted session profile. Homing is a shared
projectile-kernel steering rule driven by the owner's aim on both the server
and the owner's local prediction.

**Why.** One owner per concern: the server owns kill reward and damage, the
shared kernel owns projectile motion, the interaction registry owns authored
use, the existing HUD owns the panel, and the profile store owns items. No new
packet authority, UI system, or effect system was added.

**Falsifiable check.** A zone-spawned monster kill must log its authored zone
and that zone's authored numbers; a two-contributor kill must split exactly
100%; a replayed reward event must not pay twice; the same kill event must
produce one reward effect on every client; the shop must open only through the
authored interaction; holding fire with the revolver must produce more accepted
shots only when the item is owned; an owned shotgun hit must log one radial
blast; an owned rocket must log bounded steering and a plain rocket must not.

## Source and config changes

- `src/network/server-npcs.cpp`: preserve `spawnZoneId` in
  `rebuildServerNpcMap`.
- `src/network/server-gamemode.{h,cpp}`: per-victim damage ledger
  (`NpcDamageShare`), `serverRecordNpcDamageContribution`, share split and
  remainder, `kill.reward.share` and `kill.reward.duplicate`, per-player
  `PACKET_RPG_REWARD`, victim position on `KillEventPacket`, explosive-shotgun
  radial blast helper.
- `src/network/server-damage.cpp`, `server-packet-chat.cpp`,
  `server-gamemode.cpp` area effects: ledger hooks at the existing damage sinks.
- `src/network/packets.h`, `schema/packet-gamemode.h`,
  `schema/packet-header.h`: `PACKET_RPG_REWARD = 86`, `RpgRewardPacket`,
  victim position fields, `PROTOCOL_VERSION` 53 -> 54.
- `src/network/multiplayer-tick.cpp`: reward effect spawn and per-player reward
  application; removed client reward persistence from the kill packet so one
  owner applies a reward.
- `src/network/server-attack.cpp`, `server-projectiles.cpp`,
  `multiplayer-projectiles.cpp`, `src/combat/projectile-simulation.{h,cpp}`,
  `src/network/server.h`: explosive-shotgun call sites, homing ownership at
  spawn, shared-kernel steering, server and local aim sources.
- `src/rpg/rpg-profile-store.{h,cpp}`: `ownsItem` and
  `sessionProfileOwnsItem`.
- `src/interaction/world-interaction-runtime.cpp`: built-in `shop.open` action.
- `src/engine/engine-tick-combat.cpp`: full-auto revolver input rule.
- `src/engine/engine-tick-ui-game-hud.cpp`: X close through the shared input
  router and `rpg.shop.close`.
- `src/main-systems.cpp`: `agent.input key F|X` mapping for runtime proof.
- `config/maps/grasslands.json`: authored `shop_keeper` entity and
  `shop_counter_use` interaction. The north zone was temporarily set to 40/60
  for a per-zone probe and then restored to the authored 25/40; the per-zone
  delta is still unproven.
- `config/weaponsets.json`: RPG starter set 35 now includes revolver, shotgun,
  and rocket launcher so purchased upgrades have their weapons. Known gap: this
  is a global loadout, not profile-gated, so a fresh character can equip them
  without buying them; recorded as a follow-up.

## Evidence

Source/build:
- Build `build-request-04cddc4e2252` published generation **1120**
  (`game-dll-20261208T153253434436Z-17cb5f`) after fixing one compile error.
- Build `build-request-c354e7351b39` published generation **1123**
  (`game-dll-20261208T164554824346Z-4f41a6`) with the F/X proof enabler.
- `python devscripts/packet_registry_codegen.py --check` passed (84 packets).

Runtime (pinned isolated runs, generation 1120 unless noted):
- Run `20261208_155133`: `kill.reward` for victim 100011 logged
  `victim_zone: "goblin_zone_north"`, `shares:
  [{player: 1, damage: 98, gold: 25, xp: 40}]`, `total_damage: 98`; victim
  100008 logged `victim_zone: "goblin_zone_east"`. Client logged
  `rpg.reward.applied` (`damage 93`, `total_damage 93`, `gold 25`, `xp 40`,
  `revision 45`) and `rpg.reward.effect` for the same kill event id.
- Run `20261208_161020`: with the revolver and no upgrade, a 120-tick primary
  hold produced **1** accepted shot; after `data_profile item
  upgrade_revolver_full_auto 1`, the same hold produced **12** total accepted
  shots (`weapon.attack.fired`).
- Proof records: `proof record` returned `proven` for `kill.reward`,
  `rpg.reward.effect`, and `weapon.attack.fired`.

## Not proven in this activation (explicit exemptions)

- `rpg-shop-interaction`: implemented and authored; the pinned client spawned
  away from the hub (observed player y=38, hub y=-60) and two isolated clients
  died under host memory pressure (postmortem: minimum free memory 486 MB,
  pagefile 30.4/32.6 GB). The F-edge harness mapping landed only in generation
  1123. Human visual/click acceptance was deferred by the user.
- `rpg-upgrade-explosive` and `rpg-upgrade-homing`: the server rejects client
  RPG profile uploads with `reason_code: world_sharing_disabled`, so the
  server-owned ownership check stays false by default; `rpg_profile_sharing 1`
  was requested but the run was lost to the client death before the retest.
  Follow-up issue text recorded under `issue-f671d8d149fd`.
- A two-contributor 50/50 split was not driven; the single-contributor share
  path, remainder logic, and duplicate-pay guard are source-reviewed and
  single-client proven.

## Risks and follow-ups

- `PROTOCOL_VERSION` 54 means mixed old/new clients are rejected; both
  endpoints must run generation 1120+.
- A pinned isolated run can silently migrate to a newer generation when another
  agent publishes (`game.transport.path generation=1122 migrated=true`) and
  then crash; recorded as proof-identity risk.
- RPG spawn selection can place the player outside the authored hub; the shop
  is unreachable from those spawns.
- Server-side upgrade ownership depends on profile sharing being enabled for
  the world; the RPG world should make that default explicit or purchases
  should become server-accepted transactions.
