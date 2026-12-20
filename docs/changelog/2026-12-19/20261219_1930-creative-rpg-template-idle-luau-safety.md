# Creative RPG continuation: authored NPC templates/idle animation and Luau script safety

- Session ID: work-7f9905949e17
- Owner: creative-rpg-perf-fix
- Status: authored NPC idle animation + template update modes and Luau script safety proven on generation 1399; remaining handoff slices (continuous Play/Pause authoring, two-client collaboration, RPG reward/profile/inventory persistence, final combined RPG acceptance) remain open
- Issue: issue-565902eed8a7 (parent issue-7fa82d2dcce5); preserves gen-1392 crash-fix baseline (issue-3d8e64aefe02)

# Decision record

## Change 1: Authored NPC templates and idle animation use existing map/actor/animation owners

- Problem and observed evidence: the creative RPG handoff required authored NPC templates with editable fields, explicit update modes (live existing instances vs newly spawned only), multiple distinct NPC instances from one template, and an authored idle animation clip that survives save/reopen. The earlier gen-1392 crash baseline had proven only generic script-spawned NPC dialogue. Iterations on generation 1393–1398 exposed the concrete owner gaps: `run 20261219_171918` showed template appearance revision updates worked but server NPC adoption overwrote random avatars/behavior; `run 20261219_172719` showed sandbox mode profile sync (`npc.profile-applied` `nervousbad`) overwrote idle behavior; `run 20261219_184820` showed avatars preserved and `npc.actor-state` still chose Patrol because the hot `npc-behavior-module.cpp` overrode host state and the Luau spawn path did not propagate `behavior.aggression` into `tuning.aggression`; `run 20261219_190734` showed the module held Idle (`npc.actor-state state=0`) and `anim.override.applied` fired for contact-actor poses, but `anim.npc.ticklocked` was absent because server physical-contact pose proxies had `Player::isNpcActor=false`.
- Options considered
  1. Add a parallel NPC template store and NPC-only animation replication (rejected: duplicates `MapConfigRegistry` map document, actor spawn, and `AvatarAnimationRegistry`/`AnimationOverrideRegistry` owners).
  2. Silently mutate all existing live actors on every template edit (rejected: violates explicit live-edit control and would break pinned spawn revisions; chosen policy is `future` default, `existing` opt-in).
  3. Replace the hot behavior module decision path or hard-code actor IDs (rejected: violates shared NPC behavior owner and reusable template semantics).
  4. Extend existing `NpcPreset`/`MapConfigRegistry` fields with persisted `revision` and `update_mode`, mirror template data/bindings thread-safely in `src/npc/npc-template-runtime.*`, spawn/bind through `api_actor_spawn`, apply `existing` revisions in `simulateSharedNpcs`, preserve template-bound behavior through adoption/respawn/mode sync, make zero-aggression profiles hold Idle in the existing behavior module, and mark NPC-backed server contact-actor poses with `isNpcActor` so the shared animation owner emits NPC tick-lock evidence. Chosen: smallest change that preserves one map document, existing actor/system owners, existing animation override registry/editor commands, existing hot module, and existing server contact pose path.
- Why this option: map ownership stays in `MapConfigRegistry`, live actor state/health/IDs remain owned by `NpcSystem`/`Npc`, idle clip overrides stay in `config/animations/overrides/` through the existing animation editor commands, and the `idle` behavior profile's zero aggression naturally maps to stationary `NpcState::Idle` without a new animation subsystem.
- Falsifiable check: pinned scenarios (`rpg_creator_slice6_template_idle_anim_v1` and `rpg_creator_slice6_template_reopen_v1`) on gen 1399 must show template create/update revisions 1–5, two distinct initial actor IDs 100/101 and third actor 102, existing-mode update preserving IDs 100/101 at rev 3, future-mode new spawn at rev 5, dialogue, `anim.editor.override.saved`, `anim.override.loaded` (reopen), `anim.override.applied`, and `anim.npc.ticklocked` with avatar `abusiveboy`/clip `mimita_sizing_6_idle_003` at speed 0, both before and after fresh-process reopen with no denied/authority/crash events. Result: `20261219_192359` PASS 23/23 and `20261219_192443` PASS 14/14 (proofs `task-proof-c96337d10a6d`, `task-proof-14e5582b0d9c` verified `proven`).
- Rollback: remove `NpcPreset.revision`/`updateMode` and the `npc_template` command/runtime mirror/bindings, drop `isNpcActor` assignment in `server-physical-contact-actors.cpp` and the zero-aggression branch in `npc-behavior-module.cpp`; old map files load with defaults (`revision=1`, `update_mode=future`), and the authored override JSON file can be removed independently.

## Change 2: Luau script safety uses compiler locations and per-script quarantine events

- Problem and observed evidence: the handoff required malformed-reload line/column/reason, last-valid script preservation, memory quota, infinite-loop quarantine, and no server starvation. Existing compile paths called `Luau::compile`, which returns an encoded error blob instead of throwing location details, and budget/memory stops emitted only a generic `luau.script.failed`; runtime errors also lacked column metadata.
- Options considered
  1. Regex/source scanning to estimate line/column (rejected: fragile around comments/strings and would misreport malformed input).
  2. Shut down the whole runtime/project on a bad script (rejected: starves peer scripts and drops last-valid state).
  3. Silent allocator failure with no event (rejected: masks quota offenders and leaves only generic errors).
  4. Use `Luau::compileOrThrow` with `Luau::BytecodeBuilder` to capture `ParseError`/`CompileError` line and column and emit `luau.script.failed` plus `code_editor.live_reload.rejected`; keep per-script last-valid VMs; add bounded `luau.tick.budget_exceeded` and `luau.memory.cap_exceeded` quarantine events for the offending script only. Chosen.
- Why this option: diagnostics use the compiler's own `Location`, quarantine is per-script with `quarantined=true`, peers keep ticking, and external file validation uses the same compile helper.
- Falsifiable check: pinned `rpg_script_safety_v1` on gen 1397 DLL + known-good EXE must reject malformed guard at line 4 column 16, preserve guard's prior VM and peer ticks, quarantine `spin` on execution budget and `leak` on memory cap, keep peer tick announcements after both quarantines, and emit no denied/authority/crash events. Result: run `20261219_185532` PASS 22/22; proof `task-proof-107e025b9fda` verified `proven`.
- Rollback: restore `Luau::compile` compile path and remove budget/memory event emission; last-valid reload behavior and external-file rejection remain compatible with the prior generic `luau.script.failed` event.

# Specification alignment

- `docs/specs/entity-editor/entity-editor.md`: added `R-NPC-TEMPLATE-UPDATE-01` and `R-NPC-IDLE-ANIM-01` good/bad events, update-mode decision log, zero-aggression idle/contact-pose tick-lock rule.
- `docs/specs/animations/animations.md`: added authored NPC idle animation evidence/decision note for `R-NPC-IDLE-ANIM-01`.
- `docs/specs/mods/luau-scripting.md`: added 2026-12-19 decision log for `R-LUAU-EDIT-01` compile line/column diagnostics and quarantine events.
- `config/hot-reload/packet-ledger.json` and `src/host/generated/packet-registry-v1.h`: regenerated line references after `luau-script-host.cpp` edits; `packet_registry_codegen.py --check` passes (`ok packets=89`).

# Implementation

- `src/gamemode/map-config.h/.cpp`: `NpcPreset` persisted `revision=1` and `update_mode="future"` fields in map JSON.
- `src/gamemode/map-edit-applier.h/.cpp`: `Animation=18` / `UpdateMode=19` NpcPreset properties; every accepted NpcPreset write increments revision and upserts the runtime mirror.
- `src/npc/npc-template-runtime.h/.cpp` (new): thread-safe template mirror and actor-binding registry.
- `src/mapeditor/world-edit-commands.cpp`: new `npc_template` terminal command (`create`, `set`, `list`, `show`) with `npc.template.created`/`npc.template.updated` events.
- `src/mapeditor/map-editor.cpp`: playtest syncs authored templates into the runtime mirror.
- `src/luau/luau-script-host.cpp`: template lookup/binding in `api_actor_spawn`/`api_actor_remove`; template fields on `luau.actor.spawn` and `npc.template.spawned`; propagate behavior aggression into `tuning.aggression`; `compileLuauSource` using `compileOrThrow`/`BytecodeBuilder`, line/column extraction, per-script execution-budget/memory-cap flags and quarantine events.
- `src/network/server-npcs.cpp`: `syncAuthoredNpcTemplates` applies `existing`-mode revisions to live actors and emits `npc.template.applied`; template-bound actors keep appearance/movement and scripted idle behavior through adoption/respawn/mode-profile sync.
- `src/npc/npc-state-machine.cpp`: zero-aggression profile holds `NpcState::Idle`.
- `src/npc/npc-behavior-module.cpp`: `decideActorState` keeps zero-aggression profiles in Idle with zero attack/movement input.
- `src/network/server-physical-contact-actors.cpp`: NPC-backed contact pose proxies set `pose.isNpcActor` so `Player::updateProceduralAnimation` runs the existing NPC tick-locked clip path and evidence.
- `src/entities/player-animation.cpp`: bounded 250 ms `anim.override.applied` evidence for sampled override poses.
- `config/animations/overrides/abusiveboy/mimita_sizing_6_idle_003.json`: authored override asset saved through the existing animation editor command (`anim_play`, `anim_part`, `anim_scrub`, `anim_nudge`, `anim_key`, `anim_save`).
- `devscripts/scenarios/rpg_creator_slice6_template_idle_anim_v1.json`, `rpg_creator_slice6_template_reopen_v1.json`, `rpg_script_safety_v1.json`: pinned scenarios used for proof.
- `docs/evidence/creative-rpg/slice6-template-idle-anim-20261219.md`, `luau-safety-20261219.md`, and measurement extracts `measure-20261219_192359.md`, `measure-20261219_192443.md`, `measure-20261219_185532.md`.

# Evidence

Build evidence (separate from runtime proof):
- Generation 1399 published from build request `e394f15254be` / attempt `game-dll-20261219T192024986153Z-38d077`: total 137.875 s, compile 84.328 s, link 6.859 s, 7 compiled / 781 skipped; `server-physical-contact-actors.cpp` compiled 22.01 s; postmortem `.dev/build-timings/game-dll-20261219T192024986153Z-38d077.json`. `server-physical-contact-actors.cpp` in `changed_sources`; `luau-script-host.cpp` and `npc-behavior-module.cpp` compiled in the preceding gen-1398/1397 shared trains. `packet_registry_codegen.py --check` passed before the build.
- Generation 1398 published from `game-dll-20261219T190040765083Z-ab1643` (total 186.579 s; `luau-script-host.cpp` 90.485 s, `npc-behavior-module.cpp` 7.813 s).
- Gen 1397 `game-dll-20261219T183500666958Z-12ed63` compiled `luau-script-host.cpp` (43.009 s) and shipped the safety diagnostics; `game-g1397.dll` sha256 `b2934e83bfb1451dc08f1d7bcde9355c5c86b1514bf3f465ae6b26859fbefecd`.

Runtime evidence:
- `20261219_192359`: `rpg_creator_slice6_template_idle_anim_v1` PASS 23/23 on gen 1399 DLL sha256 `c9bf38a67577189fc12cc986899d674df7a3578afedc957467e60ce21c2a7a22` + pinned EXE `f6f5e1f9d7f69d1917fe7fa200e67431abfd52b392f2b4d6648ad5d0f9fbe06f`; `anim.override.applied` 82, `anim.npc.ticklocked` 74 total (54 idle-clip samples at avatar `abusiveboy`/clip `mimita_sizing_6_idle_003`, e.g. tick 251 speed 0.0), template revisions 1–5 and actor IDs 100/101/102, dialogue, clean return. Proof `task-proof-c96337d10a6d` proven.
- `20261219_192443`: `rpg_creator_slice6_template_reopen_v1` PASS 14/14 fresh-process reopen of saved `rpg_template_probe`; 3 template spawns rev 5, `anim.override.loaded` 1, `anim.override.applied` 43, `anim.npc.ticklocked` 41 (21 idle clips; last tick 632 speed 0.0), dialogue, returned, no crash. Proof `task-proof-14e5582b0d9c` proven.
- `20261219_185532`: `rpg_script_safety_v1` PASS 22/22 on gen 1397 DLL sha256 `b2934e83bfb1451dc08f1d7bcde9355c5c86b1514bf3f465ae6b26859fbefecd` + same pinned EXE. Malformed guard rejection `line:"4"`, `column:"16"`, `reason:"compile_error"` at tick 581; prior guard + peer responses at tick 749; `spin` budget quarantine tick 892 (`elapsed_ms:2.0`, `safepoint_cap:250000`, `quarantined:true`); `leak` memory quarantine tick 1095 (`elapsed_ms:8.0`, `bytes:15055960`, `cap_bytes:16777216`, `requested_bytes:2097152`, `quarantined:true`); peer tick announcements every 60 ticks through tick 1439; final interaction tick 1350; no denied/authority/crash. Proof `task-proof-107e025b9fda` proven.
- Iteration/calibration runs retained and explicitly not final proof: `20261219_171918`, `20261219_172719`, `20261219_184820` (21/23), `20261219_190734` (22/23), `20261219_185158` (INCONCLUSIVE; interned repeated strings and Verbose log filter), `20261219_184514` (BLOCKED; new 18:23 EXE artifact no client packets), `20261219_190356` (post-build launch verification not used as proof). The known-good EXE pin avoids the new artifact's normal-launch regression while loading the published game DLL.

# Remaining work and unresolved gaps

- Continuous Play/Pause authoring semantics (pause scope, transient state/rollback, permissions, editing while playing/paused, pause-preserving chat/file transfer) are not implemented or proven.
- Two-client live collaboration (accepted/rejected edits, conflict window/authoring resolution, author-scoped undo, reconnect convergence, host authority) is not implemented or proven.
- RPG reward dedupe, profile/inventory persistence across reconnect/restart, world-lineage scope, and no offline/account-wide fallback remain unproven.
- Final combined RPG acceptance (create village → script healing pool → create NPC → play with another client → earn reward → save → restart → reopen → verify inventory/world) remains unproven; keep `rpg-final-acceptance-proof` and parent milestone open.
- Human visual/Gate 2 acceptance is not claimed; isolated visible runs had no human screenshots/review. Keep unrelated dirty work and other agents' processes intact.
