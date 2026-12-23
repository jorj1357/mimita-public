# issue-5810e023e925: Map Editor scalable primitive parts and shared physics

## Human report (verbatim, immutable)

> can u  make or find or expand the issue where replacing blocks in map editor with parts?
> 
> a part can be any shape, block, wedge, corner wedge, ladder, cone, sphere, etc
> and u can stretch a shape on whatevr axis u want
> so stertch a spehre to 3,1,1 = its a elongated spehre
> stretch a cone to like 1,1,10 = its like a long thin spike bc Z is up/down
> 
> can u make an issue abt this and then give  aprompt for another agent to fully finish the issue and then prove it by doing tings in map editor like parts putting all of them in the game adn proving they all are collidable and work same as other parts
> liek phsics for them works the same  and stuff


## Agent suggestion

### 2026-12-22T16:26:00.781Z — map-parts-issue

Implementation handoff and decision record (2026-12-22, context ctx-ecc02142593a)

Decision: expose parts as the common Map Editor authoring concept, with selectable shapes and independent XYZ dimensions in meters (Z up). A sphere at 3,1,1 is an ellipsoid; a cone at 1,1,10 is a tall thin spike. Reuse the existing map, transform, collision and physics owners. A separate visual-only shape path risks mismatched contact; keeping only boxes cannot satisfy the request. Verify by placing and physically testing every shape in the editor.

Prompt for the implementing agent

Fully implement issue-5810e023e925 in the shared checkout. Read AGENTS.md, docs/ROUTER.md, the routed entity-editor, collision, movement/surface-traversal and ladders specs, and runtime proof/build coordination rules. Inspect existing implementation and related issue-df8a47013261 before changing anything. Preserve existing maps and unrelated edits.

1. Trace the existing block and shape data, editor placement/selection/gizmos, serialization, rendering, collision and physics paths. Update the relevant spec and Decision log first for cross-owner behavior. Name rule IDs, good/bad events, numeric tolerances and failure cases. Reuse canonical owners and names; identify unsupported shapes explicitly.
2. Make the editor offer block, wedge/ramp, corner wedge, ladder, cone, sphere and other existing supported primitives. Place each, change shape where supported, move, rotate and independently scale X/Y/Z using numeric fields and gizmos. Keep identity, material, collision and anchored settings. Verify undo/redo, copy/paste and save/reopen. Preserve legacy block maps and defaults.
3. Match rendered surface, picking, raycasts and actual collision to the transformed shape. Apply scale once in local axes before rotation. Handle nonuniform spheres as ellipsoids and cones as elliptical cones. Use the same physics/contact path as other parts, including static and movable bodies where supported, mass/inertia and contact response. Preserve ladder climb volumes and traversal. Check empty space inside bounding boxes but outside curved or sloped surfaces. Never silently substitute a box collider.
4. Build only through the root dev-loop approval and batch protocol. Launch a pinned real run, use the Map Editor to build a showcase containing every shape, including sphere 3,1,1 and cone 1,1,10, plus rotated and nonuniform examples. Play it, walk onto and against each shape, drop or move a dynamic body onto surfaces, test ladder climb and collision disabled. Record expected and measured contacts and misses per shape, including positions, dimensions, normals and tolerances where applicable. Verify server/client agreement with two clients for replicated parts.
5. Save, reopen and play the same world again. Capture screenshots or video of actual editor and gameplay results alongside exact run IDs, generation/SHA and events.jsonl paths. Compare before/after evidence and record failures honestly. If a shape fails, fix its owning path and repeat. A compile or synthetic test alone does not complete this issue. Record technical review and leave human visual acceptance for the human reviewer. Link proof to tasks and update issue status only when supported.

Related umbrella issue-df8a47013261 and parent issue-565902eed8a7 remain separate. Implementation and runtime proof are currently unverified.

## Agent suggestion

### 2026-12-22T18:02:15.291Z — rpg-workflow-review

RPG author reports gizmo/outline move or scale while actual block remains in place during play. Verify authored versus live physics/render transform ownership for unanchored parts; capture visible pose and authoritative state before/after. Avoid assuming this is only a rendering defect.
