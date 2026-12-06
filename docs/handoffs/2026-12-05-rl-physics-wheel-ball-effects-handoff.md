# RL physics handoff — wheel/visual truth, ball consistency, flip effects, observability

**Date:** 2026-12-05
**Issue:** `issue-9a83c12db29a`
**Spec:** `docs/specs/vehicles/rl-freeplay-1to1.md`
**Previous handoff:** `docs/handoffs/2026-12-05-rl-physics-build-1-2-3.md`
**Baseline generation:** 1047 (`build-request-fde799e06bfe`)
**Creator run analysed:** `20261205_215401_01` (gen 1047, `rl_arena`)
**Status:** implementation handoff for the next agent.

## 1. Creator decisions (locked)

1. **Flip/dodge effects**
   - Normal dodge/flip: bright **red (255,1,1)** effect, visible about one tick,
     plus a dodge sound.
   - **Dark green (1,123,1)** flip-available indicator: fires when you leave a
     surface while you still have a flip (for example drive up the ceiling and
     fall off). It sits at the base of the car, between the wheels. It is alive
     while the flip is available (refresh the one-tick part each tick) and when
     the flip is used it disappears in an effect explosion at the same point.
   - **Bright green (1,255,1)** is only for a flip reset on the **ball**
     (all four wheels touch the ball). Same underlying base-sphere path as the
     dark green indicator, different colour and a different sound.
2. **RocketSim first, then visuals.** Do not invent a wheel collider. RocketSim
   uses a ray + collision radius per wheel and a box chassis. Make the visual
   wheel/beam show exactly that ray + radius. A “wider” ray means a larger
   collision radius; a “longer” ray means longer reach. Test 1x/1.5x/2x radius
   and reach, but show the real values.
3. **Match RocketSim/Bullet as closely as possible; remove special cases.**
   If RocketSim does not do it, delete it unless it is networking/authority or a
   safety boundary. Do not add a wheel sphere/capsule proxy if RocketSim does
   not use one. Fix the car geometry/contact order instead.
4. **Pass is a 1:1 networked feature.** Client requests with its pose/velocity at
   request time; server accepts, computes the pass from that request-time state
   plus prediction/speed, sends the result; client predicts the same pass. Keep
   the client/server split, no pose teleport.
5. **Wall landing must be wheel-first and lenient.** 2–3 wheels on a wall counts;
   the car settles onto the wall, not bounces off. A chassis edge/corner touch
   must tip/fall, never settle on the corner. No wheel/part inside the world.
6. **The visual wheels must equal the collision model.** If the collider is a ray
   + 0.15 m radius, draw the ray and the 0.15 m sphere, not a wider cylinder that
   implies collision width.

## 2. What run 20261205_215401_01 proves

Client journal:

- 117 actual dodges; median 317.7°, max 356.3°. No dodge effect event.
- 77 landings; 15 wall-ish; **14 `edge_contact`**.
  `wall_support=true` works for 2–3 wheel contacts, but 3 wall landings had
  **0–1 wheel contacts** (chassis won first).
- `vehicle.side.recovery`: 0 (edge assist is off), so the visible edge settle is
  physics, not the assist.
- 67 `vehicle.velocity.drop`, **all `sweep_normal`**; 22.9→4.4, 23.0→8.9,
  22.9→9.0 m/s with gap 0.02–0.09 m. The swept clamp is still a speed brake.
- 369 stick samples; wheel contacts 1 in 122, 0 in 102, 4 in 102; sticky scale
  0.43–1.5 (1.5 g max, correct). The car is often on 0–1 wheels.
- 900 powerslide samples; max yaw 5.49 rad/s at 13.1 m/s, but the max-yaw
  samples have 1–2 wheel contacts. Powerslide is limited by wheel contact.
- **572 client `arena.ball.contact`, all 572 with
  `car_velocity_before=[0,0,0]`; server only 51.**
- 168 `soft_correct`, median 5.24 m, max 24.66 m; 24 hard resyncs
  (12 divergence_safety, 12 server_reset_pose), max 26.33 m.
- Ball roll `ω·r/v` median 1.14, max 3.62; visual spin may not match physics.
- Server ball stayed inside (`max |y| 40.65`); client diverged.

## 3. First root causes

### 3.1 The ball never takes the car-ball path

`src/physics/physical-entity.cpp:2404-2406`:

```cpp
const bool carBall =
    (arenaBallA && b.persistenceId.rfind("vehicle-", 0) == 0) ||
    (arenaBallB && a.persistenceId.rfind("vehicle-", 0) == 0);
```

The chassis persistence id is `runtime-physical-2`, not `vehicle-*`, so
`carBall` is false for every hit. Consequences:

- no car-ball friction 2.0 / restitution 0;
- no RocketSim car→ball extra impulse (`:2452` also checks the name);
- `carVelocityBefore` is zero (`:2437`);
- the ball uses generic pair restitution → beach-ball bounce.

**Fix:** identify the car by `vehicleChassis` / `vehicleBallCollisionOwner`, not
the persistence-id prefix; apply the car-ball material and extra impulse; log
the contact part.

### 3.2 The chassis box is larger than the RocketSim hitbox

`config/vehicles/octane_rl.json` currently has:

```
collisionLength 1.20507, collisionWidth 0.866994, collisionHeight 0.386591
collisionCenter [0.138757, 0, 0.20755]
```

The comment says the Octane hitbox is 1.18 × 0.84 × 0.36. The current box is
about **2.5 cm larger in every dimension**, so its corner/side can contact the
wall before the wheel ray. That matches the “the corner of my car hits before
the wheel” report.

**Fix:** audit the exact RocketSim `CarConfig` hitbox and offset
(`Car.cpp:210` `btBoxShape((config.hitboxSize * UU_TO_BT)/2)`, the Octane
`hitboxSize`/offset) and set the collision box to the exact values. Do not add a
contact suppression to hide a wrong box.

### 3.3 Chassis contact suppression with 1 wheel

`src/physics/physical-entity.cpp:322-323` skips a chassis contact only when
`vehicleWheelContacts > 0`. If the chassis hits first, the wheel contacts are 0,
so the chassis is accepted. With 1 wheel grounded, the suppression can also let
the car rest on one suspension instead of tipping.

**Fix:** remove the suppression. If the exact box/wheel geometry still loses,
the geometry is wrong; a special contact filter is not the answer.

### 3.4 The swept chassis clamp is still a speed brake

`src/vehicles/vehicle-system.cpp` around `:6079` sets velocity to the tangential
part plus a capped normal part. 67 drops, all `sweep_normal`. Remove it and let
the Bullet-style contact manifold handle penetration. If penetration appears,
fix the manifold/swept contact, not a velocity cap.

### 3.5 Edge settle is physics, not the assist

`side.recovery` is 0. The car settles because the chassis suppression and the
custom solver let it rest on 1 wheel / edge. Remove suppression, remove custom
vehicle rolling resistance, and ensure sleep/rest is only allowed on wheels or
roof. Add `vehicle.edge.rest` to prove it.

### 3.6 Ball rolling visual

`ω·r/v` median 1.14, max 3.62. Tie the visual ball spin to physics
`angularVelocity` and log `ω`, `v`, radius, ratio. Do not render a separate
speed/radius spin.

## 4. Build plan

### Phase 0 — Instrumentation first (no behavior change)

Add bounded events so an agent can see the game without the creator explaining:

- `vehicle.contact.first` — once per landing: first part (`wheel:<index>`,
  `chassis`, `corner`), point/normal, wheel mask, `grounded`, `supported`, car
  pose/velocity, surface, client/server tick.
- `vehicle.contact.manifold` — first contact and every 30 ticks: point count,
  per-point `r`, normal/tangent impulse, warm start, restitution, friction,
  internal edge, triangle, linear/angular before/after.
- `vehicle.wheel.visual` — hub, ray origin/direction/length, collision radius,
  suspension length, contact point, **visual wheel center**, chassis lowest
  point, and whether the visual center is above/below the contact. This is how
  we see the “wheels above the car” bug.
- `vehicle.grounded` — on transitions: wheel mask, grounded, supported,
  `onGround`, last contact normal, wall/floor/ceiling.
- `vehicle.velocity.drop` — owner (`sweep`, `contact`, `containment`, `rest`,
  `network`), before/after, normal, gap, triangle, wheel mask.
- `vehicle.edge.rest` — sleep/rest on an edge/corner with up/tilt and part.
- `vehicle.special_case` — every remaining special case with name, reason,
  before/after. The goal is to make this event disappear.
- `arena.ball.pair` — client/server tick, car entity/owner/chassis flags,
  pose/velocity, ball pose/velocity, contact part.
- `arena.ball.contact` — add contact part (wheel/chassis/corner), client/server
  tick, car/ball pose, both velocities, impulse.
- `arena.ball.roll` — `angular_speed`, `speed`, radius, ratio, visual spin.
- `arena.ball.pass.request` / `.pass` / `.pass.ack` — request tick, request-time
  car pose/velocity, target, speed, ball before/after, server ack.
- `vehicle.flip.available` / `.used` / `.reset` — source (`surface_leave`,
  `ball_reset`), color, position, sound, all-four wheel mask, tick.
- `physics.summary` — once per second: wheel contacts, grounded, wall support,
  speed drops, ball client/server delta, rolling ratio, powerslide yaw/radius,
  edge rest count.

**Observability gaps the new agent must close:** the current events are
aggregate/rate-limited. They do not show the first contact part, the visual
wheel center vs collider, the client vs server pass request, the ball contact
part, or the sleep/rest reason. Add the above before changing physics so the
next run explains itself.

### Phase 1 — Car-ball identity and material (P0)

- Detect the car by `vehicleChassis` / `vehicleBallCollisionOwner`.
- Apply car-ball friction 2.0, restitution 0, RocketSim extra impulse.
- Log the contact part and both velocities.
- Acceptance: 0 client contacts with zero car velocity; client/server contact
  counts comparable; center-field hits recorded on both sides.

### Phase 2 — Match RocketSim car geometry and wheel contact (P0)

- Audit the exact Octane `CarConfig` hitbox size/offset and wheel connection
  points/rest lengths/radius against `octane_rl.json` and
  `applyVehicleEntitySpec`; set the exact values.
- Remove the swept chassis clamp.
- Remove the chassis contact suppression; the exact box/wheel geometry must
  decide contact order.
- Test 1x/1.5x/2x collision radius and ray reach. Do not add a wheel sphere/
  capsule proxy unless the RocketSim/Bullet reference has one.
- Keep 2–3 wheel wall support; target 3–4 contacts so `onGround` (3) is true.
- Remove custom vehicle rolling resistance; use the shared Bullet-style solver.
- Acceptance: 2–3 wheel wall landing counts; no 0–1 wheel contact in normal
  wall driving; no penetration; can jump off immediately.

### Phase 3 — Edge/corner fall (P0)

- No sleep/rest on an edge or corner; only wheels or roof.
- A corner contact must tip under COM. If it does not, inspect the manifold
  point/lever arm; do not add recovery torque.
- Keep `manualRightingEnabled=false`; `vehicle_edgeassist on` remains opt-in.
- Acceptance: a box dropped on a corner falls; `vehicle.rest.edge` zero; no
  visual corner settle.

### Phase 4 — Ball world/rolling/pass (P0/P1)

- Fix sphere-vs-wall normal/winding (previous valid side / inward winding,
  RocketSim side planes).
- Visual spin = physics `angularVelocity`; log rolling ratio.
- Pass: client request with tick/pose/velocity; server computes from
  request-time state + prediction/speed; applies a ball impulse/velocity, no
  pose teleport; sends ack; client predicts the same pass.
- Acceptance: client/server ball delta converges; no out-of-bounds reset in
  normal play; pass smooth on a single localhost client; rolling visual matches
  speed.

### Phase 5 — Powerslide (P1)

- After wheel contact is reliable, re-check the RocketSim handbrake curves
  (lat 0.1, long 0.5→0.9, non-sticky both axes, drive scaled by long).
- Add `vehicle.powerslide.state` with all four wheel contacts, yaw, lateral,
  radius, speed.
- Acceptance: full throttle + full steer + powerslide = controlled 180.

### Phase 6 — Flip/dodge effects and visual truth (P1)

- **Red** dodge effect `(255,1,1)` at dodge start, one-tick part, dodge sound.
- **Dark green** `(1,123,1)` flip-available indicator when the car leaves a
  surface with a flip available. Position: base of the car between the wheels
  (midpoint of the wheel hubs projected to the chassis bottom). Refresh the
  one-tick sphere each tick while available; on flip use, stop refreshing and
  spawn an explosion at the same point. Normal flip-available sound.
- **Bright green** `(1,255,1)` ball flip reset (all four wheels on the ball),
  same base-sphere path, different colour and dedicated sound.
- Add `vehicle.flip.available`/`used`/`reset` events with source/color/sound.
- Add a `vehicle_hitbox`/wheel overlay showing the actual box, ray, radius,
  contact, visual wheel center. Use it to prove visual = collider.
- Acceptance: every dodge/reset shows the right colour/sound at the right
  point; the overlay matches the physics.

### Phase 7 — Remove special cases (P0/P1)

Audit and remove MiMITA-only physics behavior:

| Path | RocketSim/Bullet? | Action |
|---|---|---|
| `vehicle.sweep.clamp` | no | remove |
| `vehicleWheelContacts` chassis suppression | no | remove; fix geometry |
| vehicle `rollingResistance` | no | remove for cars |
| no-input `rest latch`/settle | no | remove/align to Bullet sleep |
| `wall drive solverLoss` | no | remove |
| sticky speed gate | no | remove if unused |
| pushback approach-only | deviation | decide whether to match `resolveSingleCollision` |
| side recovery | no | opt-in only |
| containment clamp | safety | keep + log |
| ball owner filter/reconciliation | networking | keep |
| camera probe | presentation | keep |

Every remaining special case must emit `vehicle.special_case` until removed.

## 5. Suggested questions the next agent must answer from events

- What part touched first: wheel 0–3, chassis, or corner?
- Was the car grounded/supported; which wheels contacted?
- Did the visual wheel center match the ray/contact, or was it above/below?
- Did the chassis box win before the wheel ray? Which point/normal?
- Did a velocity drop have a real contact/impulse, or was it a special case?
- Did the ball hit the local predicted car or a mirror; what was the car velocity?
- Did the server see the same ball contact tick/pose as the client?
- Did the ball roll at `ω·r/v ≈ 1`, or was the visual spin separate?
- Did the pass use the request-time car pose/velocity and get ack’d?
- Did a dodge/flip-available/flip-reset effect fire with the right colour/sound?

Add `devscripts/rl-events.py` (read-only) to print a timeline of those events
from a run so an agent can answer these without the creator explaining.

## 6. Build/proof protocol

- Begin coordination, take edit leases, queue a build note with measured
  header fanout, request `--auto`, build through the root dev-loop.
- Never edit compiler inputs after the build snapshot; the live-source guard
  will reject the build.
- After publish, start a visible `rl_arena` run pinned to the generation.
- The creator drives; the agent tails `client-01` and `server-01` journals and
  reports first-contact/ball/drop/pass/effect evidence.
- No synthetic test is acceptance; the creator’s drive is.
- Update the issue, changelog, and spec decision log with the exact build/run.

## 7. Open questions

1. Dark green indicator: is it a persistent pulse refreshed every tick while
   the flip is available, or a single one-tick flash when leaving the surface?
   The current interpretation is “alive while available, explosion on use.”
2. Sound asset names for dodge / flip-available / ball flip-reset; use
   placeholders if needed.
3. Pushback: match RocketSim `resolveSingleCollision` (can add separation
   speed) or keep the approach-only creator deviation?
4. If the exact RocketSim box/ray still loses to the chassis on a wall, do we
   accept RocketSim behaviour or investigate the hitbox/wheel connection
   geometry further? Do not add a wheel proxy unless the reference has one.
