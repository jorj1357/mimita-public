# Monster world collision and per-avatar animation direction

- Date: 2026-12-07
- Owner: monster-limb-design
- User context: `ctx-f1b773a3757b`
- Collision issue: [issue-8d6db25817ec](../../issues/capability/20261127-monster-and-big-avatar-limb-collision-capsules-a-issue-8d6db25817ec.md)
- Animation import issue: [issue-080f9d15a74f](../../issues/capability/20261204-monster-animation-export-and-practical-triangle--issue-080f9d15a74f.md)

## Question and evidence

The user wants large monsters' limbs to stop entering walls, prefers capsules because they seem cheaper, clarifies that Griever is a rotating ball, and wants each monster to use its own animations.

The existing collision contract in `docs/architecture/collision/collision.md` (2026-10-31) requires final animated body-part and held-weapon collision meshes against static world triangles. It says capsules may be coarse/LOD or actor-pair proxies, but may not silently replace the static-world hitbox. It bounds the actor narrowphase at 200,000 triangle tests and 64 contacts per part, with cached world broadphase and actor-local acceleration structures. `docs/specs/npc-behavior/npc-behavior.md` has the same final-pose rule.

Implementation owners already exist: `src/physics/movement/actor-collision-mesh.cpp` loads per-part CPU collision triangles from GLB; `src/physics/movement/actor-triangle-solver.cpp` owns final-pose triangle collision; `src/physics/movement/physics-collision-mesh.cpp` gathers nearby static-world candidates. No pinned many-monster cost measurement was found in this review.

The monster authoring spec already defines per-avatar collision profiles and per-avatar animation sets. `docs/specs/animations/animations.md` defines an avatar's `animations.json` with clip includes and state-to-clip assignments. The six exported monsters from the latest Blender source have clip files, but their current `avatar.json` files do not reference an `animations.json` profile. Griever's `avatar.json` already declares `movement.mode: roll`, radius `3.5`, and height `0.0`; no Griever clips were found in the inspected Blender inventory.

## Decision record

- Problem: choose a world-collision shape that prevents visible limb penetration without creating a large invisible actor box, and ensure monster animation assignments are actor-specific.
- Options considered:
  - Use every render triangle directly: preserves detail but has higher variable narrowphase cost and can produce sharp or snagging features; not needed if a simpler collision mesh preserves the body silhouette.
  - Replace static-world limb collision with capsules: likely cheaper and easy to tune, but conflicts with the current authoritative collision spec. Capsules remain suitable for actor-pair collision or documented coarse/LOD proxies.
  - Use reduced per-part collision triangle meshes for final static-world collision, retain capsules as separate proxies, and assign each monster a distinct animation profile: chosen because it follows the current spec and reuses the existing owners.
- Chosen direction: simplify each monster's collision mesh while preserving the visible body region; evaluate the final animated parts against nearby world triangles and let containment move only the actor root. Keep each monster's `animations.json` mapped to its own idle/locomotion/attack/hurt clips. Treat Griever as a rolling sphere, not a humanoid limb rig.
- Human decision still open: exact collision simplification budget and whether the user wants to change the existing rule that static-world collision uses final-pose meshes rather than capsule proxies.
- Falsifiable check for implementation: in a pinned test map, run each authored monster through idle, locomotion, attack, and hurt poses beside walls and through a doorway; render its final collision mesh overlay; verify no visible overlap beyond the 1–2 cm standoff, no limb animation is rewritten by containment, no budget stop occurs, and per-part triangle tests remain below 200,000 per actor. Separately verify each avatar loads only its assigned clip IDs and Griever rolls/spins with its own roll profile.

## Work performed

No implementation or spec edit was made. The user clarification and the collision/spec reconciliation were appended to the two linked issue discussions. No build, runtime test, or performance claim was made.
