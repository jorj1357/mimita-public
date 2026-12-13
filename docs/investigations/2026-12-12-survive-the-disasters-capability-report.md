# MiMITA capability investigation: Survive the Disasters

**As of:** 2026-12-12  
**Specification:** [Survive the Disasters — Executable Flow & Regression Contracts v1](https://chatgpt.com/space/page_5111aea2eddc8191b725eb2b63e459a3)  
**Investigated commit:** `0a323033c75859ac50b73a7f9282f7a4371ac076`  
**Scope:** read-only repository investigation; no production code changed.

## Executive findings

- The checkout already has substantial Survive-the-Disasters core behavior: deterministic selection, no immediate repeat, round lifecycle, survivor awards, a points ledger, touch-pad unlock, disaster packages, physical primitives, NPC spawn, environment override and cleanup.
- Historical generation-1012 runtime evidence proves several core slices. It records 35 rounds ended, 0 immediate repeats, 21 awards, durable counter restart, a points unlock and cleanup with 0 orphans. The same changelog says primitive contact events were not observed and item equip, client points mirror and other behaviors were deferred.
- On-disk journals examined for 2026-12-12 contain package-load observations, but the `run.json` manifests identify the live runtime as **Vehicle Arena — Rocket League Free Play** on `rl_arena`. Those observations prove catalog scanning/package loading only, not Survive gameplay or any requested authoring flow.
- There are no checked-in scenarios for the 86 IDs in this parent specification. Existing Luau/RPG/map-editor scenarios are useful infrastructure but do not satisfy these contracts without matching their assertions.
- Generic causal logging, assertion evaluation, performance gates and issue-linked runtime proof exist. The requested universal `causes[]` event graph is not in the canonical gameplay JSONL contract. Mutation testing is described as a desired practice in the continuous-evidence spec, but no complete generic mutation runner was identified.
- This is a capability map, not an implementation plan authorization. The largest design conflict is whether Luau owns only disaster content or also the four-phase director. Existing Luau annex assigns scheduling to the native runtime; the new executable flow assigns phase/round management to Luau.

## Checkout, journals, and search scope

Working tree was already dirty. Existing edits were preserved. HEAD was `0a323033c75859ac50b73a7f9282f7a4371ac076`.

Searches covered `src`, `config`, `devscripts`, `docs/specs`, `docs/workflows`, `docs/regressions`, `build`, `.dev` for disaster, survive, Luau, project, command, event, assertion, mutation and scenario terms; focused follow-up searches covered terminal dispatch, disaster event families, scenario assertions and currentgame. Historical docs were used to locate earlier evidence, not treated as current runtime proof.

Six active journal files existed across two 2026-12-12 run folders, with rotated segments. Both manifests identify the process context as Rocket League Free Play. In `20261212_174123_01`, server PID 19248 is reported `build_match=false`; in `20261212_035546_01`, server PID 28916 and client PID 17804 are on `rl_arena` / Vehicle Arena Free Play with matching build identity. The server journals contain `disaster.package.loaded` for `avalanche` and `jason_fog`, emitted at tick 0 by `DisasterCatalog::loadDirectory`. Example payload:

```json
{"event":"disaster.package.loaded","correlation_id":"avalanche","event_id":"DUEL_1","fields":{"bodies":48,"catalog":"survive","duration":45.0,"id":"avalanche","npcs":1,"path":"config\\disasters\\survive\\avalanche\\config.json","primitives":3},"instance_id":"server-01","run_id":"20261212_174123_01","tick":0,"seq":56}
```

This event has `event_id`, per-process `seq`, `run_id`, `instance_id`, `tick`, and `correlation_id`; it has no causal predecessor array. No matching runtime events for a Survive round, awards, scenario assertions, or a completed disaster were located in those current run journals.

## Capability profiles

Each requirement in the JSON matrix points to one of these profiles. The profile supplies source references, discovered execution path, known event and payload mapping, existing assertion/scenario coverage, test commands, historical evidence, gaps, minimal recommendation and unresolved decisions. `function signatures` are listed where verified; uncollected signatures are called out rather than invented.

### Launch, project and text editing — STD-001..009, EDIT-01..11

Current menu, map-editor project and world-project owners exist, but the exact specified click-to-authoritative-state paths were not fully traced here. For all these IDs, spec-specific events/assertions and checked-in regression scenarios were not located. EDIT capabilities are classified `UNKNOWN` because this pass did not exhaustively resolve every text widget/input owner; absence of the new event name does not prove the underlying editor operation is missing.

Recommended next step: map existing input routing and project store owners; use visible, bounded UI scenarios and inspect actual widget state and rendered bounds. Preserve unknown editor sub-capabilities until traced.

### Empty project, live simulation and map editing — STD-005..009, MAP-01..07

Map editor and world edit subsystems are present. The report found no scenario assertions for exact entity-count changes, stable-ID cross-view agreement, transform/collider/render parity, undo, roof traversal, save/reload geometry or anchor/weld physics under these IDs. The existing generic systems are partial capability evidence, not proof of each acceptance.

Recommended next step: map these checks onto the existing project/entity/collision owners and the scenario runner; inspect current event producers before deciding whether instrumentation is missing.

### Luau authoring and script lifecycle — LUA-01..10

The repository contains a Luau host/runtime/code editor and existing scenarios:
- `devscripts/scenarios/luau_sandbox_remote_project_v1.json`
- `devscripts/scenarios/luau_sandbox_items_weapons_v1.json`
- `devscripts/scenarios/luau_sandbox_grab_prompts_v1.json`
- `devscripts/scenarios/luau_profile_save_load_v1.json`
- `devscripts/scenarios/luau_rpg_capabilities_v1.json`

They are not equivalent to script IDs, folder moves, selected child activation, independent concurrent lifecycles, callback teardown, compile-error rollback, unauthorized client writes or budget isolation in LUA-01..10. No matching LUA journal was located.

**Architecture conflict:** `docs/specs/gamemodes/disaster-luau-packages.md` says the native runtime owns when a disaster starts/runs/ends and Luau owns its content. The main survive spec says Luau is not required for core content. This new parent page seeks an authored Luau round manager and a fully novel script-created disaster. Resolve intended ownership and sandbox/permission policy before implementation tickets.

### Commands and round manager — CMD-01..05, ROUND-01..08

Generic terminal command infrastructure exists. A repository search for `currentgame` did not find an implementation in `src`, `config` or `devscripts`; thus CMD is classified `IMPLEMENTATION_MISSING` for the specific requested command contract. The minimal direction is a generic project-defined command registry backed by existing command authority, not a disaster-specific native dispatcher.

The core round implementation exists partially in `disaster-runtime.*` and `server-gamemode.cpp`. The declared pure functions include deterministic seed, selection, configuration, begin, duration test and self-test. Server mode setup wires selection and primitive Begin/Tick/End into mode phases. Historical run evidence is substantial:
- Run `20261203_230922`, generation 1012: 37 selections, 35 round ends, 0 immediate repeats; no-repeat IDs and duration were recorded.
- Run `20261204_000503`, generation 1012: points/shop and zero-survivor control; no duplicate award or point decrease.
- Run `20261204_002524`: process restart loaded disaster counter 51 and continued at 52.

This does not verify the new page’s exact Luau causal phases, 15/3/30/5 second schedule, multi-client agreement, join/disconnect transitions, or mutation controls. No ROUND-01..08 scenario file was found.

Available launch profiles are `devscripts/dev-profiles/survive-core.json` and `survive-proof.json`. The relevant supported command shape is `python devscripts/dev-loop.py --profile survive-core --headless`; this investigation did not execute it. The CLI's `--scenario-explain` mode can inspect a future scenario without running.

### Revolver Jason — RJ-01..07

The disaster primitive runtime can spawn a Jason through shared NPC ownership, and `config/disasters/survive/jason_fog/config.json` is present. Historical notes say Jason spawned and moved in run `20261203_223054`. These are partial evidence. No RJ contract scenario was located, and no evidence proves preset immutability, all loadout/aim values, movement displacement threshold, or the full same-ID target → projectile → damage → death chain.

### Physics and disaster primitives — PHY-01..08

Reusable package validation, primitive spawn/contact/cleanup, physical entity, constraints and shared damage owners exist. Exact source event producers include `disaster.primitive.spawn`, `disaster.contact.begin`, `disaster.contact.damage`, `disaster.contact.end`, `disaster.environment.apply`, `disaster.cleanup.done`, `disaster.budget.exceeded` and `disaster.tick_overrun`. Their exact fields should be read from the cited producer lines before creating issues.

`disasterPrimitivesSelfTest(std::string&)` exists in source but a direct invocation/CLI path was not found. It is not runtime proof. Historical generation-1012 notes report 14 snow spheres and cleanup of 300 bodies/10 NPCs with 0 orphans; contact begin/damage/end were specifically still unobserved. No PHY-01..08 scenario exists.

### Shop and persistence — SHOP-01..04, DATA-01..04

A touch interaction, survival point owner and one shop-pad unlock path exist. Historical run `20261204_000503` documented a 100-point unlock, repeat response `already_owned`, and a monotonically increasing balance. The changelog says the first pad records a lifetime unlock but does not equip the weapon until the per-player hotbar owner exists. No physical inventory grant/equip/use/drop proof or reconnect-exactly-once scenario was found.

Source and prior event names use `survive.points.awarded` and `survive.tool.unlock`; the parent proposes `mode.points.awarded`. Canonical-name reconciliation is needed before any new event producer. The `mode-points-ledger.md` document is still draft and lists unresolved server ledger location/player identity and cross-server continuity.

### Environment and presentation — ENV-01..05

The server disaster environment packet and client fog override exist. Historical runtime evidence records fog apply and clear. This does not establish ambient color live edits, music lifecycle, environment cycling/owned prop cleanup, damage accumulation/reset policy, client parity for every field, or authorization behavior. No ENV regression scenario found.

### Gold end-to-end flow — GOLD-01..08

The generic dev-loop scenario runner supports start/step/assert/finish records and optional perf gates. Canonical journals use process identity, sequence/tick and correlation ID. Issue proof tooling can require a passing `scenario.finished` event. Existing scripts/docs describe negative controls and mutation/continuous regression practice. No integrated GOLD suite exists, and current journals are not matching runs.

A conservative implementation path is several composable, pinned scenarios whose evidence links through project/script/package hashes and issue proof IDs; keep publication, multi-client authority and human visual acceptance as separate gates.

## Shared infrastructure audit

| Infrastructure | Current capability | Gap against parent contract |
|---|---|---|
| Causal event correlation | `event_id`, `seq`, `run_id`, `instance_id`, `tick`, optional `correlation_id`; cross-process journals are separate. `event-driven-runtime.md` specifies `caused_by` in its own use. | No universal `causes[]` causal DAG in gameplay JSONL. Sequence is ordering evidence, not causal proof. Adopt/reuse canonical event envelope carefully before requiring causal edges everywhere. |
| Assertion evaluation | Dev-loop emits `scenario.assert` with expected/actual/tolerance/passed; `scenario.finished` includes `assertions_evaluated`. | No requirement-specific assertion definitions or scenario files for these 86 IDs. |
| Assertion history | Append-only per-instance journals and proof references in coordination state. | No requirement-level cross-run evidence index/history identified for these IDs. |
| Mutation testing | `continuous-evidence-and-regression-loop.md` calls for relevant negative/mutation checks and detects weakened assertions. | No general mutation runner mapped to this capability set; mostly documented/manual control practice. |
| Performance gates | Dev-loop perf gate integration and `devscripts/perf-goal-gate.py` exist. | No disaster-specific budgets/gates mapped to runtime phases, script budget or population scale. |
| Regression-to-issue mapping | Coordinator proof records can tie runtime evidence/scenario verdicts to issue/task and enforce runtime proof before close. | No mapping from each STD/EDIT/MAP/LUA/CMD/ROUND/RJ/PHY/SHOP/DATA/ENV/GOLD requirement ID to a checked-in test and owning issue. |
| Read-only negative evidence | Exact searched path families and current run manifests were inspected. | Search coverage does not prove every unsupported implementation absent; matrix uses UNKNOWN/partial where not fully traced. |

## Exact test and inspection commands

These commands were identified but **not run**; this task requested an investigation and test-command inventory, not a new runtime test.

```powershell
# Inspect supported dev-loop options
python devscripts/dev-loop.py --help

# Existing profile launch/control shape; would launch/control runtime if run
python devscripts/dev-loop.py --profile survive-core --headless

# Explain a scenario without executing it
python devscripts/dev-loop.py --scenario-explain --scenario-file <scenario.json>

# Execute a scenario through an already running root dev-loop
python devscripts/dev-loop.py --scenario-file <scenario.json>

# Existing nearby Luau scenario example, not a full LUA-contract test
python devscripts/dev-loop.py --scenario-explain --scenario-file devscripts/scenarios/luau_sandbox_remote_project_v1.json
```

Pure self-test functions were declared but no callable command/test registry path was found for `disasterRuntimeSelfTest` or `disasterPrimitivesSelfTest`. Do not invent a command.

## Requirement-by-requirement matrix

The companion JSON contains all **86** requirement IDs. Each row preserves the exact action/causal chain and acceptance text from the specification, carries independent classification values and points to its evidence profile. Profiles include implementation references, function signatures or explicit signature gaps, observed path, event/payload evidence, journals, assertions, scenarios, commands, historical results, missing instrumentation, recommended minimal reuse, and dependencies/open decisions.

Status labels use the requested vocabulary. `UNTESTED` means no matching run was executed or verified in this investigation; historical evidence is described separately and never elevated to current verification. `IMPLEMENTATION_MISSING` is used only for the searched currentgame dispatcher; broad editor/authoring areas remain partial or unknown.

## Recommended issue sequencing

1. Resolve the native-vs-Luau director ownership and canonical event envelope, then document causal proof representation.
2. Build the authoring foundation contracts: project creation, text editing, map editor state observation, and Luau file lifecycle.
3. Add generic project-defined terminal command registration and catalog snapshot/forced selection.
4. Add per-contract scenarios for round lifecycle, Jason, physics primitives, shop/persistence and environment using current authoritative owners.
5. Compose GOLD flows from those scenario steps and issue proof references; add mutation controls only where the check can be safely isolated.
6. Keep package publication, client asset/hash validation, permission model, and human-visible verification as explicit later gates.

No production code, config, tests, builds, launches or external issues were changed by this investigation.

## Source reference index (exact checkout lines)

- Project create/open: `src/mapeditor/map-editor-projects.cpp:231-358` (`openProject`, `activateWorldProject`, creation path and `world-project.created`); command surface at 542-607. Persistent project creation: `src/worldproject/world-project-store.cpp:650-669` (`WorldProjectStore::createFromMap`).
- Text editor: `src/luau/luau-code-editor.cpp:52-58` event helper; 98-149 insertion/undo snapshot; 212-268 run/undo/redo; 323+ document open; 461+ key handling.
- Luau lifecycle: `src/luau/luau-script-host.cpp:3521-3707` reload and poll; 4116-4133 runtime start and `luau.script.started`; server/client poll callsites at 4359 and 4412.
- Disaster selection: `src/gamemode/disaster-runtime.cpp:16-112` seed/select/configure/begin/duration; 152-267 pure self-test.
- Package validation/catalog: `src/gamemode/disaster-package.cpp:266-338` validation; 340-409 file parse/load; 431-523 catalog scan and load event; 528-558 reload polling.
- Disaster primitives: `src/gamemode/disaster-primitives.cpp:134-142` event helper; 233-362 body spawn; 363-492 NPC spawn; 565-742 contact processing; 788-1005 lifecycle/cleanup; 1040-1108 self-test.
- Server round path: `src/network/server-gamemode.cpp:3608-3627` pack/catalog selection context; 3775-3822 touch unlock checks/results; 8194-8216 award events; 12097-12100 Begin hooks; 12198 ACTIVE tick; 12286 duration check; 12351 cleanup tick.
- Points and counter: `src/gamemode/mode-points.cpp:60-80` identity/ledger setup; 102-223 configuration, award and unlock; 259+ save. `src/gamemode/survive-counter.cpp:102-177` counter configure/load and advance.
- Generic scenario infrastructure: `devscripts/dev-loop.py:7496` event set; 7728-7753 assertion and verdict writes; 6780-6904 performance gate path.

Where this index marks a symbol as untraced, the matrix does not claim a complete execution path for that requirement. The numbered ranges are source references for the existing owner, not proof that every acceptance criterion in the parent specification is implemented.
