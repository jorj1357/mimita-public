# Map Editor objects, Play/Pause physics and surface materials proof

# Task

- Task ID: issue-1fde7fee00b1
- Session ID: opencode-editor-objects
- Owner: opencode-editor-objects
- Focus: Map Editor Add Object/Object Explorer, attachment hierarchy, rope workflow, Play/Pause, material properties/surface footsteps, shared command/Luau parity and pinned runtime proof
- Summary: Implemented shared editor object/child/rope/material/simulation operations, GUI menu/explorer/Play-Pause controls, real physical-entity rope simulation, configurable surface footsteps, Luau `editor.request` parity, and proved generation 1440 with a pinned scenario and negative control. Issue stays open for GUI input checks, shared-session authority/replication and human visual/audio acceptance.
- Status: implemented and runtime-proved for the pinned scenarios; human acceptance and shared-session items open
- Date, time, timezone: 2026-12-20T23:20:00Z
- Branch: current shared checkout branch (not committed)
- Base commit: current HEAD; working tree also contains unrelated pre-existing changes preserved untouched
- Final commit: none (uncommitted shared checkout work)

# Pre-existing changes

- Exact status output was heavily dirty before this session (devscripts, docs, launcher, shaders, other agents' source files). Those files were preserved.
- Files not created or modified by this session were not reverted or claimed. Temporary diagnostics were removed from `src/map/map-authored-geometry.cpp`, `src/game/server-policy-module.cpp` and `src/gamemode/map-config.cpp`; `config/maps/rl_arena.json` was restored from backup and is clean.
- A stale object cache layout issue was diagnosed after generation 1435; the shared full-rebuild request from `server-join-crash-fix` restored consistent object layouts before generation 1437+.

# Requested behavior

Right-click block -> Add Attachment/second attachment -> 20 m rope between endpoints -> anchor first/unanchor second -> Play advances falling/swinging physics -> Pause freezes the exact state -> edit while paused -> Resume continues without resetting unrelated bodies -> save/reopen preserves references; shared commands, Luau and GUI use the same owners; material properties and surface-specific footsteps are configurable; keep human visual/audio acceptance separate.

# Decision record (required for every source or config change)

## Change: reused typed attachment child records, shared physical constraint/physical-entity owners, and one editor request bridge

- Problem and observed evidence (run/issue link): issue-1fde7fee00b1; generation-1439 run `20261220_225339` showed command-level objects but `simulation.inspect` returned zero entities/constraints because the client editor tick did not call the authored runtime sync. Earlier generation-1437 run failed rope attachment endpoint validation and Luau access.
- Options considered:
  1. Visual-only rope and scripted kinematic fallback - rejected because it would not use the shared physical constraint owner or prove real physics.
  2. A second map-editor physics/state store - rejected because it would duplicate `PhysicalEntitySystem`/`ConstraintSystem` and violate one owner per concept.
  3. A new parallel attachment array or hardcoded material/sound table - rejected because existing `MapAttachment` persistence and `config/materials.json` already own those data and must remain backward-compatible/hot-reloadable.
  4. Store typed child nodes in `MapAttachment`, route world/child/rope/material/pause operations through the existing `editor` bridge and Luau `editor.request`, sync dynamic authored bodies through client editor tick and keep pause in the shared physical fixed-step gate - **chosen**.
- Why this option: one validated command path serves console, external agent, Luau and GUI; existing saved `attachments` format remains compatible; shared physical entities/constraint solver own motion; material sound selection is data-driven through `config/materials.json`.
- Falsifiable check (event or metric that proves it worked): pinned generation-1440 run `20261220_231454` must show `editor.runtime.spawned` with entity_count=1/constraint_count=1, moving/paused/resumed entity poses with exact frozen paused pose and tick, `editor.rope.sample` taut/within-limit with 20 m rope, persisted rope after reopen, Luau success, and the negative-control copy must fail only the deliberately changed assertion.
- Rollback: revert this session's listed source/config/doc file changes and restore generation/artifact from `build/game/generation-1440/`; do not revert unrelated worktree changes.

## Change: client editor tick runs authored runtime sync and rope anchors use attachment-local frames

- Problem and observed evidence (run/issue link): run `20261220_231244` on generation 1439 passed 24 flag assertions but `simulation.inspect` had zero entities and zero constraints; client `engineTickCombat` never called `MimitaEditor::tickAuthoredPhysicsRuntime`. Rebuilding constraints from authored block positions after a paused edit would also shift a moved body's rope anchor.
- Options considered:
  1. Only call runtime sync on the dedicated server - rejected because the editable project map lives in the client editor session in this workflow, leaving client Play with no bodies.
  2. Rebuild/teleport bodies on every revision - rejected because it resets unrelated body pose/velocity and violates the resume-without-reset requirement.
  3. Call `tickAuthoredPhysicsRuntime` from the client editor tick before `advanceKinematics`, preserve surviving bodies, resolve endpoint offsets in block-local frames, and switch static preview geometry off on Play - **chosen**.
- Why this option: editor Play operates on the same editable world and shared physical owner without a duplicate solver; unrelated bodies retain pose/velocity while paused edits only rebuild constraints around local anchors.
- Falsifiable check (event or metric that proves it worked): generation-1440 run `20261220_231454` shows entity motion while unpaused, identical entity array and physics tick across paused inspections after `paused_bool` creation, motion after resume, rope taut samples with endpoint distance max 20.018 m and excess max 0.018 m, and no process crash.
- Rollback: remove the client editor tick call and local-frame anchor changes; revert `map-editor.cpp` Play preview toggle. Generation 1439 remains a prior artifact if needed.

# Specification alignment

- Current specification paths: `docs/specs/entity-editor/entity-editor.md` (R-MAP-EDITOR-AGENT-01/02/03, R-MAP-EDITOR-SIM-01, R-MAP-EDITOR-MATERIAL-01 and Add Object/explorer rules), `docs/specs/creators/materials-and-surface-sounds.md`, `docs/handoffs/2026-12-20-map-editor-objects-play-materials.md`.
- Exact requirements: shared validated operations; typed child hierarchy with cycle rejection and persistence; attachment/block rope endpoints with 20 m length validation and real constraint motion; Play/Pause gate freezing physics while editing/saving continue; material density/friction/restitution/mass persistence; configurable surface/asset mapping through one footstep owner; keep human acceptance separate.
- Why the change follows the specification: decision logs and rule/event updates were added to the two specs; tests/observations use the specified events `editor.runtime.spawned`, `editor.rope.sample`, `map-editor.simulation.paused/playing`, `editor.request.completed/rejected`, and `luau.runtime.execution.succeeded`.
- Conflicts or decisions: this proof covers the local editor acceptance scenario; replicated shared-session pause/host authority, GUI pointer/keyboard interaction assertions, and human listening/visual acceptance remain explicitly open on the issue.

# Exact implementation changes

## File: `src/editor/creative-authoring.h` / `src/editor/creative-authoring.cpp`

- Added shared editor request operations `world.create_child`, `world.transform`, `world.parent`, `world.unparent`, `world.rope_set`, `world.material_set`, `world.anchor`, `simulation.play/pause/inspect`, `evidence.read`, `project.reopen` and `tickAuthoredPhysicsRuntime`.
- Added client/server authored runtime sync for unanchored boxes/spheres, constraint creation from attachment-local offsets, surviving-body pose preservation across revisions, and bounded `editor.runtime.spawned` / `editor.rope.sample` evidence.
- Fixed stale rope endpoint validation to accept attachment IDs via `MapConfigRegistry::createRope`; material result events include `field`; `lastEditorResultJson` supports synchronous Luau calls.

## File: `src/engine/engine-tick-combat.cpp`

- Calls `MimitaEditor::tickAuthoredPhysicsRuntime(g_clientSimulationTick)` before client `advanceKinematics` while Map Editor is active so Play/Pause acts on real authored entities in the editable project.

## File: `src/mapeditor/map-editor.h` / `.cpp` / `map-editor-commands.cpp`

- Extended context Add Object/explorer: grouped searchable 15-tick-hover/click menu, expandable tree, attachment/value/rope creation and selection, property material controls, Play/Pause controls/commands, transform/parent/unparent/rope/material helpers and undo/redo integration.
- On Play, toggles authored physics preview geometry off for unanchored blocks so dynamic owners replace static preview; Pause preserves the frozen owner state.
- Added command/Luau-compatible child/rope/material/pause operations and validation errors (missing endpoints, bad length, parent cycle, unknown material property).

## File: `src/gamemode/map-config.h` / `src/gamemode/map-config.cpp`

- Added per-block material fields (`density`, `massOverride`, `friction`, `restitution`) and typed `MapAttachment` child fields/local transform/value; changed block parsing to pre-sized indexed writes to avoid reallocation during parsing.
- Extended rope creation to accept attachment or block endpoints; persists/loads attachments, children and ropes through the existing map JSON schema.

## File: `src/config/material-config.cpp`, `config/materials.json`, `src/impact/impact-event.h`, `src/audio/audio.h` / `audio.cpp`, `src/entities/player.cpp`, `src/network/multiplayer-interpolation.cpp`

- Extended material config with friction/restitution and configurable surface/walk sound mapping (grass -> `grass.mp3`, metal/steel -> `metal.mp3`, wood/plastic -> `woodplastic.mp3`) without C++ rebuild.
- Added one shared `playSurfaceFootstep` selector/event owner used by local players, remote players and NPCs, with unknown-surface fallback and bounded single event per step.

## File: `src/physics/physical-entity.cpp`, `src/editor/authored-physics-preview.h`, `src/map/map-authored-geometry.cpp`

- Added shared `MimitaEditor::simulationPaused()` gate at the start of `PhysicalEntitySystem::advanceKinematics` freezing fixed physics including falling bodies and constraints while networking/editor/chat/saving continue.
- Dynamic Play preview skips static copies of unanchored authored blocks so physical-entity owners are not ghosted or double-collided.

## File: `src/luau/luau-script-host.cpp`, `src/luau/luau-runtime.cpp`

- Added discoverable `mimita.editor.request` capability-checked binding in host API and registered `editor.request` in the `luau_eval` runtime with JSON/table structured result conversion through the same editor bridge.
- `luau_eval` proof script inspected `rope_20m` length 20 and `simulation.inspect.paused` successfully.

## File: `docs/specs/entity-editor/entity-editor.md`, `docs/specs/creators/materials-and-surface-sounds.md`, `devscripts/scenarios/map_editor_objects_play_proof_v1.json`

- Updated decision/rule contracts and added the pinned proof scenario with 24 assertions plus four framebuffer screenshot captures.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/editor/creative-authoring.h` | absent | shared editor bridge/runtime header | command/Luau parity owner | remove file |
| `src/editor/creative-authoring.cpp` | absent | shared editor bridge/runtime implementation | single validated commands and real authored runtime sync | remove file |
| `src/editor/authored-physics-preview.h` | absent | preview/pause gate helper header | shared pause/static-preview state | remove file |
| `src/engine/engine-tick-combat.cpp` | no authored tick | client editor tick calls authored runtime sync before physics | fixes zero-entity Play proof | revert diff |
| `src/mapeditor/map-editor.h` | base editor interface | object/child/rope/material/pause API additions | GUI/command/shared operations | revert diff |
| `src/mapeditor/map-editor.cpp` | fixed context menu/editor | grouped explorer/menu, hierarchy, rope/material/Play-Pause operations | in-game editor workflow and parity | revert diff |
| `src/mapeditor/map-editor-commands.cpp` | base map-editor commands | child/rope/material/simulation commands and validation | console/agent/Luau parity | revert diff |
| `src/gamemode/map-config.h` | old authored structs | material fields and typed attachment child fields | persistence/typed hierarchy/material ownership | revert diff |
| `src/gamemode/map-config.cpp` | old parser/rope endpoints | pre-sized block parse, material/child serialization, attachment rope endpoints | preserve schema and validate endpoints | revert diff |
| `src/map/map-authored-geometry.cpp` | always static preview | skips unanchored static preview during Play | avoid ghost/double bodies | revert diff |
| `src/physics/physical-entity.cpp` | always advanced fixed step | shared pause gate skips integration/solve while paused | exact freeze while editor/network continue | revert diff |
| `src/config/material-config.cpp` | density-only surface config | friction/restitution/surface walk sound fields | configurable material behavior | revert diff |
| `config/materials.json` | base presets | friction/restitution and surface asset mappings | data-driven surface footsteps | revert diff |
| `src/impact/impact-event.h` | base impact metadata | material/surface metadata additions | carry actual supporting material identity | revert diff |
| `src/audio/audio.h` | base audio API | surface footstep selector declaration | one sound selector owner | revert diff |
| `src/audio/audio.cpp` | generic walk playback only | shared `playSurfaceFootstep` with bounded fallback and event | surface-specific configured footsteps | revert diff |
| `src/entities/player.cpp` | generic local footstep call | uses shared surface footstep owner | local/remote/NPC parity | revert diff |
| `src/network/multiplayer-interpolation.cpp` | generic remote footstep call | uses shared surface footstep owner | remote action parity | revert diff |
| `src/luau/luau-script-host.cpp` | no editor API binding | capability-checked `editor.request` API registration | Luau capability/parity | revert diff |
| `src/luau/luau-runtime.cpp` | only creative/UI bindings | `editor.request` wrapper over shared bridge | `luau_eval` editor access | revert diff |
| `docs/specs/entity-editor/entity-editor.md` | partial editor rules | object/child/rope/Play-Pause/material rule contract + decisions | durable specification trace | revert diff |
| `docs/specs/creators/materials-and-surface-sounds.md` | missing surface mapping rule | configurable material/surface sound rule + decision | durable material/sound specification | revert diff |
| `devscripts/scenarios/map_editor_objects_play_proof_v1.json` | absent | 34-step, 24-assertion proof scenario with screenshots | reproducible pinned proof | remove file |
| `docs/changelog/2026-12-20-map-editor-objects-play-proof.md` | absent | this final changelog | session record | remove file |

# Contract / ABI changes

- No new network packet/schema was invented. Existing `editor` request schema was extended with world/child/rope/material/pause operations; existing map JSON attachments array carries typed child nodes and block material fields were added with backward-compatible defaults.
- Compatibility: existing block/rope/attachment JSON parses with defaults; existing `world.connect` block-id endpoints remain accepted alongside attachment ids.
- Reverse: revert listed source/config changes; restore prior map project data from backup if desired.

# State / schema changes

- Domain: authored map JSON (`AuthoredBlock`, `MapAttachment`, `AuthoredRope`), world-project saved versions and `config/materials.json`.
- Old schema: blocks with position/size/density and generic attachment records with no typed child/value.
- New schema: added block density/massOverride/friction/restitution fields and typed attachment `type`/local transform/value; ropes may reference attachment IDs. Defaults preserve old files.
- Migration: read-time defaults; save/reopen proof persists through `WorldProjectStore`.
- Reverse: restore old source generation and project version; old maps without new fields remain readable.

# Deleted paths

- None.

# Diagnostics

- Owner/category: `editor.runtime.spawned`, `editor.rope.sample`, `editor.request.completed/rejected`, `map-editor.simulation.paused/playing`, `surface.sound.played`, Luau runtime events in `StructuredLogger` General/World categories.
- Input: authored runtime revision, rope endpoint positions, pause flag, editor request envelope, supporting material surface.
- Decision: emit structured bounded evidence with stable request/project/rope/entity ids and validation reasons; no temporary `[DIAG]` stderr prints remain.
- Output: journal events listed above; runtime proof uses these events and persisted scenario assertion results.
- Failure or rejection reason: explicit structured reasons (`rope endpoint does not exist`, `rope length must be a finite positive number of metres`, `parent_cycle`, `no_project_open`, etc.).
- Rate limiting: rope sample cadence is 6 ticks near sync then 60 ticks later; note duplicate per-render-frame samples were observed in the proof journal, a minor follow-up cleanup candidate (not a behavioral failure).

# Validation

- Focused skill paths and results: no skill invoked; followed root dev-loop build approval, coordinator, router/spec rules, issue evidence.
- Build status: **published** generation 1440, request `build-request-630822b7ecf8`, attempt `game-dll-20261220T231009036368Z-bda08e`; 4 compiled / 787 skipped, no errors, 128.0s vs 300s budget; DLL `build/game/generation-1440/game-g1440.dll` SHA-256 `d7e31d97a6cacc166a245afe2b50e1fc1b5fe5f0045b9b580feecc30c3743d8d`.
- Runtime evidence: run `20261220_231454`, scenario `map_editor_objects_play_proof_v1`, **PASS 24/24**, execution_complete=true, no crash, both instances verified generation 1440.
- Negative control: run `20261220_231606` copy with `A-ROPE` expected length changed to 21.0, **FAIL** with only `A-ROPE` failed (23/24 passed), execution_complete=true; temp file removed, original unchanged.
- Build postmortem: `.dev/build-timings/game-dll-20261220T231009036368Z-bda08e.json`; compile 75.4s dominant, slowest `map-editor.cpp` 40.3s, object scan 17.3s, max TU queue wait 33.8s, peak CPU 100%, min free RAM 1676 MB; recorded in issue discussion.
- Output files: scenario result JSON, measurement JSON, four PNG screenshots, journals under `logs/2026-12-20/20261220_231454/`.
- Changelog validation: `python devscripts/changelog.py --validate docs/changelog/2026-12-20-map-editor-objects-play-proof.md` (run after writing; must pass).

# Measured evidence

- Before values (generation 1439, run `20261220_231244`): command assertions passed but `simulation.inspect` reported entity_count 0/constraint_count 0; no real falling/swing body.
- After values (generation 1440, run `20261220_231454`): `editor.runtime.spawned` entity_count=1/constraint_count=1; falling_block mass 8000 kg; moving tick 2242 position `[-5.6375,-0.0009,10.7941]`, velocity `[13.0102,0.0008,-3.1067]`; paused tick 2401 position `[8.3388,0.0010,11.7603]`; after paused child edit map_revision 14->15 the full entities array, position, velocity and physics_tick 2401 are identical (A-PAUSED-FROZEN); resumed tick 2614 position `[-7.6034,-0.0010,11.4490]`, velocity `[4.1576,-0.0002,-1.0784]`; rope endpoint distance min 15.263/max 20.018 m, excess max 0.018 m, taut=true/within_limit=true, paused rope samples present; save version `0bfaff99...` map hash `b730159b...`, reopen map_revision 17 preserves `rope_20m`; Luau editor script succeeded with 3 safepoints; no process.crash.
- Timestamps: build published 2026-12-20T23:12:19Z; runtime proof run started ~23:14:54Z; negative control run ~23:16:06Z.
- Tick/frame/network measurements: client physics ticks above; rope samples 1092 rows, measurement report path noted below. Shared-session network replication/pause authority not proven in this run.

# Regression review

- Regression entry appended: no
- Why this is or is not a confirmed regression: this is feature/proof work; cache layout stale-object fault was an infrastructure regression already tracked by the existing link-lost-TU regression and shared rebuild, not a new durable feature regression. One minor follow-up candidate: duplicate rope sample events per render frame at same tick.
- Related regression paths: `docs/regressions/dev-loop/game-dll-link-loses-translation-units-REG-2026-11-27.md`.

# Human acceptance

- Visual review: screenshots captured under `logs/2026-12-20/20261220_231454/client-01/screenshots/` (rope ready, playing, paused, reopened); human visual review not claimed and remains open.
- Gameplay review: automated command/Luau/physics proof passed; GUI pointer/keyboard interaction acceptance (15-tick hover/click/search/100-child/F-focus/undo) and live human gameplay review remain open.
- Multiplayer review: shared-session host permission, replicated pause state and two-client chat/file transfer remain unproven/open.
- Still unverified: audible surface footstep listening/fallback audio review, human GUI interaction visual acceptance, shared-session authority replication; issue remains open.

# Agent handoff context

- Owner: opencode-editor-objects
- Focus: generation 1440 proof is complete for local editor command/Luau rope/Play-Pause/material/save-reopen workflow.
- Files to check: scenario `devscripts/scenarios/map_editor_objects_play_proof_v1.json`; runtime proof artifacts under `logs/2026-12-20/20261220_231454/`; issue `issue-1fde7fee00b1` discussion.
- What another agent should not redo: do not rebuild generation 1440 or rerun the same proof unless changing source; do not overwrite pre-existing dirty worktree changes; do not claim human visual/audio or shared-session multiplayer acceptance.
- Next exact step: perform independent human GUI/audio review and add any missing shared-session pause replication/authority proof; optionally clean duplicate rope-sample cadence follow-up in a separate scoped change.

# Automatic evidence

- Branch/base/final: current shared checkout; uncommitted; base HEAD unchanged
- Git status: dirty with unrelated pre-existing changes plus this session's listed files
- Diff stat: 19 tracked files changed (+2013/-128) plus untracked editor/scenario files (see captured state below)
- Build identity: request `build-request-630822b7ecf8`, attempt `game-dll-20261220T231009036368Z-bda08e`
- Generation: 1440
- Artifact: `build/game/generation-1440/game-g1440.dll` SHA-256 `d7e31d97a6cacc166a245afe2b50e1fc1b5fe5f0045b9b580feecc30c3743d8d`
- Journal path: `logs/2026-12-20/20261220_231454/client-01/events.jsonl`, `logs/2026-12-20/20261220_231454/server-01/events.jsonl`, `logs/2026-12-20/20261220_231454/dev-loop/events.jsonl`
- Scenario result: `logs/2026-12-20/20261220_231454/scenario-results/map_editor_objects_play_proof_v1-scenario-map_editor_objects_play_proof_v1-27cf1820.json`
- Measurements: `logs/2026-12-20/20261220_231454/scenario-results/map_editor_objects_play_proof_v1-measurements.json`
- Negative control result: `logs/2026-12-20/20261220_231606/scenario-results/map_editor_objects_play_proof_negative_probe-scenario-map_editor_objects_play_proof_negative_probe-4aaba79f.json`
- Session ID: opencode-editor-objects

# How to reverse

- Uncommitted source file: `git checkout -- <file>` for tracked modified files; remove untracked new files listed above only if intentionally discarding this session's work.
- Deleted file: none from this session.
- Committed change: not committed; no revert needed.
- Generated file: rerun scenario/build generators or restore prior generation artifact from backup; preserve unrelated worktree changes.
- ABI/state/schema change: restore prior saved project version/working map backup and older DLL generation; old maps with default fields remain compatible.

# Related feature record

- Feature path: `docs/specs/entity-editor/entity-editor.md`, `docs/specs/creators/materials-and-surface-sounds.md`, `docs/handoffs/2026-12-20-map-editor-objects-play-materials.md`
- Issue: `issue-1fde7fee00b1` (remains open for human visual/audio and shared-session acceptance)
