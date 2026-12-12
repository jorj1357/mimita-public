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
