# Game authoring Stage 0 and partial Stage 1

## Task

Persist the ordered game-authoring implementation plan into `issue-df8a47013261`, create focused issues for uncovered gaps, and begin Stage 0 runtime baseline plus agent-addressable UI and Stage 1 authoring parity. Issue: `issue-df8a47013261`; focused issues `issue-a73b9cba3000`, `issue-85972a461f00`, `issue-eb696e143a41`, `issue-e81cbdbe36ed`, `issue-001bcfd0a0e5`.

## Changes

- `docs/handoffs/2026-12-30-game-authoring-implementation-plan.md`: ordered plan, capability matrix, per-task in-game demonstration requirements, and issue links.
- `src/gui/ui-system.h`, `src/gui/ui-system.cpp`: optional stable ids for checkbox/slider tracking; last non-empty tracked-widget cache read by agent GUI commands (`uiGetStableTrackedWidgets`); cache refreshed at `uiEndFrame`.
- `src/gui/ui-system-buttons.cpp`: `uiCheckbox`/`uiSlider` accept explicit ids and register tracked widgets.
- `src/gui/gui-element-render.cpp`: slider and text inputs register tracked ids.
- `src/luau/luau-app-ui.h`, `src/luau/luau-app-ui.cpp`, `src/luau/luau-script-host.cpp`: Luau app widgets use `script:app:widget` tracked ids; checkbox/slider/text inputs register tracked rects; widget result uses submitted spec state unless user input changed it (`userChanged`, `takeResult`) so checkbox/slider/text state no longer oscillates after interaction.
- `src/mapeditor/map-editor.cpp`: context-menu stable ids; Explorer arrow hit zone uses drawn row indent/depth and respects explicit collapse under search; block inspector Shape cycle button; `createAuthoredBlock` accepts box/sphere/wedge/cylinder/cone.
- `src/mapeditor/map-editor-projects.cpp`: `worldproject script-save` derives declared `@context` and kind from script header instead of forcing server context.
- `src/editor/creative-authoring.cpp`: `world.create` accepts wedge/cylinder/cone and rotation/params; new `world.shape`, `world.group_model`, `world.set_primary` request operations with schema entries.
- `src/main-systems.cpp`: `agent.gui_scan`/`agent.gui_button` read the stable tracked-widget cache.
- `devscripts/scenarios/agent_ui_addressability_v1.json`: real-pointer agent UI proof.
- `devscripts/scenarios/game_authoring_shape_request_v1.json`: authoring shape/group/primary request proof.

## Evidence

- Build `build-request-65cc3bb9467d` generation 1721 published; postmortem cause was `ui-system.h` header fanout (132 dependents) plus host contention.
- Build `build-request-6783ef9152a8` generation 1722 published (DLL `f1ef15fc...`).
- Build `build-request-031fa9e1b24d` generation 1723 published (DLL `36c2f2d7...`).
- Build `build-request-94508d07af42` generation 1724 published (DLL `6ba23126617831e53d870634d9fddfcd3d829895047c11aa7f1ed55932e0c99c`).
- Stage 0.1 baseline: run `20261230_235218`, generation 1720, `creative_agent_bridge_v1` copy FAIL 11/15 due to stale reused project id keeping editor inactive; editor.request create rope/undo/redo passed and exact rejection text changed. Recorded as stale scenario evidence on `issue-df8a47013261`.
- Stage 1.1/1.4 partial: run `20261231_003920`, generation 1722, `game_authoring_shape_request_v1` PASS 11/11. Wedge/cylinder/cone/sphere create completed; world.shape changed shape; group_model and set_primary completed; unsupported profile and missing shape rejected; no crash. Journals `logs/2026-12-31/20261231_003920`.
- Stage 0.2: run `20261231_010028`, generation 1724, `agent_ui_addressability_v1` PASS 10/10. Real-pointer `agent.gui_button` produced `gui.button.clicked` + `luau.script.event` once; checkbox toggled once with no oscillation; slider changed to 0.5 once; text input got pointer focus; Map Editor Add Object Block created block and shape cycle emitted `map-editor.block.shape`; missing widget id emitted `agent.gui.button.failed` with 30 visible widgets. Screenshots `logs/2026-12-31/20261231_010028/client-01/screenshots/795-agent_ui_luau_clicked.png`, `1514-agent_ui_editor_block.png`. Gap: `agent.input key ... tap` does not deliver a real text character callback; only focus proven; record as missing input capability.
- TDM two-client demo: isolated test run `20261231_010152`, generation 1724, profile tdm-validation launch mode 41 map atdm, two clients. Server phases intermission(1)->countdown(301)->go(482)->active(527); round1 results tick 5582 29-30 winner_team=1; intermission 5883; map vote opened 5882 candidates dust2cyberiav4/mimita-verticaltdm/funworld3 (no selection observed); countdown round2 6184; go 6365; active 6410; roster [5,5] humans [1,1] 8 NPCs; 24 reward kills; 0 crash/0 script failed. Both clients `network.mode.active` map atdm mode tdm; client-01 2618 pose receipts mode5 limb_count6 + 1 weapon definition receipt; client-02 3135 pose receipts + 2 weapon definition receipts; remote_players=1. Screenshot `logs/2026-12-31/20261231_010152/client-01/screenshots/tdm-round2-client01.png`. No live edit/map switch in this run; not full TDM acceptance.

## Continuation evidence (gen 1725, DLL e7cb99b1...)

- Real text-input automation closed: run `20261231_012402`, generation 1725, `agent_ui_addressability_v1` PASS 11/11. Focused Luau text input received real `agent.input key a tap` and `b tap` through `handleGameInputChar`: `ui_proof.text` = `a` (tick 315), `ab` (tick 363); screenshots `logs/2026-12-31/20261231_012402/client-01/screenshots/856-agent_ui_luau_clicked.png` and `1606-agent_ui_editor_block.png`. Recorded on `issue-a73b9cba3000`.
- Shape save/reopen: runs `20261231_012448` and clean variant `20261231_012844`, generation 1725, PASS 17/17 assertions. Wedge/cylinder/cone/sphere/anchor/hanging/20 m rope created via `editor.request`, saved (`editor.project.saved`), reopened (`creator.project.action.applied`), inspected identical shapes/rope, playtest started and returned; screenshot `logs/2026-12-31/20261231_012448/client-01/screenshots/1980-stage1_shape_rope_playtest.png`.
- Counterevidence: Play Test physics not accepted. During runtime generation 11 the entity mapped to `s1_hanging` changed from mass 418879.03 kg at [40,0,13.926] to mass 30 kg at [0.41,0,2.38] at playtest start, and rope endpoint distance reached 49.36 m for a 20 m rope (14/95 samples `within_limit=false`; speed >10 m/s). Earlier `within_limit=true` samples were editor-preview generations 8-10 where the ball was stuck on its static preview copy, not valid playtest proof. Recorded on `issue-5810e023e925` and `issue-df8a47013261` as an open physics defect; do not claim Stage 1 physics completion.
- Sphere geometry now uses independent radii X/Y/Z (ellipsoid support); Stage 1 still lacks dynamic curved-shape collision, authored constraints, ladders, runtime authored-object properties/block triggers and Explorer model-row runtime proof.

## Editor-to-Play-Test physics fix (gen 1726)

- Root cause: `clearRuntimeObjects("listen-server-start")` cleared `PhysicalEntitySystem`/`ConstraintSystem`, but `AuthoredRuntimeState` kept stale `blockEntities`/`constraints` and its unchanged signature skipped `syncRuntime`; a stale entity id then pointed at an unrelated 30 kg body near the origin, detaching the rope constraint from the authored ball.
- Fix: `MimitaEditor::resetAuthoredPhysicsRuntime(reason)` clears authored runtime tracking/signature when runtime objects are cleared; `syncRuntime` drops stale entity ids and respawns at authored pose with authored density and rebuilt constraints. Files `src/editor/creative-authoring.h`, `src/editor/creative-authoring.cpp`, `src/physics/runtime-objects.cpp`.
- Build `build-request-6eb0e3f9bd9f` generation 1726 published (DLL `a34906dd490332e48b5b593d785983ba0025d905e8ae083295295d6ebf30130e`), 78.4s; postmortem slowest `luau-script-host.cpp` 29.5s, `server-gamemode.cpp` 29.1s, `creative-authoring.cpp` 18.7s; peak CPU 95.3%.
- Runtime proof run `20261231_013555`, `game_authoring_stage1_physics_fix_v1` PASS 18/18: `editor.runtime.reset` reason `listen-server-start`; playtest generation 10 spawned rope ball mass 418879.03 kg at authored [40,0,15] with 1 constraint. Tick-by-tick rope samples: tick 0 z15.000 distance15.000; tick 6 z13.666 distance16.334; tick 12 z9.863 distance20.137 (overshoot, taut, within_limit true); tick 18 z9.986 distance20.014; ticks 24+ steady 20.014–20.015; all 93 playtest samples within_limit true. Screenshot `logs/2026-12-31/20261231_013555/client-01/screenshots/1958-stage1_shape_rope_playtest.png`. Recorded on `issue-5810e023e925` (`finding-29e52f0993ca`) and `issue-df8a47013261` (`finding-99d1d29a690d`).

## Decision record

- Problem and evidence. The investigation found the game-authoring path blocked by non-addressable editor/Luau UI, incomplete editor.request parity, source-only shape/constraint/actor paths, and TDM lifecycle gaps. The agent UI scenario also exposed a real Luau widget feedback oscillation and a tracked-widget between-frame race.
- Rejected alternatives. Creating a parallel UI automation framework was rejected because `agent.gui_scan/gui_button` and `uiTrackWidget` already exist; adding a second editor request handler was rejected because `creative-authoring.cpp` already owns the shared request surface; marking source-present features complete or trusting historical runs was rejected because current runtime scenarios exposed stale project ids and widget bugs.
- Chosen option. Extend the existing tracked-widget registry and Luau app UI result path; extend the existing `editor.request` and MapEditor owners for shape/group/primary; reuse existing scenarios with isolated pinned runs and capture exact journals/screenshots. TDM remains the end-to-end acceptance target; run a two-client TDM demo on the current generation to verify the path while leaving unimplemented stages open.
- Falsifiable check. Run `agent_ui_addressability_v1` on a pinned current generation: real pointer clicks must correlate `agent.gui.button` with owner events and produce screenshots; checkbox/slider must not oscillate; Map Editor add-object and shape events must appear; missing id must fail. Run two-client TDM and observe round phases, results, next round, both clients' snapshots/poses and no crash. These passed in runs above; remaining Stage 1-3 gaps stay open in their issues.

## Remaining work

Ladders (`issue-85972a461f00`), authored constraints (`issue-eb696e143a41`), primitive-part actor/runtime limbs (`issue-e449b56a4e8b`, `issue-95ed539d592d`), dynamic curved-shape physics/ellipsoid scaling (`issue-5810e023e925`), broader shared object ops/Explorer model rows/arrow proof (`issue-0ab11baa2e13`, `issue-d021422a7e40`), runtime authored-object properties/block-bound triggers (`issue-71388a825c56`, `issue-90346cebf5f2`), Luau authority/reload cleanup (`issue-e81cbdbe36ed`), TDM lifecycle cleanup (`issue-001bcfd0a0e5`), Luau GUI migration (`issue-abf78ac324d9`), live mode catalog (`issue-495b31431059`), and full TDM end-to-end acceptance with live edits and human visual review (`issue-734b62c71cd1`).
