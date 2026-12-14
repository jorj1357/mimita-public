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
