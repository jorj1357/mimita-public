# issue-fc2dadbf5bd3: AI-authored live Lua disaster from in-game request

## Human report (verbatim, immutable)

> parent issue goal: i can ask AI to do  live lua code edits/generation e.g. im plauing survive the disasters, i ask for  a new disaster that is like total novel, e.g. crates falling frmo teh sky, ai can get that, mmake a new .lua file for that disaster live, it shown live to be working live 
> an hten i can have that disaster happening to me in real time like sub 1 sec 
> no hot reload of c++ needed its just  lua 
> 
> then sub issues is like
> idk 
> what do we have what do we not have 
> what is there what isnt there
> etc
> and what has passed tests and hasnt passed tests
> then each sub issue passes and fixes its 
> well
> issues can pass but its like likelihoods, it can be 99.9999% sure its working but awlwas that little percent it migh te bbe broken 
> so we should try to get to that 99.99999% likelihoold its wroking, bc if we reallt do have runtime proof, of events.jsonl, with the expected and actual ordering and values matching, and assert tests pass, and mutated assert tests pass/fail if desigend to fail, and regression tests pass, and befoerhand we inesitgate like ok what do we ned e.g. rocket league issue we need diffrent phsics not expanding our exiistng bc our existing not super good 
> so its liek research is an issue part of the isuse seeing if we eeven n
> do we make code all oruselevs or can we get with new exsiting thing taht does what we re doing 
> etc
> and thn that is gate 1 and making gate 1 better more proving 
> as close to 0% lieklihood that if gate 1 passes then gate 2 wont pss


## Triage

### 2026-12-13T18:07:15.709Z — luau-live-disaster-issue-design

Summary: End-to-end proof that an AI coding agent can add a novel disaster as a new Luau file during live Survive the Disasters play, activate it without a C++ rebuild, and produce its first in-world effect within one second of save.
Owner: (unchanged)
Priority: high

## Task linked

### 2026-12-13T18:08:17.122Z — luau-live-disaster-issue-design

Task: live-disaster-capability-inventory (step 1)

## Task linked

### 2026-12-13T18:08:18.617Z — luau-live-disaster-issue-design

Task: live-disaster-file-lifecycle (step 2)

## Task linked

### 2026-12-13T18:08:20.199Z — luau-live-disaster-issue-design

Task: live-disaster-ai-authoring (step 3)

## Task linked

### 2026-12-13T18:08:21.970Z — luau-live-disaster-issue-design

Task: live-disaster-crate-fall-slice (step 4)

## Task linked

### 2026-12-13T18:08:23.450Z — luau-live-disaster-issue-design

Task: live-disaster-integrated-gate1 (step 5)

## Task linked

### 2026-12-13T18:08:25.193Z — luau-live-disaster-issue-design

Task: live-disaster-human-gate2 (step 6)

## Plan ready

### 2026-12-13T18:09:26.851Z — luau-live-disaster-issue-design

Packet: docs/handoffs/2026-12-13-ai-authored-live-lua-disaster-plan.md
Estimate hours: 0.00
Next check: Claim live-disaster-capability-inventory; trace current Wasp runtime evidence and exact owners; write the reviewed spec before feature implementation.

## Agent suggestion

### 2026-12-13T18:28:41.497Z — live-lua-readonly-inventory

Read-only implementation handoff completed: docs/handoffs/2026-12-13-ai-authored-live-lua-disaster-readonly-handoff.md. Key gap is live new-file registration/deletion into the existing Luau project manifest/runtime; edits to already registered scripts have a reload path. Current Luau disaster definition API/catalog path is absent in inspected source; disaster package DRAFT describes target. Existing project store and physical-part/native disaster owners are likely reusable, pending write-agent confirmation. Wasp evidence is useful but does not prove file add/edit/delete and is not a formal issue run. Shared checkout was dirty and a build was in progress; no source/build/runtime changes made. Handoff includes function map, existing evidence/limits, exact files/specs to inspect, event chain, regression/mutation assertions, and write sequence. Gate 1 remains pending.

## User context

### 2026-12-13T18:30:15.957Z — opencode

<!-- user-context:ctx-04c430210a6e -->
Context: `ctx-04c430210a6e`
Source reference: `ses_d8f548f4dffedjldMTwWXoJupG:msg_270ab70af001fE6OM4x3bOxWaD`

> AI-authored live Lua disaster: read-only implementation handoff
> Date: 2026-12-13 (UTC)
> 
> Parent issue: issue-fc2dadbf5bd3 — AI-authored live Lua disaster from an in-game request.
> 
> Related issues: issue-495b31431059 (Lua-first game architecture), issue-72fedaa9334b (Wasp Swarm Lua disaster), and issue-e3703b9886e9 (round/disaster lifecycle context).
> Read/write boundary
> This is a read-only capability investigation. No gameplay source, configuration, or runtime was changed or exercised in this pass. The checkout is dirty with work from multiple agents, and a whole-game build was active when inspected. Treat every uncommitted item listed below as shared in-progress work. The implementation agent must re-check the live tree and coordination ownership before editing.
> 
> Repository baseline observed: branch codex/creative-studio, HEAD 93b972e721c248efcc3f9b45388acd380947eb82. The published generation observed during this pass was stale relative to the checkout (generation 20, last success 2026-12-10); dev-loop reported a whole-game build in progress. Do not infer that current dirty source has shipped.
> Intended user outcome
> While playing Survive the Disasters, the user asks an AI coding agent for a novel disaster, such as crates falling from the sky. The agent writes a Lua file into the active project. The running server discovers, validates, activates, and executes it without rebuilding C++. The disaster becomes observable in live play in under one second, and its events can be traced to the request, source revision, round, and resulting world state.
> 
> This handoff addresses registration and runtime readiness. It does not implement an embedded AI prompt or claim that the full user outcome is available today.
> Capability inventory
> Capability	Current evidence	Readiness
> Run authoritative Luau scripts in a project	src/luau/luau-script-host.cpp; current docs/specs/mods/luau-scripting.md	Present; verify against published generation
> Detect edits to an already registered script	checkExternalFiles in src/luau/luau-script-host.cpp; emits code_editor.external_change.detected and validates candidate	Present/partial; current watcher indexes existing docs by basename
> Activate a valid edit at a safe runtime boundary	reloadRuntime and syncProjectRuntime in src/luau/luau-script-host.cpp; emits luau.script.reloaded, code_editor.live_reload.applied, code_editor.external_change.applied	Present for known scripts; runtime proof needed
> Discover a newly added .luau file as a script	checkExternalFiles scans materialized working/scripts/*.luau, but compares only against current docs; it does not create a new script document/manifest entry	Missing in current observed implementation
> Detect deletion and unregister/clean up the running script	External watcher has no observed delete-to-manifest path; project store has stale-readable-file cleanup only when writes go through it	Partial/missing; lifecycle behavior must be designed and proven
> Keep project script manifest and blobs consistent	WorldProjectStore::readWorkingScripts / writeWorkingScripts in src/worldproject/world-project-store.cpp	Present for store-mediated edits; external file watcher needs safe integration
> Read current round/disaster identity from Luau	api_game_round and api_game_on_round_phase in src/luau/luau-script-host.cpp; mimita.game.round and mimita.game.on_round_phase in current dirty capabilities/API files	In-progress source, not proven in published runtime
> Define/register Lua disaster as a selectable catalog item	docs/specs/gamemodes/disaster-luau-packages.md proposes disaster.luau, manifest/config, and mimita.disaster.define; no corresponding observed Luau registration API	Missing in observed source; target spec is draft
> Native crate physics and world replication	api_entity_spawn_part in src/luau/luau-script-host.cpp creates a physical replicated part; disaster-primitives.cpp also owns native spawn_physics_body	Reusable primitives appear present; validate contact and cleanup behavior at runtime
> Shared damage owner	api_actor_apply_damage in src/luau/luau-script-host.cpp; native disaster contact-damage path in src/gamemode/disaster-primitives.cpp	Exists, but Wasp evidence exposed attacker=self/environment semantics; do not invent another damage path
> Disaster catalog scans Lua packages	DisasterCatalog::loadDirectory in src/gamemode/disaster-package.cpp is JSON/config driven; candidates are JSON. DisasterCatalog::pollReload has no observed caller in the repository search performed	Missing/partial; verify call graph before extending
> Trace the full live-edit-to-gameplay causal chain	Existing live-edit and Luau world events exist; Wasp run recorded world events	Partial; current events do not yet establish a complete correlated request→source→activation→disaster→world-state proof
> Embedded AI prompt that generates code	No implementation identified in this pass	Unverified/missing; separate from an external coding agent writing a project file
> Source map for the write agent
> Luau host and file lifecycle
> - src/luau/luau-script-host.cpp
>   - checkExternalFiles (around lines 3708–3786): server-side scan of working/scripts/*.luau; detects changes only for already-known script docs; compares by basename; compile-checks candidate; emits external-change diagnostics.
>   - reloadRuntime (around line 3816): swaps known script VMs at the runtime boundary and preserves unchanged script state; changed/removed script stop behavior is handled here.
>   - syncProjectRuntime (around lines 4021–4077): reads project state, checks file changes/signature, and triggers synchronization/reload.
>   - Locate and verify the actual poll interval (pollIntervalMs/`nextPollMs`) before promising sub-second activation. The Luau spec says 100 ms, but the implementation default was not confirmed in this inventory.
>   - api_game_round / api_game_on_round_phase (around line 3244): round context and phase callback APIs, currently in dirty source.
>   - api_entity_spawn_part (around line 1994), api_entity_remove_part (~2069), api_part_set_physics (~2094), api_part_impulse (~2123), api_part_apply_force (~2145): available world-object APIs. api_part_apply_force is a dirty-tree change and was not part of the published Wasp generation.
>   - api_actor_apply_damage (~3031): common Luau damage bridge; inspect attacker/cause semantics before using it for falling-crate damage.
>   - Search emitEffect and scriptFields to determine whether script/project/hash/tick identity is automatically attached to world events. If not, add bounded correlation fields through the owning event path, not a second logger.
> Project persistence
> - src/worldproject/world-project-store.cpp
>   - dataRoot (around lines 111–126): MIMITA_WORLD_PROJECTS, otherwise LocalAppData/AppData/platform fallback.
>   - readWorkingScripts (around line 887): reads working/scripts.json plus immutable content-addressed blobs.
>   - writeWorkingScripts (around lines 910–951): writes blobs, materializes readable files under working/scripts/, removes stale materialized .luau files, atomically writes the manifest.
> - External edits must reconcile with this canonical manifest/blob state. Do not make the loose materialized directory a second source of truth.
> - Use rg -n "writeWorkingScripts|readWorkingScripts" src and inspect every caller before changing ownership or persistence semantics.
> Disaster runtime
> - src/gamemode/disaster-package.cpp
>   - DisasterCatalog::loadDirectory (around line 431) scans JSON-based disaster directories/configs and emits package-loaded events.
>   - DisasterCatalog::pollReload (around line 528) polls JSON timestamps; repository search found no call site. Confirm this before relying on catalog hot reload.
>   - ModePackRegistry::loadDirectory loads the disaster catalog.
> - src/gamemode/disaster-primitives.cpp
>   - isSupportedPrimitive accepts luau_script, but disasterPrimitivesTick has no observed luau_script execution branch. Do not mistake schema acceptance for execution.
>   - Native primitive path already owns spawn_physics_body, spawn_npc, contact damage, and cleanup. Prefer this existing scheduler/owner if the Lua package can invoke it safely.
> - config/disasters/survive/wasp_swarm/config.json is an untracked package file with type: luau_script. It is evidence of current shared work, not a shipped registration path.
> Specs and workflows to read before implementation
> The repository router is docs/ROUTER.md. For this feature, follow its routes and reconcile at least:
> - docs/specs/gamemodes/disaster-luau-packages.md
> - docs/specs/gamemodes/disaster-packages.md
> - docs/specs/gamemodes/disaster-primitives.md
> - docs/specs/gamemodes/survive-the-disasters.md
> - docs/specs/mods/luau-scripting.md
> - docs/specs/hotreload/live-editing-and-hot-reload-architecture.md
> - docs/specs/world-projects.md
> - docs/workflows/runtime-scenario-validation.md
> - docs/specs/dev-loop/quality-gates.md
> - docs/specs/debug-logging/canonical-jsonl.md
> - docs/specs/dev-loop/agent-proof-and-verification.md
> - docs/specs/dev-loop/agent-coordination.md and docs/specs/dev-loop/agent-lanes-build-authority.md
> The disaster Luau package spec is a DRAFT target, not proof of current behavior. Its desired shape is a package manifest plus disaster.luau, mimita.disaster.define, safe reload/removal, server authority, and reuse of existing native owners.
> Existing Wasp runtime evidence and limits
> docs/evidence/20261213-wasp-swarm.md records run 20261213_165739, generation 1206 (game-dll-20261213T164417993819Z-758e98), mode survive_disasters, map funworld3, server PID 26976/client PID 15108. It reports ten parts spawned/removed, four actor damage events, five sound broadcasts/receives, round selection, and no crash. Script scripts/wasp_swarm.luau hash: d2ced426aa8a1c4582ce8205515f09fdd329ba765a31fe0d72aefcaf3599f7ab.
> 
> Limitations recorded in the evidence report:
> - Project pin had to be set manually in the terminal; the then-published generation did not honor the profile's --luau-project selection.
> - Original script applied an impulse every tick, producing 4,980 impulse events in one round. A sampled force API and project environment fallback were later edited in the dirty tree, not in generation 1206.
> - Placeholder crate appearance, self/environment damage attribution, and host performance measurement remained open.
> - The issue has zero formal runs despite the evidence report. This is evidence useful for investigation, not a formal Gate 1 pass or proof of live add/edit/delete.
> Reuse decision for implementation planning
> Based on the inspected owners, the smallest likely change is to integrate new-file registration and deletion with the existing Luau project manifest/host lifecycle, then invoke the existing disaster package/runtime or existing physical-part primitives. A second Luau VM, second damage formula, or unrelated physics system is not justified by the present evidence. For a falling-crate slice, existing replicated physical parts appear sufficient unless a focused runtime experiment demonstrates a missing property such as authoritative contact, damage, cleanup, or stable identity.
> 
> This is an implementation hypothesis, not a finalized spec decision. Before code, the write agent must confirm it against the live tree, existing specs, owner call graph, coordination leases, and an actual Wasp baseline journal. If a different owner is required, record the evidence and decision in the spec before editing behavior.
> Recommended write-agent order
> 1. Re-run coordination sync/board and dev-loop --status; identify active owners, current build, and current published generation. Preserve all unrelated edits and runs.
> 2. Inspect current (not assumed baseline) contents of the source map above. Confirm whether the Wasp/runtime agent has already completed or changed any proposed work.
> 3. Update docs/specs/gamemodes/disaster-luau-packages.md with the exact package/file lifecycle, authority, event schema, scan/reload budget, failure handling, and acceptance numbers. Resolve its DRAFT decisions against package, project-store, and hot-reload specs before source edits.
> 4. Implement only the smallest missing lifecycle path: new file registration; validation; manifest/blob persistence or explicit staged candidate; safe activation; deletion/unregistration; cleanup; and no duplicate catalog/runtime owner.
> 5. Add bounded good/bad events with stable IDs and fields sufficient to join: project ID, script ID, source hash/revision, disaster ID, round ID/seed, server tick, operation/entity IDs, and reason on rejection/removal. Confirm through emitEffect that these fields do not already exist.
> 6. Keep the falling-crate slice minimal: select a Lua-authored disaster, spawn physical replicated crates on the server, observe a client, and verify cleanup/round-end. Reuse native contact/damage behavior only after semantics are confirmed.
> 7. Define scenario assertions for: added file detected→candidate validated→registered→activated→disaster selected→crate spawned→client observed→cleanup; edit changes hash and behavior without rebuild; invalid edit rejected while last-good revision remains active; delete unregisters and cleans owned entities; unrelated scripts and ordinary JSON disasters still work. Assert exact IDs, order, counts, and values; exclude setup events from the experiment.
> 8. Add paired negative/mutation controls that intentionally break registration, activation, entity correlation, and cleanup, and prove each is caught by its intended assertion. Then run regression scenarios and an actual live play scenario through the root dev-loop. A self-test alone is not runtime proof.
> 9. Capture exact executable/generation, config/project, script hashes, server/client run IDs, events.jsonl, scenario assertion report, mutation results, regression results, and time from saved file to first observed crate. The <1 s target must be measured with the actual polling path.
> 10. Close only after proof tasks verify Gate 1 and a human completes Gate 2. Build success alone does not prove the feature.
> Expected event chain to prove
> Use existing event names where their owner and fields fit. Names below marked required if absent are a schema requirement, not claims that the event currently exists.
> Order	Expected observation
> 1	File watcher observes new relative path and hash (required if absent; existing code_editor.external_change.detected is edit-oriented)
> 2	Candidate validation succeeds with project/script/source hash, or rejects with path/line/reason while last-good remains active
> 3	Manifest registration/persistence succeeds; stable script ID is assigned
> 4	Runtime activation reports script ID, old/new revision, server tick, elapsed reload time
> 5	Disaster definition/catalog selection reports disaster ID, round ID, seed, script revision
> 6	Server spawns crate with operation/entity ID and authoritative position/physics; independent state observation confirms it exists
> 7	Client replication/observation confirms the same entity ID
> 8	Round end or file removal unregisters script and removes owned entities exactly once
> The event contract should also include bad-path events for compile rejection, activation failure, permission denial, over-budget callback, duplicate registration, stale revision, failed persistence, missing owner entity, and cleanup timeout, as applicable. Rate-limit repeated diagnostics.
> Proof and status at handoff
> - Source/readiness inspection: performed, with dirty-tree caveat above.
> - Build evidence: no build performed by this read-only task; shared build was already active.
> - Runtime evidence: existing Wasp report summarized; no run started or controlled in this task.
> - Gate 1: pending. Existing runtime report is not formalized in issue run records and does not prove live new-file registration or removal.
> - Gate 2: not started; requires Gate 1 plus human review/play acceptance.
> - First falsifiable implementation claim: after the server sees a valid new Lua disaster file, its matching activation and crate-spawn events occur in causal order within 60 server ticks (1 second at 60 Hz), the client observes the same entity ID, and deleting the file cleans up that entity without a C++ build.  can u 
> 
> can u do this
