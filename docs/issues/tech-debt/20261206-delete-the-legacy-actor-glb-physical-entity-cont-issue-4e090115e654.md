# issue-4e090115e654: Delete the legacy actor GLB physical-entity contact pass after one gated release

## Human report (verbatim, immutable)

> 3. gate it, mark for deleetion in issues and exlpain why and what we can beenfit from deleting


## Agent suggestion

### 2026-12-06T18:25:43.478Z — payload-pose-fix

Scope correction from implementation (2026-12-06): reading src/physics/movement/physics-collision-glb-main.cpp:233 and physics-collision-glb-sweep-slide.cpp:267 shows the actor triangle solver and the legacy physical-entity box pass are mode-exclusive, not simultaneous. Arcade modes (Payload, arcade_collision=true) skip the triangle solver and use the capsule GLB sweep, whose box pass is the only arcade entity contact; non-arcade modes run the triangle solver and skip that box pass. So the safe gate is the mode split, and a config flag that disables the arcade box pass would remove the only arcade entity owner. Deletion target remains the arcade-only entity pass, but it becomes deletable only after arcade entity contact moves to the shared owner; the measured deletion benefit and the behavior-neutral commit requirement are unchanged.
