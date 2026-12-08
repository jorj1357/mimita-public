# Handoff — RPG playable loop: rewards, shop, upgrades (2026-12-08)

Tracker: `issue-f671d8d149fd` (tasks `rpg-rewards-and-shop`, `rpg-world-entry`).
Owner: `rpg-rewards-shop` (this activation), then next build agent.
Source plan: `C:\Users\guita\.opencode\plan\2026-12-08-rpg-playable-loop-handoff.md`
(authoring session was read-only).

## Scope executed in this activation

1. Rewards completion: authored zone reward, damage-share rewards, replicated
   reward visual.
2. Shop/upgrade completion: authored interaction opens the shop, panel close
   behavior, and the three purchased weapon upgrades.

## Current state (verified before editing)

- Generation **1118** published; proof run `20261208_135321`, isolated mode 82,
  map `grasslands`.
- Mode fallback reward paid 25 gold / 40 XP; shop purchase worked through
  `rpg_buy`; panel compiled but had no human visual pass; upgrades were profile
  items with no behavior; damage share did not exist.

## Root cause found for Defect 1

`rebuildServerNpcMap` (`src/network/server-npcs.cpp:1682`) rebuilds `npcs` from
`NpcSystem` every tick and did not carry `spawnZoneId`. The spawn path set it,
then the next rebuild dropped it, so `kill.reward.victim_zone` was empty and the
mode fallback paid. Fix: carry `spawnZoneId` in the existing carry-over block
next to `proceduralRoomNumber`.

## Implemented (this activation)

- Rule ids + good/bad events added to `docs/specs/gamemodes/rpg.md`:
  `R-REWARD-ZONE-01`, `R-REWARD-SHARE-01`, `R-REWARD-VISUAL-01`,
  `R-SHOP-OPEN-01`, `R-UPGRADE-FULLAUTO-01`, `R-UPGRADE-EXPLOSIVE-01`,
  `R-UPGRADE-HOMING-01`.
- Damage-share ledger: `serverRecordNpcDamageContribution` keyed by victim
  `transformEpoch`; one reliable `PACKET_RPG_REWARD` per contributor with its
  own event id; remainder to the largest contributor; duplicate kill call pays
  nothing.
- Reward visual: `KillEventPacket` carries the victim position; every client
  spawns the same presentation-only beam (`rpg.reward.effect`).
- Shop: `shop_counter_use` interaction in `config/maps/grasslands.json`,
  built-in `shop.open` action in `world-interaction-runtime.cpp`, `X`/Close
  both close and log `rpg.shop.close`.
- Upgrades: full-auto revolver input rule; explosive shotgun server radial
  blast gated on the server-accepted session profile; homing steering in the
  shared projectile kernel driven by the owner's aim on both server and owner
  prediction.
- `PROTOCOL_VERSION` 53 -> 54; packet registry regenerated and `--check` passes.

Build: `build-request-04cddc4e2252` -> generation **1120**
(`game-dll-20261208T153253434436Z-17cb5f`); `build-request-c354e7351b39` ->
generation **1123** (`game-dll-20261208T164554824346Z-4f41a6`, F/X proof
enabler). Build notes `5e5350e8e3c4`, `5683510c4851`, `f2141b66aa1b`.

## Proof status

Proven on pinned generation 1120:
- `R-REWARD-ZONE-01`: run `20261208_155133` logged
  `kill.reward.victim_zone = goblin_zone_north` and `goblin_zone_east` for
  zone-spawned goblins with `killer_is_player: true`.
- `R-REWARD-SHARE-01` (single contributor, deterministic split, one reward
  event): `shares: [{player: 1, damage: 98, gold: 25, xp: 40}]`,
  `total_damage: 98`; client `rpg.reward.applied` with matching `kill_event_id`.
- `R-REWARD-VISUAL-01`: client `rpg.reward.effect` for the same kill event.
- `R-UPGRADE-FULLAUTO-01`: run `20261208_161020`, a 120-tick hold fired 1 shot
  without the item and 12 shots with `upgrade_revolver_full_auto`.
- `proof record` returned `proven` for `kill.reward`, `rpg.reward.effect`, and
  `weapon.attack.fired`.

Not proven (exemptions recorded under `issue-f671d8d149fd`):
- `rpg-shop-interaction`: authored and wired, but the pinned client spawned
  outside the hub (observed y=38 vs hub y=-60) and two clients died under host
  memory pressure; the F-edge harness fix landed only in 1123. Next actor:
  start a run with no build queued, confirm the hub spawn, press F at
  `shop_keeper`, then X, then move to show input is not captured.
- `rpg-upgrade-explosive` / `rpg-upgrade-homing`: blocked by
  `rpg.profile.sync.rejected` reason `world_sharing_disabled`, so the server
  never learns the purchased item. Re-run after `rpg_profile_sharing 1` or
  after purchases become server-accepted.
- Two-contributor 50/50 split and the per-zone reward delta are not
  runtime-proven.
- Human visual/click acceptance was deferred by the user.

## Follow-ups recorded

- RPG spawn selection can place the player outside the authored hub, making the
  shop interaction unreachable.
- Server-side upgrade ownership requires RPG profile sharing; make that default
  explicit for the world or make purchases server-accepted transactions.
- `config/weaponsets.json` set 35 now lists revolver/shotgun/rocket so upgrades
  are usable, but it is a global loadout, not profile-gated.
- A pinned isolated run can silently migrate to a newer generation when another
  agent publishes and then crash; run proofs with no build queued.
- `PROTOCOL_VERSION` 54 requires both endpoints at generation 1120+.

## Files of interest

- `src/network/server-npcs.cpp`, `server-gamemode.cpp/.h`, `server-damage.cpp`,
  `server-packet-chat.cpp`, `server-attack.cpp`, `server-projectiles.cpp`,
  `multiplayer-tick.cpp`, `multiplayer-projectiles.cpp`, `packets.h`,
  `schema/packet-gamemode.h`, `schema/packet-header.h`, `server.h`.
- `src/combat/projectile-simulation.cpp/.h`, `src/rpg/rpg-profile-store.*`,
  `src/interaction/world-interaction-runtime.cpp`,
  `src/engine/engine-tick-combat.cpp`, `engine-tick-ui-game-hud.cpp`,
  `config/maps/grasslands.json`, `docs/specs/gamemodes/rpg.md`.
