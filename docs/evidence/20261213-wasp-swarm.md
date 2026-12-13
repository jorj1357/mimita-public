# Wasp Swarm: Lua physical-part disaster evidence

Date: 2026-12-13. Issue: `issue-72fedaa9334b`. This is runtime evidence, not
human visual acceptance.

## Identity

- Run: `20261213_165739`
- Game generation: `1206` (`game-dll-20261213T164417993819Z-758e98`)
- Profile/mode/map: `survive-core` / `survive_disasters` / `funworld3`
- Server `server-01` pid 26976; client `client-01` pid 15108
- Project: `survive_the_disasters` (pinned with `luau_project` after launch)
- Script: `scripts/wasp_swarm.luau`, hash
  `d2ced426aa8a1c4582ce8205515f09fdd329ba765a31fe0d72aefcaf3599f7ab`
- Journals: `logs/2026-12-13/20261213_165739/server-01/events.jsonl`,
  `.../client-01/events.jsonl`

## Functional evidence

- `wasp_swarm` loaded from `config/disasters/survive/wasp_swarm/config.json`
  and was selected for round **321** at tick 22301.
- `luau.world.part_spawned` = **10** (ten physical wasp parts).
- The script applied per-tick steering impulses (`luau.world.part_impulse`).
- `luau.world.actor_damaged` = **4**; the player's health reached **39**.
- `luau.sound.broadcast` = **5**; the client emitted
  `luau.sound.received` = **5** (wasp idle/attack clips played client-side).
- `luau.world.part_removed` = **10** at results; cleanup removed every wasp.
- 7 `survive.round.end` events across the run; no crash.

## Efficiency finding

The first steering implementation used `part.impulse` every tick for every
wasp. That produced **4,980** `luau.world.part_impulse` events in one round.
The journal and script-phase cost are unacceptable for a normal round.

A sampled `part.apply_force` (one proof event per script per second) and a
`MIMITA_LUAU_PROJECT` env fallback were implemented in the working tree, but the
shared build is currently blocked by another agent's
`game_build_worker.py`/RocketSim dependency `stop_event` closure error. Those
two improvements are not in published generation 1206. The gen-1206 script was
returned to `part.impulse` so the delivered disaster remains runnable.

## GUI

Generation 1206 includes the My Creations additions:

- rename input/button (title only; stable project id unchanged)
- open-folder button (Explorer)
- selected project path, script count, version count, updated time
- the new `survive_the_disasters` project titled **Survive the Disasters**

The project store list is populated from
`%LOCALAPPDATA%\Mimita\WorldProjects\survive_the_disasters`; the folder contains
`working/scripts/wasp_swarm.luau` and the project map. Human visual acceptance
of the menu actions is still required.

## Caveats

- The wasp body currently renders the generated crate/box placeholder; the
  existing `monstermutantwasp` avatar and animation clips are available but not
  yet bound to a physical part.
- Damage is applied through `actor.apply_damage` as self/environment damage; the
  player health reduction is authoritative, but the damage event's attacker id
  is the victim, not the wasp part.
- The profile `luau_project` pin did not load on the pinned EXE artifact; the
  run used the `luau_project` terminal command. The env fallback needs a build.
- The server performance was not measured on a clean host for this wasp round.
