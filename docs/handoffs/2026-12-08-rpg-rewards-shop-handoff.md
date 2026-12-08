# RPG rewards/shop handoff — 2026-12-08

## Current state

Rewards and the shop purchase path are implemented and runtime-proven on
generation 1118. World entry, goblin zones, the healing pool, profile
seed/autosave, kill rewards, and a shop/inventory surface now exist.

The full RPG issue is still open. Drop/pickup, upgrade behavior, damage-share
rewards, the shop interaction-to-open path, and the authoring/Luau/scale tasks
remain.

## Evidence

- Published build: generation 1118, attempt
  `game-dll-20261208T134654116346Z-b2930a`, 56 TUs compiled, compile 266.296 s,
  link 3.796 s.
- Proof run `20261208_135321` (isolated mode 82, grasslands, generation 1118):
  - `kill.reward` gold 25 / XP 40, awarded true.
  - client `rpg.reward.applied` gold 25 / XP 40 applied, gold totals 4625 then
    4650, revisions 33 and 35.
  - `rpg.profile.save.complete` after each reward.
  - `rpg.shop.purchase` mace committed at gold 4600, revision 31, saved.
  - repeat mace rejected `already owned`; homing rockets rejected
    `insufficient gold`.
- Proofs: `task-proof-d0ceda16d750` (reward),
  `task-proof-6618f685c33e` (shop).
- Journals: `logs/2026-12-08/20261208_135321/{server-01,client-01}/events.jsonl`.
- Earlier entry/heal proof: run `20261208_095909`, generation 1110.

## Implemented files

- `src/network/packets.h` — kill packet reward fields.
- `src/network/server-gamemode.cpp` — reward resolution, `victim_zone`, healing.
- `src/network/multiplayer-tick.cpp` — reward apply + immediate save.
- `src/rpg/rpg-profile-store.{h,cpp}` — `addGold`, `addXp`, atomic `purchase`.
- `src/rpg/rpg-shop.{h,cpp}` — catalog and transaction.
- `src/terminal/rpg-profile-commands.cpp` — `rpg_shop`, `rpg_buy`,
  `rpg_inventory`.
- `src/engine/engine-tick-ui-game-hud.cpp` — inventory/shop panel.
- `src/gamemode/gamemode.{h,cpp}` — mode-level `npc_reward`.
- `config/rpg/shop.json`, `config/gamemodes/rpg.json`,
  `config/maps/grasslands.json`, `config/gamemodes/masterlist/...`.

## Open defects and gaps

1. **Authored per-zone reward does not resolve.** `kill.reward.victim_zone` is
   empty for melee kills even though the victim was zone-spawned. The mode-level
   `npc_reward` fallback pays 25/40. Root cause not isolated; `spawnZoneId` is
   set in `spawnPersistentNpcBatchIfDue` but empty at the kill lookup.
2. **Upgrade behavior is not wired.** Items `upgrade_revolver_full_auto`,
   `upgrade_shotgun_explosive`, `upgrade_rocket_homing` persist but do not
   change firing.
3. **Damage-share rewards are not implemented.** Only the credited killer is
   paid.
4. **Shop panel is code-complete but not human-verified.** Terminal purchase
   and rejections are proven; the clickable panel still needs a visual/click
   pass.
5. **Interaction-to-open is missing.** `openinventory` opens the panel; an
   authored shop entity/interaction does not.
6. **Drop/pickup is not implemented.**

## Drop/pickup next design

Use the existing physical-entity owner, not a new item world:
- Backspace sends one authoritative drop request (chat command or a small
  packet) with the held item.
- The server atomically removes the item from `RpgProfileStore`, spawns a
  `PhysicalEntity` at the player position with
  `persistenceId = "rpg-tool:<item>"`, `replicate = true`,
  `modelPath = <weapon glb>`, and a small box collision.
- The server checks actor proximity each fixed tick; on contact it grants the
  item back through the same profile transaction and removes the entity.
- Replicate the initial spawn plus a low-rate authoritative pose; do not let a
  client claim pickup or spawn.
- Prove conservation across drop, pickup, reconnect, and a duplicate request.

## Next exact steps

1. Fix `spawnZoneId` propagation so authored zone rewards replace the fallback.
2. Wire the three upgrade flags to weapon behavior.
3. Add damage-share reward split.
4. Implement drop/pickup per the design above.
5. Human-verify the shop panel and add interaction-to-open.
