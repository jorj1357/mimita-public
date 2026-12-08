# RPG grasslands world entry, profile seed, goblin zones and healing pool

# Task

- Task ID: issue-f671d8d149fd / rpg-world-entry (supporting: rpg-grasslands-world)
- Session ID: rpg-plan work session
- Owner: rpg-plan
- Focus: make the RPG launchable as its own grasslands mode, bind and seed the
  world profile, spawn authored goblins, and restore health in the authored pool
- Status: runtime-proven entry slice; the full RPG issue remains open
- Date: 2026-12-08

## Decision record

**Problem.** The registered `rpg_goblin` entry resolved to `goblin_test` on
`atdm`; there was no RPG gamemode, no grasslands map, no profile bind on world
entry, no goblin spawn zone pool, and no healing-volume behavior.

**Options considered.** Relabel the existing goblin test (rejected: no
grasslands, no persistent world entry, no profile lifecycle); create a new
standalone mode/runtime outside the shared gamemode and map owners (rejected:
duplicates spawn, damage, and map ownership); reuse existing owners with a new
mode file, an authored block map, the persistent zone spawner, the existing
profile store, and the existing area-effect packet (chosen).

**Chosen action.** Added `config/gamemodes/rpg.json` (team 0 players, team 1
monsters, `persistent_zones` spawn policy), `config/maps/grasslands.json` plus a
minimal `assets/maps/grasslands.glb`, the `rpg_grasslands` monster pool, the
`rpg` community mode, dev-loop profile 82, a client profile bind/seed/autosave
path, a `healing_pool` authored entity restoring 1% max health per fixed tick,
and the opt-in `persistent_zones` spawn policy that suppresses the generic
unknown-role fallback.

**Falsifiable check.** A pinned isolated mode-82 run must record
`rpg.world.enter` for world `grasslands`, `monster.spawned` only with
`role=goblin`, and `rpg.healing.tick` with `health_restored=1`. Run
`20261208_095909` did: 12 goblin spawns, 0 empty-role NPC spawn events, 2 heal
summaries, 1 world-enter, 1 profile save.

## Files and records changed

- `config/gamemodes/rpg.json` (new) — playable RPG mode.
- `config/maps/grasslands.json` (new) — ground, hub, river, trees, healing
  pool, four spawnpoints, four goblin zones with 120-140 m activation radii.
- `assets/maps/grasslands.glb` (new) — minimal base scene; authored blocks own
  the visible and collision geometry.
- `config/monster-pools.json` — added `rpg_grasslands` → role `goblin`.
- `config/weaponsets.json` — added set 35 `rpg_starter` (`swordsword`, `nothing`).
- `config/onlinemodes.json` — appended `rpg` / `RPG - Grasslands`.
- `config/gamemode-good-maps.json` — added `grasslands`.
- `config/gamemodes/masterlist/gamemode-masterlist.json` — allowed
  `npc_spawn.policy` value `persistent_zones`.
- `devscripts/dev-launch-modes.json` — added mode 82.
- `devscripts/dev-profiles/rpg-grasslands.json` (new) — isolated proof profile.
- `src/network/server-gamemode.{h,cpp}` — `persistent_zones` state, zone-only
  fallback suppression, `healing_pool` tick and heal-pulse packet.
- `src/network/schema/packet-gamemode.h` — heal-pulse effect id and sound flag.
- `src/network/multiplayer-tick.cpp` — heal-pulse color/effect and sound.
- `src/rpg/rpg-profile-store.{h,cpp}` — load-or-seed and worker-thread apply.
- `src/terminal/rpg-profile-commands.{h,cpp}` — world entry bind, seed,
  result drain, and periodic autosave.
- `src/engine/engine-tick.cpp` — calls the throttled RPG profile tick.
- `config/hot-reload/packet-ledger.json`, `src/host/generated/packet-registry-v1.h`
  — regenerated derived packet ledger (packets=82).
- `docs/specs/gamemodes/rpg.md`, `docs/specs/gamemodes/rpg-vertical-plan.md` —
  decision logs and proof-event contract.
- `issue-f671d8d149fd` — implementation evidence and remaining gaps.
- `issue-848a5ba01470` — map-editor click-through evidence.
- `issue-9672ae310802` — new build-friction issue for the packet-ledger gate.

## Validation

- `python devscripts/packet_registry_codegen.py --check` — ok, packets=82.
- `python -c "json.load(...)"` on every changed JSON/JSONC file — passed.
- Build attempts `game-dll-20261208T093528685561Z-35766d` and
  `game-dll-20261208T095103176885Z-03aaca` failed in the pre-worker packet
  ledger gate before compiling; the ledger was regenerated each time.
- Build `game-dll-20261208T095207844526Z-9cf545` published generation 1110:
  106 TUs compiled, 625 skipped, compile 295.124 s, link 4.632 s, total
  312.573 s.
- Runtime proof run `20261208_095909` on generation 1110:
  - `rpg.world.enter` (client, tick 29) world `grasslands`, player
    `player26576`, path
    `%LOCALAPPDATA%/Mimita/WorldProjects/grasslands/profiles/player26576.json`.
  - `rpg.profile.save.complete` revision 1, gold 100, XP 100, one item.
  - `monster.spawned` × 12, all `role=goblin`, zones starter/west/east/north.
  - `npc.roster-profile-resolved` role `goblin`, actor preset `goblin`,
    weapon set 34, `monster_goblin_claws`.
  - `rpg.healing.tick` × 2 summary events, `players_healed=1`,
    `health_restored=1`, `interval_ticks=1`.
  - Empty-role NPC spawn count: 0.
- Proofs recorded and verified: `task-proof-2f472610718a` and
  `task-proof-83ee46a619cb` (`rpg-world-entry`), `task-proof-c634377f1bf8`
  (`rpg-grasslands-world` healing).
- Earlier evidence runs: `20261208_094745` (entry, heal, seed),
  `20261208_094924` (goblin spawn plus the unwanted generic fallback),
  `20261208_095759` (schema rejected `persistent_zones`).

## Known gaps

- Starter weapon is `swordsword`, not a distinct wooden-sword asset.
- Server-browser entry was not exercised; only dev-loop mode 82 and the shared
  `rpg` community-mode registration were proven.
- Kill rewards still do not write `RpgProfileStore`; the kill packet carries no
  gold/XP value.
- Shop, inventory, drop/pickup, editor input capture, UV stretch/per-face modes,
  authoring, Luau capabilities, and scale remain open tasks.
- `MAX_PLAYERS` is 100; 999-player work needs a separate network-cap and
  headless-load decision.
- Build notes were queued after the first compiler-input edit twice. This is a
  process miss, recorded here and in the issue, not hidden.

## Human acceptance

Not claimed. Combat feel, healing visuals/audio, editor usability, multiplayer,
and the 240 FPS target still require direct human review.

## Rollback

- Revert the listed source/config files.
- Delete `config/gamemodes/rpg.json`, `config/maps/grasslands.json`,
  `assets/maps/grasslands.glb`, and `devscripts/dev-profiles/rpg-grasslands.json`.
- Generated packet ledger/header can be regenerated; do not hand-edit them.
