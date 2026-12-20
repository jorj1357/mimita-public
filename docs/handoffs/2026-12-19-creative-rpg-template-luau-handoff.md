# Creative RPG continuation handoff after template/idle + Luau safety proof — 2026-12-19

## 1. Task and session identity

- **Continuation issue:** `issue-565902eed8a7` under parent `issue-7fa82d2dcce5`; preserve the gen-1392 crash/reopen baseline (`issue-3d8e64aefe02`) and all unrelated dirty work.
- **Previous agent/session:** `creative-rpg-perf-fix`, session `work-7f9905949e17` (this handoff is being written because remaining work exceeds remaining context; wake the new chat as the continuation owner).
- **Checkout:** `C:\mimita-v9`, branch `codex/creative-studio`, HEAD `85e1976ac`.
- **Current published game generation:** `1399`, `build/game/generation-1399/game-g1399.dll`, sha256 `c9bf38a67577189fc12cc986899d674df7a3578afedc957467e60ce21c2a7a22`. Build attempt `game-dll-20261219T192024986153Z-38d077` (request `e394f15254be`), total 137.875 s, postmortem `.dev/build-timings/game-dll-20261219T192024986153Z-38d077.json`.
- **Pinned known-good EXE for isolated runs:** `.dev/builds/2026-12-17T19-21-56.702508Z/mimita.exe`, sha256 `f6f5e1f9d7f69d1917fe7fa200e67431abfd52b392f2b4d6648ad5d0f9fbe06f`. The newer 2026-12-19 EXE artifacts (`18:11`/`18:23`) failed normal-launch/hot-client verification and a client did not receive packets in run `20261219_184514`; keep `"build_id": "2026-12-17T19:21:56.702508Z"` pinned in scenario launch while setting `"game_generation"` to the desired game DLL generation.
- **Root dev-loop status at handoff:** another agent is starting/running `20261219_192244` (mode 60) and has a proposed request; do not stop/kill other agents' processes. Our build requests are published/rejected; no active build from this session.

## 2. Current state

### Implemented in source and compiled into generation 1399

1. **Authored NPC templates + idle animation**
   - `NpcPreset` in `src/gamemode/map-config.h/.cpp` has persisted `revision` (default 1) and `update_mode` (`"future"` default, or `"existing"`).
   - `src/gamemode/map-edit-applier.h/.cpp`: NpcPreset property ids `Animation=18`, `UpdateMode=19`; accepted writes increment revision and upsert runtime mirror.
   - `src/npc/npc-template-runtime.h/.cpp` (new): thread-safe template mirror and actor bindings.
   - `src/mapeditor/world-edit-commands.cpp`: `npc_template create/set/list/show` with `npc.template.created`/`npc.template.updated`.
   - `src/mapeditor/map-editor.cpp`: `playTest` syncs map templates into the runtime mirror.
   - `src/luau/luau-script-host.cpp`: `api_actor_spawn` resolves `template`, rejects unknown/disabled templates, applies template appearance/movement, binds actor revision, emits `npc.template.spawned` and template fields on `luau.actor.spawn`; `api_actor_remove` unbinds; spawn behavior propagates `behavior.aggression` to `tuning.aggression`.
   - `src/network/server-npcs.cpp`: `syncAuthoredNpcTemplates` applies `existing` mode revisions to live actors at fixed tick and emits `npc.template.applied`; template-bound actors retain appearance/movement/scripted behavior through adoption, respawn, and mode-profile sync.
   - `src/npc/npc-state-machine.cpp` and `src/npc/npc-behavior-module.cpp`: zero-aggression (`idle`) profile holds `NpcState::Idle` with zero movement/attack input rather than Patrol.
   - `src/network/server-physical-contact-actors.cpp`: NPC-backed server pose proxies set `pose.isNpcActor`, sharing the existing NPC tick-locked clip path/evidence.
   - `src/entities/player-animation.cpp`: bounded 250 ms `anim.override.applied` evidence for sampled override poses.
   - Authored override asset: `config/animations/overrides/abusiveboy/mimita_sizing_6_idle_003.json` sha256 `3898140e6a57c9b8aefa7d4306ff3676cbf1a4dc4b165561263a19d677acf3f8`.

2. **Luau script safety**
   - `src/luau/luau-script-host.cpp`: `compileLuauSource` uses `Luau::compileOrThrow` + `Luau::BytecodeBuilder` to report parse/compile line and column; compile failure keeps prior valid VM for that script id; `boundedAllocator`/safepoint flags emit `luau.memory.cap_exceeded` / `luau.tick.budget_exceeded` with `quarantined=true`, elapsed/bytes/cap fields, then `luau.script.failed`; only offending script is marked failed.
   - `config/hot-reload/packet-ledger.json` regenerated for `luau-script-host.cpp` line shifts; `packet_registry_codegen.py --check` passes (`ok packets=89`).

### Proven in pinned runtime (generation 1399 DLL + known-good EXE)

| Run | Scenario | Result | Key evidence |
|---|---|---|---|
| `20261219_192359` | `rpg_creator_slice6_template_idle_anim_v1` | PASS 23/23 | template created rev1, existing mode rev2, appearance goblin rev3 applied to actors 100/101 preserving IDs, future mode rev4, appearance abusiveboy rev5, third spawn actor102 rev5 idle; `anim.override.applied` 82; `anim.npc.ticklocked` 74 total (54 idle clip `mimita_sizing_6_idle_003` at avatar abusiveboy, e.g. tick 251 contact_actor_100 speed 0.0); dialogue; returned; no denied/authority/crash |
| `20261219_192443` | `rpg_creator_slice6_template_reopen_v1` | PASS 14/14 | fresh process reopen `rpg_template_probe`; 3 template spawns rev5; `anim.override.loaded` 1; `anim.override.applied` 43; `anim.npc.ticklocked` 41 (21 idle clips through tick 632 speed 0.0); dialogue; returned; no crash |
| `20261219_185532` | `rpg_script_safety_v1` | PASS 22/22 on gen 1397 DLL (`b2934e83bfb1451dc08f1d7bcde9355c5c86b1514bf3f465ae6b26859fbefecd`) + known-good EXE | malformed guard rejected tick581 `line:4 column:16 reason:compile_error`; prior guard+peer responses tick749; spin budget quarantine tick892 (`elapsed_ms:2.0 safepoint_cap:250000 quarantined:true`); leak memory quarantine tick1095 (`elapsed_ms:8.0 bytes:15055960 cap_bytes:16777216 requested_bytes:2097152 quarantined:true`); peer tick announcements every 60 ticks through tick1439; interaction tick1350; no denied/authority/crash |

- Proof records verified `proven`: `task-proof-c96337d10a6d` (slice6 create), `task-proof-14e5582b0d9c` (slice6 reopen), `task-proof-107e025b9fda` (safety). Tasks added to `issue-565902eed8a7`: `rpg-slice6-npc-idle-template-proof`, `rpg-luau-script-safety-proof`. Parent milestone and `rpg-final-acceptance-proof` remain open.
- Evidence docs: `docs/evidence/creative-rpg/slice6-template-idle-anim-20261219.md`, `docs/evidence/creative-rpg/luau-safety-20261219.md`, plus `measure-20261219_192359.md`, `measure-20261219_192443.md`, `measure-20261219_185532.md`.
- Final changelog validated: `docs/changelog/2026-12-19/20261219_1930-creative-rpg-template-idle-luau-safety.md`.

### Iteration/calibration runs retained (not final proof)

- Slice6: `20261219_171918` (adoption wiped avatar/behavior), `20261219_172719` (mode profile overwrote idle to nervousbad), `20261219_184820` (21/23; hot module forced Patrol), `20261219_190734` (22/23; contact pose `isNpcActor=false` hid ticklocked event).
- Safety: `20261219_185158` INCONCLUSIVE (identical `string.rep` interned; peer log Verbose/filtered; scenario updated to unique `table.create` tables and `ui.announce` ticks).
- Launch: `20261219_184514` BLOCKED (new 18:23 EXE artifact, client received 0 packets / connect_timeout).
- Build/source note: gen1393/1394/1395/1398/1399 builds and postmortems were tracked in issue discussion; gen1397 shared train compiled luau-script-host.cpp for safety before our separate gen1399 request; packet-ledger regen fixed a pre-build codegen failure (`49379ddec74d`).

## 3. Evidence paths

- `logs/2026-12-19/20261219_192359/` (client-01/events.jsonl, scenario-results, run.json)
- `logs/2026-12-19/20261219_192443/`
- `logs/2026-12-19/20261219_185532/`
- Retained failed/calibration runs above under `logs/2026-12-19/<run>/`.
- Saved probe project (must preserve for reopen evidence; clean only before rerunning create): `%LOCALAPPDATA%\Mimita\WorldProjects\rpg_template_probe` (working map has template `village_guide_tpl` rev5 `update_mode:"future"`, appearance `abusiveboy`, animation `mimita_sizing_6_idle_003`). Safety probe `rpg_script_safety_probe` currently exists from safety run; clean only if rerunning `rpg_script_safety_v1`.

## 4. Open items / ordered next steps

1. **Continuous Play/Pause authoring** (handoff item 3): no implementation/proof yet. Reuse existing `src/worldproject/world-edit-session.*`, server gamemode/NPC owners, and C10–C13 specs. Author/update spec with pause scope, transient state vs authored state rollback, pause permissions, editing while playing/paused, same-world save, pause-preserving chat/file transfer; implement smallest owner changes; build through root dev-loop; prove pinned runtime scenario.
2. **Two-client collaboration** (handoff item 4): reuse issue `issue-421c5be1669f` tasks `live-edit-session`, `live-edit-defer`, `live-collab-proof` and C10–C13, `src/worldproject/world-edit-session.*`, collaboration specs under `docs/specs/live-collaboration/`. Note some spec-referenced `src/live-code/*`/`src/network/server-live-collaboration.*` files were not present in the current checkout—search actual sources/specs first. Prove accepted/rejected edits, conflict window, author-scoped undo, reconnect convergence, permissions/host authority, pause-preserving chat/file transfer with a second client (dev-loop supports second-client runs).
3. **RPG reward/profile/inventory persistence** (handoff item 5): prove scripted reward once/dedupe, inventory persisted across reconnect/restart, world-lineage profile scope, no offline/account-wide fallback; use `docs/specs/data-saving/rpg-world-profile-sync.md`, `docs/specs/gamemodes/rpg.md`, `src/rpg/*`, `src/network/server-rpg-drops.cpp`.
4. **Final combined RPG acceptance** (handoff item 6): build village → script healing pool → create NPC → two-client play → earn reward → save → restart → reopen → verify inventory/world. `rpg-final-acceptance-proof` and parent milestone stay open until this passes pinned.
5. Keep all unproven tasks open; human visual/Gate 2 acceptance not claimed.

## 5. File ownership

### Changed by this session (preserve; do not overwrite blindly)

- `src/gamemode/map-config.h/.cpp`
- `src/gamemode/map-edit-applier.h/.cpp`
- `src/npc/npc-template-runtime.h/.cpp` (new)
- `src/mapeditor/world-edit-commands.cpp`, `src/mapeditor/map-editor.cpp`
- `src/luau/luau-script-host.cpp`
- `src/network/server-npcs.cpp`, `src/network/server-physical-contact-actors.cpp`
- `src/entities/player-animation.cpp`
- `src/npc/npc-state-machine.cpp`, `src/npc/npc-behavior-module.cpp`
- `config/hot-reload/packet-ledger.json` (regenerated line refs)
- `config/animations/overrides/abusiveboy/mimita_sizing_6_idle_003.json` (new authored asset)
- `docs/specs/entity-editor/entity-editor.md`, `docs/specs/animations/animations.md`, `docs/specs/mods/luau-scripting.md`
- `devscripts/scenarios/rpg_creator_slice6_template_idle_anim_v1.json`, `rpg_creator_slice6_template_reopen_v1.json`, `rpg_script_safety_v1.json`
- `docs/evidence/creative-rpg/luau-safety-20261219.md`, `slice6-template-idle-anim-20261219.md`, `measure-20261219_185532.md`, `measure-20261219_192359.md`, `measure-20261219_192443.md` (and previous-session evidence docs under `docs/evidence/creative-rpg/`)
- `docs/changelog/2026-12-19/20261219_1930-creative-rpg-template-idle-luau-safety.md`
- `docs/handoffs/2026-12-19-creative-rpg-template-luau-handoff.md`

### Other agents' dirty work (preserve)

- Shared tree is heavily dirty: `config/analytics.json`, `camconfig.json`, gamemode/gui/hitfx/maps/networking/weapon configs, `devscripts/dev-loop.py`, `dev_loop/gui.py`, `parallel_test_runs.py`, dashboard scripts, `src/debug/*`, `src/engine/*`, `src/gui/ui-system.cpp`, `src/game/window-bridge-module.*`, `src/host/*`, `src/main.cpp`, `src/network/reliable-gameplay-events.cpp`, `src/network/multiplayer-projectiles.cpp`, `src/network/server-projectiles.cpp`, explosion-fx, etc. Do not revert or claim them. Active peers around this handoff include `performance-fixer`, `ai-launch-focus`, `dashboard-*`, `animation-smoothness-impl`, `map-gizmo-input`, etc.; run `agent-coord.py sync` and `board` before editing shared files.

## 6. Build/run commands and gates

- Activate new continuation agent: `python devscripts/agent-coord.py begin --agent <name> --issue issue-565902eed8a7 --task "<task>"`, then `python devscripts/agent-coord.py --agent <name> sync`; inspect `brain_check` and claim/edit leases before shared edits.
- Build gate: queue `python devscripts/build-note.py --agent <name> --changes ... --why ... --files ... --expected-seconds N --risk ... --proof ...`; create approved request via `python devscripts/agent-coord.py --agent <name> build request --auto --kind integration --issue issue-565902eed8a7 --why ... --expected-seconds N --paths ...`; if blocked by a stale peer approval use `build auto-approve <request>` after policy/stale handling; never start a second build while one is approved/building. Launch via root dev-loop:
  `$env:MIMITA_AGENT_ID='<name>'; python devscripts/dev-loop.py --request agent-build --build-request <request>`.
  Read postmortem `.dev/build-timings/<attempt>.json` after every build and append cause/suggestion to the issue. Regenerate `python devscripts/packet_registry_codegen.py` whenever `luau-script-host.cpp`/packet-referencing lines shift (check `--check`).
- Isolated scenario run: `$env:MIMITA_AGENT_ID='<name>'; python devscripts/dev-loop.py --scenario-file devscripts/scenarios/<file>.json`.
- Always pin both `launch.game_generation` (current gen 1399 or newer) and `launch.build_id: "2026-12-17T19:21:56.702508Z"` for reliable isolated runs. Pin exact run result/journal and use `measure-events.py <run> --event ... --out docs/evidence/...` for durable measurements.
- Current dev-loop may report post-build normal-launch verification failures unrelated to pinned isolated runs; do not treat those as gameplay proof and do not stop other agents' runs. Preserve `rpg_template_probe` for reopen proof; clean probe dirs only before rerunning that scenario.
- Coordination cleanup for outgoing agent: update `agent-coord.py activity set`, then `agent-coord.py end`; new chat is woken via `agent-wake.py add --agent <new> --when manual --adapter opencode --prompt "..."` and `agent-wake.py run --once`.

## 7. Coordination state

- Our tasks `rpg-slice6-npc-idle-template-proof` and `rpg-luau-script-safety-proof` are owned by `creative-rpg-perf-fix` and have verified proof records; next agent can continue remaining open tasks (`editor-tagged-healing-pool-luau`, `creator-proof`, `rpg-final-acceptance-proof`, `rpg-profile-reward-integration`, etc.) and should create/claim tasks for Play/Pause and collaboration as needed.
- Our stale proposed request `8b923733325f` was rejected/superseded; `e394f15254be` published. Do not use old request IDs.
- No unanswered asks/blockers remain in our session; earlier messages to `performance-fixer` about ledger/idle fixes were informational and their requests were superseded/published.
- Continuation wake queued: `wake-6b4f3a830dad` for agent `creative-rpg-collab` via `agent-wake.py add --when manual --adapter opencode`; first `run --once` returned `deferred` with `build_in_progress:batch_build_pending` (another agent's batch build was pending), so the daemon should dispatch it when the build clears. If it does not dispatch, run `python devscripts/agent-wake.py run --once` again or start a new top-level OpenCode chat with this handoff.
- No cache quarantine was performed by this session; packet-ledger regen resolved the codegen failure. Other agents' processes/runs preserved.

## 8. Known limits / do not claim

- Do not claim continuous Play/Pause, two-client collaboration, RPG reward/profile/inventory persistence, final combined RPG acceptance, or human visual/Gate 2 acceptance—they remain unproven/unimplemented.
- Do not claim `build` success is behavior proof; runtime evidence above is isolated pinned run evidence only.
- Do not claim gen-1399 post-build normal launch verification succeeded; it failed visible top-level window/hot gate while pinned isolated runs passed.
- Do not revert or claim unrelated dirty work; do not remove authored override file unless intentionally rolling back that asset.
