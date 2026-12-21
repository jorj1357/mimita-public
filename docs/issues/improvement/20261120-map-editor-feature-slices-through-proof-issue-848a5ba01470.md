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

## User context

### 2026-12-20T14:43:20.979Z — map-editor-text

<!-- user-context:ctx-ecd55b92d42d -->
Context: `ctx-ecd55b92d42d`
Source reference: `codex-work-map-editor-text-work-beb4ae454301`

> can u also add to map eidtor issue in creator tool thing we need a text feature like  put this objcet down and write in it and it has text? like blender, 
> 
> and surface GUI and world space GUI like
> 
> put a part down, a child of the part is like a gui object, child of that is screen gui, that gui has properties like  trasnparenc, bakcground color, size, size relatve to distacne scale etc, absolute scale etc etc  nedes more expansion but this allows like making a sign in the game

## Agent suggestion

### 2026-12-20T14:44:57.234Z — map-editor-text

User request (ctx-ecd55b92d42d) — Creator Tools / Map Editor text and signs

Add an insertable Text object that can be placed in the 3D world and edited in the properties panel, similar to Blender text. Also support GUI attached to a part surface and world-space GUI that can float near a part. The immediate example is making a sign in the game.

Proposed authoring workflow
1. In Map Editor, place a Part and add a Surface GUI as its child. Add a Text Label under that GUI and type the sign text in the properties panel. Select the face and position/resize the label on that face.
2. For floating text, add a Billboard GUI or world-space GUI to a Part and add a Text Label. Support camera-facing and fixed orientation where appropriate.
3. Offer a standalone 3D Text object for Blender-like placement and transforms. Confirm whether extruded geometry, flat text, or both are wanted before choosing its rendering and collision behavior.

Proposed object model
Part
  Surface GUI
    Text Label
Part
  Billboard GUI
    Text Label
Screen GUI is for viewport UI. Reuse the shared GUI primitives and properties for all three spaces. The exact names and parent/attachment rules need review against the existing GUI architecture.

Properties to specify
- Text, font, font size, text color, text transparency, alignment, wrapping and clipping.
- Background color and transparency, size, position, anchor, rotation and draw order.
- Surface face, orientation, padding and pixel density or canvas size.
- World offset, fixed world-unit size or screen-relative size, optional distance scaling, maximum viewing distance, fade and depth/occlusion behavior.
- Define how absolute and relative sizes combine and show a live preview while editing.

Acceptance and proof
- Create a readable sign on a chosen face entirely in the Map Editor, save and reopen the project, and verify the text and properties persist.
- Change text, colors, transparency and size live. Verify the sign stays attached when the part moves or rotates.
- Place floating text and verify the chosen orientation and distance scaling at near and far camera positions.
- Verify edits replicate to another client with the same object identity and that reload/undo preserve the authored values. Capture pinned runtime events and visual review for the sign and floating text.
- Reuse the shared GUI rendering and data model where feasible. Confirm current support and gaps before implementation. This is a proposed feature slice, with no runtime proof claimed.

## User context

### 2026-12-20T15:52:40.500Z — map-editor-preview

<!-- user-context:ctx-1bf50776dd55 -->
Context: `ctx-1bf50776dd55`
Source reference: `codex-map-editor-preview-20261220-session-1`

> we also need like
> 
> mapeditor_previewbox 0 | 1 
> 
> 0 = same behavior as rigth now
> 
> 1 = whatever u hover over, has a outline around it like its aabb bounding box
> start color = like dark blue, tick 1 client tick = light blue , tick 30 = slightly bright blue, tick 59 = back to dark blue, infinite repeat over and over
> but thts just hovering
> 
> and this works for anthing, any part u hover over , any model hoevr over, any actor, any weapon any thing, any object in the game u hover over  when ur in map edior
> 
> then, when u actual click it, while u click it, ur cursor is the grab cursor, todo we need custom cursor for it bc it lookscool, but the outline is like a full bright turqoise like 0,255,255 , if cursor held == true then that is the color of the outline
> adn its screenspace not like invertedhull thing
> 
> so we should get that , adn replace the inverted hull plauer outlines that we have rightn ow for combat gamemodes with the screenspace, liek mode 1 = inverted hull, mode 2 = screenspace
> but that i tihnk nedss  a new c++ function so we add that then use that in here and thats for the preview thigns 
> 
> all thigns u have selected  get the box aronud them individually 
> 
> unlesss u are selecting liek 5 parts then ctrl + g  bc then it becomes a model, then it 1 big AABB bounding box around the entire thing, and u can select each part individuallt still thru object explorer
> 
> if 5 parts selected, not hovering over any of them, default fade in/out from darker blue to slight lighter blue , over 60 ticks , tick 1 dark, tick 30 brighter, tick 59 darker indefinite repeat
> 
> if hovering over one of them, slight brighter hovering indefininte repeat like 1.5x brighter
> 
> if clicking and holding one of them, full brightest outline 0,255,255, let go = back to the hovering if hovering, else the normal one not hovering at all 
> 
> i want to focus on like 
> usability adn fun of the editors here so its not just like a tool like we make it pretty and colorful and reactive thats the biggest thing
> no default cursors and slow reactiosn  i want it to be like  a game itself to add things remove things etc

## Agent suggestion

### 2026-12-20T15:56:02.371Z — map-editor-preview

Creator Tools / Map Editor — reactive preview boxes and cursors (ctx pending in linked user context)

Add proposed console control mapeditor_previewbox 0 | 1. 0 preserves current behavior. 1 enables immediate screen-space preview feedback while the Map Editor is active. This is a proposed feature, with no implementation or runtime proof claimed.

Targets and selection
- Hover any pickable scene object, including parts, models, actors and held or placed items. Resolve the hovered object using the editor's existing picking and selection rules. Show its projected world AABB as a screen-space outline.
- Show a separate box for each selected object. A grouped Model (Ctrl+G) gets one combined AABB enclosing its children. Its individual children remain selectable through the object explorer. Do not draw duplicate child boxes for the selected model unless a child is explicitly selected.
- Preserve existing selection, multi-selection and drag behavior. Preview must not steal clicks from editor UI.

Visual states, highest priority first
1. Held with grab cursor: solid bright turquoise RGB (0, 255, 255), immediate while the pointer is held on the object. Use a custom grab cursor and restore the appropriate state on release.
2. Hovered: blue pulse, approximately 1.5 times the normal brightness as an initial tuning target, clamped to display range. Continue pulsing while hovered.
3. Selected: each selected box pulses dark blue to lighter blue and back over 60 client ticks, repeating indefinitely. Suggested phase points are tick 0/1 dark, tick 30 lighter, tick 59 dark.
4. Unselected and not hovered: no preview outline.

The report also describes a light blue at tick 1 for hover. Confirm the exact first-tick color and interpolation in the design review. Use client ticks for phase, with no dependence on rendering FPS. Held overrides hover and selection. Release returns to hover if still over the object, otherwise to selected or no outline.

Rendering and usability
- Reuse or add a generic C++ screen-space outline rendering capability. Keep projected AABB boxes distinct from silhouette outlines. Review clipping at screen edges, near-plane crossings, moving objects, occlusion and high-DPI/stretch modes.
- Record requested rendering choice for existing outlines as mode 1 inverted hull and mode 2 screen-space. Preserve existing behavior by default pending review. The shared renderer should support the editor's box presentation and existing outline presentation where appropriate.
- Make editor feedback immediate and colorful. Replace default OS cursor presentation in the editor with custom cursors for the relevant interaction states. Define assets, hotspots, scaling and fallback behavior. Avoid input lag and avoid changing cursor outside editor ownership.
- Keep visual settings data-driven and hot reloadable where the existing GUI architecture permits. Review actual renderer ownership and existing capabilities before adding a duplicate path.

Acceptance and evidence
- Toggle 0 and verify unchanged editor behavior. Toggle 1 and verify hover, selected, held, release and pointer exit in a real editor session.
- Select five parts, hover one, hold and release it, then group them and verify the single model box and individual outliner selection.
- Verify the 60-tick pulse and held RGB, immediate state transitions, custom cursor hotspot, and no click-through over UI. Check windowed and stretched fullscreen modes.
- Capture bounded owner-level events for toggle, state changes and target identity, plus visual evidence for appearance and responsiveness. Assert state priority and bounds in the live run, and retain regression coverage for the toggle and group bounds. Record generation, run ID and journal. Visual acceptance remains open until observed.
