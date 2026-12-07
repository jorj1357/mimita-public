# issue-8d6db25817ec: Monster and big-avatar limb collision: capsules along limbs, no invisible box

## Human report (verbatim, immutable)

> but out of scope but an issue to mark : monsters /big avatars need to have their actual bod parts collide witht the wordl could approximate with cpasule along their limbs, so there is no big floating invisible box i wnat to be able to run thru the monsters legs no like invisible cpasule that is there


## Agent suggestion

### 2026-12-07T06:28:37.754Z — monster-limb-design

Proposal from ctx-f1b773a3757b: keep actor-pair broadphase separate from per-part world collision and attack hitboxes. Start with a small editable collision proxy set per avatar: capsules along long limbs, and a sphere or zero-length capsule for a round head/core. Place each proxy from that GLB part’s local bounds, then tune it in the in-game collision overlay so it covers the visible limb without becoming a large invisible box. Evaluate previous and final fixed-tick animated transforms and sweep the proxy against nearby world triangles; retain the existing cached world broadphase. Use render triangles only for silhouette-critical details such as spikes if a capsule misses required contact. There is already a triangle actor/world solver and CPU GLB part-triangle loading, but no measured monster workload comparison was found, so the exact triangle-path cost is unknown. Griever is a rolling ball: treat the core as a sphere/rolling body, not a humanoid limb rig; keep spike contact separate if needed. Scope still needs authored radii/endpoints and NPC-count/performance proof.

## Agent suggestion

### 2026-12-07T06:30:22.569Z — monster-limb-design

Correction and spec reconciliation for ctx-f1b773a3757b: docs/architecture/collision/collision.md (Actor-vs-world triangle ownership and NPC/monster containment, 2026-10-31) already requires final animated body/weapon collision meshes against static-world triangles. It allows limb capsule proxies only as documented coarse/LOD or actor-pair shapes, and says they must not silently replace static-world hitboxes. `src/physics/movement/actor-collision-mesh.cpp` loads per-part GLB triangles; `src/physics/movement/actor-triangle-solver.cpp` owns final-pose triangle collision and cached local acceleration structure; `src/physics/movement/physics-collision-mesh.cpp` gathers nearby world candidates through chunk AABBs. The authoritative 200,000 triangle-test and 64-contact-per-part budgets are already specified, but no pinned large-monster workload measurement was found. Therefore the capsule-first suggestion above is not a valid replacement decision under the current spec. Recommended next step: generate/author reduced per-part collision triangle meshes that preserve the visible shape, retain the root capsule for actor-pair broadphase, and use capsule overlays only for coarse/LOD/debug unless the human explicitly changes the static-world rule. Griever is the ball exception: use its round core's own compact collision shape/low-poly sphere mesh and rolling profile rather than humanoid limb capsules. Evaluate all shapes on the final per-monster animation pose; containment may translate the actor root, never rewrite authored limb transforms.
