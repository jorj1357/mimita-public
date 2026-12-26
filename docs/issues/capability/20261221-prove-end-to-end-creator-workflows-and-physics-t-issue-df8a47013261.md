# issue-df8a47013261: Prove end-to-end creator workflows and Physics Test V2 usability

## Human report (verbatim, immutable)

> how close is all of this to being real and how do we make it so the map edidtor is proven to be able to do all fhtese things


## Agent suggestion

### 2026-12-21T19:47:18.256Z — creator-audit

Physics/editor walkthrough: Create Physics Test V2 in My Creations. Recent project name and template dropdowns; improve new project background. Console must display above menu. Edit and Play launch same world, Edit additionally enables mapeditor 1; provide easy editor toggle. Starter floor has texture. Move, scale in one direction, rotate update continuously while dragging; rotation gizmos visible. Entity visibility indicator and toggle with per-category editor options. UV sliders, property frames/tables, general reusable hit testing, live editable Luau GUI rather than hardcoded pixel layouts. Selectable skyboxes including better defaults. Attachment menu click reliably matches visible button. Object explorer readable Block 1/2/3 names with stable underlying IDs and drag reparenting. Hover glow; selection outline follows moving orientation with AABB option and oriented bounds default. Unanchored simulated part retains exact appearance, identity and selection, follows physical pose, is editable in play, and survives save/reopen; diagnose invisible floor separately. Rope connects two selectable attachment points and visibly constrains a body. Save while moving offers authored original state or exact current state choice; clarify whether exact state includes velocity. Admin Z plus click server-authoritative raycast teleport counts as movement. Distinguish reported symptoms from verified failures; session log logs/12-21-2026/Gameterminal_log_143329.txt shows 3 blocks, 2 applied, cause unknown. See issue-1fde7fee00b1 and issue-59e539d742ba.

## Agent suggestion

### 2026-12-21T19:47:31.850Z — creator-audit

Creation scenarios and acceptance: ffatest from My Creations has Edit or Play, eight actors total (one human plus seven NPCs), boy/girl avatars, in-editor map, grouped and welded creator-built rifle and sniper models, Luau-controlled weapons/damage and NPC decisions with configurable movement and aim error, custom editor or Luau animations. Infinite rounds: first to 20 kills before five minutes wins; if nobody reaches 20 at five minutes it is a draw and a new round begins. Related issue-66dded389b23. ropetest: anchored part and unanchored part each have an attachment; parent rope, choose its endpoints from scene or hierarchy, see rope and hanging moving part; edit and save as described in physics walkthrough. 2012rpgworld: create weapons and Luau VFX, monsters, drops, XP, inventory, own currency and persistent player progress; interactive 2D shop with 3D previews or 3D display and purchase pad. Check and subtract gold and add item atomically; dropped bought item leaves saved inventory and exists in world until picked up via proximity/interact/touch/click. Each creation has isolated data by default; cross-creation currency sharing requires explicit permission. Support real tested backups and restore over long periods; do not promise guaranteed decades. payloadv2: entire mode and NPC decision strategy in Luau, using native primitives for navigation and physics; NPCs navigate map and move payload. TDM in Luau: mode, weapon definitions and NPC decisions, editor-created actor parts, live behavior edits including rocket jumping. See issue-2b0780a4d20c. Parts support block, wedge, sphere, cone, ladder, corner wedge and GLB meshpart. For each scenario inventory existing working/partial/unverified capabilities and missing C++ primitives, design contracts and test authoring, actual visuals, multiplayer authority, save/reopen and rejoin. No completion claim from compile or spec alone.

## Agent suggestion

### 2026-12-21T19:49:21.854Z — creator-clarification

User decisions 2026-12-21: When selecting save current simulation state, restore position, rotation, speed and spin. Dropped purchased item on server shutdown: make save in world versus return to owner inventory configurable; choice/default and scope remain open. FFA round end: reset scores and respawn all eight actors, then start the next round. Priority 1: map editor consistent and working, every visible button works with no ghost controls; physics is first. Priority 2: creator-made weapons and combat against NPCs with configurable NPC behavior, delivering FFA test. Audit every visible control, prove its click hit area and actual action with positive and negative cases, hide or clearly disable unsupported controls rather than leaving active-looking nonfunctional controls; verify with actual UI and runtime. Run physics proof before FFA, reuse existing feature issues and record dependencies; implementation not yet proven.

## Agent suggestion

### 2026-12-21T19:49:46.112Z — creator-clarification

Further user decisions 2026-12-21: Default dropped-item restart policy keeps the item in the world; creator can configure return to owner instead. During simulation, gizmo dragging moves a moving part immediately and physics continues afterward. First FFA test: both rifle and sniper usable by all eight actors. Exact release velocity and selection controls remain implementation/design questions; preserve authority and prevent duplication.

## Agent suggestion

### 2026-12-25T05:04:48.119Z — creator-parts-spawner

User context ctx-947c979091b7 reports falling physical objects change texture and disagree with their editor gizmo, possibly related to unanchored cloud blocks. Existing creator workflow contract calls for appearance and selection to follow the simulated pose. Exact affected object and run are unverified; trace authored material/shape/anchor state into physical rendering and selection.
