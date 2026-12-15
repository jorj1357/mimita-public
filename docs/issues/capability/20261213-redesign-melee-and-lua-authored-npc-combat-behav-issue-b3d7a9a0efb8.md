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
