# Creative RPG continuation handoff — 2026-12-19

## 1. Task and session identity

- **Continuation issue:** `issue-565902eed8a7` under parent `issue-7fa82d2dcce5`.
- **Previous agent/session:** `opencode-creative-rpg` (session `work-8950ab3d143f`), ended cleanly; all of its isolated test runs were stopped.
- **Checkout:** `C:\mimita-v9`, branch `codex/creative-studio`, HEAD `85e1976ac`.
- **Working tree:** heavily shared/dirty with other agents' work and docs. Preserve all unrelated edits and processes.
- **Current published artifact (`build/game/current.json`):** generation `1390`, `build/game/generation-1390/game-g1390.dll`, code hash `2cd8b4f9d6dbedce697619d04f35e1c1fb1b5ae7eb20c5ced2b6414c5978a4a9`, generated `2026-12-19T05:57:17Z`.
- **Root dev-loop at handoff check:** active shared run `20261219_142903` (`run=RUNNING`, server PID `27056`, client PID `27592`, map `rl_arena`, mode `vehicle_freeplay`). Preserve it; it is not this task's run. `dev-loop --status` showed `game-build status=published generation=1387` while `build/game/current.json` showed `1390`: verify the actual daemon/state before requesting a build.

## 2. User directive for the next agent

Continue `issue-565902eed8a7` under `issue-7fa82d2dcce5`, in this order:

1. **First fix `issue-3d8e64aefe02`** using its crash report and minidump.
2. **Reproduce the abrupt exit in run `20261219_061221` separately.**
3. **Determine the actual causes before changing code.**
4. **Prove that a saved project opens in a fresh process, NPC dialogue works, and the client remains healthy.**
5. Then implement **authored NPC animation**, **script safety**, **continuous Play/Pause editing**, and **two-client collaboration**.
6. Finish with an RPG created entirely in MiMITA: build village → script healing pool → create NPC → play with another client → earn reward → save → restart → reopen → verify inventory and world.
7. Use the root dev-loop, pinned runs, and journal evidence. **Keep unproven tasks open. Preserve other agents' work.**

## 3. Current state

### Source implemented by the previous agent (published in generation 1390)

- **Durable Model/Folder grouping** in the existing authored map document:
  - `src/gamemode/map-config.h`, `src/gamemode/map-config.cpp`: `MapObjectGroup` / `MapGroupMember`, JSON serialize/load, collision-resistant generated IDs across authored object kinds, group create/find/delete/prune.
  - `src/mapeditor/map-editor.h`, `src/mapeditor/map-editor.cpp`: ray-based Part placement with approved 10 m forward fallback on miss, Ctrl+G model grouping, PrimaryPart assignment, model/child selection expansion, persistence, delete cleanup, placement/group events.
  - `src/mapeditor/map-editor-commands.cpp`: `group`, `group_folder`, `primary`, `select_model`, `groups`, `select_child`.
- **In-game multi-line project script authoring**:
  - `src/mapeditor/map-editor-projects.cpp`: `script-save` decodes `\n`, `\r`, `\t`, `\s` (space), `\\`; persists declared capabilities with the script document.
  - `src/luau/luau-script-host.h`, `src/luau/luau-script-host.cpp`: shared `declaredSourceCapabilities()` using the existing `parseScriptFileHeader()` owner.
- **Scenarios added** under `devscripts/scenarios/`:
  - `rpg_creator_slice1_identity_grouping_v1.json`
  - `rpg_creator_slice4_healing_pool_v1.json`
  - `rpg_creator_slice5_npc_dialogue_v1.json`
  - `rpg_creator_restart_reopen_v1.json`
- **Persisted measurement:** `docs/evidence/creative-rpg/slice4-healing-20261219_060628.md`.
- **Session changelog:** `docs/changelog/2026-12-19/20261219_0615-creative-rpg-editor-slice.md` (validated; decision record included).
- **Crash issue:** `issue-3d8e64aefe02`; full record `docs/issues/bug/20261219-goblin-avatar-npc-spawn-in-creator-playtest-cras-issue-3d8e64aefe02.md`.

### Proven in pinned runtime

| Slice | Run | Generation / DLL | Result | Proof task | Journal |
|---|---:|---|---|---|---|
| Editor create, placement, group, PrimaryPart, selection, same-process save/reopen | `20261219_052714` | gen 1386, DLL SHA `9b20c78cbce6106cc9ae84fe9d22ecc9db4c4f83e440146637aba06316c4d734` | PASS 10/10 | `task-proof-a7b39e91936f` (`rpg-slice1-editor-grouping-proof`) | `logs/2026-12-19/20261219_052714/client-01/events.jsonl` |
| Script-save capabilities + healing pool fixed-tick script | `20261219_060628` | gen 1390, DLL SHA `2cd8b4f9d6dbedce697619d04f35e1c1fb1b5ae7eb20c5ced2b6414c5978a4a9` | PASS 8/8 | `task-proof-c15bd4cf9fd8` (`rpg-slice4-healing-tick-proof`) | `logs/2026-12-19/20261219_060628/client-01/events.jsonl` |
| Two NPC instances, dialogue, return/reopen | `20261219_061029` | gen 1390, DLL SHA `2cd8b4f9d6dbedce697619d04f35e1c1fb1b5ae7eb20c5ced2b6414c5978a4a9` | PASS 13/13 | `task-proof-42780e84b28a` (`rpg-slice5-npc-dialogue-proof`) | `logs/2026-12-19/20261219_061029/client-01/events.jsonl` |

Observed details:

- Healing run: script capabilities persisted as `actor.apply_damage, actor.get_state, actor.heal, log.info, world.find_actors`; authoritative damage 20 left health 80; 20 `luau.actor.heal` events at script ticks 20–39 restored health 81→100 at 1 HP per fixed tick; no `luau.api.denied`, `luau.authority.attempt`, `process.crash`.
- NPC run: two distinct spawn IDs `100` and `101`, names `Village Guide A`/`B`, role `counter_terrorist`, avatar `abusiveboy`; two `luau.interaction.activate` events (`guide_a`, `guide_b`) and two `vehicle.ui.announce` dialogue lines; `creator.project.action.applied` reopened `rpg_slice5_probe`; no denied/authority/crash.
- Generation 1390 was published with the previous source changes; `build/game/generation-1390/game-g1390.dll` hash is authoritative.

### Unproven / not implemented

- **`issue-3d8e64aefe02` is unresolved and unowned.** Goblin-avatar NPCs crash the client.
- **Fresh-process restart/dialogue proof is incomplete.** Run `20261219_061221` opened `rpg_slice5_probe` and reloaded its script in a new process, spawned NPC IDs 100/101, then the client was gone before `luau_fire interact`; there was **no** `process.crash` event in its client journal.
- **Authored NPC animation** (specific authored idle clip, save/reopen and runtime playback) is not proven; the previous NPC proof shows native spawn/avatar/dialogue only. No animation-specific journal evidence for the spawned NPCs was found (journal animation events were for player/remote-human actors, not the guide NPCs).
- **Template update modes** (update existing vs new instances) are not implemented/proven; state-migration policy is open.
- **Script safety** beyond fixed-tick healing: malformed-reload precise error/line/column, last-valid script preservation, memory quota, infinite-loop quarantine, and exact reload timing are not proven.
- **Continuous Play/Pause authoring** and pause-preserving chat/file transfer are not implemented/proven.
- **Two-client collaboration** (accepted/rejected/competing edits, conflict window, author-scoped undo, reconnect convergence, permissions, rollback, host authority) is not proven.
- **Full RPG integration**: scripted reward, inventory persistence across reconnect/restart, duplicate-reward dedupe, world-lineage profile scope, combined village+pool+NPC+two-client workflow are unproven.
- **Human visible/Gate 2 acceptance** is not claimed. Scenarios ran `visibility=visible`, but no screenshots/human review were recorded for this session.

## 4. Crash `issue-3d8e64aefe02` — exact evidence and first steps

- **Issue:** `issue-3d8e64aefe02`, state `new`, owner unowned, severity `high`.
- **Reproduction run:** `20261219_060930`, generation `1390`, mode `rpg-grasslands` / launch mode 82 / map `grasslands`, visibility visible.
- **Scenario at time of crash:** slice 5 script used two Luau-spawned NPCs with `role="goblin"` (avatar `goblin`) and two overlapping dialogue interactions. Both interactions activated and both `vehicle.ui.announce` lines were emitted; then client PID `908` crashed on its next render/tick interval.
- **Crash event:** `process.crash`, `ACCESS_VIOLATION (0xc0000005)`, read at `0xffffffffffffffff`, `ntdll.dll+0x9566`.
- **Crash report:** `logs/2026-12-19/20261219_060930/crashes/crash-2026-12-19_01-09-57-908.txt`.
- **Minidump:** `logs/2026-12-19/20261219_060930/crashes/crash-2026-12-19_01-09-57-908.dmp` (315,339 bytes).
- **Client journal:** `logs/2026-12-19/20261219_060930/client-01/events.jsonl`.
- **Server journal:** `logs/2026-12-19/20261219_060930/server-01/events.jsonl`.
- **Reported stack (most recent first):** `RtlGetSuiteMask`, `RtlSizeHeap`, `RtlFreeHeap`, `free`, `game-g1390.dll+0x223238`, then `GetMimitaNpcPerceptionModuleAPI+0x930fc`, `+0xa1b4d`, `GetGameAPI+0xa79fa`, `GetGameAPI+0xa8744`, `GetMimitaGameExportV1+0x13df`, `mimita.exe+0x3cf2c`, `+0x4b987`, `+0x70b84`, `+0x1157`.
- **Important:** the current on-disk `devscripts/scenarios/rpg_creator_slice5_npc_dialogue_v1.json` has been switched to `role="counter_terrorist"` to make the dialogue slice pass. Copy it or parameterize it back to `role="goblin"` for the dedicated crash reproduction; do not assume the current file reproduces the crash.
- **Suggested first checks (read-only before edits):** map `game-g1390.dll+0x223238` using the saved PDB/symbol map if available; inspect minidump with available Windows debugging tools; compare crash timing with the final `server.npc.admitted`, `npc.*`, render, and `luau.interaction.activate` events; run a reduced scenario with one goblin NPC, then two, to isolate spawn/render/free behavior. Record whether the crash is avatar/model unload, NPC perception/state pointer, or renderer buffer lifetime before changing code.

## 5. Abrupt exit in run `20261219_061221` — separate investigation

- **Scenario:** `devscripts/scenarios/rpg_creator_restart_reopen_v1.json`.
- **Run:** `20261219_061221`, isolated visible, generation 1390.
- **What happened:** `mapeditor open rpg_slice5_probe` succeeded (`creator.project.action.applied`, action `edit`), `luau.script.loaded`/`started`, and `luau.actor.spawn` events for actor IDs `100` and `101` appeared in the fresh client journal. Before the scenario's `luau_fire interact` step, the client process was no longer alive; the command queue reported `test client client-01 is not alive`. No `process.crash` event was present; the client journal ends abruptly with normal physics/animation/performance events.
- **Journals:** `logs/2026-12-19/20261219_061221/client-01/events.jsonl`, `logs/2026-12-19/20261219_061221/server-01/events.jsonl`, `logs/2026-12-19/20261219_061221/dev-loop/events.jsonl`.
- **Dependency:** the saved project `rpg_slice5_probe` must exist in `%LOCALAPPDATA%\Mimita\WorldProjects`; recreate it with `rpg_creator_slice5_npc_dialogue_v1.json` if missing. Clean the probe directory only before a scenario that uses `mapeditor_create` with that fixed ID.
- **Required outcome:** distinguish this exit from `issue-3d8e64aefe02` (different avatar/role, no crash event), capture process exit reason and exact last events, fix the actual cause, then rerun the fresh-process open/play/dialogue flow pinned and healthy.

## 6. Ordered next work and acceptance criteria

1. **Fix goblin NPC crash (`issue-3d8e64aefe02`).**
   - Add/claim a task linked to the issue with explicit rule/owner function/proof event requirements.
   - Cause must be identified from crash report/minidump and reduced reproduction before code changes.
   - Acceptance: pinned journal proves goblin-avatar NPC spawn, dialogue, render/animation path and clean return without `process.crash`; no regression on human-avatar NPC dialogue.

2. **Reproduce and fix fresh-process abrupt exit (`run 20261219_061221`).**
   - Use a separate run; capture exit status/crash/minidump even if no `process.crash` event is written. Inspect whether process exit is caused by host lifecycle/cleanup, scenario command queue, or a native fault.
   - Acceptance: fresh process opens saved project, runs persisted Luau, dialogue interactions activate, client remains alive through return, all asserted in pinned journals.

3. **Authored NPC animation + template modes.**
   - Reuse actor-preset, animation, `src/entities/player-avatar-animations.cpp`, `src/creative/creative-time.h`, and timeline owners; do not add a parallel animation system.
   - Author an idle animation for an NPC template, spawn two independently identified instances, verify dialogue + animation after save/reopen.
   - Resolve template state-migration policy before implementing Mode 1 updates; record owner decision in owning spec.

4. **Script safety and reload semantics.**
   - Reuse `src/luau/luau-script-host.cpp`, capability registry, creative kernel. Test malformed source reload with exact line/column/reason, last-valid revision preservation, excessive memory failure, infinite-loop budget/queue behavior, and no server starvation.
   - Resolve exact resource limits/termination/rollback policy with owner where material.

5. **Continuous Play/Pause authoring.**
   - Reuse `src/worldproject/world-edit-session.cpp`, server gamemode owners, C10–C13. Implement/prove editing while playing and paused, pause freezes simulation/movement while chat/file transfer/editor continue, edits save into same world, snapshots/undo/rollback semantics.
   - Required owner decisions: pause scope, transient-state persistence, rollback of runtime vs authored state, permissions/pause authority.

6. **Two-client collaboration.**
   - Reuse `issue-421c5be1669f` tasks (`live-edit-session`, `live-edit-defer`, `live-collab-proof`) and C10–C13.
   - Prove authorized edit acceptance/rejection without mutation, competing edits/conflict visibility and resolution policy, conflict window N, author-scoped undo, reconnect convergence, and pause-preserving chat/file exchange.
   - Required owner decisions: conflict window N, permission override, pause/time semantics, transient state.

7. **RPG reward, profile, inventory persistence.**
   - Use `docs/specs/data-saving/rpg-world-profile-sync.md`, `docs/specs/gamemodes/rpg.md`, existing `src/rpg/rpg-profile-store.cpp`, `rpg-shop.cpp`, `src/network/server-rpg-drops.cpp` and profile commands.
   - Verify NPC interaction, healing, scripted reward once (duplicate event ID rejected/deduped), inventory persisted across reconnect/restart, world-lineage scope, and no silent fallback to offline/account-wide totals.

8. **Final combined RPG acceptance.**
   - Create 3D project inside MiMITA → build/group village → author healing pool with Luau → create NPC dialogue + authored idle animation → second client joins → live play/edit while playing and paused → earn scripted reward → save → restart server/client → reopen → verify same project/world, inventory, healing, NPC dialogue/animation, and collaboration state.
   - Record pinned EXE/DLL identity, generation, run IDs, server/client journals, expected/actual values, rejected operations, and visible UI acceptance. Keep `rpg-final-acceptance-proof` open until observed.

## 7. File ownership and current dirty tree

### Files owned/edited by the previous creative RPG session

- `src/gamemode/map-config.h`
- `src/gamemode/map-config.cpp`
- `src/mapeditor/map-editor.h`
- `src/mapeditor/map-editor.cpp`
- `src/mapeditor/map-editor-commands.cpp`
- `src/mapeditor/map-editor-projects.cpp`
- `src/luau/luau-script-host.h`
- `src/luau/luau-script-host.cpp`
- `devscripts/scenarios/rpg_creator_slice1_identity_grouping_v1.json`
- `devscripts/scenarios/rpg_creator_slice4_healing_pool_v1.json`
- `devscripts/scenarios/rpg_creator_slice5_npc_dialogue_v1.json`
- `devscripts/scenarios/rpg_creator_restart_reopen_v1.json`
- `docs/evidence/creative-rpg/slice4-healing-20261219_060628.md`
- `docs/changelog/2026-12-19/20261219_0615-creative-rpg-editor-slice.md`
- `docs/issues/bug/20261219-goblin-avatar-npc-spawn-in-creator-playtest-cras-issue-3d8e64aefe02.md` (intake-generated)

### Other agents' dirty work to preserve (not exhaustive)

- Fullscreen/graphics/postfx: `src/render/post-fx.cpp`, `src/render/postfx-commands.cpp`, `src/render/dynamic-light.h` if present, `src/video/video-settings.cpp`, `src/video/video-presentation.h` (untracked), `src/gui/ui-system.cpp`, `src/engine/engine-tick*.cpp`, `src/debug/debug-visuals-labels.cpp`, `devscripts/scenarios/fullscreen_full_frame_v1.json`, `docs/evidence/fullscreen-*`, `docs/changelog/2026-12-19/20261219_060027-*`.
- Network/projectile variants: `src/network/network-weapons.cpp`, `src/network/server-npcs.cpp`, `config/weapons/projectile_revolver/`, `config/weapons/projectile_shotgun/`, `config/weaponsets.json`, `config/maps/grasslands.json`, `config/analytics.json`, `config/camconfig.json`, related issue/spec/changelog docs.
- Do not revert or overwrite any of these.
- **Active agents at handoff check** (coordination sync): `RL-CAMERA-GAMEPLAY` (implementing camera/gameplay), `map-gizmo-input` (building map editor input/gizmo), plus `animation-smoothness-impl`, `client-perf`, `crouch-hitbox-continuation`, `melee-proof-3weapons`, `observe-next-dll-1222`, `root-resource-profiler`, `vehicle-ai-impl` in their reported phases. Treat activity as stale until checked, but **ask/coordinate before editing `src/mapeditor/map-editor.cpp`/`.h` or other shared owners**; no coordination leases were present at check.
- **Next safe investigation:** read crash report/minidump and journals first; inspect `src/npc`/`src/entity`/`src/avatar` ownership and run `agent-coord.py sync` + relevant edit leases before touching source.

## 8. Build, run, and coordination instructions

- Activate next: `python devscripts/agent-coord.py begin --agent <new-agent> --issue issue-565902eed8a7 --task "..."` and `python devscripts/agent-coord.py sync --agent <new-agent>`.
- Before compiler-input edits: `python devscripts/build-note.py --agent <new-agent> --changes "..." --why "..." --files <paths> [--header-fanout N] --expected-seconds S --risk "..." --proof "..."`.
- Build request: `python devscripts/agent-coord.py build request --auto --kind integration --issue issue-565902eed8a7 --why "..." --expected-seconds <n> --paths <changed paths>`. If `ask`, notify peers; if `approved`, start only through root dev-loop: `MIMITA_AGENT_ID=<new-agent> python devscripts/dev-loop.py --request agent-build --build-request <request>`.
- Never invoke `build.py`, a compiler, a module worker, or a second dev-loop. Delegate long build waits to a subagent/observer; read `.dev/build-timings/<attempt>.json` and its `postmortem` after every build.
- Root dev-loop is currently running an unrelated active run (`20261219_142903`). Preserve it. Before isolated runs check `--status` and active coordination build list; avoid overlapping builds/runs (previous command-queue timeouts happened under concurrent build pressure).
- Run an isolated scenario pinned to a generation, for example:
  `MIMITA_AGENT_ID=<agent> python devscripts/dev-loop.py --scenario-file devscripts/scenarios/<scenario>.json`.
  Each scenario's `launch.game_generation` pins its requested generation; verify `game_dll_identity.loaded_generation` in the result and both process journals before claiming proof.
- Clean only probe projects you create when rerunning fixed-ID scenarios (e.g. `%LOCALAPPDATA%\Mimita\WorldProjects\rpg_slice4_probe`, `rpg_slice5_probe`, `rpg_slice1_probe`). Do not delete unrelated user projects.
- Build self-repair state: no object-cache quarantine was performed. Previous stale build `build-request-b222e75ab1df` was released as `superseded` after its worker exited; dev-loop was restarted earlier and is currently healthy. If a worker dies with dev-loop idle and coordination still building, use `build release` / the dev-loop restart skill rather than starting a second build.
- Record runtime evidence with `python devscripts/measure-events.py <run> ... --out docs/evidence/...`; write one final changelog for the new session with a Decision record and validate with `python devscripts/changelog.py --validate <path>`.

## 9. Coordination state and known limits

- **Parent/issue:** `issue-565902eed8a7` is `in_review`, owned by no active agent, 15 tasks (7 original + missing integration tasks + proof tasks). Broad tasks remain open; the three proof tasks are marked `proven` by proof records, not human-accepted closed work.
- **Verified proof records:** `task-proof-a7b39e91936f`, `task-proof-c15bd4cf9fd8`, `task-proof-42780e84b28a`.
- **Open task families:** `editor-tagged-healing-pool-luau`, `editor-npc-dialogue-animation`, `rpg-slice5-npc-dialogue-animation-proof`, `rpg-project-envelope-proof`, `rpg-profile-reward-integration`, `rpg-final-acceptance-proof`, `creator-map-editor-controls`, `creator-authored-geometry`, `creator-monster-authoring`, `creator-playtest-and-creations`, `creator-proof`, `creator-modes-and-xxity`, and `issue-421c5be1669f` live collaboration tasks.
- **Open owner decisions:** project manifest/subdocument layout, Model vs Folder transform semantics and reparent defaults/singular scale, exact numeric precision beyond finite transforms, conflict window N, permission/override policy, pause scope and transient-state persistence/rollback, script resource limits/quota/termination/last-good semantics, template update/state migration, healing cadence vs overload policy (rpg.md uses fixed 60 Hz 1% per tick while owner decision record leaves overload/cadence open).
- **Do not claim:** final Gate 2/human visual acceptance, full unbroken two-client live-edit proof, authored NPC animation proof, script-safety proof, goblin crash fix until fixed/proven, fresh-process dialogue proof until healthy run is pinned, or full RPG reward/inventory/restart workflow.
- **Current known risks:** isolated command delivery can fail under concurrent build load; a fixed `mapeditor_create` ID fails if prior probe data exists; `dev-loop --status` game-build generation and `build/game/current.json` disagreed at handoff and must be reconciled before building; active `map-gizmo-input` activity may overlap map-editor files.
