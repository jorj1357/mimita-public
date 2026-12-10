// 2026-12-10 03:45 UTC
/* purpose
* Record the Luau world-authoring runtime implementation and its pinned proof
* preserve the decision, evidence, and remaining gaps for review
* this file DOES NOT replace the feature record or claim human acceptance
*/

# Luau world authoring: capability registry, fixed-tick host, gravity gun, live reload

# Task

- Task ID: creator-studio-luau-world-authoring
- Session ID: session-8df06124bd30 / work-1938826bbaec
- Owner: creator-studio-luau-world
- Focus: P0-P8 of the Luau world-authoring slice
- Summary: Added a persistent per-script Luau sandbox, reviewed capability dispatcher, fixed-tick server script phase, client presentation context, runtime part spawn/carry/throw, shared body-contact damage, readable project scripts, and bounded live reload. Proved the gravity-gun and existing-mode NPC script in a pinned runtime.
- Status: Implemented and runtime-proven on the pinned generation; some target-experience gaps remain
- Date, time, timezone: 2026-12-10T03:45:00+00:00
- Branch: codex/creative-studio
- Base commit: efe18126ccb1e4bc3b987a2cda47040166220a5d
- Final commit: uncommitted working tree

# Pre-existing changes

- The checkout already contained many unrelated modified and untracked files.
- Owned new/changed paths: `src/luau/luau-script-host.{h,cpp}`,
  `src/network/server-body-contact.cpp`, `src/physics/physical-entity.{h,cpp}`,
  `src/network/server.h`, `src/network/server-packet-chat.cpp`,
  `src/game/server-runtime-module.cpp`, `src/game/game-module.cpp`,
  `src/engine/engine-tick.cpp`, `src/main-systems.cpp`,
  `src/worldproject/world-project-store.cpp`, `config/luau/`,
  `devscripts/luau-api-docs.py`, and the three updated specs plus canonical names.
- No other agent's files or processes were adopted, stopped, or reverted.

# Requested behavior

Turn Luau from a one-shot scratchpad into a language that can author a playable
world and change behavior in an existing gamemode: scripts run when the world is
enabled, one shared script can target many matching objects, engine capabilities
are reviewed and owner-backed, server state is authoritative, client effects are
local, editing is fast and external, invalid edits keep the last-good script,
and the proof is visible in `events.jsonl`.

# Decision record (required for every source or config change)

## Change: one reviewed capability registry over a fixed-tick sandbox host

- Problem and observed evidence (run/issue link): before this change
  `LuauRuntime::execute` compiled and ran one expression with no bindings,
  lifecycle, scheduler, or reload (`src/luau/luau-runtime.cpp`). The audit in
  `issue-f671d8d149fd` and `issue-5534074d9309` found no gameplay bindings,
  persistent script lifecycle, fixed-tick scheduler, or external file watch.
- Options considered:
  1. Add a C++ feature per authored behavior - rejected because every script
     change would need a native rebuild, defeating the product goal.
  2. Run all scripts in one long-lived VM - rejected because one fault or
     host-safety failure would take down every script and the last-good
     revision could not stay active.
  3. One sandbox per script, a reviewed descriptor registry, a fixed-tick op
     phase, and per-context filtering - chosen.
- Why this option: it keeps the authoritative owners (physics, damage, NPC,
  interaction, audio, networking) as the only implementations, isolates script
  failure, allows server/client separation, and makes a script-only edit a
  bytecode compile rather than a C++ build.
- Falsifiable check (event or metric that proves it worked): a pinned run shows
  `luau.script.loaded`/`started`, `luau.world.part_spawned`,
  `luau.world.part_grabbed`/`thrown`, `impact.body_contact.applied` with
  `cut_created=true`, `luau.world.actor_damaged` for NPCs, and
  `luau.client.presentation` only in the client journal; an invalid edit emits
  `code_editor.live_reload.rejected` with file/line and the next script call
  still works; an external valid edit emits `luau.script.reloaded` with the
  exact new hash and `reload_latency_ms < 1000`.
- Rollback: remove the `serverTick`/`clientTick` calls and the new TU; the
  previous scratchpad behavior is unchanged.

## Change: readable project scripts plus bounded reload

- Problem and observed evidence: script source lived only in content-addressed
  blobs and `working/scripts.json`, so an external editor could not see a file
  and there was no external-change path.
- Options considered:
  1. Keep blobs only - rejected because external editing was a stated goal.
  2. Add a second writer that scans files - rejected because it splits project
     ownership and can bypass hash/path validation.
  3. `WorldProjectStore::writeWorkingScripts` also materializes
     `working/scripts/*.luau`; the host validates a changed file before asking
     the store to write it - chosen.
- Why this option: one writer, one revision, real files for VS Code and AI tools.
- Falsifiable check: an external save changes the on-disk hash, the store
  updates, and `luau.script.reloaded` `to_hash` equals `sha256(file)`.
- Rollback: delete the readable-file block; blobs remain canonical.

# Specification alignment

- `docs/specs/mods/luau-scripting.md` v1 contract (registry, lifecycle,
  scheduler, ops, diagnostics, external edits, measurement) and its decision log.
- `docs/specs/world-projects/world-projects.md` readable `working/scripts`.
- `docs/specs/creator-tools/code-editor.md` output/reload contract.
- `docs/architecture/naming/canonical-names.md` `impact.body_contact.applied`.
- `docs/specs/networking/presentation-authority-boundary.md`: server scripts
  request shared changes; client scripts only present locally.

# Exact implementation changes

- `src/luau/luau-script-host.{h,cpp}`: per-script `lua_State` with bounded
  allocator, safepoint interrupt, `luaL_sandbox`/`luaL_sandboxthread`, only safe
  libraries, chunk name `@scripts/<id>.luau`, capability dispatcher, fixed-tick
  server phase and client presentation phase, project polling, last-good reload,
  `luau_scripts`/`luau_reload`/`luau_demo`/`luau_project`/`luau_fire` commands.
- `src/physics/physical-entity.{h,cpp}`: `PartSpawnSpec` and `spawnPart`
  (shape triangles, density-derived mass, friction, restitution, damping,
  gravity, destructible record); authored mass re-applied after destructible
  init.
- `src/network/server-body-contact.cpp`: shared moving-part contact damage
  (actor hits through `applyActorDamage(PhysicalContact)`, part hits through
  `ImpactSystem::submit`), rate-limited per pair.
- `src/network/server-packet-chat.cpp`: admin-gated `luau_project` and
  `luau_fire` commands.
- Tick wiring: `src/game/server-runtime-module.cpp` (script phase before
  publish), `src/engine/engine-tick.cpp` (client presentation phase),
  `src/game/game-module.cpp` (VM shutdown).
- `src/worldproject/world-project-store.cpp`: readable script materialization.
- `src/terminal/crate-commands.cpp`: `crate_spawn` now uses `spawnPart`.
- `config/luau/capabilities.json`, `config/luau/mimita-api.luau`,
  `docs/specs/mods/luau-api-reference.md`, `devscripts/luau-api-docs.py`.

# Evidence

- Source audit and plan: issue `issue-5534074d9309` (plan append 2026-12-10).
- Builds (game DLL, root dev-loop):
  - generation 1165, `build-request-c71baebcac69`, published.
  - generation 1166, `build-request-e45ecf76786b`, published.
  - generation 1167, `build-request-97110c269a34`, published.
  - generation 1168, `build-request-e3d870dbc4db`, published.
  - generation 1169+, `build-request-92ed2514a1ca`, published (empty-bytecode
    rejection and failed-revision retry guard).
- Runtime runs (visible, pinned):
  - `20261210_032156`, generation 1166, mode `npc_waves`, map `npcwavesv2`.
  - `20261210_033446`, generation 1167, same mode/map.
  - `20261210_034416`, generation 1168, same mode/map (final behavior proof).
  - `20261210_035414`, generation 1169, same mode/map (invalid-edit retry guard).
- Journals:
  - `logs/2026-12-10/20261210_032156/{server-01,client-01}/events.jsonl`
  - `logs/2026-12-10/20261210_033446/{server-01,client-01}/events.jsonl`
  - `logs/2026-12-10/20261210_034416/{server-01,client-01}/events.jsonl`
  - `logs/2026-12-10/20261210_035414/{server-01,client-01}/events.jsonl`
- Measured behavior (generation 1168 run): authored density reached the owner
  (`luau.world.part_spawned` mass 2.0); `luau_fire interact` spawned a part;
  `luau_fire attack` produced `luau.world.part_grabbed` (part 13) and
  `luau.world.part_thrown` (20 m/s); `impact.body_contact.applied` damaged the
  player (80, health 20) and a part hit another part with `cut_created=true`;
  `luau.world.actor_damaged` drove NPC health from 72 to 58 through the one
  `npc-zap` script; `luau.client.presentation` appeared only in the client
  journal.
- Live reload (generation 1168): external valid save
  `fd72be...` -> `151c90...` in **130 ms**; `reload_latency_ms` samples on 1166
  were 6/29/43/123/138 ms. `since_reload_ms` first behavior event **2-5 ms**.
  An invalid edit was rejected with line 2, but it also exposed two defects:
  the store persisted the broken source and the reload retried every poll. Both
  are fixed in `build-request-92ed2514a1ca` (empty bytecode is rejected before
  persistence; a failed signature is remembered) and re-checked in FINAL_RUN.
  Final retest on 1169: exactly one `luau.script.failed` and one
  `code_editor.live_reload.rejected`, the last-good script still spawned parts
  on `luau_fire interact`, and the two `reload_latency_ms` samples were 4 and
  117 ms. The retest still showed that the **working copy persisted the broken
  source** before the runtime rejected it; the runtime stayed last-good but the
  store record is not preserved. That remains open (see gaps).
- Measurement report: `.dev/luau-proof-reload.json` (5 samples, min 6 ms,
  mean 63.4 ms, p50 43 ms, p95 135 ms, max 138 ms).

# Remaining gaps

- The starter project floor is 10x10 m, not the requested large floor, and the
  starter map has no starter actor. `src/mapeditor/map-editor-projects.cpp`
  `starterMapJson()` is the follow-up owner.
- External watching is a 100 ms bounded reconciliation scan, not
  `ReadDirectoryChangesW`; the spec names the scan as the fallback and the
  event-driven watcher as a follow-up.
- An invalid external edit still writes the broken source into the working copy
  before the runtime rejects it. The runtime keeps last-good and reports one
  bounded failure, but the project working copy is not preserved. First missing
  step: compile the candidate before `WorldProjectStore::writeWorkingScripts`
  and write only after a successful compile/load.
- A reload rebuilds the whole runtime's scripts instead of swapping only the
  changed script, so transient script state resets on edit.
- Project-script distribution to a remote dedicated server is not implemented;
  the proof uses a local host sharing one project root, and the server is told
  the project with `luau_project`.
- The demo NPC script applies 2 damage to every wave NPC; at wave scale it can
  exceed the 4 ms phase target (`luau.tick.budget_exceeded`), which is reported
  and rate-limited but not hidden.

# Validation

- `python devscripts/changelog.py --validate <this file>`
- `python devscripts/luau-api-docs.py` (16 capability entries generated)
- Build postmortems read for 1165/1166/1167/1168; no compile/link failure in the
  final two attempts.

# Human review still needed

- Visual review of the crate spawn/throw/drop sequence and the client
  notification on a visible client.
- Acceptance of the starter-world template and the mode choice (`npc_waves`
  instead of the RPG grasslands profile, which ships 0 NPCs).
