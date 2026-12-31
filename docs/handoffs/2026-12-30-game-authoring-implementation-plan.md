# MiMITA complete-game authoring — ordered implementation plan

Date: 2026-12-30
Parent issue: `issue-df8a47013261` (end-to-end creator workflows)
Architecture parent: `issue-495b31431059` (Lua-first architecture)
End-to-end acceptance experience: Team Deathmatch (`issue-734b62c71cd1`, spec `docs/specs/gamemodes/luau-authored-teamdeathmatch.md`)
Baseline: generation 1720; latest TDM runtime proof generation 1718. All statuses below are from read-only source/issue/evidence investigation; nothing is marked complete from source or compilation.

> Plan-mode note: this file lives in the plan directory because Plan mode is read-only for the repository. The durable record still has to be written to the repository issues/specs/evidence and the issue time ledger in the first implementation agent activation.

## Rules for every task

1. Reuse the existing owner named below. Do not create a second object store, physics engine, editor mutation path, script host, or mode framework without disproving the existing owner in the issue.
2. Spec-first for cross-owner work: update the named spec and rule IDs (good/bad events, numeric tolerances, failure cases) before code. Record decisions in the spec Decision log.
3. Builds only through the root dev-loop under `AGENTS.md` gate 0 (build note, approved build request, delegation of long build wait, postmortem). No direct compiler invocation.
4. A task is complete only when the named **in-game demonstration** has been observed in a pinned isolated run on the stated build/generation, with:
   - run ID, build attempt/generation, executable/DLL hash, script hash, map/project ID;
   - client/server instance, tick, expected/observed state, event IDs, journal path;
   - screenshot or frame sequence where visual;
   - negative-case evidence (rejection must leave state unchanged);
   - evidence recorded in the issue/proof ledger and separate labels for source, build, runtime, and human acceptance.
5. Source present or a green build is never runtime proof. Human visual acceptance (Gate 2) is separate and must be recorded by a named human.
6. Record active, wait, build, run and proof time in the existing coordinator ledger; create build-friction issues for avoidable waits.
7. Preserve unrelated agent work; use edit leases and liveness rules. Do not stop other agents' processes.

## Current capability status (summary)

### Runtime-proven (historical pinned runs; re-verify on current generation in Task 0.1)
- Primitive-part actor MVP (gen 1760, EXE artifact 2026-12-31T07-40-12.041170Z, DLL SHA-256 16e07918...a8dc8): Play Test `map_editor_actor_primitive_v1` PASS 27/27 run `20261231_190242` (spawn/edit/reject/preview/pick/save/reopen, Play Test NPC rig, Luau claim/pose negatives, raycast torso/head hits, player-walk deflection, screenshots); two-client run `20261231_190212` errors=[] with both clients binding/rendering the 6-part primitive actor, no avatar fallback, steady-state angular rate 365/373 deg/s, 0.0 deg held-pose difference at source_tick=499, 0 session mismatches. Evidence `docs/evidence/primitive-actor/20261231-primitive-actor-playtest-and-two-client.md`; human visual acceptance unclaimed.
- TDM Luau server script auto-load, hash reporting, movement policy live edit, NPC move/combat inputs, six-limb `virtual-canonical-6` pose claims and mode-5 client receipt (gens 1682/1696/1699/1702/1706).
- TDM Luau lifecycle commits, Luau scoring, timeout/results, team capacity 5/5, map vote open/finish/request/apply and two-client map swap (`20261228_203053`, `224057`, `225104`, gen 1706).
- Luau weapon definition overlay/hash replication and NPC execution of revolver/shotgun/rocket_launcher (gen 1706, run `225104`).
- TDM beam configure/equip and controlled beam damage; 5/5 roster with one human (gen 1714, run `20261230_055651`).
- Host Public TDM lifecycle phases, repeated rounds, HUD limits, live goal/time edit, results at 30/25 and 26/30 (gens 1717/1718, runs `20261230_063613`, `064159`).
- Map editor external-agent bridge: open buffer read/replace/save, anchored sphere + unanchored sphere + 20 m rope, project save/reopen, rope constraint 20.0139 m settle (gen 1416, runs `20261220_093652`, `093904`).
- Luau movement/camera/animation composition and procedural pose/IK on ffatest (gen 1465 runs `20261222_000958/001116`; gen 1486 run `20261222_062818`).
- Authored actor model hierarchy/health/inventory/weapon-model override scenario `map_editor_actor_model_v1` gen 1555 run `20261224_185513` (20/20) — historical, not rerun.
- RPG profile/shop/reward/actor slices gen 1191; part-bound spawner gen 1719 run `20261230_070315`; explicit goblin team gen 1720 runs `20261230_074613/075139` (NPC→player damage only).

### Incomplete (source present or partial; current runtime unverified)
- Map editor object/parts authoring: shape storage and static triangle collision for box/sphere/cylinder/cone/wedge/profile/boolean exist; GUI has no shape selector; `editor.request world.create` allows only box/sphere; sphere/cylinder/cone radii ignore size.y/z (no ellipsoid/elliptical cone); dynamic unanchored shapes collapse to box; Add Object Wedge/Corner wedge/Sphere/Cylinder/Cone not offered.
- Models/hierarchy: `MapObjectGroup` and `MapAttachment` exist; models are not Explorer objects/rows; model members default-click selects whole model (Alt only for individual); fixed Explorer arrow hit zone `panelX+46` vs drawn `rowX+20` (project row +28, depth*16) and search-forced expansion cause `issue-d021422a7e40`; PrimaryPart stored but no runtime consumer; copy/paste limited to entity/block/vehicle/goal/route/cart; child_copy/paste terminal only and skips actor-root children; reparenting preserves position only; drag-drop only folder membership; load/registry no cycle/parent validation; uniqueId misses several owners.
- Constraints: only Rope has authored data + runtime solver; Add Object Motor/Rod/Spring/Weld are inert `MapAttachment`; ConstraintSystem already supports Point/Hinge/Slider/Spring/Rope.
- Actors: primitive-part actor MVP is proven on gen 1760 (test evidence above) for six editable box Parts, solid colour rendering, Luau named-part rig_info/claim/set_pose with translation/rotation/scale, mode-5 replication, Play Test NPC reuse and two-client rendering. Still incomplete: GLB-bound actor-part runtime scale/collision/skinning/per-part hide (`issue-95ed539d592d`), primitive `collision=false` runtime consumption, >6 replicated parts (six-slot wire limit), root rotation/scale, actor authoring through `editor.request`, `script.parent` only for block-parented scripts, and human visual review. `AuthoredActor` itself remains minimal (position/yaw, preset/behavior/avatar); `ActorObject` health/inventory and `ActorPart` GLB-node bindings remain the existing owners.
- Luau editor/authoring: `editor.request` is real but gated on `creative.submit` (server scripts can pass; registry says client+editor) and lacks shape/boolean/group-model/actor/copy-paste/attachment-value/entity/vehicle/zone/GLB/environment ops. Terminal tokenizer/; risk and stale `lastEditorResultJson` on invalid JSON. `creative.*` world delegate only writes kernel WorldEditSession, not live map. No `terminal.*` binding capability.
- Luau authority/lifecycle: `on_tick/on_interact/on_attack/wait` ungated; trigger/interaction volumes and held parts/actors cleared only in `closeRuntime`, not per-script reload/removal; `state.*` is in-memory/hot-reload only despite `persistent_state`; `part.*` failure returns mismatch docs; `entity.remove_part` no ownership check.
- Runtime authored-object access: no stable-ID read/write outside `editor.request`; no runtime authored-block property update (issue-71388); trigger bounds not bound to blocks (issue-90346); no touch/contact for runtime parts; `object.on_click/hover` only Frame/Label/Button, broadcast to all callbacks.
- Luau GUI: rich `gui.*` + `gui.rendered/button.clicked` events, TDM map vote UI and persistent map GUI exist; menus/HUD/settings/community browser remain native/JSON (issue-abf78ac324d9); no generic native-to-Luau screen routing; no terminal action binding for custom buttons; `gui.window.closed` read by `update-settings.luau` missing; widgets persist when a script stops submitting.
- TDM: scripts own movement/NPC/pose/weapons/lifecycle/vote/beam; `luauMatchControlled` set once and never cleared; early return at `server-gamemode.cpp:11830-11957` skips kill queue drain (`pendingKillEvents` grows), `updateActorStates`, live-join roster repair, MapConfigRegistry/geometry reload, team brain, native match persistence; `tdm.json` still 99999/50 kills and weapon-set defaults compete; TDM bootstrap hardcoded and overwrites working script from repo source each start; players are beam-equipped and Luau weapons unequipped; hosted creation disables map vote; late join map stale.
- Live mode catalog: missing; only static `config/onlinemodes.json` and native TDM/vehicle loaders; client never loads creation `mode.json`.
- AI UI operation: `agent.gui_scan/gui_button` track only JSON GUI widgets (`uiTrackWidget` in `gui-element-render.cpp`); Map Editor and LuauAppUi widgets are not addressable by stable ID; Lua GUI injection (`luau_gui_pointer/key/mouse`) is synthetic; real pointer path exists for JSON widgets and coordinate clicks.

### Missing
- Ladders (spec-only; enum only).
- Authored Weld/Rod/Spring/Motor/Point/Hinge map objects wired to ConstraintSystem.
- Arbitrary GLB-bound named-part Luau pose authoring and >6 replicated parts (the six-part primitive rig is proven in the Task 2.1 MVP).
- Runtime authored-object property API + block-bound trigger/contact.
- Agent-addressable Map Editor/Luau GUI widget registry + events.
- Live Luau mode catalog + generic mode bootstrap + creation mode delivery to remote clients.
- Generic native-to-Luau screen routing/entry and terminal-action binding for creator buttons.
- Head-attached billboard health GUI (`issue-711d17bff3bd`).
- Unified TDM proof: menu click, remote join, live limb/weapon/GUI edits, invalid-edit retention, human visual acceptance.

## New focused issues needed (only where no issue owns the gap)
- **N1** Agent-addressable UI element registry/events for Map Editor and Luau GUI (extends `agent.gui_scan/gui_button`, `uiTrackWidget`, `gui.rendered`; links `da1892ae15d6`, `abf78ac324d9`, `551d13c0da34`).
- **N2** Authored ladders (implements `docs/specs/movement/ladders.md`; links `5810e023e925`).
- **N3** Authored physical constraints Weld/Rod/Spring/Motor/Point/Hinge (extends `ConstraintSystem`, mirrors rope; links `0ab11baa2e13`, `fda17e0de6a2`).
- **N4** Luau capability authority and reload cleanup defects (ungated callbacks, editor.request gating/transport, per-script trigger/interaction/hold cleanup, state persistence semantics, part.* contracts; links `495b31431059`, `3eb6fc359e3d`, `d130ab3e3277`).
- **N5** TDM Luau-controlled branch lifecycle cleanup and native fallback (focused bug child of `734b62c71cd1` if the owner prefers bug-level tracking over the umbrella issue).
- Optional: **N6** Runtime authored-object access by stable ID and block-bound triggers/contacts (or extend existing `71388a825c56` and `90346cebf5f2`; prefer extending those two and use N6 only as a coordination parent).
- Reuse existing issues for: shape authoring/physics (`5810`), shared object ops/hierarchy (`0ab11`, `1fde7fee00b1`, `d021422a7e40`), actor (`e449`, `95ed`, `168abca`, `187589`, `584a`, `fda17`), live mode catalog (`495b`), TDM (`734b`), GUI (`abf78`, `551d13c0da34`), script reconciliation (`3eb6`, `addd4fee479e`), spawn deletion (`515f95e451e1`), RPG (`f671`, `711d`, `c665`).

## Ordered tasks

Dependencies are stated per task. Tasks 0.1 and 0.2 start together. TDM acceptance runs through every phase on the current build to reveal regressions; TDM final acceptance is Task 3.5.

### Task 0.1 — Baseline current-artifact proof audit (issue-df8a47013261)
- **Current/first step:** no current-generation replay of historical scenarios; historical logs pruned.
- **Owner/reuse:** existing dev-loop isolated runs + scenarios; no code change unless a scenario is stale.
- **Change:** run the existing scenarios on pinned generation 1720 through the root dev-loop: `gizmo_gate1_final_v1`, `map_editor_actor_model_v1`, `map_editor_actor_glb_parts_v1`, `creative_agent_bridge_v1` + `creative_agent_bridge_reopen_v1`, `ffatest_luau_motion_v1`, `ffatest_luau_procedural_anim_v1`, `rpg_spawner_part_proof_v1`, and a two-client TDM validation profile. Record pass/fail, missing logs, environment/contention notes.
- **In-game demonstration:** each run launches the real executable; for failures, capture first failing assertion/event and mark the corresponding capability unknown/failed instead of inheriting historical proof.
- **Evidence/acceptance:** pinned run IDs, exact scenario results, build/generation, journals; failures filed/linked to existing issues. **Forbidden:** claiming any historical proof applies to gen 1720 without a replay.
- **Risks:** host contention; use event-driven build/run wait policy, do not block.

### Task 0.2 — Agent-addressable UI elements for Map Editor and Luau GUI (new N1; links da1892ae15d6, abf78ac324d9, 551d13c0da34)
- **Current/first missing step:** Map Editor and `LuauAppUi` widgets never call `uiTrackWidget`; `agent.gui_scan/gui_button` only see JSON GUI elements; Lua GUI uses synthetic pointer injection.
- **Owner/reuse:** `src/gui/ui-system.*`, `gui-element-render.cpp`, `src/luau/luau-app-ui.cpp`, `src/mapeditor/map-editor.cpp`, `src/main-systems.cpp` (`agent.gui_scan/gui_button`, `agent.mouse_*`). Extend existing registry; keep real pointer path.
- **Change:** register Map Editor interactive regions and every `gui.*` widget (`gui.button`, checkbox, slider, text_input, window controls) with stable element IDs and design/screen/window rects; include widget ID, script/app ID, owner action where possible; emit bounded `gui.element`/tracking events; expose `agent.gui_scan` entries for them; keep `agent.gui_button <id> click` posting the real cursor/mouse through `InputRouter`.
- **In-game demonstration:** pinned isolated visible client:
  1. `agent.gui_scan` lists Map Editor Add Object/Block and property controls plus a project Luau `gui.button` with IDs/rects.
  2. Real pointer click on Add Object → Block creates a block (`map-editor.block.created`/owner event + screenshot).
  3. Real pointer click on a Luau button emits `gui.button.clicked`, invokes script handler, effect visible.
  4. Negative: locked gameplay cursor and click outside control do not activate; wrong/widget-disappeared ID reports `agent.gui.button.failed` without mutation.
- **Expected/forbidden events:** good `agent.gui.scan`, `agent.gui.button`, owner event correlated by tick; forbidden missing widget ID, click-through, synthetic-only proof labeled as real UI.
- **Done only when:** real-click demo + screenshots + journals recorded; this tool is then used by later tasks.
- **Risks/rollback:** additive tracking; hide behind debug flag if overhead; no new GUI framework.

### Task 1.1 — Shape authoring parity, non-uniform curved shapes, corner wedge, dynamic shape physics (issue-5810e023e925)
- **Current/first step:** GUI shape selector absent; `editor.request world.create` only box/sphere; sphere/cylinder/cone use `size.x` as radius; dynamic non-sphere parts become boxes; corner wedge missing.
- **Owner/reuse:** `src/map/map-authored-geometry.cpp` (`buildSphere/buildCylinder/buildCone/buildWedge/buildProfile`), `src/gamemode/map-config.*`, `src/mapeditor/map-editor.cpp`, `src/editor/creative-authoring.cpp`, `src/physics/physical-entity.cpp` (`spawnPart`, contact paths), `src/map/map-loader-collision.cpp`. Reuse triangle geometry and PhysicalEntity mesh path; no new physics engine.
- **Change:** spec rule/events first; add GUI shape selector + params in Add Object/property panel; extend `editor.request` with shape/profile/boolean create/change; implement true independent XYZ dimensions (ellipsoid, elliptical cone, box/wedge/profile X/Y/Z) applying scale once in local axes; add corner-wedge shape (or explicitly documented profile preset usable as corner wedge); make dynamic authored parts carry actual shape collision (triangle mesh path for wedge/cylinder/cone/profile/boolean, analytic ellipsoid or validated mesh for sphere) while preserving box/sphere fast paths; keep render, picking, raycast, collision same triangles/params.
- **In-game demonstration:** in the Map Editor via visible GUI + Luau/command, place every shape: block, wedge, corner wedge, sphere 3,1,1, cone 1,1,10, cylinder, profile, ladder placeholder (ladder is Task 1.3); rotate and save; reopen same project; Play Test; walk into/onto each, raycast through empty bbox space vs solid, drop a dynamic body on each; verify contact normals/positions/tolerances; shut off collision; two clients see same replicated parts; negative invalid shape/negative size/non-finite rejected with no mutation.
- **Expected/forbidden events:** `map-editor.block.shape`, shape params, collision-synced/live geometry events, contact evidence per shape, save/reopen hash; forbidden silent box substitution, bbox accepts raycast inside curved empty space, render/collision mismatch.
- **Done only when:** pinned run evidence incl. screenshots/video of shapes and measured contacts; both static and dynamic; human visual review open.
- **Risks/rollback:** dynamic collision perf; keep box/sphere fast paths; schema additive; rollback feature flag for new shapes.

### Task 1.2 — Authored constraints: Weld, Rod, Spring, Motor, Point, Hinge (new N3; reuse ConstraintSystem)
- **Current/first step:** Add Object entries create inert `MapAttachment` records with no endpoints/runtime; only rope has authored record and runtime creation (`creative-authoring.cpp syncRuntime`).
- **Owner/reuse:** `ConstraintSystem` (`src/physics/constraints/constraint-system.cpp`, `constraint.h`) already solves Point/Hinge/Slider/Spring/Rope; `MapConfigRegistry`/`MapEditor` for authored record/UI; mirror rope creation/validation/sampling.
- **Change:** spec contract for authored constraint data (kind, two stable endpoint refs/frames, params, enabled, break limits); validate endpoints/cycles/finite values; GUI Add Object + properties + endpoint picker; terminal + `editor.request` ops; syncRuntime creates/deletes constraints; samples/events like `editor.rope.sample`.
- **In-game demonstration:** Play Test scenes: hanging chain (rope), rigid welded stack that stays together under collision, rod keeping two bodies at distance, spring compressing/oscillating then settling, motor spinning a hinged part, point connection; move/delete endpoints and reparent; save/reopen identical behavior; two-client motion agreement; negative missing/self endpoint, cycle, invalid params rejected unchanged.
- **Expected/forbidden events:** constraint runtime samples (distance/angle/impulse within tolerance), physical pose changes; forbidden NaN/explosion, unconstrained motion, inert attachments accepted.
- **Done only when:** physical positions/velocities observed over fixed ticks on both server/client and saved/reopened; video/screenshot where visual.

### Task 1.3 — Authored ladders and climbing (new N2; spec docs/specs/movement/ladders.md)
- **Current/first step:** only `MovementContactKind::Ladder` enum; no authored volume, climb state, NPC, replication; spec draft.
- **Owner/reuse:** authored ladder volume/block shape (after Task 1.1 shape surface), shared movement kernel (`movement-step.cpp`, `movement-contact-types.h`), NPC navigation/traversal owners, networking replication.
- **Change:** implement spec: ladder authoring property/marker, attach/detach/top-bottom exits, climb speed/bounds, jump off, NPC traversal profile, replicated state, events.
- **In-game demonstration:** Creator places ladder via GUI/Luau, saves/reopens; player walks in + climbs to top, steps off, jumps off, re-attaches; descends; NPC with ladder capability routes and climbs (or documented player-only scope with issue); second client sees position; remove ladder mid-climb → no stale attach; negative invalid entry/top/bottom rejects.
- **Expected/forbidden events:** `ladder.attach/climb/detach/jump_off`, `ladder.npc.route`; forbidden `ladder.stuck/desync/attach_rejected` outside failure path.
- **Done only when:** observed movement/positions over ticks in real game and saved map; human visual review open.

### Task 1.4 — Shared object operations, hierarchy, Models, Explorer, editor.request parity (issues 0ab11baa2e13, d021422a7e40, 1fde7fee00b1; links e3ffc99a9dd8)
- **Current/first step:** arrow hit zone fixed at `panelX+46` vs drawn `rowX+20`; search forces expansion; models not rows/addressable; member click selects whole model (Alt only); grouping/primary/copy-paste absent from editor.request; reparent preserves position only; drag-drop folder-only; load/registry validation gaps; uniqueId collisions; `editor.request` transport/gating bugs.
- **Owner/reuse:** `MapEditor`/`MapConfigRegistry`, `creative-authoring.cpp` (`editor` request), `map-editor-commands.cpp`, `world-edit-commands.cpp` (`object` facade), `terminal.cpp`. One shared operation layer: GUI/Explorer/terminal/Luau call same validation + undo.
- **Change (slices):**
  a. Fix `d021422a7e40`: share row layout rect with arrow hit test; explicit collapse wins vs search filter or hide arrow while filtered.
  b. Make Models addressable `EditorObjectKind::Model` rows with expand/collapse and individual child selection; define plain/Alt/Ctrl semantics; implement individual selection as default expectation or clearly documented modifier; decide model/folder membership overlap.
  c. Model group/ungroup, PrimaryPart (runtime consumer or remove misleading surface), copy/paste/duplicate and child_copy/paste parity across GUI/command/`editor.request`; include actor-root children; attachment `value` update op; add missing object kinds (entity/vehicle/chunk/zone/GLB/boolean/env/spawn actor) to `editor.request` or explicitly document/expose via shared facade.
  d. Universal parent/child for every authored kind with full world-transform preservation (position+rotation+scale), cycle/kind/endpoint validation, load-time validation; preserve constraint endpoint refs per spec. Explorer drag-drop to non-folder invokes physical parent operation; folder drops organizational.
  e. Fix `uniqueId` collision coverage (authoredActors, weaponOverrides, chunk connectors/spawns, arena kickoffs); `createObjectGroup` validation; spawnpoint delete/property APIs (`map_editor_spawnpoint_api_missing`).
  f. Fix `editor.request` gate: own capability/role (server scripts cannot pass via `creative.submit`), capability auth for terminal/Luau payloads, invalid JSON returns structured error and clears stale result, remove whitespace/`;` tokenization risk, correct registry example; decide/document `creative.*` vs live map (route world delegate through `applyWorldEditOperation` or mark read-only/project-only).
- **In-game demonstration:** with real UI clicks (Task 0.2) and parallel command/`editor.request` calls on one project: create blocks and an actor/Folder, group via Ctrl+G into Model, see Model row in Explorer, expand it, select a child individually, rename/change property, reparent under a rotated+scaled parent and verify world pose unchanged, reject self/cycle/missing parent with no rev/undo change, copy/paste a subtree with remapped IDs, undo/redo, save and reopen identical map, delete inherited spawnpoint and reload stays deleted; Luau `editor.request world.inspect` shows same IDs/states; negative bad paths/unknown op/negative transform all reject.
- **Expected/forbidden events:** `editor.request.completed`, `map-editor.object.reparented`, `map-editor.group.created`, `map-editor.object.path_copied`, undo records; forbidden `parent_cycle` accepted, duplicate rows, transform loss, GUI/Luau divergence, stale result after invalid request.
- **Done only when:** full matrix run on pinned build with screenshots + journals and both GUI/command/Luau paths; human visual review for Explorer/model UI.

### Task 1.5 — Runtime authored-object access, block-bound triggers, part contacts (extend issues 71388a825c56, 90346cebf5f2, N4 cleanup)
- **Current/first step:** no stable-ID runtime read/write API for authored objects; no runtime block color/opacity update; trigger.add uses standalone coords; no touch/contact for runtime parts; trigger/interaction volumes not per-script owned.
- **Owner/reuse:** `luau-script-host.cpp` (`trigger.*`, `trigger.add`, state APIs), `MapConfigRegistry` runtime overlay/render/collision rebuild (`map-authored-geometry.cpp`), `PhysicalEntitySystem` contact, `src/script` trigger storage.
- **Change:** generic runtime API by stable object ID (read state; validated property changes: color/opacity/visible/material/collision, as spec decides; apply on server, replicate, keep authored base for save/non-destructive overlay), trigger.add accepts block/object ID binding with bounds/offset (moves with block), placement/removal per-script ownership, touch/contact events for parts, cleanup on script reload/removal.
- **In-game demonstration:** script creates/moves/highlights a spawn-region block at runtime: block turns translucent black → red when player enters → black when last player leaves on both clients; script moves the block and bind trigger follows; walking into old location does nothing, new location spawns actor; remove/reload script removes its trigger/overlay; second client sees visual and gets events; negative client script cannot mutate server block, invalid object ID rejects.
- **Expected/forbidden events:** bounded runtime block mutation + trigger touch events correlated by tick, replication receipt; forbidden stale hitbox at old location, ghost triggers after reload, client authority mutation.
- **Done only when:** pinned two-client run with screenshots of visuals and server/client state events.

### Task 2.1 — Actor model: primitive-part actors, runtime limbs, Luau actor authoring (issues e449b56a4e8b, 95ed539d592d, 168abca67284; follow-ups 187589fea113, 584a0c67d3b3, fda17e0de6a2)
- **Status 2026-12-31:** primitive-part actor MVP implemented and runtime-proven on generation 1760 (runs `20261231_190242` PASS 27/27 and `20261231_190212` errors=[]; evidence `docs/evidence/primitive-actor/20261231-primitive-actor-playtest-and-two-client.md`). Specs updated in `docs/specs/entity-editor/entity-editor.md` and `docs/specs/animations/animations.md`. Remaining for this task: primitive `collision=false` runtime consumption, >6 replicated parts, GLB-bound part runtime scale/skinning/visibility, root rotation/scale, actor authoring through `editor.request`, actor-child `script.parent`, and human visual review. Shared `RagdollReplicationState::sample` fallback is tracked in `issue-c3e55bcb26e8` (mode-5 path fixed locally).
- **Current/first step:** limbs bind only to avatar GLB nodes, no primitive Parts; runtime actor-part transforms are position/rotation client-render-only (server applies then restores); scale/collision/skinning/visibility unsupported; root scale absent; Luau `animation.claim` only virtual-canonical-6 canonical limb names/Euler rotations; actor authoring absent from `editor.request`; `script.parent` missing for actor-child scripts.
- **Owner/reuse:** `AuthoredActor`/`MapAttachment` schema, `actor-part-transforms.cpp`, `Player` geometry/skeleton/animation (`player-animation.cpp`, `luau-animation-authoring.h`), `map-editor.cpp` actor commands/inspector, `server-npcs.cpp` Play Test binding, `engine-tick-render.cpp`, rig-editor custom joint/box mesh precedent (`player-loader.cpp`), `luau-script-host.cpp` animation/editor APIs.
- **Change:** spec decision first: actor Model owns stable `Root`/`Head`/`Torso`/arms/legs/ActorObject/Inventory/BehaviorScript/AnimationScript; limbs are general editable Parts with optional rig/GLB binding; primitive-part geometry path (reuse triangle geometry and actor/rig adapter; either extend Player skeleton with primitive nodes or a validated actor rig adapter feeding existing render/collision/pose owners). Make `runtime_transform` truthful: server authoritative pose retained where gameplay needs it; client presentation; scale/collision/skinning/visibility consumers; root transform/scale policy (spec contract for collision/animation/network); extend `animation.claim/rig_info/set_pose` to arbitrary named actor parts with translation/rotation/scale, additive to existing virtual canonical-6 path; expose actor authoring + limb edits in `editor.request`; provide actor context to actor-child scripts (`script.parent` or binding API).
- **In-game demonstration:** spec-first, then pinned run: create primitive actor from Parts via command and `editor.request` with head/torso/arms/legs/ActorObject/Inventory/BehaviorScript, edit limb transforms/materials/visibility, save/reopen; Play Test spawns actor at authored pose with configured health/inventory (weapons and non-weapon tools), damage/heal events and attacker damage observed; Luau claims named parts and animates a walk/attack sequence with smooth transitions no snapping; second client sees same limb motion and health; scale/collision changes match rendered bounds (player walks on/against scaled limb/collider); root rotation/scale works if approved; actor script receives parent binding; negative unknown limb/malformed rig/cycle/unsupported change rejected atomically keeping last valid pose.
- **Expected/forbidden events:** `map-editor.actor.model.spawned`, `map-editor.actor.playtest.spawned`, `actor.playtest.runtime.damage/heal`, `anim.script.activated/evaluated`, `anim.script.pose_applied` plus client pose receipts; forbidden placeholder zero transforms, runtime health/pose saved to map, `scale_runtime:false`/`collision_runtime:false` while claiming support, stale pose after rejection.
- **Done only when:** observed in game with videos/screenshots and server/client state evidence; human visual review.
- **Risks/rollback:** high fanout; slice primitive authoring → runtime transforms → arbitrary pose → collision/scale; keep GLB-bound path; additive schema migration; coordinate leases on `map-editor.cpp`, `player-animation.cpp`, `luau-script-host.cpp`.

### Task 2.2 — Luau capability authority, reload cleanup, persistence semantics (new N4; links 495b31431059, 3eb6fc359e3d, d130ab3e3277)
- **Current/first step:** ungated `on_tick/on_interact/on_attack/wait`; `editor.request` gate via `creative.submit`; trigger/interaction/held state not cleaned per script; `state.*` not restart-durable despite metadata; part.* return mismatches; script attachment removal vs adopted doc; external replace can lose main.luau.
- **Owner/reuse:** `luau-script-host.cpp` (`requireCapability`, runtimes, `reloadRuntime`, `checkExternalFiles`, `appendAttachmentScripts`, trigger/hold storage, `closeScript`/`closeRuntime`), `capability-registry.*`, `world-project-store.cpp` (atomic manifest update), `creative-authoring.cpp` gating.
- **Change:** enforce capability/context on every callback including `wait` if applicable; gate `editor.request` on its own capability mapping with server/editor rules; pass validated capability authorization into the handler; per-script ownership tags for triggers/interactions/held entities cleaned on reload/removal/failure; define and implement durable state semantics (hot-reload state vs saved project/profile state; remove misleading `persistent_state` or implement disk persistence); fix part.* returns/ownership; atomic script manifest replace so failed write keeps last good; define map-attachment/document script identity on removal; preserve script state on reload.
- **In-game demonstration:** negative scripts: undeclared `on_tick` never fires; server-context `editor.request` denied if not allowed; client authority write attempts emit denial and no state changes; invalid JSON request returns error not previous result; live edit a script that registers a trigger → exactly one live trigger (no duplicates); remove script → trigger/held object gone next tick; external save with simulated write failure leaves prior script + manifest intact; restart server → only explicitly saved durable state survives; script reload preserves declared state. Also prove hot reload/rejected invalid edit keeps last-good gameplay.
- **Expected/forbidden events:** `luau.api.denied`, `luau.authority.attempt`, `luau.script.reloaded/stopped/failed`, `luau.script.state.preserved/discarded`, trigger add/remove counts; forbidden ghost trigger, resurrected script, stale state, lost main.luau, undeclared callback execution.
- **Done only when:** all negative + positive cases observed in pinned client/server runs with journals.

### Task 2.3 — Luau GUI for game screens, button/API proof, action binding (issues abf78ac324d9, 551d13c0da34; depends Task 0.2)
- **Current/first step:** only updater/video/TDM map vote/persistent map GUI are Luau; Settings/menus/HUD native/JSON; no generic entry/routing; no terminal/validated action binding for creator buttons; window closed/empty navigation gaps; widgets persist on script stop.
- **Owner/reuse:** `LuauAppUi`, `gui.*` API/host, menu routing (`gui-main.cpp`, menu state), `scripts/apps/*`, `scripts/modes/tdm/client.luau`; existing `uiTrackWidget`/`gui.rendered`/button events.
- **Change:** slice order: (1) real click + journal proof for Luau buttons/API (`gui.button.clicked` correlated with handler owner event; Task 0.2 IDs); (2) add bounded `action.invoke`/terminal-command binding capability validated by same permission/focus/action owner (terminal remains available) so a GUI button can toggle Map Editor etc.; (3) Settings screen migrated to Luau over existing settings owners, terminal parity, live edit font/layout, invalid edit last-good; (4) TDM HUD/scoreboard/phase/result screen in Luau over `game.match_state` replicated state; (5) Community browser/other screens as separate slices with explicit inventory.
- **In-game demonstration:** visible client opens Settings via Escape and a custom Luau screen; edit script live (font/size/layout/button label) → UI changes without rebuild; real click on toggle-Map-Editor button toggles editor and emits owner event; terminal same action matches; invalid Luau edit retains last good screen and actions; release/restore cursor correct; two resolutions; two clients see TDM HUD/score identical to authoritative packet; screenshot + event sequences.
- **Expected/forbidden events:** `gui.rendered` widget IDs, `gui.button.clicked` + owner action event by tick, `gui.revision.rejected`; forbidden duplicate native screen still active, click-through in locked cursor, stale last-good lost, terminal action inconsistency.
- **Done only when:** pinned visible run evidence + human visual review; no claim from `gui.rendered` alone.

### Task 3.1 — TDM Luau lifecycle correctness, cleanup, and script durability (issue 734b62c71cd1; focused bug N5)
- **Current/first step:** `luauMatchControlled` never cleared; early return skips kill queue drain/updateActorStates/live-join/map edit reload/team brain/persistence; `tdm.json` 99999/50 stale vs Luau values; native weapon set re-applied; bundled script overwritten each start; players beam-only.
- **Owner/reuse:** `server-gamemode.cpp` (branch and skipped systems), `server-npcs.cpp` respawn/loadout, `luau-script-host.cpp` (`game.*`, TDM bootstrap/get/set), `scripts/modes/tdm`; turn TDM bootstrap into template/project (Task 3.2) or preserve working edits.
- **Change:** define handoff contract in TDM spec: reset/fallback on runtime script failure + mode switch; run required shared post-phases under Luau control (or restructure early return) so kill queue drains bounded, actor states update, live-join roster repair runs, map/config/geometry reload works, team brain/aftermath/persistence honored or explicitly replaced by Luau APIs; eliminate competing native TDM defaults or mark as explicit baseline; bound `pendingKillEvents`; make TDM project template-based and preserve creator edits/versions across restart; validate commit transitions; decide player weapon policy (beam + Luau weapons equip).
- **In-game demonstration (two-client TDM):** with one host and remote client: full round score-to-30 and timeout results, intermission/countdown/Go/active/results/next round; live edit limb pose, weapon definition, goal/time, NPC strategy and confirm changed behavior on both clients; invalid script edit emitted rejection and prior script kept playing; force script runtime failure → last-good behavior or documented native fallback resumes, no frozen phase; switch mode/exit TDM and re-enter → no stale Luau control; move/edit map block during Luau match (if supported) updates collision; kill queue count bounded; restart server → TDM project edits persist and hash reported; verify live join mid-match roster repairs.
- **Expected/forbidden events:** `luau.game.match_commit`, `luau.script.reloaded/failed`, `gamemode.team-roster.resolved`, phase/score/HUD packets; forbidden frozen phase after failure, stale `luauMatchControlled`, unbounded `pendingKillEvents`, stale map geometry, lost working script edits, duplicate scoring.
- **Done only when:** unified pinned low-contention two-client run(s) with journals/measurements; all TDM spec slice gaps highlighted in issue; human visual acceptance separately recorded.

### Task 3.2 — Live Luau mode catalog, generic mode bootstrap, creation mode delivery (issue 495b31431059)
- **Current/first step:** static `config/onlinemodes.json`, hardcoded TDM/vehicle loaders, `GamemodeRegistry::pollReload` no rescan, client never loads creation `mode.json`.
- **Owner/reuse:** `WorldProjectStore` project manifest/script docs, `GamemodeRegistry` (creation mode file loader), `CommunityServerConfig`, server-policy module, menu rendering/catalog, `script.modes` convention; TDM becomes first template.
- **Change:** mode manifest/catalog on project store; add/edit/remove mode scripts live validation at safe tick; menu refresh without native build; preserve last-good on invalid; remote client receives creation mode definition (or rejects/fallbacks explicitly); generic `scripts/modes/<id>` loader replacing hardcoded TDM project copy; TDM project as `config/world-projects/templates/tdm` (or equivalent).
- **In-game demonstration:** with game running, add a new Luau mode project; menu shows entry and launching starts it with correct script hash; edit script live → behavior changes; break script → last good kept/rejected; remove mode → entry disappears and no stale callbacks; second client joins creation and runs same mode; no native compile during script/mode changes; TDM launched via normal menu entry resolves same template/project.
- **Expected/forbidden events:** catalog add/update/remove events with hashes/timestamps, menu launch event resolv same mode ID/script hash, client mode receipt; forbidden duplicate mode IDs, invalid mode visible, stale menu/callback, remote client fallback silently to wrong mode.
- **Done only when:** pinned visible two-client run with menu screenshots/events and measured save-to-activation latency.

### Task 3.3 — TDM weapons/content/player parity and visual proof (issue 734b; links 63df20a5137b)
- **Current/first step:** three weapons authored and NPC-executed; players are beam-equipped and weapons unequipped in script; player weapon use and human visual of models/animations/effects/sounds unproven; live weapon edit unproven.
- **Owner/reuse:** TDM script weapon definitions, existing WeaponRegistry/WeaponConfig overlay + snapshot kind 8, shared weapon/projectile/explosion/damage owners, audio/effect owners.
- **Change:** decide/implement TDM player loadout (beam plus or versus Luau weapons); ensure respawn preserves Luau loadout/equip policy; replace placeholder assets only to documented paths; prove live weapon definition edits update server execution and client presentation atomically.
- **In-game demonstration:** two clients TDM: player fires revolver/shotgun/rocket/beam with visible model, animation, muzzle effect, projectile/explosion, sound; damage/kill matches server damage events; NPCs also use same definitions; live edit damage/fire delay/model/effect → new behavior observed on both clients; invalid weapon definition retains previous overlay; respawn preserves weapon behavior; screenshots/video for each.
- **Expected/forbidden events:** `luau.weapon.define`, `luau.weapon.definition_received` matching hashes, `npc.shot`/player attack/projectile/damage events, audio/effect render events; forbidden client-only damage, mismatched model/hash, half-applied definition.
- **Done only when:** visible run video/frames + journals; human acceptance.

### Task 3.4 — TDM end-to-end acceptance (all previous tasks; issue 734b, df8a)
- **In-game demonstration (single pinned generation, low contention, visible clients, real UI input where possible):**
  1. Launch normal game; open My Creations / Community menu with real clicks; select Team Deathmatch; map selection; start Host Public / server via visible UI (not command only).
  2. Join with a second client; verify 5/5 roster (one human + 9 NPCs when solo, remote join behavior recorded), actor hierarchy/skins/pose visible.
  3. Observe intermission → countdown → GO → active → results → next round → map vote/switch; verify HUD scores/timer match server packets; score and timeout endings; two clients agree.
  4. Observe player/NPC movement, dash/down-dash/freeze/jump transitions with smooth Luau animation; no snapping/reversals; client presentation matches authoritative state.
  5. Observe each weapon's model/animation/effects/sound; player and NPC usage; damage/kill/ammo consistent.
  6. Make live edits (limb pose, NPC strategy, movement, goal/time, weapon, client UI) via file save → observe activation without rebuild; invalid edits rejected and last good kept; restart and confirm durable saved project edits.
  7. Exit mode/re-enter; script failure fallback; no stale state or memory growth.
  8. Negative: non-host/permission wrong actions rejected; locked cursor cannot click GUI; deleted script leaves no active triggers; invalid map vote ignored.
  9. Save, close, reopen project in editor and play again; stable IDs/scripts intact.
- **Evidence:** complete journal excerpts, measure-events report, screenshots/frame sequences with run/build/script identity, proof ledger entries, and explicit Gate 2 human visual acceptance for animations/weapon visuals/HUD/UI.
- **Done only when:** every item above observed and recorded; issue 734b closed only after unified proof + human acceptance or explicit reasoned exemptions. Until then TDM stays open.

### Task 3.5 — Reuse verification in RPG world (issue f671d8d149fd; links 711d17bff3bd, c665496f3fec)
- **Current:** shared profile/shop/reward/spawner proof exists; goblin team fixed gen 1720 but player→NPC outgoing damage under automated input unproven; head-attached health billboard missing; local playtest crash after second teleport unexplained.
- **Change:** reuse, do not create RPG-specific duplicates: fix/verify automated player→NPC damage; implement head-attached BillboardGui health per guv2 proposal using existing GUI tree/pose/replicated health (`issue-711d`); diagnose crash (`issue-c665` with crash dump/symbol owner); re-run shop purchase → save → rejoin → inventory check and drops; re-run spawner proof.
- **In-game demonstration:** RPG playtest: player damages goblin (health decreases, numbers/health bar update on both clients), kill/reward, purchase in shop atomically deducts gold/adds inventory, rejoin restores, dropped item persists/pickup, spawner cap/reload, no crashes after teleports; show same Luau/editor owners as TDM (object spawn, GUI, persistence).
- **Done only when:** pinned two-client evidence for shared capabilities and separate human acceptance.

### Task 3.6 — Distribution/packaging and remaining follow-ups (defer with reason)
- Packaging/share, profile world-scoped progression, encrypted backups, world collaborative sync: track under `docs/specs/distribution/distribution.md` and `world-projects`; not required for first complete TDM experience, but record explicit deferral and dependency owner in `issue-df8a`.
- Remaining actor presentation follow-ups (`187589`, `584a`, `fda17`) not blocking primitive actor MVP are ordered after Task 2.1 or folded into it by owner decision.
- Verify inherited spawn deletion (`515f95e451e1`) live in Task 1.4.
- Verify code-editor live reload for the open script (`addd4fee479e`) within Task 2.2.

## Suggested cross-task sequence

1. **Wave 1 (parallel, disjoint files):** 0.1 baseline audit; 0.2 UI tracking; 1.1 shapes; 2.2 authority/cleanup.
2. **Wave 2:** 1.4 object ops/Explorer/request parity; 1.2 constraints; 1.5 runtime object/trigger access; 1.3 ladders.
3. **Wave 3:** 2.1 primitive actor/runtime limbs; 2.3 Luau GUI slices; 3.1 TDM lifecycle cleanup.
4. **Wave 4:** 3.2 mode catalog/template; 3.3 TDM player weapons/visual; 3.5 RPG reuse.
5. **Final gate:** 3.4 unified TDM end-to-end acceptance + human Gate 2.

## Rollback and risk summary
- Additive, schema-versioned map fields (`shape`, constraints, actor parts) with load defaults; reject unsupported geometry/feature flags before replacing active map.
- No deletion of native fallback paths until Luau path passes two-client proof; `luauMatchControlled` reset/fallback behind explicit contract.
- Shared large files (`luau-script-host.cpp`, `map-editor.cpp`, `server-gamemode.cpp`, `player-animation.cpp`) are high-contention and slow TUs; use leases, small focused patches, regenerate `config/hot-reload/packet-ledger.json` via canonical generator when packet sources shift, and batch shared builds through the root dev-loop.
- Every new capability/catalog/manifest validates whole candidate, keeps last-good on failure, and emits bounded events with stable IDs/hashes.
- No new dependency for shapes, constraints, ladders, actors, GUI, or UI automation; reuse existing owners. External physics/library adoption only if an owner proves inadequate with measured evidence.
