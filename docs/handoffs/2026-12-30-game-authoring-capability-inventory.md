# Game authoring capability inventory

## Goal and scope

A creator can make a playable game in MiMITA using the editor and Luau. Use Team Deathmatch as the first complete example, a small physics scene to establish object operations, and the RPG creator workflow to check reuse. The game-wide inventory should grow as real creation workflows reveal gaps. No finite list establishes support for every possible game.

Parent issue `issue-df8a47013261` tracks end-to-end creator workflows. Architecture direction lives in `issue-495b31431059`. TDM delivery is `issue-734b62c71cd1`. Preserve the existing owners and link focused issues as dependencies.

## How to find gaps

1. Describe each action a creator or player takes, from blank project to saved, reopened, playable multiplayer game. Include failure, undo and live edit paths.
2. For each action trace the editor/terminal entry, shared object operation, Luau capability and permission, runtime consumer, save/load, replication and visible result. Record exact path, function, line, revision and relevant spec rule.
3. Search existing capabilities, source consumers, related issues and scenario definitions. A registered API or an event name alone establishes only a source lead. Check a known working example as a positive control.
4. Classify each link as source present, runtime proven, partial, missing or unknown. Record a pinned run, build/generation, script hash, journal and event fields for runtime claims. Record the first missing or incorrect step and the next discriminating check.
5. Compare reuse, extension and external libraries where the gap warrants it. Record the upstream revision, license, relevant source, integration costs, performance and rollback. Revisit the decision when evidence changes.
6. Link an existing issue for each gap. Create a complete focused issue only when none fits. Put dependencies in order and leave unrelated work out of the first playable path.
7. Implement approved slices through the root dev-loop. Exercise the real editor and game, collect evidence, then repeat the creator walkthrough from a clean project. Keep the inventory current.

## Starting inventory

These are source leads and historical contracts. The live status of each row is unknown until the current artifact is exercised.

| Creator action | Starting owner and source | Existing issue or scenario | Next check |
|---|---|---|---|
| Create, select, group and reparent objects | `src/gamemode/map-config.h`, `src/mapeditor/map-editor.cpp`, `src/mapeditor/map-editor-commands.cpp` | `issue-0ab11baa2e13` | Compare GUI, command and Luau results, stable IDs, transforms, undo and reopen |
| Make primitive parts and physical connections | `src/physics/physical-entity.cpp`, map editor and map config | `issue-5810e023e925` | Drop and connect parts, inspect actual pose, contacts, touch and collision settings |
| Author actors and limbs | `src/gamemode/map-config.h`, `src/mapeditor/map-editor.cpp`, avatar and pose owners | `issue-e449b56a4e8b`, `issue-95ed539d592d`, `map_editor_actor_model_v1` | Build a primitive rig, edit and animate it, verify rendered pose and runtime state |
| Author scripts and live edit | `src/luau/luau-script-host.cpp`, `src/luau/capability-registry.cpp`, `config/luau/capabilities.json` | `docs/specs/mods/luau-scripting.md` | Trace one script edit through activation, result and invalid revision rollback |
| Set movement and NPC decisions | `src/motion/motion-policy.cpp`, `src/physics/movement/movement-step.cpp`, `src/npc/` | `issue-734b62c71cd1`, `issue-aba1be512746` | Observe movement and final pose on player and NPC over ticks, including transitions |
| Define items and presentation | `src/combat/weapon-registry.cpp`, `src/combat/weapon-json-config.cpp`, `src/effects/effect-part-system.cpp`, `src/audio/` | `issue-63df20a5137b` | Verify authored content, visual and audio outcomes and inventory ownership in a live game |
| Run rounds and choose maps | `src/network/server-gamemode.cpp`, `scripts/modes/tdm/init.luau`, `scripts/modes/tdm/client.luau` | `issue-734b62c71cd1`, `docs/specs/gamemodes/luau-authored-teamdeathmatch.md` | Observe intermission, countdown, active, results, next round and selected map on two clients |
| Create GUI and operate it | `src/luau/luau-app-ui.cpp`, `src/gui/`, `src/input/input-router.cpp` | `issue-abf78ac324d9`, `docs/specs/gui/guiv2.md` | Edit a screen live, click actual controls, check focus and owner results |
| Import assets and save a project | `src/worldproject/world-project-store.cpp`, `src/gamemode/map-config.cpp`, asset and material owners | `docs/specs/world-projects/world-projects.md` | Save, close, reopen and play the same project with referenced assets and stable IDs |
| Multiplayer and hosting | `src/network/server-browser.cpp`, `src/network/server-gamemode.cpp`, replication owners | `docs/workflows/multi-client-dev-testing.md` | Launch owned server and two clients, compare authoritative and received state and rejection paths |
| Reusable progression and inventory | `src/rpg/rpg-profile-store.cpp`, existing inventory and interaction owners | `issue-f671d8d149fd`, `docs/specs/mods/luau-rpg-capability-gap.md` | Purchase a collectible, rejoin, check persistence and player isolation |
| Observe and prove behavior | `devscripts/scenarios/`, `devscripts/evidence-watch.py`, `devscripts/measure-events.py` | `docs/specs/dev-loop/quality-gates.md`, `docs/specs/dev-loop/agent-proof-and-verification.md` | Run existing scenarios, capture actual input, state, rendered frames and failure reasons |
| Author maps, lighting and materials | `src/mapeditor/map-editor.cpp`, `src/gamemode/map-config.cpp`, `src/map/map-loader-material.cpp` | `issue-0c4715a0004c`, `issue-5810e023e925` | Build a map, change a material and spawn point, save and switch to it during a match |
| Bind input and focus | `src/input/input-router.cpp`, `src/input/input-commands-bind.cpp`, `config/input/binds.json` | `docs/specs/input/input-router.md` | Remap an action, use it from gameplay and UI, check focus prevents accidental actions |
| Animate and play sound or effects | `src/entities/player-animation.cpp`, `src/effects/effect-part-system.cpp`, `src/audio/` | `issue-aba1be512746`, `issue-9f9ee451928f` | Compare final pose over time, rendered effects and actual audio output; check resource cleanup |
| Live edit and recover | `src/worldproject/world-project-store.cpp`, `src/luau/luau-session-state.cpp` | `issue-d73c3dfb4d78` | Save a valid edit, reject an invalid one, preserve the last good session and reopen |
| Package and share a creation | `src/worldproject/`, `src/network/`, project distribution owners | `docs/specs/distribution/distribution.md` | Check asset references, version identity and join permissions using a second client |

For each workflow also audit permissions, failure recovery, resource budgets, keyboard/controller accessibility and supported platforms. Record applicability and evidence for each. Distribution and platform work may be deferred from the first TDM proof with a reason and a linked owner.

## Delivery and proof

Start with a blank project and the existing physics and actor scenarios. Establish the shared object operations and save/reopen behavior. Then prove a primitive actor and live Luau animation. Integrate the TDM mode, UI, map selection and repeated rounds. Verify a second client sees the same authoritative state and that a valid live edit takes effect. Use the RPG shop and persistent inventory as a second composition check.

For each missing capability, record the expected and forbidden events, field predicates and timing bounds. Include a negative control that fails when the behavior is absent. Capture framebuffer evidence for visible results and owner events for state changes. Keep visual acceptance separate from automated proof. Report unknown or inconclusive checks explicitly.

Use the root dev-loop build authority and the repository's build-note and approval gates. Record active time, wait time, build/run IDs, attempts, proof links and the next check per issue. Stop only agent-owned runs. Preserve unrelated edits and existing mode behavior. Retain a rollback path for schema or runtime changes.
