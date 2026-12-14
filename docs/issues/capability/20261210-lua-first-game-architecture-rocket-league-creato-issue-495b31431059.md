# issue-495b31431059: Lua-first game architecture: Rocket League, creator tools, live updates, and distributed content

## Human report (verbatim, immutable)

> todo 2026 12 10 — rocket league mode: prob get npc behavior, use lua to get npc behavior to be good in rocket league, and make rocket league mode the first thign that is like as much done in lua as psosbile


## User context

### 2026-12-10T15:45:27.349Z — live-editing-spec-clarification

<!-- user-context:ctx-e6dbd9be56ca -->
Context: `ctx-e6dbd9be56ca`
Source reference: `workmode:2026-12-10:live-editing-answers-q1-q10`

> 1. u can change zombie chas ebehavior, u can change the actor's preset like change a zombie to a CS npc , to a new monster, make a new monster and change it to that with total new sounds animations wepaons behaivors  messages/things it says  tings it makes as sounds etc, u can add total new npc behavior like all npcs walk to this specifc spot on the map, all npcs dash there, make it s o npcs dont dash, npcs onl dash, npcs only walk, npcs only bhop, npcs only rocket jump, etc. u can edit the entire gmameode, make a bigger map live, blocks update live like i jsut saw  gold refrence yesterady the  blocks update live and npcs get the new map live i saw it, u can make a new map entirel, import a new .glb, a new .wav a new  antthing to use int he projcet and ppl mirror that as soon as u get it /import it , add total new scripts and their behaivor live like zombie tower but npcs can shoot rocket launchers and revovlers and stuff, or u cna spawn 100 allied npcs who are ultra aggressive and go kill monsters that attack you, make better pathfinding for npcs live so they know to go up/down and just bc fine on x/y level doesnt mena that they are on the rigth Z level, has to match  or be similar, edit visuals of guns like edit animations edit hitbox positions and sizes and animation times, animation poses, sounds that are used, their pitch their volume, weapon size scaling, like .json rightnow we have for this tuff but also have it for in lua and for more involved things, like prett much everything u can edit live. i want to ove time makit so u can edit the c++ live too like, adding somethign total new like idk, stepup , or ladders, u can do live with multiple ppl on muktiple platforms multiple netwrok configurations all agree and get the new update of c++ live
> 2. anuone who has perms, admin perms host perms, etc, the host auto gets host/admin perms, if ur logged in and have like admin role or owner role etc u can have  perms in like whatever game  i think u want? matbe?
> 3. the one u are running right then and there, other servrs can get it too if they want like, ifu make a game and like 100 servers are running that gamemode, u can say ok all servers get this new change, or just my own server with my own people
> 4. at the next safe tick like as soon as possible
> 5. nothing stops its continuous 100% continuous
> 6. keep old , show error
> 7. yes , server gets new script and client connected to server so its fine
> 8. yes remember all that, health, pos, target, anything important, applies to all things like objects etc remember their pos velocity orientation etc
> 9. yes show that plus, do it live like ctrl + s of a .lua file = auto updates live, like i want to make that the default method, just ctrl + s the file and it updates live not even needing apply button
> 10. i can edit the .lua in vscode, or notepad, or whatever code editor, i can edit it inside of mimita itself, i can ask AI to edit the code, most likely i ask AI to do it

## Agent suggestion

### 2026-12-10T15:49:53.539Z — live-editing-spec-clarification

User clarification (context ctx-e6dbd9be56ca) fills the live-edit scope: creators can change NPC behavior/presets, gamemode rules, maps/blocks, imported GLB/WAV and other assets, weapons/hitboxes/animations/sounds, and later native C++ capabilities. Normal Ctrl+S from an external editor, in-game editor, or agent should automatically validate and publish without an Apply button. Apply to the current server or an explicitly opted-in group of servers. Host gets host/admin permissions; authenticated owners/admins/authorized editors may publish, with global-vs-per-world role scope still open. Activate at the next safe tick without stopping simulation, preserve important entity/world state, keep last-good content and show errors on rejection. Server runs authoritative NPC scripts; clients receive authoritative outcomes and only need client-context code/assets. Cross-platform C++ target requires compatible module artifacts and revision agreement. New DRAFT contract: docs/specs/hotreload/live-editing-and-hot-reload-architecture.md. This records target behavior only; no runtime proof is claimed.

## User quote

### 2026-12-10T16:34:10.047Z — codex-todo-followup-2026-12-10

Via codex-todo-followup-2026-12-10; supports Adds creator-roadmap requirements for custom Rocket League audio, Lua-authored presentation, live app/content updates and social presence, interactive streaming, Rocket League physics/camera/NPC goals, Lua RPG and disaster modes, a cautiously considered mod-discovery/Discord workflow, human-to-human collaboration, and Lua physics-playground tools.:

> todo also  

rocket leauge sounds make new custom ones for in the game

more visuals lua driven  work more on making the lua scripts  and stuff 

auto udpater so that ppl can just downlaod mimtia exe and then play with me and then we can update things live like
just downlaod teh exe and then it can just auto check on github if new things 
and prob do sometlike social thing slike
idk
discord integration like 
we coudl do frindes adn stuff like user ID 1 is frineds iwth user ID 2  
but data storage and centralization risk idk 
so integrade discord and then shwos status like im plauing mimita right now nad u cna join live

need more live things  stream things 
interactive things 

when  i do the live stream need to 
idk matbe make thumbnail new one each time but i want to ahve premade ones and premade titels etc but that small friciton
need to ensure i have  energ for it and not dreaed it 
matbe try starting work  before stream and turin it on after it begings but i want to capture the total  0 to finish steps not just the nicer part so idk 

fl studio custom RL sounds 
rl pla testing, back wheel isuse why slow lanidng, and collisiosn why not able to smooth drive up a wall like stick froce of some kind idk
camera needs bettering
then  use lua to make new npc behavior for  RL  mode so npcs can be  
u can pla agsint ncps and npcs are like RLCS tier like passing and air dribble and freestyle etc 

rpg mode use lua to make it 
use lua to maek more surivve th disaster diasters

matbe some  mod sstem game banana was suggestd in mimtia discord, matbe a discord watcher  AI can do  to see waht is happenign or 
idk that feels wierd
also human to human  elemnet or ethics like  take the less efficent route even if it is less efficine tlike 
could  colllct bunch of data ands tuff but  sometimes better o just talk to people direct so do that more  

gravit gun and lua phsics plaground  using lua making that

## Agent suggestion

### 2026-12-10T16:34:11.150Z — codex-todo-followup-2026-12-10

Follow-up triage (2026-12-10): preserve custom Rocket League audio and Lua-driven visuals alongside the existing Rocket League NPC/physics child work; carry forward the Lua RPG and disaster-authored behavior goals; add a creator-facing/live-stream interaction workstream that lowers setup friction while preserving the creator's wish to capture the full start-to-finish process and avoiding a workflow that causes dread or drains energy; investigate low-friction reusable stream titles/thumbnails as an optional aid. Consider Discord presence/join and friend/social features only through an explicit consent, data-minimization, and centralization-risk review. Treat GameBanana/mod discovery and a Discord-watching AI as an open question, not an approved integration; favor direct human conversation when it serves the collaboration goal better than collecting more data. Add a Lua physics playground using existing primitives (gravity gun and configurable grab/heavy-block tools) as a reusable authoring proof. Existing Rocket League camera/contact/physics and custom audio owners should be searched before splitting; do not duplicate implementation issues. This is roadmap intake only; no feature or human workflow is implemented or approved by this note.

## Agent suggestion

### 2026-12-13T17:35:40.390Z — live-luau-mode-discovery

User requirement (2026-12-13): “i can just ask u can u make this new gammeode in lua entirely nad then it works like i can just play it and u are juts editing lua so it can update and get added live ... lua acn get added live? like added removed and then it runs live ... itll show up as a new gamemode live like int eh menu ... when a new lua file added, removed, edtied, what lines what file path what time in iso 8601 time it got edited i want todo that and perserver that.”

Evidence: src/luau/luau-script-host.cpp::checkExternalFiles matches external .luau files only to existing docs by basename. It validates and reloads edits, but does not register new files or detect deletions. Its detected event has relative_path and hashes, but no changed-line ranges or dedicated persisted change-history record. config/gamemodes/*.json are loaded by GamemodeRegistry::loadDirectory; pollReload checks the masterlist and known slots but does not rescan for new/deleted files. No verified bridge currently connects live Luau mode registrations to the running menu.

Proposal: extend this existing Lua-first architecture issue, not create a duplicate. Specify a live Luau mode catalog/manifest on the existing project store. Reconcile add/edit/remove operations; validate and activate them at safe server tick boundaries; refresh the menu/catalog without a native build; preserve last-good content on invalid candidates; safely unload removed callbacks/state. Persist operation type, normalized project-relative path, old/new hashes, operation ID, observed_at_utc ISO-8601 UTC, persisted_at_utc, and changed-line ranges where applicable. Record filesystem source_mtime_utc separately when available; observed time is detection time, not claimed editor-save time. Reuse project revision/history and existing event journal.

Acceptance: add/edit/remove a Luau mode in a running game; events prove ordering, paths, hashes, timestamps and line ranges; history survives restart; unchanged scans emit no change; invalid syntax/manifest/duplicate IDs preserve last-good mode; menu entries update live and a valid new mode launches; no native compilation occurs for script-only changes. Measure save-to-activation/menu latency and retain journal/history paths.

## Agent suggestion

### 2026-12-13T17:47:08.650Z — lua-gates-review

Proof-gate review (2026-12-13): the two-gate method exists in docs/workflows/issue-intake-and-triage.md and docs/specs/dev-loop/agent-proof-and-verification.md. The NPC Random Weapon TDM spec has a feature-specific event contract and one mutation, but this Lua-first architecture parent issue is not yet sufficient to prove Lua as a whole. The parent acceptance is a broad roadmap. The live-mode proposal calls for add/edit/remove and event fields, but lacks per-slice owners, complete event order, independent state assertions, setup exclusion, regressions, mutations, and measured performance bounds.

Add a proof matrix to each vertical slice, and do not claim one broad “Lua works” gate. Record: (1) requirement and current state (present/partial/absent/unverified); (2) exact source path/function for event emission, state mutation, independent observation; (3) pinned scenario/run and experiment ID with setup events excluded; (4) good and bad event sequence, stable IDs/causal links, exact fields/ranges/tolerances, expected vs actual, and independent engine-state observation; (5) passing and failing assertions plus a deliberate implementation/assertion mutation that fails for the intended reason, then restored pass; (6) regression commands and results for relevant existing Lua/RPG/runtime, mode lifecycle, permissions/authority, deterministic tick, reload, networking; (7) approved build/generation/script revision/hash, run ID, journal/history paths, FPS/server tick/script budget with sample window; (8) unknowns and proof owner. A green compile or synthetic fixture is not runtime proof.

Minimum live-Luau-mode slice:
- Existing script edit: code_editor.external_change.detected -> validation -> code_editor.live_reload.applied / luau.script.reloaded -> first behavior effect. Assert path, old/new hashes, revision, activation tick, latency, resulting behavior, and no native compile.
- Add mode: registration -> validation -> entry appears in running menu -> launch resolves the same mode ID/revision -> first authoritative behavior. Add missing owner events as needed. Bad syntax, duplicate ID, unavailable capability, or permission denial must not publish or appear and must preserve last-good.
- Remove: detected removal -> safe unload -> catalog/menu removal -> no later callback from removed revision. Assert activation boundary and callback absence.
- Audit: operation ID/type, normalized relative path, hashes, changed line ranges, observed_at_utc and persisted_at_utc, optional source mtime; reopen history after process restart. Label watcher time as detection time unless a save hook provides true save time.
- Authority/error/budget/state: wrong role/context denied; syntax/runtime/budget failure has a bad event, preserves last-good, and does not stall/corrupt the world.
- Regressions: unchanged files emit no changes; existing scripts/modes still work; setup cannot satisfy experiment assertions; script-only changes trigger no C++ build; measure applicable frame/tick/script budgets under matched workload.

Mutation examples: suppress registration -> menu assertion fails; skip reload -> hash/first-effect assertion fails; activate early -> safe-boundary assertion fails; allow duplicate ID -> uniqueness assertion fails; skip unload -> post-removal callback-absence assertion fails; corrupt audit line/hash/time -> audit assertion fails; bypass role validation -> negative authority assertion fails. Restore implementation and rerun to pass. If a safe live mutation harness is unavailable, use isolated pinned runs and document it; synthetic-only mutation cannot replace runtime Gate 1.

Gate 1 passes for a slice only after approved build identity, pinned runtime journal, required assertions with expected/actual, negative/mutation control, regressions, and performance bounds are recorded. Gate 2 is a separate human observation of that exact artifact/run: add/edit/remove through the normal workflow, verify menu and launch, observe behavior, record accepted or concrete misses. Keep parent issue open until every committed slice passes its own gates.

Current status from specs/source review: runtime/capability model and some RPG capabilities have prior runtime-proof claims in docs/specs/mods/luau-scripting.md; existing-script edits are partial; add/remove project script discovery and live mode-menu registration are missing; random-weapon TDM has a design spec but no implementation/runtime proof. This is a proof plan, not a claim that these features work now.

## Agent suggestion

### 2026-12-14T02:13:49.734Z — lua-total-mode-issue

New vertical-slice proposal, based on the user's 2026-12-14 request (preserve verbatim):

> "both , either can have  npcs or humans on it  , can u amke issue about hwo to get this to be a total lua made mode liek using inagem map editor and entit editor to make  like jason model adn weapon and stuff adn use that to prvoe this"

Intent: make a complete, selectable and playable Jason-versus-fighters mode whose game rules and authored content are Luau/project-owned and can be changed live. Either team must allow configurable human and NPC participants. The baseline acceptance roster is one Jason on one side and 50 fighters on the other; prove both human and NPC roster composition for either side, rather than assuming a side is permanently player-only or NPC-only. Use the in-game map editor and entity editor to author the map plus Jason model/rig, weapon, and needed entities/assets; make the project-owned results the actual match inputs. Add dark environmental fog and a specified one-shot song behavior: play on the first mode start, then do not replay on later starts according to a clearly declared persistence scope. The exact song asset and whether “first time” means once per project, server session, or player profile remain decisions to resolve during the spec pass.

Scope rule: “total Lua made” means Lua owns mode-specific rules, roster composition policy, round/phase behavior, and authored actor/content behavior. Native engine capabilities may continue to own validated primitives and generic authority/mechanics (actors, damage, weapon execution, map/entity storage, fog/audio presentation, networking and match lifecycle), but mode behavior must not secretly fall back to a separate hard-coded Jason implementation. Inventory current API support and gaps before implementing; expose missing generic owner operations to Luau through reviewed capabilities rather than adding a second system. Content/script-only edits should activate live without a C++ rebuild once the necessary stable APIs exist.

Proposed work sequence:
1. Recon the current Lua-first parent, `docs/specs/mods/luau-scripting.md`, `docs/specs/gamemodes/vs-jason.md`, `docs/specs/creator-tools/code-editor.md`, entity/map editor and world-project specs, and current source/runtime evidence. Make a present/partial/absent/unverified capability matrix for live mode discovery, roster assignment and human/NPC parity, match rules/phases, NPC behavior, authored model/weapon/animation/sound, editor persistence, fog/audio, and safe live reload. Name exact owners and gaps; do not treat draft specs as implementation proof.
2. Update the relevant specs with one Jason-mode vertical slice and rule ID(s) before behavior edits. Define API/data ownership, source revision and content identity, live update boundary, one-shot music scope, failure/rollback behavior, and runtime event contract. Reuse the existing world-project store, editor owners, match lifecycle, actor/weapon owners and Luau host.
3. Use the in-game map and entity editors to create or edit the actual map and Jason actor/model/rig, weapon, and assets. Save them into the same world project used by the running mode. Author mode selection/registration, roster policy, and mode behavior in Luau; make a live script edit while the same server is running and observe the changed behavior without a native build.
4. Prove match registration/launch; exact 1-versus-50 roster; each team with humans and with NPCs (including mixed rosters where supported); Jason's authored model and weapon; fighter assignment; dark fog; song plays on first start and remains silent on the next start within the declared persistence scope; mode behavior changes after live reload; rejected syntax/API edits preserve last-good mode; removing the mode/content safely unregisters it. If 50 connected humans is outside supported networking/session limits, distinguish 50 total fighter actors from 50 human clients and record the actual limit instead of claiming it.
5. Gate 1: pinned executable/DLL generation, project revision, script and asset hashes, run ID, scenario steps, setup exclusion, exact journal and persisted measurement report. Include good/bad events for mode discovery/selection, roster/identity assignment, actor and weapon resolution, environment/music, script reload, and rejection. Compare journal claims to an independent authoritative roster/world-state observation. Include positive and negative controls, a deliberate mutation that makes an assertion fail, then restore and pass; run linked mode/Luau/editor regressions and report FPS, server tick, script phase cost and save-to-activation latency with units/sample window. Gate 2: human plays and visually accepts/rejects the created map, Jason model/weapon, fog, and match feel.

Observed repository context: `config/gamemodes/vs_jason.json` and `docs/specs/gamemodes/vs-jason.md` already define an existing Jason mode; that mode is not evidence of a fully Luau-authored mode. `docs/specs/mods/luau-scripting.md` is marked DRAFT. The broader live mode catalog and safe add/remove behavior are already discussed in this parent issue; this slice should extend that work and its proof matrix, not create another mode-registration architecture. No implementation, build, runtime proof, 50-actor capacity claim, or visual acceptance is claimed by this proposal.

## Agent suggestion

### 2026-12-14T19:25:19.373Z — spec-capture-2026-12-14

2026-12-14 spec capture: extend this umbrella Lua-first creator issue to track three connected requirements and cross-link their canonical owners. (1) In-game GUI: all game GUI is intended to become Luau-authored/reloadable; reusable widgets support expressive and playful behavior, while a narrow native shell owns window/input/rendering, authority, safety, and a stable UI capability API. Require hot-save validation, last-good UI on failure, and proof that buttons/input work across clients. Route: docs/specs/gui/guiv2.md, docs/specs/gui/gui-general.md, docs/specs/mods/luau-scripting.md. (2) DAW collaboration: each participant keeps a local draft and can inspect the single host-authoritative revision; host validates note/automation/sample operations, content availability, permissions, and base revision before broadcast. Samples use content hashes as identity independent of name/path; upload/download is requested through the host, shows progress/destination/reason, validates bytes/license/type, and never treats hash as virus proof. Route: docs/specs/creator-tools/mimita-daw.md, docs/specs/live-collaboration/live-revision-protocol.md, docs/specs/world-projects/world-projects.md. (3) Shared Lua authoring: RPG monsters/doors, disasters (including novel creators' disasters), weapon/projectile definitions, presentation/effects, and eventually Rocket League mode behavior should use the existing sandboxed Luau APIs; C++ remains reusable native primitives, safety/authority, simulation, and performance owners. Missing API calls are logged with capability name, script/source, requested effect, and denial reason, then investigated as capability issues. Do not claim all these owners currently exist or are implemented. Proof targets are Lua-only edit/reload in a running mode, two independent stable-ID doors with a shared tag, live projectile spawn from the authored muzzle, and a live-created fire/smoke effect. Relevant existing specs: docs/specs/hotreload/live-editing-and-hot-reload-architecture.md; docs/specs/mods/luau-scripting.md; docs/specs/vehicles/rocket-league-recovery-plan.md; docs/specs/effects/effects.md; docs/specs/creator-tools/weapon-authoring.md.
