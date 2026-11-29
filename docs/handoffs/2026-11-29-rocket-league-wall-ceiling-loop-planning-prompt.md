# Initial planning prompt — Rocket League wall/ceiling loop, collisions, and materials

- Date: 2026-11-29
- From: `payload-falls-acceptance` (durable copy of the initial planning prompt)
- Target agent: a dedicated Rocket League vehicle/collision agent
- Issue: `issue-41547751ca1c`
- User context: `ctx-2c1566c3afad`
- Current game generation at authoring time: **884**, status `ok`, revision
  `f4d20c5b03a825646291644112173609aa4cc454616b76cac16c8fba3af6535d`
  (`build/game/current.json`)
- This document is a planning and evidence prompt. It is not a spec, and it
  does not grant build, merge, or proof authority.

## Non-negotiable user goal

> can u mkae a initial plannign prompt for another agnet to work on the rocket
> elague isuses like collisiosn and materials
>
> the goal is i boost up a wall, 100% smooth no jitter no bounce, i go up the
> wall, onto the ceiling, i fall off the ceiling, lanad and rest on rooft,
> holding boost still, then i go up the opposite wall on m roof holding boost,
> no jitter 100% smooth, onto the ceiling, natruall land on wheels, then
> continue doing that indefiitely
> goal no jitter no collision issues on wall etc

Acceptance is the user's experience, not a build. Preserve the roof-down leg
and the continuously-held boost. If "climb the opposite wall while resting on
the roof" is not representable by the current control model, record that as a
precise question/decision in the plan; do not silently drop or rewrite it.

## First pass is planning + evidence only

Do not edit physics, collision, config, or map files; do not queue a build; do
not claim the loop fixed. Produce a plan grounded in current code and a pinned
live run. Implementation starts only after the plan (and any user decision)
is recorded in the issue.

## Current known state (label observed vs inferred vs unknown)

Read and re-verify before trusting this summary; treat older runs as historical
until their exact build identity and relevance are checked.

- **Observed (changelog `docs/changelog/2026-11-29/20261129_0110-rl-boost-hold-underground-recovery.md`, gen 884):**
  - `rl_arena` is the default mode-60 map. It is the real stadium GLB collision
    shell plus authored floor/ceiling boxes.
  - A full-rate wall run reaches the ceiling and can drive it: gen 884 max z
    ~20.0 m, ~91 ceiling samples, climbing speed ~8.8-12.2 m/s.
  - Landing bounce and parked-car pogo were fixed with damping, a rest latch,
    and skipping suspension impulses on a sleeping chassis. A seated 3 m drop
    settles at z ~0.33 m with no bounce above 0.1 m.
  - A roof rest is accepted (`up.z < -0.90`, no wheels) and the car can sleep.
  - Open drivable wall/floor seams previously produced penetration,
    out-of-world, and raw-normal jitter; gen 862-863 removed the sampled
    penetration/containment/raw-normal jitter on the side-wall test.
- **Inferred:** the loop the user describes has never been accepted as one
  sustained, boost-held, repeated sequence (wall -> ceiling -> fall -> roof rest
  -> opposite wall roof-down -> ceiling -> wheel landing). Wall climb and
  ceiling samples exist separately.
- **Unknown:** whether "boost up the opposite wall while resting on the roof"
  is intended as roof-contact climbing, a flip/roll transition, or a demo of
  preserved boost while re-entering the wall; current ground/friction/roof
  behavior at that pose; whether surface materials affect vehicle contact at
  all.

## Code/spec disagreements to resolve in the plan, not silently

- `docs/specs/gamemodes/vehicle-arena.md` (~line 380) says wall driving uses a
  data-driven adhesion force and **ceiling contacts do not adhere**, so gravity
  pulls the car off. Current code added a wall/ceiling tangent assist (gen 875+).
  The user now explicitly wants to drive onto the ceiling and across it.
  Quote both, then propose the smallest safe alignment (for example a
  profile/mode option for ceiling adhesion) instead of a global behavior flip.
- The map declares surface materials (`grass` floor, `wallv2`/`wallv4`
  walls/ceiling) but `rg material` in `src/vehicles`, `src/physics`, and
  `src/map` shows material used for **textures**, not for vehicle contact
  friction/restitution. The vehicle uses profile `bodyFriction` /
  `bodyWallFriction` and shared restitution. Decide whether that is intended or
  whether wall/ceiling/floor materials should drive contact parameters; do not
  invent per-material physics without spec ownership.

## Required reading (use the router)

- `AGENTS.md` gates 0, 0b, 0c, 0d, 6; `docs/ROUTER.md`.
- `docs/specs/gamemodes/vehicle-arena.md`
- `docs/specs/vehicles/vehicles.md`
- `docs/architecture/collision/collision.md`
- `docs/workflows/runtime-scenario-validation.md`
- `docs/specs/dev-loop/scenario-input-recording.md`
- `docs/specs/dev-loop/agent-proof-and-verification.md`
- `docs/specs/dev-loop/agent-lanes-build-authority.md`
- `docs/specs/dev-loop/change-to-evidence-latency.md`
- `docs/handoffs/2026-11-28-rocket-league-mode-continuation-handoff.md`
- `docs/changelog/2026-11-29/20261129_0110-rl-boost-hold-underground-recovery.md`
- `docs/changelog/2026-11-28/20261128_2320-rl-pad-prediction-smooth-slope-collision.md`

Related shared issues: `issue-e5a086b0a441` (car physics priority),
`issue-a4958b2df5e5` (settling), `issue-6ef0214ec7c1` (profile/ramp collision),
`issue-9b7bf195d8af` (car stuck against a wall), `issue-b09435bb9d9d`
(client/server static-map collision scale), `issue-2ba48bb85d4a` (ball, related
context only).

## Ownership / likely files

- `src/vehicles/vehicle-system.cpp` — drive/boost, wheel support, adhesion,
  rest latch, containment, prediction.
- `src/vehicles/vehicle-test-driver.{h,cpp}` — `va_wall_run`, `va_wall_test`,
  `va_goal_test`.
- `src/vehicles/vehicle-commands.cpp` — `va_spawn`, `va_unstick`,
  `va_infboost`, `va_boost_hold`, `va_car_reset`.
- `src/vehicles/vehicle-render.cpp` — wheel/boost presentation.
- `src/physics/physical-entity.{h,cpp}` — contact correction/impulse,
  restitution/friction, render interpolation.
- `src/map/map-static-union.cpp`, `src/map/map-authored-geometry.cpp`,
  `config/maps/rl_arena.json` — collision shell and authored surfaces.
- `config/vehicles/octane_rl.json`,
  `config/vehicle-profiles/rl_soccar*.json` — profile constants.
- `devscripts/scenarios/rocket_wall_ceiling_v1.json`,
  `rocket_boost_smooth_v1.json`, `rocket_goal_curve_v1.json`.

Reuse existing owners. Do not add a parallel solver, a second per-frame
collision path, or a map-editor change. Gameplay physics stays at fixed 60 Hz,
cached broadphase is preserved, and hot loops allocate nothing.

## Planning-pass steps

1. `agent-coord.py sync`, read `brain_check`, and run
   `evidence-watch.py list --json`. Inspect any relevant live run's exact
   PID, map/mode, executable/build generation, and journal before asking for a
   relaunch. Preserve human/other-agent processes.
2. Trace the full path for one transition at a time:
   boost/input -> vehicle tick -> wheel ray/suspension vs chassis box contact ->
   static-map contact and material lookup -> contact response (normal,
   restitution, friction, adhesion) -> client prediction/server authority ->
   render interpolation/camera.
3. Identify the first incorrect or missing step per transition and name the
   exact owner/function/line. Distinguish jitter from physics, from render
   interpolation, and from client/server correction.
4. Record observed/inferred/unknown separately in the issue. Do not infer a
   cause from a single frame or from a hidden-window run.

## Evidence plan

Baseline scenario: fresh isolated run on `rl_arena`, mode 60, with the client
window **visible** and at least ~30 vehicle probe samples/s. Hold boost
continuously for the full sequence and record:

- `vehicle.state.surface_kind`, contact surface/material, contact normal(s)
- wheel mask and per-wheel normals, `up_dot_world_up`, tilt/pose
- position/velocity/acceleration, tangent speed on wall/ceiling
- `vehicle.penetration`, `vehicle.out_of_world`, `vehicle.jitter`,
  `vehicle.contact.dump`, `vehicle.autoroll`, `vehicle.side.recovery`,
  `vehicle.rest`, `vehicle.bounce`
- `jitter.window`/`jitter.verdict` per-window vehicle and camera accelerations
- boost input and charge across the whole loop
- client vs server pose/correction events

Persist a `measure-events.py` report and quote exact numbers and journal paths.
Only verdicts with enough samples are valid; a hidden-window low-FPS run is not
smoothness evidence (recorded in `issue-82719c273086`).

## Ordered smallest slices (plan before implementing)

1. Pinned baseline of the exact user loop; identify the first failing
   transition and classify it.
2. Contact ownership across floor -> wall -> ceiling: wheel-ray support vs
   chassis box contact at the ramp/wall/ceiling seams; no sink, no pop, no
   double support.
3. Material/friction/restitution audit: what the map material actually drives,
   what the profile drives, and whether wall/ceiling drive needs per-surface
   values. Reconcile with the spec.
4. Boost-held roof rest: settle on the roof without bounce, slide, or the
   parked-car pogo; boost remains held.
5. Roof-down opposite-wall/ceiling leg: either prove it works or record the
   precise control-model question and propose the smallest profile/mode option.
6. Natural wheel landing and a bounded repeat (for example 5 complete loops or
   ~3 minutes) with zero unintended bounce/jitter/penetration/correction.
   "Indefinitely" is represented by a bounded sustained window, not infinite
   proof.

Each slice needs a falsifiable hypothesis, a pinned run, and a rollback. Do not
globally raise adhesion/friction to hide a geometry defect.

## Build and proof gates

- Any source change: `build-note.py` before saving compiler inputs, then
  `agent-coord.py build request --auto`, then
  `dev-loop.py --request agent-build --build-request <approved>`. Never invoke
  a compiler, `build.py`, or a second dev-loop.
- Read `game-generation.ready.postmortem` after every build.
- A build is not behavior proof. Acceptance requires the exact pinned run's
  client and server `events.jsonl`, the bounded loop window, and visual
  observation of the transition sequence.
- Record source, build, runtime, and human-review evidence as separate claims.
- End with one changelog and update `issue-41547751ca1c` with the plan,
  evidence, and remaining unknowns. Leave follow-ups unowned unless claimed.

## Do not

- Do not stop, adopt, or relaunch another agent's or the human's run.
- Do not edit the map editor or unrelated agents' files.
- Do not claim "no jitter / no bounce / works indefinitely" from a build, a
  plan, or a short run.
- Do not make the car a capsule or add per-pose position hacks.
- Do not duplicate the earlier planning suggestion; extend it with evidence.
