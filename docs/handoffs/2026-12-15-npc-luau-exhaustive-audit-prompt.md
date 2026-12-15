# NPC Luau migration audit prompt

## Audit follow-up — 2026-12-15

See 2026-12-15-npc-luau-audit-findings.md for source traces, capability gaps,
recording observations and the ordered proof plan. The linked branch inventory
and repository coverage ledger are a lexical review queue. Semantic review
and external dispatch coverage remain open. The next task is to resolve the
FCS goal arbitration path and prove a live script revision changes an actual
NPC goal. Keep the parent issue open.

Copy the prompt below into a new agent. The agent should append its findings to issue-b3d7a9a0efb8 and link any inventory files from that issue.

## Prompt

You are auditing C:\mimita-v9. Your deliverable is a complete, evidence-backed inventory of every place that controls NPC behavior and a concrete migration and proof plan for server Luau. Work in the shared checkout and follow AGENTS.md and docs/ROUTER.md. Read the NPC behavior, Luau scripting, replay, runtime scenario validation and coordination specifications. Read the existing issue issue-b3d7a9a0efb8 and the handoff docs/handoffs/2026-12-14-luau-npc-cold-agent-handoff.md. Preserve other agents' changes.

### Goal

Every NPC policy decision is authored in live server Luau. Fun Counter Strike is the first mode to demonstrate this. The same generic capabilities must support other modes and actor archetypes. Luau owns goals, perception policy and memory, target and weapon choices, team coordination, route selection and replanning, movement technique selection and sequencing, action timing, dialogue and recovery. C++ owns actor lifecycle, authoritative world facts, bounded queries and path computation, shared simulation and action execution, legality, collision, networking and presentation. Record any boundary ambiguity explicitly.

### Audit the whole repository

1. Record the checkout revision, dirty paths and audit time. Enumerate tracked and untracked files with git ls-files --cached --others --exclude-standard. Account for submodules, generated registries, ignored runtime inputs and build-selected sources where relevant. Avoid reading secrets. Maintain a coverage ledger showing files inspected, excluded with reason, and still unresolved.
2. Search across source, headers, scripts, configuration, assets with behavior references, mode definitions, build manifests, tests and documentation. Start from NPC types, actor IDs, update entry points, behavior providers, callbacks, capability registration, movement and navigation inputs, mode state, and event names. Follow calls, dispatch tables, overrides, feature flags, configuration loaders and runtime consumers in both directions. Expand searches when you find new names. Include indirect C++ decisions in server mode code, shared actor code, module fallbacks and Lua bindings. Distinguish active, conditional, legacy, unreachable and unverified paths with evidence.
3. Inspect each decision branch and state transition. Include spawn and profile selection, sensing and memory, goals and objectives, target selection, team strategy, route scoring and commitment, traversal, movement input, recovery, gameplay action selection, animation and speech intent, tuning values and random choices. Identify the underlying shared engine mechanisms separately. Include mode-specific overrides and any native fallback that can still act after Luau is enabled.
4. Inspect the Luau host registration and capability manifest together. Follow each API to its native consumer, authorization, return values, error path and proof event. Check whether the operation is genuinely available to NPCs or only to players. Find declared APIs with no implementation and implementations missing from the manifest. Identify live reload, script selection, revision tracking, state preservation and rollback behavior.

### Required inventory

For each distinct decision site, append a row to the issue or to a linked inventory file indexed from the issue. Include a stable row ID, file and line, symbol and relevant branch, caller and reachability, inputs and configuration, decision and outputs, current owner, existing Luau API and native consumer, target Luau module responsibility, missing generic capability, native mechanism to retain, removal or migration action, evidence event and proof status. Split a function into rows when it makes different decisions. Include exact call chains for representative end-to-end flows and all unresolved cases. Group pure mechanics separately with reasons for keeping them native.

For each search record the exact command, roots, hit counts, positive controls and disposition of results. Report totals for files and decision rows by status. Reconcile the discovered sites against the ledger and list any unreviewed files or dynamic dispatch that prevents a completeness claim. Do not stop at keyword hits or treat an empty search as proof of absence. If the issue cannot hold the entire inventory, attach a durable, complete inventory file, link it from the issue and record its row count and location there.

### Migration plan

For each row, specify what to move into Luau, the existing native owner to call, the smallest missing observation or action contract, and how to remove the competing native decision after proof. Describe inputs, outputs, authority, failure handling, tick ordering and revision identity for proposed capabilities. Reuse shared player action and physics paths. Keep physical execution and authoritative validation in C++. Provide dependency ordered slices beginning with one live Fun Counter Strike policy edit, then the full mode and reusable archetypes. Identify changes that need a C++ build once to expose a capability and subsequent edits that should hot reload. Link existing FCS, navigation and payload issues instead of duplicating them.

### Recording evidence

Inspect devscripts/scenarios/user/scenario-20261215_152103.jsonl read only. The source is the user's solo movement recording on dust2cyberiav4. The initial audit found schema 2, 60 Hz, 9,232 client ticks, 9,231 server ticks, a valid footer and only player:1 in the actor tracks. The user describes combined rocket jumps, air strafing with A/D or W, bunny hopping and dash/down-dash actions, plus one shotgun knockback example. Inspect the actual fields and tick alignment before attributing a movement outcome to an action. The header reports client sandbox and server TDM, and has an empty journal path. Actor contact arrays were empty in the initial scan. Check the nested collision fields and any available supporting journal before claiming contact or ability resets. The recording has no opponent or squad examples.

The client tick flags were true on 7,141 ticks for jump, 168 for jump_pressed, 288 for dash_pressed and 122 for down_dash_pressed. These are field counts, not verified maneuver counts. Client collision records contain contact counts and ground flags. Server actor records contain input, position and velocity. Check what is missing, including action outcomes and world identity, before using this trace as a proof oracle.

Produce a short list of useful segments with tick ranges, observed inputs and state, outcome, confidence and missing evidence. Record units and coordinate conventions from the code. Separate the user's description from observations. Explain how to turn a segment into a reusable Luau skill with preconditions, feedback, completion and interruption conditions. Compare the reference trace with varied starts, goals and routes. Exact replay can check fidelity on compatible content. Dynamic policy must respond to current state and find another valid route when conditions change. Do not claim that a recording automatically produces a policy.

### Proof plan

Read the existing Gate 1 and Gate 2 contracts. For each migration slice, specify the real runtime scenario, required and forbidden events, expected fields, assertion IDs, numeric tolerances and their sources. Join script revision and decision ID to requested action, native acceptance or rejection, actual outcome and goal progress. Include a live edit that changes behavior without rebuilding C++ or respawning the NPC, invalid edit rollback, a deliberate wrong-policy mutation, alternate routes, and regressions for shared modes. Include runtime identity, journal paths, server tick and client frame budgets, and criteria for human review of the same visible run. Identify missing instrumentation and scenarios as work to implement. Solo movement data cannot prove opponent or team behavior.

### Deliver

Append the findings, inventory links, coverage totals, unresolved questions and ordered implementation tasks to issue-b3d7a9a0efb8. Update the handoff with the next concrete task and references. Keep the audit focused on source and proof design. Preserve the user's recording and existing unrelated changes. Follow the repository's coordination and build authority rules if later implementation is authorized. Report source inspection, runtime observations and human acceptance separately. Leave the behavior issue open until its proof requirements are met.

