# Prompt for the next agent — RL Skyline visual, wireframe hitbox, wheel-ray arrows

Copy everything below the line into a new agent session. It is self-contained;
the agent should not need this file's context beyond what is quoted here.

---

You are working in `C:\mimita-v9` (MiMITA game repo, shared checkout, current
branch). Follow `AGENTS.md` and `docs/ROUTER.md` in full — coordination
(`agent-coord.py begin/sync/end`, edit leases), build approval through the root
dev-loop only (never a compiler, `build.py`, a module worker, or a second
dev-loop), and proof rules (a build is not behavior proof). This is a scoped
slice of parent issue `issue-76c1a6c2ff82` ("Rocket League end-to-end
implementation backlog"), child task `rl-car-hitbox-debug`. Do not create a
duplicate issue; append evidence/proposals to that issue.

Verbatim user request (context `ctx-2c5425b8af42`, 2026-12-10):

> can u make prompt for another agent to invesigate and do fixes
>
> and also make it so skyline car is the car visual, hitbox is drawn with
> wireframes, and wheels are drawn with rays like a wire and an arrow to where
> its pointing so u can see at th etip of the arrow = where u are colliding
> witht he world so that there is no fake visual

Governing rule (already written, read it first):
`R-RL-COLLISION-VISUAL-01` in `docs/specs/vehicles/rl-freeplay-1to1.md`
(lines ~153-200 and the 2026-12-10 decision-log entry). Also read
`docs/specs/vehicles/vehicles.md` (vehicle render/debug sections) and
`src/vehicles/rl-constants.h`. If you find the rule cannot be observed as
written, amend the spec before editing code — do not silently diverge.

## Verified starting state (2026-12-10, re-check before trusting)

- The Skyline asset exists in-repo (creator-supplied; do not download another
  model, and record whether any licence file is present):
  `assets/objects/things/gamemode-objects/vehicles/nissan-skyline-gt-r-r34/source/Nissan Skyline GT-R (R34).glb`
  with textures under `.../nissan-skyline-gt-r-r34/textures/`.
- It is NOT the car visual today. `config/vehicles/octane_rl.json` still has
  `"bodyTexture": "assets/textureshq/240sx.png"`, and every spawn/mirror path
  in `src/vehicles/vehicle-system.cpp` sets
  `entity->modelPath = "generated:vehicle-box"` and
  `entity->texturePath = spec->bodyTexture` (e.g. spawn ~line 1042, mirror
  ~1162/1180/1206). So the car is a textured box, not a car model.
- A GLB prop path exists: `drawPropModel()` in
  `src/physics/physical-entity.cpp` (~4418), used when `entity->renderModel`
  is true. WARNING: it scales the mesh non-uniformly to
  `halfExtents * 2 / nativeExtent` per axis — feeding it the Skyline would
  squash the car flat to the Octane box (1.20507 x 0.866994 x 0.386591 m).
  Measure the GLB's native bounds and axis convention first; you likely need
  a render-only uniform scale + axis remap + centre offset for the vehicle
  body, not blind reuse of that scaling.
- A physics overlay already exists but is partial. Terminal command
  `vehicle_wheels [on|off]` (`src/vehicles/vehicle-commands.cpp` ~1309)
  toggles `sVehiclePhysicsDebug` (default **false**,
  `src/vehicles/vehicle-render.cpp:37`). When on, `drawVehicleWheels()`
  draws: per wheel the 3 lateral ray lines (`raySampleOrigin[3]`, length
  `rayMaxDistance`), an XYZ contact cross on hits, hub→centre and
  contact→centre lines, 3 radius circles, and `drawDebugChassisBox()` — an
  orange wireframe of the AABB of `entity->localTriangles`
  (`vehicle-render.cpp` ~56-95). Gaps vs the request:
  1. No arrowheads anywhere — a ray is a plain line, so "where it points /
     where it hits" is not readable at a glance.
  2. The decorative textured-cylinder wheels are always drawn at full
     opacity, so they can imply contact the rays do not support (fake
     visual). The GLB also contains its own wheel meshes — a double-wheel
     risk once it becomes the body.
  3. Rays are drawn from recomputed hub + `suspensionAxis` for length, while
     the stored per-sample origins (`wheel.raySampleOrigin`) are used for
     the line start. Draw from the actual stored query
     (`rayOrigin`/`rayDirection`, per-sample origin/distance in
     `VehicleWheelState`, `src/vehicles/vehicle-types.h` ~205-227) so the
     overlay cannot drift from the solver query.
  4. Misses and hits differ only by the presence of a cross; there is no
     distinct miss tip at the query limit, and no visual distinction for
     swept/extended/fallback samples if the solver uses any (trace pass 1
     of the RocketSim wheel update in `vehicle-system.cpp` ~2876+ and the
     wall-adhesion extended-reach logic before assuming all samples are
     primary current-pose rays).
- Debug drawing API is `DebugVis` in `src/debug/debug-visuals.h`:
  `drawLine`, `drawFilledBeam` (thick), `drawPointCross`, `drawWireSphere`,
  `drawFilledSphere`, etc. `drawWireBox` is axis-aligned only — do not use
  it for the rotated car. An arrowhead can be built from 3 `drawLine` calls
  (shaft + 2 head fins) with a perpendicular basis derived from the actual
  ray direction; keep it allocation-free (lines accumulate in the existing
  vertex buffer) and bounded (4 wheels x 3 samples).
- Journal evidence already exists: `vehicle.wheel.contact` (ray
  origin/direction/distance/max, hit, contact point/normal) and
  `vehicle.wheel.visual` (1 Hz, local car). Reuse these; do not add
  per-tick unbounded logging.
- A live RL run existed at prompt time (server + client, run
  `20261210_154414_01`, mode "Vehicle Arena - Rocket League Free Play",
  map `rl_arena` on the server). Do not trust this — re-run
  `python devscripts/evidence-watch.py list --json` at start and inspect
  any live run read-only (never adopt/stop/restart another agent's or the
  human's process).

## Required behavior

1. **Skyline is the car visual (render-only).** In Rocket League /
   `vehicle_freeplay` the visible car body is the Skyline GLB above. Make it
   config-driven like `bodyTexture` (e.g. a body-model field on the vehicle
   spec, set for `octane_rl`), loaded for both locally spawned cars and
   replicated mirrors (`spawnMirror` paths included — check all three
   places that set `modelPath`/`texturePath`). Uniform scale + axis remap +
   offset so the GLB aligns to the Octane presentation origin: GLB roughly
   centred on the collider centre (config `collisionCenter`
   [0.138757, 0, 0.20755], half extents from `collisionLength/Width/Height`
   in `octane_rl.json`), GLB wheels visually near the physics hubs
   (front x 0.5125, rear x -0.3375; y ±0.360/±0.380). Measure, don't guess:
   log/print the GLB native bounds once. Non-uniform squash to the hitbox
   is a failure, not a shortcut.
2. **Physics values do not move.** Do not change the RocketSim collider
   dimensions/offset, wheel hubs/radii/rest lengths, mass, inertia, or
   solver values to make the Skyline "fit". The mesh is presentation only;
   if measured evidence shows a solver bug, that is a separate documented
   fix with journal evidence, not a tuning tweak. Existing good behavior
   (front-wheel landing, wall driving) must not regress.
3. **Hitbox wireframe = the real collider.** Draw the chassis collision box
   as a wireframe from the same centre/half-extents/orientation/transform
   the solver uses (the existing `drawDebugChassisBox` approach or the spec
   values — verify they agree; note the AABB-of-triangles method would
   silently grow if wheel sphere triangles ever get `collisionRadius > 0`).
   Wireframe must be visible by default for the local car in RL freeplay
   (the `vehicle_wheels` toggle still turns it off/on), and must use the
   same presentation pose as the body (`physicalEntityRenderTransform`),
   with any tick-pose vs render-pose difference kept within the rule's
   0.01 m tolerance or explicitly reported.
4. **Wheel rays are wires with arrowheads at the truth.**
   - For every wheel, draw every ray the solver actually queried in the
     last tick — today the 3 lateral samples per wheel
     (`raySampleOrigin/Hit/Distance[3]`, centre = index 1) — from its actual
     stored origin along its actual stored direction.
   - **Hit:** the arrow tip is exactly at that sample's world contact point
     (`origin + direction * distance`). A small tip marker is allowed; a
     separate floating cross away from the tip is not.
   - **Miss:** the arrow tip is at the query limit
     (`origin + direction * rayMaxDistance`), drawn in a visibly different
     "no-hit" style (dimmer/hollow), with **no** contact marker.
   - Arrowheads show direction on both hits and misses.
   - If any sample comes from a swept, extended-reach, or recovery query
     rather than the primary current-pose ray, style it distinctly
     (different colour) and say so in the issue evidence — never draw a
     fallback contact as a primary ray hit.
   - No second ray-length tuning value: lengths come from the live query
     state only.
5. **No fake visual in debug view.** While the overlay is on, hide or ghost
   the decorative wheel meshes (procedural cylinders and, if the GLB body
   draws its own wheels, those too) so only the real rays/contacts imply
   support. Also resolve the normal-mode double-wheel question explicitly:
   either the GLB wheels or the procedural steer/spin cylinders, not both
   drawn over each other — record the choice and why in the spec decision
   log. In normal (overlay-off) mode the car must still look like a car on
   its wheels on the ground.

## Out of scope (do not bundle)

- The separate damage/blood report (`issue-d1f8fbc9e984`) and the broader RL
  physics investigations (wall contact loss, rear-wheel settle, dodge
  cancel, ball snap) belong to the broader prompt already on
  `issue-76c1a6c2ff82` (context `ctx-95fab8d211df`). This slice only makes
  the visuals truthful so those bugs can be seen. If the new overlay exposes
  a physics divergence, record the first divergent tick/owner in the issue
  — do not silently retune physics here.

## Build & proof protocol

- `agent-coord.py begin/sync` first; `edit begin` before touching leased
  files; check `board` for who owns `vehicle-render.cpp`,
  `vehicle-system.cpp`, `vehicle-types.h`, `octane_rl.json`.
- Before the first compiler-input save: `build-note.py` with changes/why/
  expected seconds, then `agent-coord.py build request --auto ...`. DLL
  builds only via `dev-loop.py --request agent-build --build-request <id>`.
  If you edit a shared header, run `dependency_graph.py --affected` first
  and record fanout in the build note. Delegate the build wait to a
  background subagent; do not poll in the main agent.
- Prove in a pinned live `rl_arena` run (record EXE build id, game
  generation, run id, PIDs, journal paths): drive on floor, up a wall, on
  the ceiling if reachable, and airborne (all-miss rays). With
  `vehicle_wheels` on, capture the view (screenshot/terminal path the repo
  already provides — discover it, don't invent one) and pair it with the
  same-tick `vehicle.wheel.contact` journal. Acceptance numbers from
  `R-RL-COLLISION-VISUAL-01`: every hit arrow tip within 0.01 m of the
  journaled contact point; wireframe within 0.01 m of the transformed
  collider; zero contact markers on misses; swapping the body texture/model
  changes nothing physical. Bad events: marker on a miss, tip mismatch
  > 0.01 m, fallback drawn as primary, GLB change altering mass/shape/
  contact.
- Keep claims separate: source / build / runtime journal / human visual
  acceptance. Do not claim the behavior is proven without a pinned run
  journal (or a reasoned proof exemption on the issue). Append results to
  `issue-76c1a6c2ff82` task `rl-car-hitbox-debug`; final report must list
  changed files, the measured GLB bounds/transform, build id + generation,
  run id + journal paths, max endpoint error in metres, and remaining gaps.
