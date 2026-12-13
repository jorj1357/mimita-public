# Wasp Swarm Lua disaster, project browser actions, and server sound

# Task

- Task ID: work-f570dfa33fef
- Session ID: work-f570dfa33fef
- Owner: survive-luau-loop
- Focus: first Lua-authored physical-part disaster, in-game project browser,
  and server-sent client-played sound
- Summary: Added a `wasp_swarm` disaster package whose behavior is a project
  Luau script driving ten floating physical parts toward the closest living
  player; added `actor.get_state`, `part.get_state`, and `sound.broadcast`;
  added My Creations rename/open-folder/path details; created the
  `survive_the_disasters` project and pinned it for survive-core.
- Status: Wasp behavior and sound runtime-proven on generation 1206; GUI code
  built but human visual acceptance pending; sampled-force/auto-pin build is
  blocked by another agent's build-worker fault.
- Date, time, timezone: 2026-12-13T17:22:00+00:00
- Branch: codex/creative-studio
- Base commit: 0a323033c75859ac50b73a7f9282f7a4371ac076
- Final commit: working tree (not committed by this session)

# Pre-existing changes

- The checkout was already dirty with unrelated agents' changes in config,
  dev-loop, docs, and source. They were preserved.
- The build worker and RocketSim dependency changes were another agent's; their
  `stop_event` closure failure blocked the final sampled-force build.
- The shared packet ledger went stale twice; the canonical
  `python devscripts/packet_registry_codegen.py` was run each time.

# Requested behavior

User, verbatim:

> 1. gui opencode vscode first dont do that now, 2. yes lua force phsical part,
> all done in lua if we can but if we need new cpp thats ok too, 3. make a new
> project and call it survive the disasterrs and mkae it so i can see all that
> in the ingame gui like whats where and i can edit the name and open it in file
> expkorerer etc, 4. server sends an event that has a sound, clients play taht
> sound when they recieve the event/see it happen, so the server does less work,
> idk might not be ideal but u can just do the most efficient thing here,
> implement

# Decision record

## Change: wasp is a physical part steered by Lua, not an NPC

- Problem and observed evidence: the existing NPC movement is ground/navmesh
  based; a floating wasp needs arbitrary 3D force. The physical entity owner
  already provides dynamic bodies, gravity scale, damping, mass, and impulses.
- Options considered:
  1. Add a flying NPC movement mode - rejected for this slice because it
     changes the NPC navigation owner and AI loop.
  2. Spawn a physical part and steer it from `on_tick` with Lua force - chosen.
- Why: one physics owner, one damage path, and the creator can tune force,
  damping, count, hit radius, and damage live.
- Falsifiable check: ten parts spawn, move toward the player, reduce health, and
  are removed at results.
- Rollback: remove the wasp package/project script; no native wasp code exists.

## Change: server sound is an existing impact-sound packet with a reserved code

- Problem and observed evidence: `sound.play` is client-only; a server-authored
  disaster could not play a sound to every client. Adding a new packet/header
  would fan out to ~195 TUs.
- Options considered:
  1. Add a new sound packet - rejected for header fanout and protocol work.
  2. Reuse `ImpactSoundPacket` with a reserved `materialId` code and a narrow
     `script-sound-codes.h` mapping - chosen.
- Why: the server only sends a small presentation event; clients own audio
  playback through the existing `AudioManager` and sound assets.
- Falsifiable check: `luau.sound.broadcast` on the server and
  `luau.sound.received` on the client with the wasp sound name.
- Rollback: remove the script sound code table and the `sound.broadcast`
  capability; impact sounds remain unchanged.

## Change: My Creations exposes rename, open folder, and location details

- Problem and observed evidence: the in-game list showed title/id but not the
  project path, script count, or actions to rename/open the folder.
- Options considered:
  1. Build a new project browser - rejected; the existing My Creations menu is
     the owner.
  2. Extend the existing menu with a title field, rename, open folder, and
     selected-project details - chosen.
- Why: stable project id remains unchanged; the title is a display field, and
  Explorer opens the store directory the editor already uses.
- Falsifiable check: selecting "Survive the Disasters" shows its path/scripts;
  rename changes the title; open-folder opens the project directory.
- Rollback: remove the new buttons/handlers and layout elements.

# Specification alignment

- `docs/specs/mods/luau-scripting.md`: server script phase, capability registry,
  live reload, and presentation-only client audio.
- `docs/specs/gamemodes/disaster-luau-packages.md`: native owns when a disaster
  runs; Luau owns what it composes.
- `docs/specs/gamemodes/disaster-packages.md`: the new package is content with a
  `luau_script` marker primitive.
- `docs/specs/world-projects/world-projects.md`: project id/title separation and
  the per-user project store.

# Exact implementation changes

- `config/disasters/survive/wasp_swarm/config.json`: 30 s disaster, no native
  primitives except the `luau_script` marker, 100 survival points.
- `src/gamemode/disaster-package.cpp`, `src/gamemode/disaster-primitives.cpp`:
  accept the `luau_script` marker primitive.
- `src/luau/luau-script-host.cpp`: `actor.get_state`, `part.get_state`,
  `sound.broadcast`; (working tree, unbuilt) `part.apply_force` sampled event
  and `MIMITA_LUAU_PROJECT` fallback.
- `src/network/script-sound-codes.h`: narrow wasp sound code mapping.
- `src/network/multiplayer-tick.cpp`: client plays the authored sound code and
  logs `luau.sound.received`.
- `config/luau/capabilities.json` and generated docs/stub.
- `src/gui/gui-main.cpp`, `config/gui/my-creations-menu.json`: rename input and
  button, open-folder button, path/script/version/updated details.
- `devscripts/dev-loop.py`, `devscripts/dev_loop/parallel_test_runs.py`: profile
  project pin (`--luau-project`, startup command, env).
- `%LOCALAPPDATA%/Mimita/WorldProjects/survive_the_disasters`: project titled
  "Survive the Disasters" with `wasp_swarm.luau`.

# Evidence

- Build generation 1206: `game-dll-20261213T164417993819Z-758e98`.
- Run `20261213_165739`: `wasp_swarm` selected round 321; 10
  `luau.world.part_spawned`, 4 `luau.world.actor_damaged` (player health 39), 5
  `luau.sound.broadcast`, 5 client `luau.sound.received`, 10
  `luau.world.part_removed`, 7 `survive.round.end`, no crash.
- Evidence report: `docs/evidence/20261213-wasp-swarm.md`.
- Failing control: no project pin / no script means no part spawns; the first
  wasp round 316 was missed because the manual pin arrived after its active
  phase.
- Efficiency finding: 4,980 `luau.world.part_impulse` events in the first
  working round; sampled `part.apply_force` is in the tree but unbuilt.

# Validation

- `python devscripts/packet_registry_codegen.py --check` -> `ok packets=89`.
- Generation 1206 build published; generation 1206 runtime used.
- My Creations GUI compiled in generation 1206; visual rename/open-folder test
  still pending.
- The final sampled-force/auto-pin build failed in the shared
  `rocketsim_dependency` pre-worker with `cannot access free variable
  'stop_event'`; that is another agent's build-worker fault, reported to
  `rocketsim-backend-integration`.
- No clean-host performance claim; the first wasp round logged every steering
  impulse.

# Follow-ups

- Fix the shared build worker `stop_event` closure and publish the sampled
  `part.apply_force` + `MIMITA_LUAU_PROJECT` changes.
- Bind the existing `monstermutantwasp` avatar/animation assets to the physical
  wasp or an NPC flying mode; the current body is a generated placeholder.
- Add a damage-source parameter so wasp damage names the wasp rather than the
  victim (self/environment).
- Human visual acceptance: open My Creations, see **Survive the Disasters**,
  rename it, open the folder, and play a wasp round.
- Clean-host 60 Hz/240 FPS measurement for ten wasps plus ten actors.

# Human review still needed

- Does the wasp feel like a swarm, do the sounds work, and are the menu actions
  discoverable and useful?
