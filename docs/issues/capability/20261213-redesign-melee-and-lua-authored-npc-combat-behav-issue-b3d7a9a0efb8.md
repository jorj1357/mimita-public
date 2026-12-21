# issue-b3d7a9a0efb8: Redesign melee and Lua-authored NPC combat behavior

## Human report (verbatim, immutable)

> need to make it so melee behavior is better like it needs likea  whole like rethnking
> and npc behaovr both same time
> so that we can  get liek npcs to be doing rocket jumps and stuff and meele and rocket launchgin etc
> 
> bc i want to make it so the npcs are like better htan humans and liek fun to play against fun is like max of it
> 
> but i also want i idk
> 
> just neds more work
> 
> and planning
> so liek we could somewhat do that
> 
> bc the thing iw anted to do is also get lua to be good endouhg to make npc behavior be how its suposed to be like
> 
> bc we keep having to edit  .cpp to change npc behaivor make npcs behauve thru lua  and then
> 
> make entire games behave thru lua really bc  there is a lot of issues that i wnt to fix e.g. anim  snapping liek jitter issues but i cant because i mean i can but it woudl takea a long time and seems not worth it


## Agent suggestion

### 2026-12-13T16:56:28.921Z — melee-npc-lua-planning

Planning proposal (2026-12-13; based on this request and current spec review): treat melee feel and NPC behavior as one combat-experience program, but prove it through small slices. The north star is a fun, readable opponent that can mix shared melee, ranged weapons, and legal movement techniques; "better than humans" is a mode/profile design target, not an assumption that perfect aim or privileged information is fun.

Observed spec mismatch to resolve before implementation: `docs/specs/npc-behavior/npc-behavior.md` assigns NPC decision logic and technique arbitration to the hot C++ `npc-behavior` module (sections "Live numeric tuning" and "Technique arbitration"), while `docs/specs/mods/luau-scripting.md` Decision log (2026-12-10) says Luau should own behavior across modes and C++ should own reusable mechanisms. Keep physical movement, collision, authoritative damage, weapon legality, and networking with their existing native owners; settle whether Luau owns high-level NPC goals/tactics and how the hot C++ module becomes a generic action executor, rather than leaving two policy owners.

Proposed sequence:
1. Capability map: inspect current melee query/contact/damage and NPC action/technique owners; label present/partial/unknown from source and pinned runtime evidence. Reuse `docs/specs/weapons/melee/melee-weapons.md`, `docs/specs/npc-behavior/npc-behavior.md`, `docs/specs/mods/luau-scripting.md`, and the existing Lua-first parent issue. Do not rewrite validated melee authority as part of the policy change.
2. Behavior contract: define melee's desired feel and readable feedback, NPC skill/fairness tiers, tactical variety, commitment/recovery/spacing, weapon selection, movement-technique eligibility and legal failure behavior. Decide what "fun" is measured by (human review plus proxies such as action variety, meaningful hit/whiff exchanges, pressure/recovery, and no dominant repetitive tactic); proxies never replace play acceptance.
3. Lua boundary: expose bounded facts and legal actions through existing capability registry; Luau owns authored decision policy, while C++ executes and validates movement/weapon/combat primitives. Script errors/budget overruns preserve last-good behavior and are observable. Missing capabilities become a named primitive proposal backed by a scenario.
4. First proof slice: visible duel against one NPC that can intentionally choose a melee engage and a ranged/rocket option, and can perform a rocket jump only when weapon/ammo/health/cooldown/geometry rules permit. Same authoritative hit path as players. First make one behavior change in Luau, save/reload live, and prove the changed choice without recompiling C++.
5. Expand profiles and modes only after the slice passes: tactical archetypes and difficulty, squad tactics, then reusable mode rules. Animation snapping/jitter is a separate owner issue; connect the shared pose evidence if diagnosis shows NPC attack behavior causes or worsens it, rather than bundling animation repair into melee policy.

Proof requirements for the first slice: events identify script/project revision, actor/target IDs, decision tick, selected tactic, eligibility facts, requested action, native accept/reject reason, resulting movement/contact/damage, and causal parent event. Exclude spawn/warmup/setup events by explicit experiment start marker and entity IDs. Good: script revision activated; legal requested action accepted; intended melee/rocket outcome observed. Bad: C++ policy fallback silently made the choice; illegal action bypassed validation; repeated same tactic beyond authored cap; script error stalls/disables the game; damage differs from shared authoritative melee path. Accuracy: script save-to-active latency, action acceptance ratio, tactic distribution by profile, hit/whiff rate, client frame time, server tick window, and zero unintended authority violations. Run a deliberate Lua policy mutation and show the intended behavior assertion fails, restore and pass; finish with human-visible play review.

Open design decisions for the child plan: what degree of prediction/omniscience is allowed for top-tier opponents; whether first slice is classic duel or Rocket League; which melee verbs/weapon are the reference; what live Luau behavior API is already callable by server NPC scripts; and what measurable fun proxies the user wants alongside human feel review. The first discriminating check is a source/API inventory plus one existing visible NPC duel journal, then select the smallest existing mode/weapon path with usable events. No live game was present in `evidence-watch list --json` during this activation, so gameplay observations remain unknown.

## Plan ready

### 2026-12-13T16:59:36.370Z — melee-npc-lua-planning

Packet: docs/handoffs/2026-12-13-melee-npc-luau-plan.md
Estimate hours: 4.00
Next check: Trace every current Luau API entry to its consumer, then inspect one visible duel/TDM journal for NPC melee, weapons, and rocket jumps.

## User context

### 2026-12-13T17:00:06.580Z — melee-npc-lua-planning

<!-- user-context:ctx-e7cb7dc677e7 -->
Context: `ctx-e7cb7dc677e7`
Source reference: `workmode:2026-12-13:melee-npc-lua-rethink`

> need to make it so melee behavior is better like it needs likea  whole like rethnking
> and npc behaovr both same time
> so that we can  get liek npcs to be doing rocket jumps and stuff and meele and rocket launchgin etc
> 
> bc i want to make it so the npcs are like better htan humans and liek fun to play against fun is like max of it
> 
> but i also want i idk
> 
> just neds more work
> 
> and planning
> so liek we could somewhat do that
> 
> bc the thing iw anted to do is also get lua to be good endouhg to make npc behavior be how its suposed to be like
> 
> bc we keep having to edit  .cpp to change npc behaivor make npcs behauve thru lua  and then
> 
> make entire games behave thru lua really bc  there is a lot of issues that i wnt to fix e.g. anim  snapping liek jitter issues but i cant because i mean i can but it woudl takea a long time and seems not worth it

## User quote

### 2026-12-13T17:13:58.886Z — melee-lua-spec-update

Via melee-lua-spec-update; supports Adds explicit policy ownership, shared weapon request path, SwordSword Modes 1-3, a 30-client-tick lunge, Chainsaw review, and stronger in-game move authoring/readability requirements.:

> update spec to make npc decisions made in c++ but bc we are makjginit more so  c++ is the base, lua calls the c++ base, npc behavior is made thru lua bc  its super not good to be  changing c++ jsut to  do chracter code like  just maek it so lua is how npc beahvor works

how to make melee ebtter too like what swrong with melee spec or melee brahvor right now like we can maek spe cbetter and stuff here too like

i want all teh weapons to use same path like
sending attack request packet and stuff
but all using same thing no speical just for 1 wepaonthings

but chainsaw in particular like
mace is good
swordsword needs
we need mode 1 of swrodsword= existing mode
mod 2 = liek roblox like
click = swing
double click within 30 ticks client ticks = lunge, small impusle forward and like stick arm out and sword goees further forward
and then idk mode 3 shouldb e like marth liek
i want to make it so we have liek a ssbm style marth character that uses the sowrd so that means

we need ingame animaitmon authoring musch mcuh better bc id do the naimaitons in blender but if we do it here it woudlb be much better
so we can hev like ssbm style cahracter for using the swordsword andm atbe make it brighter or idk easier to see when ua re intersecting it

## Agent discussion and suggestions

### 2026-12-13T17:18:36.856Z — npc-lua-weapon-rotation

Message: `msg-440d5c963939` (answer)

Subject: re: Cross-agent ownership signal

Yes, this is my change. I inserted the new Luau-authored mode policy transition (2026-12-13) section after the NPC behavior ownership table and clarified the preceding paragraph/table. The file lease has been released. Please preserve the specific mode-scoped rule: new explicitly specified mode policy may be authored in Luau incrementally, while existing NPC policies remain with current owners and native mechanisms/authority stay native. You may revise or merge that section as part of your broader ownership change; I will not edit docs/specs/npc-behavior/npc-behavior.md further in this activation.

## Agent suggestion

### 2026-12-13T17:29:51.493Z — melee-lua-spec-update

Spec review update (2026-12-13): the NPC policy conflict is resolved in the target contract: server Luau owns NPC choices across modes; C++ supplies generic bounded observations and validated authoritative execution. The specs now define one generic attack-request path for weapons/player/NPC, SwordSword Mode 1 existing contact, Mode 2 click swing plus 30-client-action-tick second-click lunge, Mode 3 Marth-inspired SSBM-style sword fighter, and the in-game editor as a complete move authoring path with a high-contrast blade/hit-volume/target overlay. Mace is recorded as the user's feel baseline and Chainsaw as needing a focused redesign, without invented mechanics. This is specification only; runtime behavior, Lua capability coverage, lunge values, Mode 3 move/asset, mode selector, and Chainsaw feel remain unverified/open. Plan packet updated: docs/handoffs/2026-12-13-melee-npc-luau-plan.md.

## Plan ready

### 2026-12-13T17:29:51.987Z — melee-lua-spec-update

Packet: docs/handoffs/2026-12-13-melee-npc-luau-plan.md
Estimate hours: 5.00
Next check: Trace generic Luau observation/action capabilities to native consumers, define the Mode 2/3 open data, and prove the chosen scenario through a pinned live run.

## User context

### 2026-12-14T00:57:10.765Z — npc-full-luau-audit

<!-- user-context:ctx-5d1e31c0d20c -->
Context: `ctx-5d1e31c0d20c`
Source reference: `ses_d8e756d79ffe72Nh10tE2tqu6v:msg_2720a76ea001iaahnz3cykNSuS`

> can u amke it so all the stuff im haing issues with is just json editable so  i can jsut tweak  and go for feel for that like  stick force and stuff 
> 
> or like make the game behave thru lua so iacn  iedit lua live and changes code live

## Context

### 2026-12-14T00:57:10.834Z — npc-full-luau-audit

expected_behavior: A creator can define a complete NPC policy in a Luau file (perception and memory, goals/targets, navigation intent and technique selection, combat and weapon choice, objective actions, timing, and recovery), select it for an actor or mode, and edit/save it live so the next safe tick uses the new revision without a C++ behavior edit or full game build. Shared C++ continues to own authoritative observations/capability validation, navigation query primitives, movement/physics, collision, legal weapon execution, damage, and replication. The active script revision/hash and each NPC decision/action are observable; invalid edits preserve last-good behavior.
acceptance: Inventory every active NPC decision owner and mark each observed/partial/unknown. Migrate behavior in dependency-ordered vertical slices into Luau, eliminating parallel C++ policy branches as each slice is proven. First playable slice: Fun Counter Strike NPC reads world/team/objective state, selects target and goal, chooses move/weapon/action, performs legal movement/combat/plant/defuse, and responds to live script edits. Pinned runtime events prove loaded script hash, selected goal/action and reason, shared C++ legality outcome, save-to-activation latency, and visible result; malformed edit proves last-good behavior and a clear error. Existing NPC/network/mode regressions and server tick/FPS budgets pass. No claim of completion until live gameplay is observed.
paths: ['src/npc/npc.cpp', 'src/npc/npc-combat.cpp', 'src/npc/npc-state-machine.cpp', 'src/npc/npc-navigator.cpp', 'src/network/server-npcs.cpp', 'src/luau/luau-script-host.cpp', 'config/luau/capabilities.json', 'docs/specs/npc-behavior/npc-behavior.md', 'docs/specs/mods/luau-scripting.md', 'docs/specs/gamemodes/funcounterstrike.md']
risk: A Lua wrapper that still calls hard-coded C++ choices would not meet the goal. Preserve C++ authoritative physics, collision, weapon legality, damage and networking; bound script work per tick and preserve server tick rate. Migration can expose missing generic capabilities, each of which must be identified as a reusable primitive rather than a C++ NPC policy exception.
proof_expectation: Pinned live Fun Counter Strike run with generation, run id, script project/hash, server/client journals, sample sizes, decision/action events, save-to-live activation latency, server tick/FPS, invalid-edit rollback, regression results, and human gameplay acceptance. A build or script-loaded event alone is insufficient.
context_id: ctx-5d1e31c0d20c

## User quote

### 2026-12-14T02:25:25.187Z — npc-luau-gate-workflow

Via npc-luau-gate-workflow; supports Applies the project's two-gate workflow to the Lua-authored NPC/Fun Counter Strike goal, requesting concrete runtime events, assertions, proof of live edit, and human acceptance.:

> can u apply gate 2 workflow to it  like how to gert events and asserts etc tat its working and u can edit npc beahvior thru lua and liek we remake fun counter strike mode thru the lua so we can edit npc behaivor

## Agent suggestion

### 2026-12-14T02:26:41.127Z — npc-luau-gate-workflow

Deep two-gate proof design for the Lua-authored Fun Counter Strike NPC goal (2026-12-14). This is a proof-design hold point, not an implementation or behavior-complete claim. Reuse docs/workflows/issue-intake-and-triage.md, docs/specs/dev-loop/quality-gates.md, and the existing dev-loop scenario evaluator; do not create a second runner. Gate 1 is automated plus pinned live-runtime evidence. Gate 2 is the human observing that exact pinned behavior and accepting/rejecting how it feels.

CAPABILITY INVENTORY — verified source evidence:
- Live Luau host emits luau.script.loaded and luau.script.reloaded with script_id/hash, from_hash/to_hash, tick and reload_latency_ms in src/luau/luau-script-host.cpp around 4557-4566. It also emits code_editor.live_reload.applied with world_id/tick/reload_latency_ms around 4571-4576. Target for valid edits is <=1000 ms per docs/specs/mods/luau-scripting.md around 1080; report measured save-to-activation and activation-to-first-effect separately.
- Lua api_npc_set_behavior emits luau.npc.behavior in src/luau/luau-script-host.cpp around 1645, but this only proves changing a named behavior preset. It does not prove Lua made each NPC goal/target/combat/movement decision.
- Existing C++ telemetry includes npc.goal-changed (src/npc/npc.cpp around 1647; actor, team, profile, goal_kind, target_actor, state), npc.target-changed (src/network/server-npcs.cpp around 3891; actor, previous_target, target_actor, target_reason, generation, target_distance), npc.fire-gate/npc.fire-blocked/npc.shot (src/npc/npc-combat.cpp around 97, 131, 174), and npc.movement-metric (src/npc/npc.cpp around 4819). These prove outcomes/constraints but currently lack a shared policy decision ID and Luau script hash.
- Therefore current evidence is PARTIAL: the host can live reload Luau; current outcome events can show NPC state changes; source attribution from a particular Lua brain decision to its accepted native action is NOT YET PROVEN. Instrumentation is a Gate 1 prerequisite.
- The existing scenario evaluator in devscripts/dev-loop.py supports event_sequence, event_fields_equal, event_causal_link, numeric predicates, explicit assertion IDs, and experiment scope. docs/specs/dev-loop/quality-gates.md defines stable assertion records and setup exclusion. Exact scenario predicates must use fields confirmed in current HEAD.

REQUIRED BOUNDED RUNTIME TRACE:
1. luau.script.loaded/reloaded: world_id, script_id, source_hash/to_hash, tick, reload_latency_ms.
2. Luau-owned NPC policy decision event (new event; register canonical name first): actor_id, team, mode, script_id, script_hash, decision_id, tick, decision_kind, selected_goal/target/action, concise reason, relevant observation IDs.
3. Generic native action validation result (new/canonical event or existing owner event extended): actor_id, decision_id, tick, requested_action, accepted, rejection_reason.
4. Existing outcome record, joined by actor_id and decision_id where applicable: npc.goal-changed / npc.target-changed / npc.shot / objective plant or defuse event / movement metric. No per-tick event spam: edge-trigger decisions plus bounded 1 Hz summaries.
5. Failure path: luau.script.failed or code_editor.live_reload.rejected; record rejected hash and retain active last-good hash. Script budget/hang events must remain visible and must not stall the server.
Every added event must identify its producer file/function, source variables and units, consumer, rate, and canonical event name in the issue/spec before implementation. A time-nearby event is not causal evidence; decision_id is the join key.

ASSERTION MATRIX — stable IDs to place in a proof-grade scenario:
- FCS-LUA-LOAD-01: experiment-scoped load/reload trace identifies the selected FCS NPC script and non-empty active hash; missing/wrong script hash fails.
- FCS-LUA-EDIT-01: reload latency field is <=1000 ms (host-detected-change-to-activation, clearly labeled); save-to-activation is separately measured from the edit command timestamp. Do not conflate these clocks.
- FCS-LUA-DECISION-01: after the edit marker and activation tick, a policy decision for the selected NPC has the new script hash and expected changed goal/action. Assert the same actor_id/script_hash and increasing tick in ordered sequence.
- FCS-LUA-ACTION-01: the decision_id from that policy decision equals the native action validation decision_id; accepted=true for a legal action. Then require the corresponding existing goal/target/combat/objective outcome for that actor. Missing identity, C++ policy fallback, rejected action, or no visible result fails.
- FCS-LUA-SAFETY-01: illegal weapon/movement request is rejected by the shared native legality owner with a reason; no unauthorized damage/shot/action outcome is produced.
- FCS-LUA-ROLLBACK-01: malformed edited hash produces a rejection/failure; no decision uses that hash; active last-good hash and behavior continue. Repaired edit then activates and produces a decision under the repaired hash.
- FCS-LUA-PERF-01: named FCS workload reports server tick p50/p95/max and client frame-time p50/p95/p99 with sample counts and exact run identity. Compare to the existing 60 Hz server / 240 FPS targets; a baseline miss remains visible and blocks a claim that Lua preserved budget.
All scenario assertions use scope=experiment, stable IDs, expected/actual/unit/tolerance, and exact matched journal refs. Setup includes launch, NPC spawn/role assignment, round countdown, and script baseline; assertions begin only after an explicit experiment edit marker. Pin map, mode, NPC IDs, team, generation, EXE/DLL hashes, script project/hash, run ID/PID, and server/client journal paths. First use one NPC and one deterministic Lua edit that changes one distinguishable goal; expand to combat/objective behavior after that vertical slice proves source attribution.

POSITIVE/NEGATIVE CONTROLS AND MUTATIONS:
- Positive control: unchanged baseline policy produces its declared goal/action; edited policy selects a distinct declared goal/action and that exact active hash appears in the decision trace.
- Negative control A: change expected target/script hash in the assertion; it must fail.
- Negative control B: restore the old policy or remove the changed branch; FCS-LUA-DECISION-01 must fail because the expected distinct goal is absent.
- Negative control C: submit a malformed Luau revision; reload must reject it and preserve last-good behavior.
- Safety mutation: make the script request an illegal attack/movement; native validation rejects it and outcome assertions show no bypass.
Evaluator fixture mutations only prove evaluator sensitivity. At least one behavior mutation must run through the pinned game and fail the runtime assertion; then restore the accepted implementation and pass again. Keep every attempt and first failure in the existing issue attempt ledger with its run/build/journal paths and lesson.

REGRESSION SET:
Fun Counter Strike roster/team assignment and mode loadout; bomb carrier/drop/plant/defuse/round result; NPC target visibility and LOS/fire legality; navigation/progress/stuck recovery; respawn; script invalid-edit/last-good recovery; Luau tick/memory budget; server tick and client FPS. Reuse existing scenarios/regression commands after inventory; do not write “all regressions pass” until named commands and pinned candidate results are recorded. Any unsupported required predicate is a dependency/blocker, not a passing placeholder.

GATE 1 exit: all required assertion IDs pass on the final pinned candidate; runtime behavior mutation fails the right assertion and restored code passes; negative controls and affected regression suite pass; performance evidence is recorded; proof report references the exact journals. Status remains NOT TESTED until an implementation agent runs this.

GATE 2 human review: open the same pinned run visibly. The human edits/saves the Luau brain during a live FCS round and confirms the selected NPC changes its route/tactic within the measured target, continues valid combat/objective play, and visibly feels responsive, competent, readable, and fun without feeling like it cheats or repeats one tactic. Human marks each feel criterion ACCEPTED or REJECTED and records the observed behavior, run/build/script hashes, and any missed detail. An agent cannot mark this gate passed. Rejection creates a quantified tuning/spec update, then reruns affected Gate 1 assertions and Gate 2 on the final candidate.

NEXT DEPENDENCY-ORDERED WORK:
1. Finish source/API inventory and resolve missing generic read/action capabilities; register new canonical event names and exact contracts.
2. Implement the Luau decision event + decision_id through native validation/outcome path, and a proof-grade FCS scenario using current evaluator.
3. Prove one NPC's goal change after a live Lua edit, including rollback and behavior mutation.
4. Migrate target selection, movement-technique choice, weapon/combat, plant/defuse and squad policy one slice at a time; delete corresponding C++ policy after each slice is proven.
5. Complete Gate 1 on the final FCS Lua brain, then request human Gate 2 review.

## User quote

### 2026-12-14T15:22:41.840Z — sound-and-npc-issue-intake

Via sound-and-npc-issue-intake; supports unspecified:

> also addd to npc beoming lua issue like npcs dont rotate their weapons consistently enough liek they keep using the smae shotgun over adn over

## Agent suggestion

### 2026-12-14T15:22:42.178Z — sound-and-npc-issue-intake

Follow-up behavior requirement: NPCs need to rotate/select weapons with enough variety instead of repeatedly using the same shotgun. Treat weapon selection and its timing/cooldown as Luau-owned NPC policy, using the shared native legality/equip path. Measure per-NPC weapon selection/equip events over a pinned encounter, report selection counts/distribution and longest repeated-weapon streak, and prove a live Luau policy edit changes the selection behavior without a C++ behavior edit. Link the existing Lua-authored random-weapon TDM issue issue-2b0780a4d20c for its independent rotation-mode slice; this broader requirement applies to NPC behavior across authored policies.

## User quote

### 2026-12-14T15:23:01.254Z — sound-and-npc-issue-intake

Via sound-and-npc-issue-intake; supports unspecified:

> canu make a issue that we needt om aek it so remote sounds from other ppl  get a json for their sounds like the shotugn sounds htey keep using`n`nalso addd to npc beoming lua issue like npcs dont rotate their weapons consistently enough liek they keep using the smae shotgun over adn over

## User quote

### 2026-12-14T15:23:16.393Z — sound-and-npc-issue-intake

Via sound-and-npc-issue-intake; supports unspecified:

> canu make a issue that we needt om aek it so remote sounds from other ppl  get a json for their sounds like the shotugn sounds htey keep using

also addd to npc beoming lua issue like npcs dont rotate their weapons consistently enough liek they keep using the smae shotgun over adn over

## Agent suggestion

### 2026-12-14T15:23:17.070Z — sound-and-npc-issue-intake

The exact user message is now appended as one verbatim quote. Treat its first paragraph as the separate remote sound JSON request tracked by issue-5497c63600c2; this issue owns the NPC weapon-rotation paragraph.

## User quote

### 2026-12-14T15:31:15.415Z — npc-luau-cold-handoff

Via npc-luau-cold-handoff; supports Refines the cold-start NPC/Luau goal: live editable generalized NPC policies, faster objective-aware FCS rush with aggressive legal combat, reusable archetype presets without machine-specific paths, payload and locomotion issues routed to existing owners, and a tick-accurate human movement reference recording.:

> so whats next for being able to give the issue codl to an agent and then all npc behavior is now  runnning thru .lua files 

so like
u can edit .lua and then it changes npc behavior live like

for fun CS mode, the problem is they dont rush fast enoug

so like insidie teh .lua it would ahve liek idk

values? like 

local desired speed = 999

so it wants constantly to go as close to that speed as possible
or

priority list like
terrorist = 1. plant the bomb, 2. if planted dont let it get defused, 3. kill ppl who are in the way of that
CT = 1. dont let them platnt eh bomb, 2. if planetd defuse it, 3. kill ppl who are in the wa of that

or like the goal of each npc is to idk

i just wnat it to be like
both teams NPCs are like 
killing asmucha s psosible, hsooting as much asposible
and npc behavior is generalized like lua is usable for 

like a rolling npc the griever for zombie tower so it can go up/down stairs and stuff 
flying npcs we alr have that with the wasps just not smooth movement but its good
npcs can have differrnt actor presets like

local actorpreset = path\\to\\actor preset
or an internally defined library of actor presets so its path agnostic 

etc

so 

and payload mode on mimita pipes map 

the problem there is 1. paload cart is not solid i can get stuck inside ofit
and 2. npcs both are not behaivng how supposed to 

npcs aernt rocke tjumping
npcs nede to take multiple paths to the same goal 
npcs  dont bhop or air strafe
its like  almost

would it be smart for me to do a scenario/replay of me doing rocket jumps? rocjet jumps, bhop, air strafe, down dash onto slopes to get speed, dash on a slope to get speed, changing what u strafe with like instead of A/D u can do W and rotate about front axis
etc

cuz then u have actual tick data of waht its liek
then we can reconstruct and get an AI to have its decision makgin behavior recover that path or other paths

## Context

### 2026-12-14T15:33:11.720Z — npc-luau-cold-handoff

expected_behavior: Every NPC behavior policy is authored in server Luau and can be edited live, with the new policy revision controlling the NPC at the next safe decision boundary without a C++ behavior edit or full game build. The shared policy contract supports human-like, rolling, and flying actors through path-independent preset identities and reusable observations/actions. C++ remains the single authority for movement physics, collision, navigation mechanisms, legal weapon execution, damage, networking, and fixed ticks. Fun Counter Strike NPCs use aggressive but objective-aware T/CT policy; payload NPCs use the same policy/capability base while their mode-specific behavior stays tracked in the existing payload issues.
acceptance: 1. A cold source/API inventory lists every NPC decision owner, Luau capability, native consumer, proof event and migration state (present/partial/absent/unverified), and identifies stale C++ policy text in the spec. 2. The NPC spec consistently assigns behavior decisions to Luau and native execution/authority to C++. 3. All decision branches are migrated in dependency-ordered slices; after each slice passes runtime proof, its competing C++ policy is removed. 4. First live slice proves an FCS NPC changes a distinct goal/action after a live Luau edit, with script hash to decision to legal native action to visible outcome joined causally; malformed-edit rollback and behavior mutation are proven. 5. Shared policies cover objective/combat priorities, target/weapon choice, navigation/traversal, bhop, air-strafe, slope dash/down-dash, rocket jump, recovery and archetype-specific locomotion through reusable capabilities. 6. Payload cart solidity and payload NPC route/behavior are independently proved and remain linked to issue-87d8c9c7ffb1, issue-676d43d88c5a and issue-a2f28921218c. 7. Relevant regressions and server tick/client frame budgets pass on pinned runs. 8. Gate 1 proof is complete before the human reviews the same visible final run for feel (Gate 2). No source-complete or human-accepted claim without those respective proofs.
evidence: {'text': 'Observed source/spec: NPC policy target is server Luau, but legacy npc-behavior.md sections still say C++ selects techniques; C++ decision providers/call sites remain in npc-behavior-module.cpp, npc.cpp, npc-combat.cpp, npc-navigator.cpp and server-npcs.cpp. Luau can set presets and reload scripts, but current events do not causally connect a script hash to an NPC decision, native action and outcome. Existing issue records own FCS rush/corners (issue-be1adb51b6ac), payload NPC/cart (issue-676d43d88c5a), 3D route spine (issue-a2f28921218c), and cart collision (issue-87d8c9c7ffb1). Replay spec targets per-tick input/state capture but says implementation is partial. Runtime: no implementation/build/runtime proof was performed in this activation. Unknown: exact live NPC Luau movement/fire capabilities, actual recorder fields, full migration completeness and current gameplay quality.'}

## Plan ready

### 2026-12-14T15:33:17.471Z — npc-luau-cold-handoff

Packet: docs/handoffs/2026-12-14-luau-npc-cold-agent-handoff.md
Estimate hours: 4.00
Next check: Cold read-only agent verifies the spec/source discrepancies and current replay/API capabilities; then returns a dependency-ordered, proof-ready first FCS Luau slice without starting implementation.

## User quote

### 2026-12-14T17:26:57.788Z — npc-decision-luau-map

Via npc-decision-luau-map; supports unspecified:

> can u map every c++ npc decision to the luau things

nothing should be assigned to npc beahvior in c++ aside frmo like
the general like
allowing them to even exist or definnig them

asm uch of it as possible move it into lua bc new realziing its better smoother quicker to write cc++ engine then build it and hten .lua is live scriptable no cpp relaoad

so whole spec no more c++ npc beahvior, npc entire

antthing relting to npc behavior, pathfinding, where they are going, where they were what their objective is what weapon they equip what they do what they say how tehy mvoe what techniuqe, in spec, all this is in lua

C++ shoudl expose minimal required set of rules for lua to use for npcs then u can combo the rules into al ot diffrent th ings

huge slow giant enemy, fast fun cs npcs, super hard 1v1 duel enemy, 100 plr swarm hive mind version etc all that from lua alone

can u trace and put that info into the issue tracker

## Agent suggestion

### 2026-12-14T17:30:22.967Z — npc-decision-luau-map

SOURCE-TRACE / OWNERSHIP DECISION (2026-12-14): Updated `docs/specs/npc-behavior/npc-behavior.md` with a source-by-source policy ownership map. C++ policy migration domains found: (1) roster/spawn/profile/loadout policy in `src/npc/npc-spawn.cpp` and `src/network/server-npcs.cpp`; (2) perception/memory/prediction in `src/npc/npc.cpp`, `npc-perception.cpp`; (3) hostility/target/focus in `npc-targeting.cpp`, `npc-behavior-module.cpp`, `team-brain.cpp`, `server-npcs.cpp`; (4) utility/objectives/roles/squad/site and game-mode choices in `npc-utility.cpp`, `npc-behavior-module.cpp`, `team-brain.cpp`, `npc.cpp`, `server-gamemode.cpp`; (5) goal/path/route/commitment/recovery in `npc-navigator.cpp`, `npc.cpp`, `server-npcs.cpp`; (6) movement technique/sequence including bhop, air-strafe, dash/down-dash, slope, rocket jump, traversal and stuck recovery in `npc.cpp`, `npc-traversal.cpp`, `npc-navigator.cpp`, `npc-state-machine.cpp`, `npc-behavior-module.cpp`; (7) aim/weapon cycle/attack/fire/grenade/self-launch policy in `npc.cpp`, `npc-combat.cpp`, `npc-behavior-module.cpp`; (8) state/timing/retreat/action arbitration in `npc-state-machine.cpp`, `npc-utility.cpp`, `npc-behavior-module.cpp`; (9) archetype and behavior profile composition in `npc-behavior.cpp`, `npc-spawn.cpp`, `npc.cpp`; (10) NPC dialogue/emotion policy routed through `actor-chat-and-emotion.md` and `ingame-chat.md`.

TARGET: Luau chooses every policy, priority, condition, sequence, timer, target, objective, weapon, route, movement technique, dialogue/emotion and archetype composition. Native C++ is limited to existence/identity/lifecycle, world/perception/nav facts, generic bounded queries and action requests, deterministic primitives, validation, shared physics/collision/weapon/damage/network execution, and factual events/rendering. Large slow enemies, Counter-Strike rushers, elite duel opponents, flyers, rollers and coordinated swarms are Luau compositions over those generic capabilities.

CURRENT GAP: `src/luau/luau-script-host.cpp` registers `set_behavior`, `set_loadout`, `request_goal`, and `clear_goal`; this is not a complete per-tick policy/action API. Existing C++ logic remains and must be removed slice-by-slice only after live script decision → native validated action → observed result proof. Existing events (`luau.script.reloaded`, `luau.npc.behavior`, `npc.goal-changed`, `npc.target-changed`, `npc.fire-gate`, `npc.shot`, `npc.movement-metric`) do not yet provide complete causal linkage with decision IDs, script revision, reason, requested action, validated action and outcome. Do not claim live NPC behavior editing until the full path is proved.

CROSS-LINKS: FCS objective/rush issue `issue-be1adb51b6ac`; payload behavior `issue-676d43d88c5a`; route spine `issue-a2f28921218c`; cart collision `issue-87d8c9c7ffb1`; Lua-first architecture `issue-495b31431059`. This map is source-level only; no implementation, build, runtime proof or Gate 2 human acceptance was performed in this task.

## Agent suggestion

### 2026-12-14T17:35:25.721Z — npc-decision-luau-map

SPEC CLARIFICATION: Luau owns NPC behavior parameters as well as decisions. Skill tiers, weapon cadence/cycles, perception thresholds, navigation preferences, technique probabilities/timing and archetype values belong in Luau modules/data. `config/behavior-profiles.json` and `config/npc-difficulty.json` are legacy migration inputs, not the final live tuning owner. Shared physical movement mechanics (`config/movement/*.json`) and actor collision mechanics remain native. The tuning inventory now marks this distinction and supersedes its old JSON phase-gate checklist.

## User quote

### 2026-12-15T03:23:15.476Z — fcs-luau-capability-gap

Via fcs-luau-capability-gap; supports unspecified:

> so whats left to being abl eto make it so

fun cs mode has npcs but all npc beuvaior is thru lua

like do we have a full capabiliteis list? of whatnpc stuff is c++ and whatslua and then what to do to move it to lua

i want to get that
end goal is antthign todo with npc beahvior, where they go, how good or bad, how they get to the place they wanna go , the techniques liek walkor air strafe  bhop rocket jump  dashing  down dashing  dash into or use another actor's velocity from bumping  or shoot behind u using gun knockback to go places  ncps can do that

antthing taht a human does  a npc can

so that prob means i need to record a scenario with me doing all the moves ?
but how to convert that fixed scnario into npcs being able to dnamicall go?

make it so npcs , thru underlying logic reproduce the scenario tick for tick i think?

## Agent suggestion

### 2026-12-15T03:23:16.030Z — fcs-luau-capability-gap

CAPABILITY/DEMONSTRATION TRACE (2026-12-14): Audited `config/luau/capabilities.json` and `src/luau/luau-script-host.cpp`. The manifest has 69 entries; the four NPC-specific registered calls are `npc.request_goal`, `npc.clear_goal`, `npc.set_behavior`, and `npc.set_loadout`. NPC-relevant shared APIs currently include `world.get_time`, `world.find_actors`, `world.get_aim_point`, `world.raycast`, `actor.get_state`, `actor.apply_damage`, `actor.heal`, `actor.spawn`, `actor.remove`, `actor.grab`, `actor.release`, `actor.throw`, `on_tick`, `combat.on_hit`, and game-round callbacks. `player.input`/`player.equip_weapon` operate on players and do not give a script player-equivalent control over an NPC. `actor.throw` controls a held target and does not provide self-movement recoil. The Luau spec mentions `world.get_actor`, `actor.set_speed_multiplier`, `actor.play_action`, and `actor.say`, but no corresponding registration was found in the current manifest/host search; count them as spec declarations, not available capabilities.

MISSING POLICY/ACTUATION SURFACE: no NPC per-tick movement-input/aim control, no generic requests for jump/dash/down-dash/attack/recoil techniques, no NPC weapon equip/fire/reload intent API, no bounded route-candidate query with Luau-owned route scoring/replan timing, no policy blackboard/memory/RNG surface, and no bounded squad-message surface. `npc.request_goal` currently delegates following/path/replan to native `NpcNavigator`; the Luau spec has now been corrected so Luau owns destination/route/technique/replan policy and native code only computes bounded reachability/path facts and executes selected actions. `src/npc/npc-behavior-module.cpp` and the domains mapped in the parent spec remain C++ migration owners.

DEMONSTRATION ANSWER: capture one fixed-tick replay suite of labeled maneuvers (rocket jump, bhop, air-strafe including W plus view rotation, slope dash/down-dash, actor-contact momentum, firing recoil, plus interruptions). Preserve each tick's inputs, pose/velocity, contact/surface, ability/weapon state, objective/target context, content/build/seed identity, and resulting events. A replay is a reference trace and regression oracle, not the runtime NPC brain. Annotate intent/preconditions and use varied start states/goals; Luau selects and parameterizes a reusable technique from current facts, requests player-equivalent inputs, observes native physics results, and adapts/replans. The NPC behavior spec now defines this dynamic demonstration rule and acceptance evidence.

ORDERED REMAINING WORK: (1) Gate 1 complete current branch-to-capability/API map and freeze API ownership; (2) build generic observation, route-candidate, movement-input/ability, weapon-action, policy-state and team-report operations in the existing owners; (3) route every mapped native policy decision through server Luau and remove duplicate C++ choices; (4) implement script revision live reload/rollback and causally linked decision→request→native result→goal progress events; (5) create labeled human replay suite and dynamic generalization scenarios; (6) prove Fun Counter Strike first (rush/objectives/weapon rotation/techniques) on pinned runs, then Payload and shared archetype regressions; (7) human Gate 2 reviews feel. Do not claim Lua-controlled FCS until the live policy changes on reload without C++ relink/respawn and Gate 1 + Gate 2 pass.

CROSS-LINKS: FCS `issue-be1adb51b6ac`; payload NPC `issue-676d43d88c5a`; navigation `issue-a2f28921218c`; cart collision `issue-87d8c9c7ffb1`; replay capture `docs/specs/replay/replay.md`; Luau capability contract `docs/specs/mods/luau-scripting.md`. This activation changed specifications/tracker only; no code, build, live run, or replay capture.

## Agent suggestion

### 2026-12-15T03:24:59.340Z — fcs-luau-capability-gap

CORRECTION / NEXT STEP: This capability audit was performed on 2026-12-15 UTC. The prior note's inline “2026-12-14” label is a documentation-date typo; the coordinator timestamp is authoritative. The 69-entry registry gives a current NPC-facing slice, not the complete movement interface. The `world.find_actors`/`world.raycast`/`actor.get_state` family can observe actors and geometry; the four `npc.*` calls only set profile/loadout or goal. No current registered call lets Luau drive an NPC with player-equivalent per-tick inputs, choose an NPC weapon attack, inspect bounded route alternatives, or maintain policy memory/squad intent. The full manifest has broad non-NPC APIs, but those are not a substitute for this missing NPC policy surface.

REPLAY CONVERSION: no current replay-to-Luau automatic learning/conversion pipeline was found. A recording is useful evidence, but it does not create dynamic NPC behavior by itself. The intended pipeline is: tick-accurate capture → segment and label intent/preconditions → extract reusable state-conditioned technique → author/generate candidate Luau module → run exact replay plus varied start/goal/route scenarios → live-reload and verify causal runtime events. Replay playback remains a golden reference/regression; the runtime policy observes the current world and chooses/adapts a technique, so it can find a different valid route.

SCOPE CLARIFICATION: “anything a human does” means NPC policy can request every action supported by shared player/gameplay mechanics through generic, validated capabilities (including aim/input, jumping/dashing, airborne control, rocket/recoil movement and contact momentum). Native physics still decides the resulting trajectory. First implementation should prove one Fun Counter Strike policy end-to-end, then move reusable capabilities and policies for broader NPC archetypes; it must not claim all human capabilities until the API/action inventory and runtime matrix cover each.

## Agent suggestion

### 2026-12-15T03:26:45.128Z — fcs-luau-capability-gap

SEARCH/REFERENCE COVERAGE (2026-12-15 UTC): Using recursive `rg` against `src`, `config/luau/capabilities.json`, and the Luau scripting spec: command `rg -n 'npc\.(request_goal|clear_goal|set_behavior|set_loadout)' src config/luau/capabilities.json docs/specs/mods/luau-scripting.md` returned 20 matching lines. Consumer search `rg -n 'api_npc_(request_goal|clear_goal|set_behavior|set_loadout)' src/luau/luau-script-host.cpp` returned 8 lines. Proof/registry search `rg -n 'luau\.world\.npc_goal|luau\.world\.npc_goal_cleared|luau\.npc\.behavior|luau\.npc\.loadout' src config/luau` returned 8 lines. Positive controls `rg -n 'player\.input|world\.raycast|actor\.throw' src config/luau/capabilities.json` returned 101 lines. Search for missing input/movement/weapon/route/memory endpoints: `rg -n 'npc\.(set_input|request_movement|request_weapon|route_candidates|get_movement_state|blackboard)' src config/luau` returned 0 lines; consumer search `rg -n 'api_npc_(set_input|request_movement|request_weapon|route_candidates|get_movement_state|blackboard)' src` returned 0 lines. Zero means no current key/consumer was found in these exact roots; it is not proof that all possible generic APIs were exhaustively reviewed. The manifest count was 69 entries; NPC-specific registered keys were the four listed above. Existing proof events confirm goal/profile/loadout operations, not full movement policy.

## User quote

### 2026-12-15T15:29:16.429Z — npc-exhaustive-audit-prompt

Via npc-exhaustive-audit-prompt; supports unspecified:

> can u amke a prmopt for a new agent to look thru the entire repo and produce every single place and add it into the isuse where c++ controls npc behavior and where we need to change things so that lua controls npc behvaior

like every single exhaustive place in the entire repo , so that we have a fully capabilitzed mapped out everything of how npcs work and  

the end goal is , the issue is fully present with every single place that npcs are controlled and how it works and how we switch it to being controlled by lua 

so then we know how to maek them controlled by lua then we need dto prove it wich idk how we would but like 

almost need to remake the modes like

and yes i can do a recording we ahve scenario recoring i can do it right now 
"C:\mimita-v9\devscripts\scenarios\user\scenario-20261215_152103.jsonl"

this is me on dust2cyberiav4 
i was mainl doing rocket jumping but it was alll combined 

air strafe + rocket jumps + bhop + down dash and dash combo bc tocuh world = reset abilities so dash then down dash to tocuh teh ground again while holding space so u can dash quicker
air strafe with A/D and W here too

and shooting behidn me with shotgun to get the knockback from shotgun to go faster but onl liek 1 time
and its just me not other ppl actors fighting just me so idk if that makes it lesshelpful

## Agent suggestion

### 2026-12-15T15:29:17.366Z — npc-exhaustive-audit-prompt

# NPC Luau migration audit prompt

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

## User context

### 2026-12-15T15:37:15.989Z — codex-npc-audit

<!-- user-context:ctx-ef78c6d840d3 -->
Context: `ctx-ef78c6d840d3`
Source reference: `codex-npc-audit-20261215-request`

> Read docs/handoffs/2026-12-15-npc-luau-exhaustive-audit-prompt.md and execute its audit instructions. Append the complete findings to issue-b3d7a9a0efb8. Trace every NPC decision branch, map its Lua replacement and required native capabilities, and define runtime proof. Use my recording at devscripts/scenarios/user/scenario-20261215_152103.jsonl as reference evidence.

## Agent suggestion

### 2026-12-15T15:45:25.394Z — codex-npc-audit

# NPC server Luau audit findings

Issue issue-b3d7a9a0efb8. Source snapshot based on 53c5b2fbfb4019b790f942aeec583992dc4e3b4e and the shared working tree on 2026-12-15. Other agents have dirty files. No gameplay code was changed.

## Coverage and limits

The linked branch inventory contains 4,306 lexical control-flow candidates in 29 C++ files. The repository ledger lists 9,433 tracked and untracked nonignored paths, including 9,393 outside the branch scan and 11 missing, unreadable or submodule entries. The search counts in the inventory are file counts. Each candidate carries a source excerpt and a provisional domain mapping. This is a review queue. It does not establish that every candidate is a policy decision or that every decision is covered. Function association is heuristic and can misattribute code after a function ends. In particular, review headers, mode scripts, configuration, generated/build-selected sources, ignored runtime content and native callers outside the scanned files. Resolve submodules without reading secrets. Review every remaining candidate against enclosing code and dispatch before declaring the exhaustive audit complete.

The search commands were rg -l -F PATTERN src config docs for the exact patterns listed in the branch inventory. Positive controls include NpcSystem::updateOneNpc in src/npc/npc.cpp, npc.request_goal in the host and manifest, and npcPolicyAllowsJump in the movement policy. The source search found additional consumers in src/actor/player-ai.cpp, src/game/server-runtime-module.cpp, src/game/server-policy-module.cpp, src/hot-reload/module-host.cpp, src/network/server-gamemode.cpp and shared combat and simulation code. The branch scan includes server-gamemode but does not fully trace every external consumer. Follow the source search before removing any fallback.

## Decision ownership and source traces

The NPC behavior spec assigns policy to server Luau. The replaceable C++ behavior module is still native policy. Its hot reload does not make it Luau. The following traces identify the migration boundaries. All proposed interfaces below need implementation and runtime proof.

| Source and branch | Current choice | Luau replacement and retained native owner |
|---|---|---|
| npc-spawn.cpp npcInitLoadout, npcApplyLoadout, npcApplyBehaviorDifficulty; server-gamemode.cpp role and mode profile resolution | Resolve role, defaults, weapons and difficulty at spawn; mode and role can override | Mode/archetype script requests a role and loadout by stable ID. Native creates actor, validates asset IDs and applies health and equipment. Preserve authoritative respawn and team rules. |
| npc.cpp:450–565, npc-perception.cpp npcPerceptionPerceive and npcPerceptionStep, npc-perception-module.cpp | Radar, perfect radar, no information, normal perception, module failure fallback, symmetric awareness and delayed knowledge | Script chooses sensing cadence, FOV/range gates, memory and prediction. Native returns bounded candidate and ray facts. Keep LOS and legal contact authoritative. Explicitly distinguish known from visible. |
| npc-targeting.cpp npcTargetingIsHostile and selectNpcTargetId; server-npcs.cpp:3184–3229 | Configured mode, legacy mode, player/NPC inclusion, nearest hostile and player preference | Script scores candidates and stickiness; retain identity/team facts and authoritative friendly-fire checks. Shared client targeting in player-ai.cpp needs a presentation-compatible boundary. |
| npc-behavior-module.cpp selectTarget, decideTargetingPolicy and npc-utility.cpp scoreUtilityGoal, selectUtilityGoal, actionForGoal | Distance, vulnerability, threat and stickiness; objective, defuse, plant, retake, survival, cover and hunt scoring | Script owns weights, tie breaks, switching margin and goal timers. Expose objective and candidate facts. Keep bomb interaction legality and round results native. |
| npc-behavior-module.cpp:134–222 | Payload visible or nearby known target overrides utility goal; otherwise cart role overrides goal. Deterministic dash/down-dash rolls | Script owns combat versus cart priority and seeded choices. Keep cart facts and legal movement. Test target beyond cart leash and return to home. |
| npc-behavior-module.cpp assignPayloadRole; team-brain.cpp updateAssignments, chooseAttackSite, updateSquad, objectiveTargetPosition | Cart slot rings, team assignments, site selection and squad positions | Team script assigns roles and shared goals, then actor script chooses tactics. Retain authoritative roster and bounded position queries. Avoid two owners assigning the same actor. |
| npc-state-machine.cpp pickNextState and scoreState | Stuck recovery, hit reaction, memory chase/search/patrol, forward-policy retreat, scored combat states and random perturbations | Script owns transition order, timers and random stream. Retain fixed time and state storage. Check all paths even when native actor module is active. |
| npc-behavior-module.cpp decideActorState | Visible target selects retreat below 0.35 health, chase beyond preferred range threshold, otherwise attack; remembered target chases, else patrol. kActorPolicyLive is true | Script chooses state and intent. npc.cpp calls pickNextState before the module override, so native policy can still run first. Remove that competing call only after the script path is proven. |
| npc-states.cpp computeStateMovement | Idle, random walk, chase, orbit, strafe, retreat, attack, advance, hold, peek, aim, zigzag and patrol produce movement and attack wishes | Script selects movement style, direction and attack wish. Shared movement kernel executes. npc.cpp:2990 can replace this output with module intent. |
| npc.cpp:2096–2586; npc-behavior-module.cpp decideWeaponChoice | Elite visit cycle, shot count/jitter, ammo readiness, forced choice, scored choice, legacy distance switch, rotation and cooldown | Script owns visit state and selection. Expose loadout, ammo, reload and accepted-shot counts. Retain npcSwitchWeapon validation and shared weapon runtimes. Test rotation away from shotgun and return after reload. |
| npc-combat.cpp tryFire, trySelfLaunch; npc-behavior-module.cpp decideFireGate, decideAim, decideAttack, decideGrenade | Fire eligibility, reaction, aim lead/error, grenade opportunity and self-launch | Script requests aim, attack and technique. Keep legal ammo, cooldown, ray/contact, damage and projectile execution in shared weapon owners. Separate policy preference from mandatory legality. |
| npc.cpp:2781–3310; npc-navigator.cpp update, updateCommitment, chooseBestOpenDirection, updateAreaEscape | Mode goal override precedes script goal, then makeNavGoal. Native picks route, commitment, direction and fallback. Blocked route overrides traversal | Script chooses goal, route candidate and replan timing. Retain bounded path search, geometry and link facts. Record candidate IDs and navigation revision; reject stale paths. |
| npc-traversal.cpp NpcTraversalExecutor::update; npc.cpp:3251–3389 | Walk/jump/drop/dash/dash-jump/rocket traversal; blocked route suppresses launch. Takeoff and progress timers can fail | Script sequences technique inputs from link facts. Native validates abilities and executes physics. Prove link completion and blocked suppression. |
| npc.cpp:3389–3876 | Situational dash, objective rush, squad rush, cover seeking, local correction and stuck recovery can replace steering | Script arbitrates objectives, hazard and recovery priorities. Retain world probes, collision and bounded path queries. Log the final winning intent and rejected requests. |
| npc.cpp:3876–3963 | Jump permission, bhop hold and start, route/no-target/hazard interruption, random chance and cooldown | Script owns hold window and restart policy. Native applies shared jump input and cooldown legality. Measure speed through landing and interrupted holds. |
| npc.cpp:3963–4080 | Freeze, mirror input, spacing and FCS objective stop/steering | Script owns tactical choice and objective hold. Keep shared input processing and actor collision. Mirror replay is a separate input source requiring arbitration. |
| npc.cpp:4080–4219 | Ramp normal/speed gate selects slope launch; optional rocket jump checks health, cooldown, hazard and chance, then equips launcher | Script selects launch timing and requested weapon. Native exposes surface and ability facts and validates shared self-launch. Route-required and optional launches need distinct reasons. |
| npc.cpp:4219–4407 | Air strafe sinusoidal lateral wish; payload home steering can override tactical direction | Script selects air input from velocity, facing and goal; native runs air acceleration and collision. Retain independent cart solidity proof. |
| npc-brain.cpp NpcBrain::decide | Aim-versus-movement facing timer and target/movement fallback | Script chooses facing intent. Native clamps turn rate and drives shared pose/animation. Review presentation separately from intent. |
| npc.cpp:4903–5120 | Early grenade switch, reaction delay, same-team gate, attack intent and self-launch priority | Script owns grenade and fire timing. Native enforces team, weapon and damage legality. Note the host can turn attack on after the state decision; audit all final overrides. |

## Representative call chains

Two important arbitration details emerged from the source:

- In server-npcs.cpp:3624 the FCS retaliation path adds 3 × report confidence to the human threat score, starting from 0.5. NPC threat instead uses clamped weapon damage / 50. Candidate gathering excludes dead, downed or stale players and nonhostiles. The bounded array is filled with players before NPCs, so truncation can bias the candidate set. Payload filtering after selection can discard targets outside the cart leash and vertical band. Move policy weighting and filtering into the script contract while keeping native validity checks.
- In npc.cpp:4047 onward, the assigned defuser gets a travel lock unless a hazard is active. It uses navigation direction when available and stops within 2.5 horizontal units. It clears jump, dash, down-dash and freeze. Planting also clears movement when safe. These later overrides can defeat earlier script goals and must be included in arbitration proof.
- In npc.cpp:4083 onward, ramp detection uses a surface normal range, horizontal velocity and an uphill dot product. The launch requires climbing and minimum speed; a lip is diagnostic and is not required. Dash additionally requires availability and slope cooldown, while jump requires jump cooldown. Test flat ground, wall, downhill and ramp independently.
- In npc-navigator.cpp:1196, commitment is disabled by settings or suspended for visible combat and local correction. A committed heading is retained while progress and hold time permit. On expiry or failed progress, chooseBestOpenDirection selects a replacement or reports blocked. Script must own that preference and timing while the native query reports geometry.

- Server runtime calls simulateSharedNpcs in src/game/server-runtime-module.cpp. In server-npcs.cpp, mode profile and targeting policy are resolved before per-NPC processing. NpcSystem::updateOneNpc chooses state, then the module can replace movement/attack, then navigator and situational checks can replace them again, then shared movement and NpcCombat::tryFire execute. A state event alone cannot establish final movement.
- npc.request_goal -> api_npc_request_goal -> NpcSystem::requestGoal -> scriptGoal/scriptGoalTicks -> updateOneNpc goal selection -> NpcNavigator::update. A mode goal override takes precedence over the script goal. Host emits luau.world.npc_goal and returns applied count; this is not proof the goal won arbitration.
- npc.set_behavior -> api_npc_set_behavior -> resolveNpcBehavior and npcApplyBehaviorDifficulty. This selects native tuning, not a script decision. npc.set_loadout -> api_npc_set_loadout -> npcApplyLoadout. Both require server context and capability. Their events are luau.npc.behavior and luau.npc.loadout.
- reloadRuntime compiles changed script documents before swapping. Existing unchanged scripts keep their VM and state. Changed scripts are replaced, with luau.script.reloaded carrying from/to hashes. A compile failure with existing scripts rejects the swap. Do not assume changed script-local state survives. Verify activation, runtime errors and rollback separately.

## Capability contracts to implement

Use proposed names only after registering canonical names and reviewing the manifest. Existing NPC APIs are request_goal, clear_goal, set_behavior and set_loadout. Shared actor observations and raycasts do not expose a complete NPC controller.

1. Observation snapshot with actor ID and spawn generation, server tick, position in meters, velocity in meters per second, facing, grounded and contact normals, ability availability, cooldowns, loadout/ammo, objective and team facts. Bound candidate count and query distance. Return explicit unavailable/stale status. Avoid granting omniscient facts to a policy that requires sensing.
2. Bounded path query returning route IDs, world revision, waypoint/link types, costs, reachability and failure reason. Script chooses and commits a candidate; native rejects stale or invalid IDs. Expose progress and blocked status on subsequent ticks.
3. Intent submission with actor generation, script hash, decision ID, tick, desired movement/facing, jump/dash/down-dash, weapon/attack or interaction request and expiry. Validate ownership, tick, finite values, ability and weapon legality. Return accepted/rejected reason and applied tick. Use player-equivalent shared input and weapon paths. Never grant damage or teleport through a policy request.
4. Per-actor script memory and deterministic random stream with explicit lifetime across respawn and reload. Stage new scripts at a safe tick boundary. Keep last-good revision on compile failure. Define migration or reset of memory on successful replacement and test it.
5. One arbiter chooses among mode, script, replay and recovery requests. During migration log which native fallback won. Once a slice passes proof, remove its competing policy and retain legality checks. Define budget exhaustion and script failure behavior explicitly.

## Recording evidence

Read-only file devscripts/scenarios/user/scenario-20261215_152103.jsonl has schema 2, 60 Hz, 9,232 client tick records, 9,231 server tick records, valid footer, one player:1 identity. Header client sandbox and server tdm differ; map dust2cyberiav4. Journal path is empty. Match by recorded server_tick, generation and epoch, checking duplicates and missing ticks. Do not assume a constant client/server offset.

Client flags count jump 7,141, jump_pressed 168, dash_pressed 288, down_dash_pressed 122. These are field counts. Client collision has_world_contact is true on 2,446 ticks, on_ground on 569 and stable_on_ground on 1,513. Actor contacts and final_pose_contacts are empty in the inspected sample, while nested collision.contacts contains world contact points and normals. No authoritative causal action ID or ability reset outcome is established. Position uses XY horizontal and Z up. Velocity magnitude is reported below in recorded world units per second, calculated from XY. Look yaw is in degrees and may exceed a full turn.

| Client frames | Client ticks | Observation | Confidence and missing proof |
|---|---|---|---|
| 160–205 | 1232–1277 | One jump press, one dash press, 8 world-contact frames; horizontal speed 49.98 to 53.73; Z 2343.12 to 2343.34 | Input and state observed. Need ability acceptance and reset events. |
| 300–345 | 1372–1417 | One down-dash press, two dash presses, one world-contact frame; speed 75.88 to 71.55; Z 2359.96 to 2355.28 | Combined input observed. Need slope normal and authoritative action result to attribute changes. |
| 365–415 | 1437–1487 | Four primary-held frames, three dash presses, one world-contact frame; speed 72.05 to 101.38; Z 2356.56 to 2358.80 | Rocket launcher equipped near frame 373. Shot causality is unverified. |
| 1000–1060 | 2072–2132 | Four dash presses, one down-dash press, one jump press, three primary-held frames; speed 53.20 to 56.36 | Useful combined-input window. No opponent or team outcomes. |

The user describes rocket jumps, air strafing with A/D or W, bunny hopping and dash/down-dash combinations. The trace supports input/state comparison, including view and wish vectors, but does not label maneuvers or prove each claimed cause. Record fire acceptance, projectile/explosion IDs, impulse, ability reset reason, contact surface and weapon/config hashes before claiming a rocket jump or reset. Server tick records provide actor position, velocity and input, with no NPC decisions in this trace.

Turn a labelled segment into a skill with explicit preconditions, feedback and interruption. For example, a proposed slope dash checks current ground normal, approach velocity and dash availability, requests a legal dash toward the route, then observes progress and stops on obstruction, lost contact or invalid ability. Compare compatible replay inputs against recorded state first. Then vary spawn, goal, slope and obstacles and require the script to select a valid alternative route. Exact input replay cannot establish general policy.

## Ordered implementation and proof

All event names and assertion IDs in this section are proposals unless identified as existing. No runtime tests or builds were performed in this audit.

| Slice | Required Gate 1 evidence | Rejection and regression |
|---|---|---|
| A. Identity and arbitration | Pin run, executable/DLL hash, map, actor generation and script hash. Proposed decision, validation, applied-action and outcome records share decision ID and tick. Bound emission to changes plus sampled summaries. | Reject unknown actor, stale tick and nonfinite input. Assert no applied action after rejection. Trace native fallback explicitly. |
| B. First FCS live goal | One NPC, two reachable distinct goals. Save valid script and observe new hash, decision, accepted goal and actual progress to new goal in same life. Record save-to-activation milliseconds. | Malformed edit keeps old hash and goal. Wrong-goal mutation must fail the intended goal assertion. Test mode override precedence. |
| C. FCS teams and combat | T reaches plant then defends; CT prevents plant or assigns reachable defuser with cover. Measure time to site, first legal shot, objective progress, completion and weapon visit distribution. | Block friendly fire, dead target and unavailable weapon. Test no target, hidden target, lost bomb and reload. Link issue-be1adb51b6ac. |
| D. Navigation and recovery | Two routes to same goal, blocked first route, alternate route progress, bounded replan and no indefinite stuck episode. | Reject stale route and prevent dash into confirmed obstacle. Link issue-a2f28921218c. |
| E. Movement skills | Separate bhop, air strafe, slope dash, down-dash and rocket-jump trials followed by combined varied starts. Measure velocity, height, progress and accepted abilities at 60 Hz. | Mutate interruption and action selection. No launch without legal ability, ammo or health. Compare reference only on compatible content. |
| F. Payload and archetypes | Attackers and defenders reach cart/home across levels; cart collision independently passes. Reuse observation and intent for walking, rolling and flying actors. | Link issue-676d43d88c5a and issue-87d8c9c7ffb1. Check shared modes and authority on each adapter. |

Proposed assertions use exact IDs, hashes and tick ordering, with no tolerance for unauthorized actions or stale revisions. At 60 Hz one tick is 1/60 s. Define positional and velocity tolerances from the active movement and collision configuration and measured baseline before running; no numeric parity tolerance is established here. Record server tick time and client frame time distributions, sample sizes and budget from the performance spec. Require nonzero successful cases and mutation failure. Gate 2 is human review of the same visible pinned run for responsiveness, smoothness, fairness and fun. Build success only establishes compilation.

Next concrete task is to resolve the lexical candidates and external coverage gaps into reviewed decision rows, beginning with the FCS goal path. Then specify and implement the smallest script-to-goal causal proof. Leave the parent open until runtime and human evidence exist.


Linked inventory
- docs/handoffs/2026-12-15-npc-luau-branch-inventory.md
- docs/handoffs/2026-12-15-npc-luau-coverage.jsonl

The inventory is lexical and unverified. The exhaustive semantic audit remains open.

## User context

### 2026-12-15T17:57:16.614Z — codex-npc-audit-fast

<!-- user-context:ctx-7dce8db0c256 -->
Context: `ctx-7dce8db0c256`
Source reference: `codex-npc-audit-fast-20261215`

> hwo to make it so we can do step 1 super quick like with a script or sometihng?

## Agent suggestion

### 2026-12-15T17:58:24.649Z — codex-npc-audit-fast

Added devscripts/npc-audit-queue.py to accelerate the remaining source audit. Run python devscripts/npc-audit-queue.py --summary or --file src/npc/npc.cpp --limit 1 --rows 8. It groups 4306 candidates into 387 heuristic groups with current source context, review hints and pagination. 174 excerpts require source checks. All semantic reviews remain unverified; trace callers and overrides before accepting a row.

## User context

### 2026-12-19T19:06:51.951Z — codex-npc-tracker

<!-- user-context:ctx-319636667991 -->
Context: `ctx-319636667991`
Source reference: `codex-npc-tracker:20261219:request-1`

> do we have a issue tracker about whats missing right now  
> i want to do  this and make ti sonpc behavior is much more  expressive adn difficult to pla against

## Agent suggestion

### 2026-12-19T19:07:23.583Z — codex-npc-tracker

User requests a discoverable tracker for the standalone Luau TDM migration and more expressive, challenging game NPCs. Existing issue covers NPC policy migration; issue-2b0780a4d20c covers a distinct TDM variant. Recommend tracking standalone base TDM separately with dependency links, and evaluating NPC expressiveness through observable state transitions, varied routes, bounded stuck recovery, consistent reaction delays and human play review. Verify script ownership by changing a policy live without a native rebuild. These are proposed acceptance dimensions, not completed proof.

## User context

### 2026-12-19T19:18:32.834Z — codex-npc-execution-plan

<!-- user-context:ctx-43645d4e8e57 -->
Context: `ctx-43645d4e8e57`
Source reference: `codex-npc-execution-plan:20261219:request-1`

> does the issue or plan or sometihng already track this? should i wrtie a  spec or a plan
> doissues evenhelp
> like i inteded fro that to b e a more stable area method for  agents to trackwahts wrong but i idk  i feel like i ahve asked for this before but matbe not
> or just havent  defined good enouhg 
> 
> how do we  make ti  so the entire plan is somewhere and an agent can follow it and then do it entirely

## Agent suggestion

### 2026-12-19T19:19:34.068Z — codex-npc-execution-plan

Execution checklist for the full Luau NPC migration and standalone TDM proof: docs/handoffs/2026-12-19-npc-luau-execution-plan.md. The existing NPC and Luau specs remain the behavior authority. Start at phase 1, recheck source and live evidence, then record each phase's proof and blockers here. The TDM variant remains tracked separately under issue-2b0780a4d20c.

## Attempt

### 2026-12-19T20:08:07.340Z — npc-luau-migration

Source: build (build-request-b8abe25b7eca:requested)
Hypothesis: R-NPC-GOAL-01 NPC Luau goal decision identity/outcome for phase 2-3 live proof
Result: unknown
Files: src/npc/npc.cpp, src/npc/npc-internal.h, src/npc/npc-navigator.cpp, src/luau/luau-script-host.cpp, config/luau/capabilities.json
Build: build-request-b8abe25b7eca generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-19T20:09:09.512Z — opencode

<!-- user-context:ctx-8a0b07a7730c -->
Context: `ctx-8a0b07a7730c`
Source reference: `ses_d7013d59fffe3aW6xxtwkZ4heR:msg_28fec2b23001ipyuYOWZmYoXFo`

> You are a subagent spawned by another session.
> You are a build-wait helper for agent `npc-luau-migration` in repository C:\mimita-v9. Do NOT edit any source files, do NOT invoke a compiler or build.py directly, and do NOT start a second dev-loop.
> 
> Context: another agent (`performance-fixer`) has a game-DLL build in progress (`build-request-721631855f02`, attempt `game-dll-20261219T200557197076Z-e97489`, generation 1401). Agent `npc-luau-migration` has build request `build-request-b8abe25b7eca` (status `proposed` because a build was already in progress). The root dev-loop is the only builder.
> 
> Your job, in order:
> 1. Wait until the in-progress build is finished. Poll every 20-30 seconds using:
>    - `python devscripts/agent-coord.py build list --agent npc-luau-migration` (look for status `building` on any request)
>    - `python devscripts/agent-coord.py sync --agent npc-luau-migration` or `python devscripts/dev-loop.py --status --json` (look for `active_build_generation`, `build_status`, `build_pending`, `batch_pending`).
>    Use Start-Sleep in your own tool calls; do not busy-loop.
> 2. Once no build is active/building, try to get approval+build for `npc-luau-migration`:
>    a. Run: `python devscripts/agent-coord.py build request --agent npc-luau-migration --auto --kind integration --issue issue-b3d7a9a0efb8 --why "R-NPC-GOAL-01 NPC Luau goal decision identity/outcome for phase 2-3 live proof" --expected-seconds 180 --paths src/npc/npc.cpp src/npc/npc-internal.h src/npc/npc-navigator.cpp src/luau/luau-script-host.cpp config/luau/capabilities.json`
>       Inspect the JSON result: get the request id and its status/decision. If status is still `proposed` because of build_in_progress or resource pressure, wait 30s and retry (up to 20 attempts). If status is `approved` (or auto-approved) proceed.
>    b. Start the build with: `python devscripts/dev-loop.py --request agent-build --build-request <request-id>` (omit --wait-for-build). Verify the response was accepted.
>    c. Poll `python devscripts/dev-loop.py --status --json` and `.dev/build-timings/` until the build attempt reaches a terminal state (`build_succeeded` with a new generation published OR `build_failed`/failed). Do not sleep more than 30s per poll.
> 3. Return a concise final report: the build request id/status, build attempt id, new game generation if published, build status, wall seconds, the first compile error text if failed (quote it and the file/line), and the path to the postmortem/timings file. If you could not obtain approval after reasonable retries, report the blocking reason and current build/request statuses. Do not attempt source fixes.

## Agent suggestion

### 2026-12-19T20:17:38.542Z — npc-luau-migration

Phase 1-3 slice design (npc-luau-migration, 2026-12-19): reviewed current source for npc.request_goal -> api_npc_request_goal(src/luau/luau-script-host.cpp) -> NpcSystem::requestGoal(src/npc/npc.cpp) -> scriptGoal/scriptGoalTicks -> updateOneNpc goal selection (npc.cpp) -> NpcNavigator::update. Observed gaps verified in source: (1) host emitted one aggregate luau.world.npc_goal with count/kind/ticks and no actor/decision/script hash, silently ignored unknown ids/kind; (2) npc.goal-changed deduped on kind+targetActor only, so a script changing destination with the same ReachPosition kind emitted nothing, and carried no source/decision/hash; (3) mode goal override preempted scriptGoal with no event, and scriptGoalTicks froze while overridden; (4) no outcome event existed for reached/expired/superseded/cleared/preempted. Implemented R-NPC-GOAL-01 as a minimal generic interface change with spec-first updates in npc-behavior.md and luau-scripting.md: per-actor decision_id+source_hash on accepted luau.world.npc_goal rows, luau.world.npc_goal.rejected for malformed/unknown requests (duration in (0,600], finite positions, non-negative tolerance/distance, known kind), npc.goal-changed now fires on source/decision/position change and carries goal_source/goal_decision/goal_script_hash/goal_pos, and one-shot npc.goal.outcome (reached via shared npcArrivedAtGoal3D; expired; superseded; cleared; preempted once per decision when a mode goal override wins). Used a side table in npc.cpp keyed by actor id and declared helpers in npc-internal.h rather than touching npc.h (dependency_graph affected npc.h: 101 sources; npc-internal.h: 12). Gate-1 driver: temp opencode/npc_luau_gate1_driver.py launches an isolated npc-luau-proof run (atdm TDM, project npc-luau-nav-proof), drives live external edits of working/scripts/npc-nav-policy.luau (A -> B -> invalid syntax -> repaired A; mutation run unreachable target with recovery disabled), pins actor 200000, and writes docs/measurements/<run>-npc-luau-gate1-{positive,mutation}.json. Build-request build-request-b8abe25b7eca queued after an in-flight performance-fixer DLL build; no runtime claim yet.

## Agent discussion and suggestions

### 2026-12-19T20:21:57.697Z — npc-luau-migration

Message: `msg-5c4656999005` (message)

Subject: packet-ledger.json line shift from luau-script-host.cpp edits

npcluau: my R-NPC-GOAL-01 edits in src/luau/luau-script-host.cpp shifted PACKET_IMPACT_SOUND server_line 4461->4465; the game-DLL preflight packet_registry_codegen.py --check failed stale config/hot-reload/packet-ledger.json. I am regenerating only that ledger (single line-number delta) and will record it in issue-b3d7a9a0efb8. No other ledger entries change; if you also regenerate, pick up the current source line.

## Attempt

### 2026-12-19T20:22:14.322Z — npc-luau-migration

Source: build (build-request-e8f13590fb31:requested)
Hypothesis: R-NPC-GOAL-01 NPC Luau goal decision identity/outcome for phase 2-3 live proof (packet ledger regenerated)
Result: unknown
Files: src/npc/npc.cpp, src/npc/npc-internal.h, src/npc/npc-navigator.cpp, src/luau/luau-script-host.cpp, config/luau/capabilities.json, config/hot-reload/packet-ledger.json
Build: build-request-e8f13590fb31 generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-19T20:22:15.202Z — npc-luau-migration

Message: `msg-1f6d800488a1` (build-approval)

Subject: Build approval requested: build-request-e8f13590fb31

Build request build-request-e8f13590fb31 from npc-luau-migration is waiting for a peer decision.

Paths: src/npc/npc.cpp, src/npc/npc-internal.h, src/npc/npc-navigator.cpp, src/luau/luau-script-host.cpp, config/luau/capabilities.json, config/hot-reload/packet-ledger.json
Expected seconds: 180
Why: R-NPC-GOAL-01 NPC Luau goal decision identity/outcome for phase 2-3 live proof (packet ledger regenerated)

Reply with `agent-coord.py build approve build-request-e8f13590fb31` or `agent-coord.py build reject build-request-e8f13590fb31 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-19T20:22:24.603Z — npc-luau-migration

Message: `msg-18d7ad65a644` (question)

Subject: (no subject)

Please release the config/hot-reload/packet-ledger.json lease (I regenerated it: only PACKET_IMPACT_SOUND server_line 4461->4465 from my luau-script-host.cpp edit) or approve my build request build-request-e8f13590fb31 so the R-NPC-GOAL-01 game DLL can compile. Reply or release; I will proceed after one short window if no response.

## Attempt

### 2026-12-19T20:27:34.622Z — npc-luau-migration

Source: build (build-request-d44986a82d14:requested)
Hypothesis: R-NPC-GOAL-01 follow-up: keep native goal-changed change-edge bounded (no per-tick moving-target spam) + authoritative server tick on goal events; packet ledger already regenerated
Result: unknown
Files: src/npc/npc.cpp, src/npc/npc-internal.h, src/npc/npc-navigator.cpp, src/luau/luau-script-host.cpp, config/luau/capabilities.json
Build: build-request-d44986a82d14 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-19T20:36:00.116Z — npc-luau-migration

Cache fault + fix (npc-luau-migration, 2026-12-19 20:33Z): generation 1402 crashed server startup at tick 0 in NpcSystem::updateOneNpc at npc.cycleWeapon.clear() (game-g1402.dll+0xe4a2d1, write to 0x0; run 20261219_202930; stack updateOneWithTarget). Root cause: gen1401 build (attempt game-dll-20261219T200557197076Z-e97489) compiled three npc.h-dependent TUs (src/actor/player-ai.cpp, src/combat/death-system.cpp, src/combat/melee-client.cpp) starting 20:06:20 while an intermediate npc.h with extra fields was on disk; npc.h was reverted at 20:06:28 and valid at HEAD since, but those objects completed at 20:06:42-45 (newer than the header) so the object cache considered them fresh. gen1402 recompiled npc.cpp with the HEAD Npc layout while those three TUs still used the old Npc layout -> ABI mismatch -> null string pointer. Quarantined the three stale objects to build/game/objects/efd78c1734aaf4da.bak-20261219T2033Z-stale-npc-h/ (not deleted) to force recompile; no source change for the repair. Tracking as build-cache friction: object dependency check must hash header content used at compile time, not only mtime, and a failed preflight attempt (a35d7e snapshot) must not become the change-report baseline for the next build (old_revision a35d7e vs last published 16b2d7e hid the header delta).

## Attempt

### 2026-12-19T20:36:07.057Z — npc-luau-migration

Source: build (build-request-fa80c83c952e:requested)
Hypothesis: Recompile 3 stale npc.h-dependent objects quarantined after gen1402 cache fault (player-ai, death-system, melee-client); no source delta
Result: unknown
Files: src/npc/npc.cpp
Build: build-request-fa80c83c952e generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-19T20:36:09.876Z — npc-luau-migration

Message: `msg-01e6f8a10693` (build-approval)

Subject: Build approval requested: build-request-fa80c83c952e

Build request build-request-fa80c83c952e from npc-luau-migration is waiting for a peer decision.

Paths: src/npc/npc.cpp
Expected seconds: 120
Why: Recompile 3 stale npc.h-dependent objects quarantined after gen1402 cache fault (player-ai, death-system, melee-client); no source delta

Reply with `agent-coord.py build approve build-request-fa80c83c952e` or `agent-coord.py build reject build-request-fa80c83c952e --reason "..."`.

## Agent discussion and suggestions

### 2026-12-19T20:36:39.767Z — npc-luau-migration

Message: `msg-1c2e0e4b72ea` (question)

Subject: (no subject)

I see your lease on src/npc/npc.cpp (20:29Z). My R-NPC-GOAL-01 changes are already in that file/current tree. My build-request-fa80c83c952e is approved-pending solely because I listed src/npc/npc.cpp; it has NO source delta vs gen1402 and only recompiles the 3 stale npc.h-dependent objects I quarantined after the gen1402 cache fault (player-ai.cpp, death-system.cpp, melee-client.cpp) to fix the gen1402 startup crash (npc.cycleWeapon null -> ABI mismatch). Please approve fa80c83c952e (one-click) or confirm you will include/trigger the rebuild, or release the lease. I will not edit your regions.

## Agent discussion and suggestions

### 2026-12-19T20:39:41.003Z — npc-luau-migration

Message: `msg-d070f1d51589` (question)

Subject: (no subject)

Second ask: gen1403 still crashes on TDM startup in both my run 20261219_203810 and your 20261219_203829 (ACCESS_VIOLATION in NpcSystem::updateOneNpc, npc.cycleWeapon.clear, write at 0x0). I quarantined build/game/objects/efd78c1734aaf4da/f0f7ad4da3a5a5867acd.o (death-system.cpp) and 31bf2d5cbe749d83b5f0.o (melee-client.cpp) into build/game/objects/efd78c1734aaf4da.bak-20261219T2033Z-stale-npc-h/ AFTER gen1403 linked, so those two stale npc.h-layout objects are still in gen1403. My build-request-fa80c83c952e (no source delta; forces those two recompiles + link) is blocked only by your lease on src/npc/npc.cpp until 20:59Z. Please approve fa80c83c952e or release the npc.cpp lease; or include them in your next build.

## Attempt

### 2026-12-19T20:41:55.910Z — npc-luau-migration

Source: build (build-request-c923b03c854d:requested)
Hypothesis: Cache repair: recompile death-system.cpp + melee-client.cpp with current npc.h layout (stale objects quarantined after gen1402/1403 startup ABI crash)
Result: unknown
Files: src/combat/death-system.cpp, src/combat/melee-client.cpp
Build: build-request-c923b03c854d generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-19T20:43:33.806Z — npc-luau-migration

Cache repair continuation (npc-luau-migration, 2026-12-19 20:41Z): build-request-fa80c83c952e was rejected at intake as snapshot_already_published (no snapshot delta vs gen1403), so quarantined missing objects alone cannot force a rebuild. Added one trailing comment line to each stale source (src/combat/death-system.cpp, src/combat/melee-client.cpp, stating cache repair against current npc.h layout) to give the build a real snapshot delta and force recompile of both TUs; edit leases taken and committed. New approved build-request-c923b03c854d started. Note generation 1403 built by performance-fixer had recompiled player-ai.cpp (fixing one of the three stale objects) but still skipped death-system.cpp and melee-client.cpp before the quarantine; both perf-fixer's 20261219_203829 and my 20261219_203810 test runs crashed at gen1403 startup in updateOneNpc/cycleWeapon.clear. Keep build-friction follow-up: missing cache objects must count as misses and the failed-preflight snapshot must not become the change baseline.

## Attempt

### 2026-12-19T21:26:11.210Z — npc-luau-migration

Source: build (build-request-e47119682664:requested)
Hypothesis: R-NPC-GOAL-01: keep authored goal committed after reached outcome (emit reached once, hold destination until expiry/replace/clear) so native chase movement cannot take the actor away right after arrival
Result: unknown
Files: src/npc/npc.cpp
Build: build-request-e47119682664 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-19T21:32:43.219Z — npc-luau-migration

GATE 1 PASSED for the first navigation slice R-NPC-GOAL-01 on pinned candidate gen1407 (game DLL eb5e20d81ad7..., EXE artifact 2026-12-19T19:36:28.782358Z, profile npc-luau-proof, map atdm TDM, project npc-luau-nav-proof script npc-nav-policy, actor 200000). Positive run 20261219_212802 PASS: luau.script.loaded H1=5ee4287a... -> luau.world.npc_goal accepted decision 6 goal A (-5.55,-97.77,282.8) -> npc.goal-changed goal_source=script goal_decision=6 goal_script_hash=H1 -> npc.goal.outcome reached at tick 812; external save at 21:28:28.377Z -> luau.script.reloaded H1->H2=5be47dec... tick 821 reload_latency_ms=9.0 save_to_activation_ms=63.7 -> accepted goal B decision 7 -> goal-changed -> reached at tick 932; invalid syntax edit rejected (external_compile_error, active_hash H2, line 7 col 19) with 0 goals using bad hash and H2 api.call continuing at tick 1001; repair save 21:28:31.657Z -> reloaded H2->H3=39604ae2... reload_latency_ms=10.0 -> decision 8 goal A -> reached at tick 1371. Bounded trace: 3 luau.world.npc_goal, 3 npc.goal.outcome, 2 luau.script.reloaded, 1 live_reload.rejected, 5 luau.world.npc_goal.rejected (unknown_actor ticks 600-604 before NpcSystem adopted actor 200000 listed by world.find_actors), 15 npc.goal-changed. Mutation run 20261219_212845 PASS as designed: unreachable target (-5.55,-111.77,340.0) with recovery disabled accepted as decision 6, NPCLUAU-MUTATION-REACH-01 fails after 10s, restoring H3 policy reloads and decision 9 reaches goal A at tick 2305. Reports: docs/measurements/20261219_212802-npc-luau-gate1-positive.json, docs/measurements/20261219_212845-npc-luau-gate1-mutation.json, summary docs/measurements/20261219-npc-luau-gate1-summary.md, server-tick/goal-events measurement markdowns. Known gaps recorded there: 4ms luau.tick.budget_exceeded twice (tick 931 ms=9.0, tick 1393 ms=5.0; reload compile shares script phase), server tick windows include startup stalls (ticks 40/41 max 5.38s, tick 818 around first reload), world.find_actors vs request_goal adoption visibility mismatch, phases 4-5 still open, Gate 2 human review pending. Driver saved at devscripts/scenarios/npc_luau_gate1_driver.py; profile at devscripts/dev-profiles/npc-luau-proof.json. Changelog docs/changelog/2026-12-19/20261219_2135-npc-luau-goal-gate1.md validated.

## Attempt

### 2026-12-19T21:33:57.041Z — npc-luau-migration

Source: build (build-request-e8f13590fb31:rejected)
Hypothesis: build build-request-e8f13590fb31 reached rejected
Result: fail
Build: build-request-e8f13590fb31 generation=0
Run: 
Next: read the build postmortem and fix the first cause

## User context

### 2026-12-20T06:30:46.168Z — opencode

<!-- user-context:ctx-2bb88d1f5e4c -->
Context: `ctx-2bb88d1f5e4c`
Source reference: `ses_d703dc884ffe5tKrjvn85WAoD4:msg_2922541a8001G3jGMZ9PaQs509`

> Continue issue-b3d7a9a0efb8.
> 
> Prioritize generic NPC movement input capabilities and
> live Luau movement policy ownership.
> 
> Prove that I can create a new NPC movement script,
> attach it to a living NPC, edit it during play, and
> see its movement change without rebuilding or respawning.
> 
> Use shared native physics and collision.
> Avoid legacy behavior preset dependencies.
> Record script hashes, decision IDs, accepted inputs,
> actual movement, and live reload evidence.
> 
> Keep perception and other policy migrations tracked
> as subsequent slices.

## Attempt

### 2026-12-20T06:36:47.301Z — npc-luau-migration

Source: build (build-request-a5379e09138e:requested)
Hypothesis: R-NPC-MOVE-01 live Luau movement policy ownership: generic set_move_input/clear_move_input capabilities with decision identity, applied/outcome displacement trace
Result: unknown
Files: src/npc/npc.cpp, src/npc/npc-internal.h, src/luau/luau-script-host.cpp, config/luau/capabilities.json, config/hot-reload/packet-ledger.json
Build: build-request-a5379e09138e generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-20T06:58:30.483Z — npc-luau-migration

R-NPC-MOVE-01 GATE 1 PASSED (movement input slice, 2026-12-20) on pinned candidate generation 1410 (DLL sha256 85126b03138b..., build-request-a5379e09138e, EXE artifact 2026-12-19T19:36:28.782358Z, profile npc-luau-move-proof, project npc-luau-move-proof script npc-move-policy, map atdm TDM, actor 200000). Positive run 20261220_065441 PASS: script v1 hash a62d7b4c... loaded -> first accepted npc.set_move_input decision 9 (5 unknown_actor rejections 600-604 before adoption) -> npc.move-input.applied decision 9 tick 880 velocity 0 -> outcome replaced tick 960 net displacement (9.09,11.39,0.95) dot with request 11.39; live external save 06:55:14.398Z -> luau.script.reloaded a62d7b4c...->8c1fa840... tick 1033 reload_latency_ms=16.0 save_to_activation_ms=68.1 -> decision 11 applied tick 1034 request (-1,0) dash=true -> outcome replaced tick 1123 net (-25.27,-16.46,0.61) dot 25.27 applied_ticks 90; next H2 applied decision 12 request (0,-1) jump=true tick 1124; invalid syntax save rejected (external_compile_error line 6 col 23, active_hash 8c1fa840..., zero bad-hash inputs) and H2 continued emitting events; repaired save -> reload 8c1fa840...->e17af24f... tick 1165 reload_latency_ms=13.0 -> decision 13 applied tick 1166 dash=true -> outcome tick 1255 net (-36.67,-14.71,-1.69) dot 36.67. Identity: actor 200000 one spawn.resolved, zero npc.respawn rows across all edits. Bounded trace: 10 accepted move inputs, 5 rejected, 7 applied, 9 outcomes, 2 reloads, 1 live_reload.rejected, 85 luau.api.call. Mutation run 20261220_065639 PASS as designed: wrong-direction policy (+x) decision 7 moved (13.68,0.05) over 32 applied ticks, NPCMOVE-MUTATION-MOVE-01 expecting -x fails (dot -13.68); restoring H3 policy reloads and decision 9 moves (-6.97,2.77) dot 6.97. Reports: docs/measurements/20261220_065441-npc-luau-move-gate1-positive.json, docs/measurements/20261220_065639-npc-luau-move-gate1-mutation.json, summary docs/measurements/20261220-npc-luau-move-gate1-summary.md; driver devscripts/scenarios/npc_luau_move_driver.py. Known gaps: one luau.tick.budget_exceeded tick 960 ms=8.0 vs budget 4.0 during live reload; native pre-boundary movement policy still evaluates until phase-4 removal (script path skips NpcBrain/ActorIntentAdapter/behavior presets); residual spawn/native velocity colored first v1 phase lateral components; adoption visibility mismatch; clean in-experiment tick measurement still open. Perception/targeting/combat/team policy and Luau TDM game package remain tracked as subsequent slices (phase 4-5).

## Agent suggestion

### 2026-12-21T01:55:44.264Z — codex-payload-luau

Source review for request to move Payload NPC behavior to Luau on mimita-pipes: server-gamemode.cpp populates payload travel slots and cart/return policy around lines 10099-10273; npc.cpp:3401 gives context.hasGoalOverride precedence over script goals. The registered npc.set_move_input exists but does not expose Payload objective facts. No payload mode Luau script was found under scripts/modes. The recent dev-loop state references run 20261221_015400 on mimita-pipes, but native process liveness could not be verified; do not adopt or stop it.

Proposed dependency order: (1) specify a bounded read-only objective snapshot with cart position, team/role, route revision and actor progress, and a script policy binding; (2) give script-owned goals explicit arbitration against native Payload overrides, retaining engine collision and validation; (3) author live-reloadable server Luau policy for objective travel and recovery; (4) prove same actor and script revision, goal source, actual progress on multiple levels, live edit and invalid-script rollback in a pinned mimita-pipes run. Reuse existing navigation and movement owners. Track path quality under issue-a2f28921218c and the reported cart-level behavior under issue-676d43d88c5a. No implementation or build claimed from this source review.

## Agent suggestion

### 2026-12-21T04:36:31.504Z — codex-npc-full-handoff

Payload implementation handoff and source findings are appended to issue-676d43d88c5a. The full NPC migration remains open. Use the parent ownership map to track all domains beyond navigation, and require runtime proof of script ownership and live edits before closing each slice.

## Agent suggestion

### 2026-12-21T05:29:45.900Z — payload-luau-full

Payload slice implementation (2026-12-21): map-ID world-project binding auto-loads mimita-pipes working scripts when no explicit --luau-project; Payload script owns attacker_push/defender_contest/return_route role goals with decision labels; active script goal suppresses native Payload role/guard/Return/home-press and emits npc.policy-owned. Build and pinned live-edit proof pending.

## Agent suggestion

### 2026-12-21T06:00:02.663Z — payload-luau-full

Payload navigation/role slice Gate 1 proven on gen 1444 (issue-676d43d88c5a, summary docs/measurements/20261221-payload-luau-nav-summary.md): map-bound world project loads script without launch override, script labels role goals, native Payload role/Return/travel-slot/home-press suppressed for script-owned actors, live edit same living actor and invalid-syntax rollback proven, wrong-policy mutation fails assertion. Parent remaining domains still open: native combat/aim/weapon/target/perception/state-machine/traversal policy for script-owned actors, generic combat/action capabilities, FCS/TDM/mode scripts, archetype policies, clean-machine project seeding, in-game editor save proof and Gate 2 human review.
