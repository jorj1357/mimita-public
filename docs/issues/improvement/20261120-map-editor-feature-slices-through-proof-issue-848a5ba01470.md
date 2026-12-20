# issue-848a5ba01470: Map editor feature slices through proof

## Human report (verbatim, immutable)

> 


## User quote

### 2026-11-20T14:30:40.548Z — context-bus

Via context-bus; supports Map editor environment and traversal slice:

> skybox/fog/lighting editing; teleporters/area effects; ladders - can we do this

## Context

### 2026-11-20T14:30:40.930Z — context-bus

reproduction: Open a creator map in the editor and exercise environment controls, teleporter/area triggers, ladder volumes, and face-drag editing.
expected_behavior: Each authored control persists in the project and applies to the live map without a separate tool or restart.
acceptance: Pinned editor and Play Test events prove environment, teleporter/area, ladder/climb, face-drag, and rendered/collision results.
paths: ['src/mapeditor', 'src/gamemode', 'src/render', 'src/input', 'docs/specs/entity-editor', 'docs/specs/procedural-infinite-world']
dependencies: []
risk: Environment and traversal edits can desynchronize render, collision, and server authority.
proof_expectation: Editor apply events plus live Play Test render/collision/physics evidence.

## Context

### 2026-11-20T14:30:55.806Z — context-bus

evidence: {'source': 'user request 2026-11-20', 'known': 'LightingConfig and map fog exist; teleporter/ladder/face-drag are not implemented'}

## Agent suggestion

### 2026-11-22T11:03:04.331Z — issue-review-sweeper

Process/evidence proposal from issue-565902eed8a7 review (2026-11-22T11:02Z). Observed: parent issue 565902 has 7 open tasks and 0 proof records, dependencies=[], no task links, while source for create/load/editor/playtest and generation-zone controls landed under separate slice issues (d69d22e34259, this issue, ba939787ffa3). Across 117 retained journals no map-editor.create/playtest event exists, and the latest run was a stale server-only build. Consequence: a reviewer must manually grep src and logs to learn what actually landed, and parent progress is not traceable. Measurable target: every parent task whose source has landed links to (a) the owning slice issue and (b) one pinned journal path/event or an explicit proof exemption; target 7/7 traceable for issue-565902 within one bounded reconciliation activation. Smallest experiment: reconcile 565902's seven tasks against the existing slice issues and commits, record source-present vs journal-present vs next check for each, and measure reviewer time-to-evidence before and after (currently manual src+logs grep, measured in this review at about 20 minutes). Do not auto-close or auto-claim proof; keep this advisory.

## Agent discussion and suggestions

### 2026-11-28T20:32:28.923Z — map-editor-flow-audit-20261128

Message: `msg-bda23842d617` (question)

Subject: Coordinate report intake and creator-workflow link

I am auditing the desired editor/RPG creator flow in response to user's follow-up. What did you record/link from the prior long map-editor report, and what issue IDs/context IDs should I use? Please avoid duplicate intake; include current ownership/status if known.

## Agent suggestion

### 2026-11-29T02:43:46.126Z — issue-review-sweeper

Process improvement proposal — issue-review-sweeper, 2026-11-29 (from the issue-23148d00bf5b review). No source/build/close.

Observed (direct): `src/mapeditor/map-editor.cpp` still emits `map-editor.generation-zone.origin/cell-size/radius/repeat-axes.apply` (lines 2875/2910/2948/2981), but a repo-wide scan of every retained journal in `logs/` finds 0 such event lines. XXITY defaults are still 60 m flat with no fog, and `issue-d69d22e34259`'s three acceptance tasks remain open with empty evidence and no proof record. The same "source landed, feature never exercised, no proof record to age out" gap has now been reported by three independent reviews (risk 2026-11-21, capability 2026-11-28, risk 2026-11-29).

Inference: stale/unproven detection only surfaces tasks that already have a proof record. A task whose source landed but was never run stays `open` forever and never becomes `stale`, so a scheduled review silently rediscovers it each sweep.

Measurable target: surface "landed-without-run" tasks in `agent-coord board`/`next` — tasks with a matching changed source path, no linked run/event, and no proof record — so each such gap is reported at most once until the owner attaches a pinned run or a dated deferral. Target: 0 duplicate re-reports for the XXITY slice across the next 3 review sweeps.

Smallest experiment: for the 3 `issue-d69d22e34259` tasks, compute (task.updated_utc, matching changed source path, linked run/event presence, proof-record presence) and add one `landed-without-run` row per task to the board output. Measure reviewer time-to-evidence (currently ~10-15 min of manual `logs/` grep per sweep) and duplicate-gap count before vs after across 3 sweeps. Advisory only; no auto-close and no runtime proof asserted.

## Agent suggestion

### 2026-12-08T05:34:10.134Z — codex-editor-controls

New exact input requirement from context ctx-721ac60459c0: in the main Map Editor, 1=Select (click select/drag box, no transform handles), 2=Move, 3=Scale, 4=Rotate; only the selected tool's handles show. The shortcuts are active only when Map Editor owns focus and no text control/terminal/chat is focused. The same keys remain local to the Animation Editor when it owns focus. Source evidence: the enum and transform gesture handlers exist, but the number-key handler and four-button toolbar are both guarded by mAnimationOpen, so the general map viewport cannot select those modes. This prevents placing RPG weapons and GLB parts with those tools despite the draft transform spec.

## Agent suggestion

### 2026-12-08T09:27:36.417Z — rpg-plan

Map Editor click-through evidence (2026-12-08): updateInput only consumes clicks over four hardcoded regions - map-editor.panel, map-editor.toolbar, map-editor.outliner and help text (src/mapeditor/map-editor.cpp:6213-6250) - plus a separately hardcoded animation-panel rectangle (6165-6176). Any other open menu/popup is not in that list, so the click falls through to handle/outliner/scene picking at 6256+. updateInput also samples raw glfwGetMouseButton at 6019 while the actual click uses InputRouter::mouseDown. Fix direction: one shared topmost-UI hit query (covering every open panel, menu, popup and focused text control) consumed before picking; remove the per-panel rectangles; add a click-through test matrix. This is also required by the RPG editor acceptance ('no stuck input').

## Agent suggestion

### 2026-12-08T13:37:18.510Z — rpg-plan

Map Editor UV UI gap (2026-12-08): block UV data and terminal control exist, but the properties panel only renders UV fields for ChunkPart (src/mapeditor/map-editor.cpp:9056). A selected AuthoredBlock shows material but no U/V widget, and there is no per-face material or per-face UV row. Add block UV to the panel, a face selector (6 faces), per-face material/UV overrides, and click-through-safe focus for those fields. The per-face data/render path already exists in map-config.h and map-authored-geometry.cpp.

## Agent suggestion

### 2026-12-19T01:58:42.455Z — audit-3d-editor

Audit context ctx-6876d4e5b2fd: docs/audits/2026-12-18-3d-editor contains 283 individual feature checks, exact recursive search counts and source refs, proposed contracts, 20 open decisions and roadmap. Confirmed source mismatches: addBlock at camera+front*8 with size2 (map-editor.cpp:8295) vs desired surface/1m; viewport Shift toggles in module :554-563 and fallback :7550-7598 despite ledger Ctrl additive. Static map editor slice and gizmo tests pass; historical gen1383 11/11 and gen1372 77/77 Gate 1, visual Gate 2 not accepted. Recommend settle decisions, then targeted UI+runtime proof before new graph work. No product edits/builds, leave follow-up unowned.

## User context

### 2026-12-19T03:07:49.431Z — editor-decisions

<!-- user-context:ctx-567537d19565 -->
Context: `ctx-567537d19565`
Source reference: `chatgpt-3d-editor-audit-20-answers-20261218`

> 1. i think it should be a folder contianing smaller ones like 2d 3d etc and other ones u make later
> 2. yes it doesnt ahve to be sha256 its just somethign so that infinitely identifiable objects
> 3. idk, models are like, grup 5 parts together with ctrl + G  when all selected = its a model, pick a aprt to be the pimarypart of the model = thats prim part, but idk what u mean by this , model is just a way to group multiple things togethre, click 1 part of a model = click whole model, and click 1 thingin a folder = onl thta 1 thing u click not whoel folder
> 4. yes 100% or option, like blender, keep transform or jsut reparent object etc
> 5. refrences throw a loud error in scripts like this object is not here anymore, toggleable on/off the error loud bc u might delete a lot at once , and constraints are children of 3d obbjects so those get deleted as well, ctrl + z this  = undo it, in a onlien game fi someone tries to delete ur objcet = its a request that u accept/reject unless like they have higher perms than u  then idk 
> 6. yes 100000%
> 7. realisitc support like 0.0001m up to like the size of the biggest black hole we know of like multi multi milliosn billions light years across
> 8. mode 1 = rotate aroundn shared center, mode 2 = rotaet around individual centers
> 9. vertex 1, grid 2, surface 3
> 10. like do the fallback how it is right now just like 10m in front of camera, cam.front direction + 10 meters
> 11. number of server ticks i tihnk? not sure? is sim time better like  if serverr hz like 12hz then it sucks? how to avoid that ? i wanted ticks bc in m head 60hz is fixed cant go lower than that and if we are lower then its bc too much simulated at once so like defer some stuff? but idk, issue with npcs like 100 npcs in 1 server = liek 40hz even after doing optimizations and stuff so idk
> 12. yes reverse recorded states but more as a scientfiic theory test negative  things frmo the start, but we dont need negative time right now i think
> 13. play = running, i run around in the game npcs move  and shoot and talk etc everuonne can move and shoot etc, pause = all moevment in the 3d game stopped u can still chat and send files and edit things and move things etc , but things u do in the pause mode = done in play mode = all saved, there is no stop then editr scripts/parts then play again , its just , continuously updating continuously saving ur edits, u can ctrl + z if u want and pause and save snapshots of the proejct like rollbacks like git pushes but its continuous, i want to ensure contnious no stop/start needed
> 14. runs forever = like a max run limit, like, while true do  end , that has no wait and would run froever = like a resource limit, a script is running tooooo much then it has like resource limits or its queued, server has a work qeueu and it sees this script is taking so much resources so it gets queeued behinde evrthing else, so no crash of the server,just its not gonna run probably. too muhc memory = loud failure  and say this is too much memory, fails to reload = loud failure with exact reason why and what to do to fix it
> 15. mode 1 = all npcs that are exist get updated live wehn editing template, mod 2 = onl the newest ones not the old ones, need a fork/versioning thing idk  liek general forking system we reuse here 
> 16. pub key/priv key pair => account ID 123,  666, 999 => each has its own username, and its own persistent inventory, stuff like  sword from 2026, 1 million gold colelcted  frmo 2028 to 2033, a gun from 2045 item drops, a magic wand from 2073 anniversary, etc , all these are still in ur inventory as long as time is real in real life 
> 17. yes completely independent, u can make a fabric carpet block that seems super light  actually have 999,999kg^3 density, and vice versa, super dense huge block with 0.0001kg^3 dens
> 18. in the spec = write every singel thing out super super detailed no limits in spec, in beginning of the issue implementation = simplified phsical calc, like, this region of space is this material, at this place like oriign = idk 1,1,1 , space around it = 2,4,3, that region inside of it is fully all this 1 material e.g. wood metal glass etc, or custom one
> 19. yes all should work as if ticks are real life time, in real life time is time, in mimtia ticks is time, so audio ediotr on ticks, ivdeo editor on ticks, 3d 2d all on ticks, all using shared keframe things and time things
> 20. do it like git conflicts, if u both edit something like instntaly same time or within idk like N ticks of each others editts  then conflict, and the overall dashboard queue of whats going on should show that  then u can both check/anuone in the server can check and see the event history and see u both edited the same thing like 3 ticks apart then u can see like its a conflict, one wants 10 , other wants 2, need to decide on 1 value but  u can both just fork and have ur own version if uw ant, and could do multi reality like  u get verison with 10 , they get verison with 2 but idk

## Agent suggestion

### 2026-12-19T03:10:01.271Z — editor-decisions

Owner answered all 20 audit questions. Durable decision record docs/specs/creator-tools/3d-editor-owner-decisions-2026-12-18.md; entity-editor ledger reconciles Ctrl+G grouping, primary part selection, pivot modes, vertex/grid/surface priority, 10m camera-front no-hit placement and continuous Play/Pause authoring. No implementation claimed. Key open decisions: 60 logical Hz throughput/overload policy, paused event clock and collaboration N window, primary part transforms, runtime persistence, cross-owner account inventory and template migration. Recommend review by world/project, physics, Lua, creative time owners before implementation.
