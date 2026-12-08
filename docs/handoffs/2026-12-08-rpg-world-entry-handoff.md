# RPG world entry handoff — 2026-12-08

## Current state

Wave 0 decisions are recorded and Wave 1's entry slice is implemented and
runtime-proven on generation 1110. The RPG is now launchable as its own
`rpg` mode on the authored `grasslands` map through dev-loop mode 82, with a
world-scoped profile seed/autosave, goblin-only authored spawn zones, and a
1% max-HP-per-tick healing pool.

The full RPG issue is **not complete**. Rewards, shop, inventory, drop/pickup,
editor input/UV, authoring, Luau capabilities, and scale remain open.

## Evidence

- Published build: generation 1110, attempt
  `game-dll-20261208T095207844526Z-9cf545`, 106 TUs compiled, compile
  295.124 s, link 4.632 s.
- Failed codegen attempts before it:
  `game-dll-20261208T093528685561Z-35766d`,
  `game-dll-20261208T095103176885Z-03aaca`.
- Final proof run `20261208_095909` (generation 1110):
  - client `rpg.world.enter` tick 29, world `grasslands`, player
    `player26576`, path
    `%LOCALAPPDATA%/Mimita/WorldProjects/grasslands/profiles/player26576.json`
  - client `rpg.profile.save.complete` revision 1, gold 100, XP 100, one item
  - server `monster.spawned` × 12, all `role=goblin`
  - server `rpg.healing.tick` × 2, `players_healed=1`,
    `health_restored=1`, `interval_ticks=1`
  - empty-role NPC spawns: 0
- Journals:
  `logs/2026-12-08/20261208_095909/server-01/events.jsonl`,
  `logs/2026-12-08/20261208_095909/client-01/events.jsonl`.
- Supporting runs `20261208_094745` (entry/seed/heal) and `20261208_094924`
  (goblin spawn plus the unwanted generic fallback), and `20261208_095759`
  (schema rejected `persistent_zones`).
- Proofs: `task-proof-2f472610718a`, `task-proof-83ee46a619cb`,
  `task-proof-c634377f1bf8`.
- Superseded: `task-proof-70b041a8cb2c` and `task-proof-4252f900e6b1` were
  created with a field name instead of a `key=value` predicate and remain
  unproven. Treat the two proven proofs above as authoritative; do not use the
  unproven pair to judge the task.

## Task ownership

- `rpg-world-entry` — owned by `rpg-plan`; partial proof recorded; the
  server-browser entry path is still unproven.
- All other RPG tasks remain unowned/open. Claim the next one with
  `agent-coord.py next --claim`.
- `issue-9672ae310802` is the build-friction record for the packet-ledger gate.

## Next exact steps

1. Prove the in-game server-browser entry uses the same `rpg`/`grasslands`
   identity as dev-loop mode 82, then record the missing half of
   `rpg-world-entry`.
2. Add server-authoritative kill rewards: the kill packet currently carries no
   gold/XP; authored zone `rewardGold`/`rewardXp` are parsed but unused.
   Extend the kill event and persist through `RpgProfileStore`.
3. Shop/inventory/purchase path (`rpg-rewards-and-shop`).
4. Drop/pickup and recovery UI (`rpg-player-recovery-ui`).
5. Map-editor topmost-UI click capture (`issue-848a5ba01470`) and UV
   stretch/per-face modes (materials owner).
6. Authoring tasks, Luau capabilities, and scale.

## Traps and lessons

- Regenerate `python devscripts/packet_registry_codegen.py` after editing any
  source that references `PACKET_` tokens (`multiplayer-tick.cpp`,
  `server-packets.cpp`, `server-gamemode.cpp`, ...). The build fails in the
  pre-worker gate otherwise.
- Queue the build note **before** the first compiler-input edit. This session
  did it after the edit twice; do not repeat.
- New `npc_spawn.policy` values must be added to
  `config/gamemodes/masterlist/gamemode-masterlist.json` enum as well as the
  C++ state.
- The persistent zone spawner requires human players on `matchTeam == 0`; an
  empty `teams` array gives team -1 and spawns nothing.
- `goal_value` is clamped to at least 1, but the RPG mode has no score or
  time win condition, so it does not end on one kill.
- The isolated test run needs `--test-profile rpg-grasslands` and
  `--test-launch-mode 82`; it pins a generation and does not disturb the shared
  runtime.
