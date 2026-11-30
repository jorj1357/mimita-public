# RocketSim parity vehicle model (RL profiles)

**Status:** in review. This specification formalises the in-flight RocketSim
parity work and is the authority for further changes to the RL vehicle model.
**Owner:** vehicle physics (primary), collision, ball, networking (consumers).
**Reference:** RocketSim `c2baacb8f4b441dd8505e63c2aeb5a1679b60b02` (MIT),
checkout `C:\mimita-reference\rocketsim`; plan and inventory in
`external/rocketsim/PARITY-PLAN.md`.
**Supersedes for RL profiles:** the attitude-lock, wall-adhesion and scripted
settle-roll text in `docs/specs/vehicles/vehicles.md` §8/§14 and
`docs/specs/gamemodes/vehicle-arena.md` §11, where they conflict with this
document. The generic vehicle spec still owns non-RL profiles.

---

## 1. Intent

Run the Rocket League car and ball on the RocketSim model, in the shared
MiMITA collision world, so wall driving, ceiling driving, landing, resting and
ball contact are produced by contact physics instead of scripted assists.

The model is selected by `VehicleProfile::rocketsimModel` (JSON
`"rocketsimModel": true`). `rl_soccar` and `rl_soccar_freeplay` enable it; all
other profiles keep the legacy solver. The flag is the only switch; there is no
mode-ID branch in the vehicle system.

"1:1" means 1:1 with RocketSim's model first, and with Rocket League through
RocketSim's measured constants second. It does not claim bit-identical retail
behaviour; RocketSim itself is approximate and our solver is not Bullet.

---

## 2. Scope

In scope:

- the RL car force model: raycast wheels, suspension, drive, brake, coast,
  steering, lateral friction, sticky force, boost, jump, dodge, air control,
  auto-roll, auto-flip, clamps;
- the car/ball and car/world contact response where the RL pair values differ;
- the evidence contract for those behaviours.

Out of scope (separate specs/owners): rendering, HUD, audio, menus, netcode
rollback, replays, match rules, arena authoring beyond the collision surface.

---

## 2a. Spec as a magic wand

This spec states what must be true and how it is seen. The mechanism (raycast
wheels, substep, friction point) may change; the event contract and acceptance
may not. If the model is implemented 1:1 and every good event is observed with
no bad event outside the defined failure path, the behaviour must be visible
and felt; if it is not, this spec is wrong and must be amended.

## 2b. Evidence contract

Events are bounded: change-edge, sampled at 10-30 Hz, or 1 Hz aggregates. The
common envelope is `docs/specs/networking/network-event-contract.md`. A missing
event means the spec is not implemented as written.

### Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `vehicle.wall_drive.server` | server test armed/disarmed | vehicle_id, enabled, seed | the authoritative test actually ran |
| `vehicle.surface.transition` | surface kind changes | from, to, normal, contact_part, point, speed, boost, tick | the wall/ceiling/fall sequence happened |
| `vehicle.state` | 30 Hz | surface_kind, wheel_mask, velocity, speed_mps, boost_input, up | climb speed and wheel contact |
| `vehicle.rest` | body sleeps | up_dot_world_up, wheel_mask, settled_on_wheels | legal rest on wheels or roof |
| `arena.ball.reset` | reset command | network_id, position | ball returned to spawn |
| `arena.ball.pass` | pass command | distance, speed, lead, car_speed, target, spin | predictive pass |
| `arena.ball.contact` | car-ball contact | velocity before/after, car velocity/angular before/after, contact point | ball weight and car angular reaction |
| `vehicle.flip.reset` | four wheels touch the ball | vehicle_id, flip_resets, height | flip reset armed |
| `map.surface.materials` | map load | batches, untextured_batches, materials | arena is textured |
| `vehicle.camera.applied` | first vehicle frame | fov_deg, distance, height | 110 FOV configured |
| `vehicle.supersonic` | 22/21 m/s hysteresis | enter/exit, speed, ticks | boost-only top speed |
| `vehicle.reconcile` | client correction | dpos, dvel, cause, accepted | every correction is explained |
| `vehicle.loop.phase` | each loop segment ends | phase, duration, min_speed, max_penetration, bounce, corrections. **Rows are per `vehicle_id`** — a server with two RL cars emits two rows per tick, so filter to the driven car before counting loops | one row per wall/ceiling/fall/roof/opposite-wall segment |
| `vehicle.contact` | contact changes or penetrates | part (wheel0-3/chassis/corner), normal, material, penetration_m | which contact owner carries the car |
| `vehicle.bounce` | first ground contact | vz_before, vz_after, rebound_apex_m, ticks_to_rest | the 0.3 restitution is not visible |

### Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `vehicle.penetration` | deep chassis contact | max_penetration_m, part | geometry/contact defect |
| `vehicle.out_of_world` | containment project | position, correction | escaped the field |
| `vehicle.jitter` | raw support normal step >20 deg | normal_dot, step_deg | seam/solver jitter |
| `vehicle.rest.tilted` | sleep out of the accepted band | up_dot, wheel_mask | illegal rest pose |
| `vehicle.bounce` | rebound apex > 0.05 m | vz_before, vz_after, apex | landing bounce above the 0.3-restitution bound |
| `vehicle.loop.phase` | `min_speed` below supersonic on a straight or loop duration > 20 s | phase, min_speed, duration | the loop slowed or stalled |
| `vehicle.reconcile` | dpos > 0.03 m or dvel > 0.3 m/s | dpos, dvel, cause | unexplained divergence |
| `arena.ball.extra_impulse` | more than once per 2 ticks | tick, car id | extra-impulse spam |
| `arena.prediction.divergence` | client/server ball mismatch | magnitude, tick | ghost-ball condition |
| `map.surface.materials` | `untextured_batches > 0` | count | black/invisible arena |
| `vehicle.wall_drive.server` with 0 wall samples | run end | samples | the test never reached the wall |

### Accuracy indicators

| Indicator | Bound |
|---|---|
| loop speed while boosting | supersonic (22 m/s) on straights; peak 23; no zero speed longer than 0.2 s |
| loop period / count | ≤ 20 s per loop; ≥ 2 full loops in 60 s |
| random turn | ±10 deg heading, every 300-900 ticks, after wall/ceiling contact |
| wall run ceiling height / samples | z ≥ 19 m with contact `normal_z ≤ -0.5`, ≥ 10 samples; the rounded top fillet counts, so `surface_kind` alone is not the test |
| landing rebound (0.3 restitution) | ≤ 0.05 m; rest within 1.5 s |
| server/client correction | dpos ≤ 0.03 m, dvel ≤ 0.3 m/s |
| steady camera angular acceleration | ≤ 2.0 deg |
| steady rendered raw lag / vehicle accel | ≤ 0.05 m / ≤ 0.05 m |
| car angular change on a clean ball hit | > 0.05 rad/s |
| ball pass lead / speed | 0.45 s, 10-45 m/s |
| jitter probe rate | ≥ 30 samples/s |

## 2c. Base and Fun Tweaks

RocketSim is the base. Every value and behaviour comes from
`src/vehicles/rl-constants.h` / RocketSim unless it is listed here. A tweak
needs a reason, a measurement, and an entry in the Decision log.

| Tweak | Why | Observable |
|---|---|---|
| Wheel colliders enabled | RocketSim's wheels are raycasts; emergent wheel/face/corner hit strength needs real contact geometry | a ball hit on a wheel transfers less than a face hit, which transfers less than a corner hit |
| Steering response/deadzone/return tuned | RocketSim curve is the base; the input response is tuned for feel | the car turns as fast as the curve allows; no snap or dead zone |
| 0.3 car-world restitution with landing damping | user chose RocketSim 0.3; damping keeps the rebound ≤5 cm | `vehicle.bounce` apex ≤0.05 m |
| Random-turn test driver | the loop needs controlled randomization | ±10 deg every 300-900 ticks |
| 120 Hz vehicle substep | RL and RocketSim are 120 Hz; 60 Hz pogoed | stable rest and landing |

**Not a tweak:** boost-only wall climbing in any pose (including roof-first)
is a required outcome of the base model. No dedicated boost-tangent, contact
redirect or roof-drive rule may be added. If the measurement cannot produce it,
this spec is wrong and must be amended; implementation may not patch it.

## 3. Tick and ordering contract

The world fixed tick stays 60 Hz. For a `rocketsimModel` vehicle inside one
60 Hz vehicle update the order is:

1. mirror branch (`serverMirror && !clientPredicted`) returns, unchanged;
2. `tickVehicleWallRun(state, simulationTick)` sets `pendingInput` **before**
   decoding. This ordering is mandatory: setting it after the force layers let
   the network write overwrite it and the server test car never steered;
2a. pose authorship: while a scripted test driver owns a vehicle
   (`isVehicleTestDriverActive`), the server refuses client pose adoption for
   that vehicle (`vehicle.pose.rejected`, reason `scripted_test`, rate-limited).
   The server must own the car for the test's duration. Measured without this
   rule on gen 910/911: `vehicle.pose.accepted` teleported the driven car from
   8.5-9.8 m back to the client's asleep kickoff pose about once per second;
3. input decode and `inputOverride` expiry, then per-field `state.*` input;
4. `rlParityWheels(state, spec, profile, dt/2, world, candidates)` **twice**
   (120 Hz force substep);
5. `updateArcadeControls` with the legacy drive, wall assist, attitude lock,
   settle-roll and lateral bleed gated off for this profile; jump, dodge, air
   control, boost, sticky and telemetry remain;
6. anti-roll, differential and aero (anti-roll is zero for the RL template);
7. rest latch and state/telemetry;
8. the shared fixed physics step (`advanceKinematics`) runs once.

The substep is two force evaluations of one car inside one tick, not a second
world and not a render-rate change. It is the documented exception in
`docs/architecture/collision/collision.md`; other actors, damage and weapon
collision remain 60 Hz.

### 3a. Car contact substep (corrected 2026-11-30)

The entity island **already** advances at a fixed 120 Hz
(`PhysicalEntitySystem::advanceKinematics`, `kFixedDt = 1/120`, two steps per
60 Hz tick, vehicle chassis included). So the car's kinematic/contact step is
not 60 Hz and no further substep is required. What the gen 918 measurement
actually shows is the **discrete bound of a 120 Hz step**:

- 23 m/s is 0.19 m per 120 Hz step, which matches the measured
  0.15-0.24 m `vehicle.penetration` on wall impacts. That is the floor of what
  a discrete step can do, not a 60 Hz defect.
- The 0.44 m `vehicle.penetration` in the top corner happens at 0.3 m/s, so it
  is a **resolution** failure (sustained overlap in a curved corner), not a
  step-rate failure.

Contract for the next mechanism:

- Add a swept chassis check for `rocketsimModel` cars: segment sweep along
  `velocity * dt` from the pre-step transform, clamp to the first hit, then let
  the normal contact resolve. Expected effect: impact penetration ≤ 0.05 m at
  23 m/s instead of the 0.19 m discrete bound.
- Resolve the sustained corner overlap separately (projection out of the
  manifold that the resolver leaves at 0.3 m/s), so a car resting in the top
  corner does not stay 0.44 m inside geometry.
- Both are `source=chassis_contact` improvements and must keep
  `vehicle.penetration` emitted so the gain is measured, not assumed.
- The step stays 120 Hz for the entity island; no second world, no render-rate
  change, no per-frame collision work.

---

## 4. Data shape

All new per-vehicle state is DLL-local and keyed by `VehicleState::id`; the
pinned `VehicleSystem`/`VehicleState` layout does not change.

```
struct RlParityContact {
    bool      contact;
    glm::vec3 point;      // world contact point
    glm::vec3 normal;     // surface normal toward the car
};
gRlParityContacts: unordered_map<uint32_t, array<RlParityContact, 4>>
```

Per wheel the existing `VehicleWheelState` carries `grounded`, `contactPoint`,
`contactNormal`, `load`, `compression`, `suspensionLength`, `steerAngle`,
`spinVelocity`, `spinAngle`; no new layout.

Constants live in `src/vehicles/rl-constants.h`, each with a RocketSim source
tag. The JSON profile owns the runtime surface; the header is the compile-time
contract and the parity harness reads it.

The contact pair shape is a `(friction, restitution)` override at the
entity-pair contact, selected by the two `PhysicalEntity::persistenceId`
values. No new entity fields.

---

## 5. Model contract

### 5.1 Ray and suspension

- Ray direction is the chassis local down (`wheel.suspensionAxis`), length
  `rest + travel + radius - 0.05`, where
  `rest = templateRestLength - 0.12` (RocketSim subtracts
  `MAX_SUSPENSION_TRAVEL` before adding the wheel).
- Contact normal is flipped toward the car; suspension length is
  `dot(hub - point, chassisUp) - radius`, clamped to `rest ± travel`.
- Force is applied at the **contact point** along the normal. The spring is
  `500 * front/back force scale (35.75 / 54.265)`, damping is
  `2.5 * critical` for the direct-impulse port, and compression damping is
  clamped so it cannot reverse the approach in one tick. The clamp is a
  deliberate port adaptation; Bullet's 25/40 coefficients assume its own solver.
- A fixed 120 Hz substep is required; a single 60 Hz step pogoed the car
  (measured z 0.17 ↔ 0.31 on gen 901).

### 5.2 Drive, brake, steer, friction

- `realThrottle = throttle`, or `1` while boosting with charge.
- Drive is per contact wheel along the surface tangent:
  `4.0 m/s^2 * DRIVE_SPEED_TORQUE_CURVE(|forwardSpeed|) * |realThrottle|`,
  quartered below three contacts. Brake is `brakingDecel/4`, coast is
  `coastingDecel/4`, both per contact wheel.
- Front wheels rotate their drive/axle by
  `state.steer * spec.steering.directionSign *
  STEER_ANGLE_FROM_SPEED_CURVE(|speed|)`. Yaw is produced by the resulting
  lateral friction, not by the legacy scripted yaw rate.
- Lateral friction is applied at the contact point projected to the
  centre-of-mass height (no rolling torque). Its scale is
  `LAT_FRICTION_CURVE(side/(side+forward))`, multiplied by
  `NON_STICKY_FRICTION_CURVE(normal.z)` when not driving.

### 5.3 Sticky, boost, jump, dodge, air

- Sticky: at least one world wheel contact; scale
  `0.5 + (1 - |up.z|)` when throttle, speed > 0.25 m/s, or boost; force into
  the surface at `6.5 m/s^2 * mass`. **No speed gate for RL profiles**.
- Boost: ground `9.91667`, air `10.58333 m/s^2`, `100` in `3 s`, minimum
  `0.1 s`, force along the nose; boost implies throttle.
- Jump/dodge/air control keep the profile values, but the dodge cancel is
  latched one-way for the rest of the flip (user decision; deviation from
  RocketSim, which resumes on release).
- Supersonic: enter at `22 m/s`, maintain at `21` for `1 s`, clamp `23`.

### 5.4 Contact pairs

| Pair | Friction | Restitution |
|---|---|---|
| car-ball | 2.0 | 0.0 |
| car-world | 0.3 | 0.3 (see open decision) |
| ball-world | 0.35 | 0.6 |
| car-car | 0.09 | 0.1 |

The car-body template must be set to `bodyRestitution 0.3` to match this table.
The observable "no visible bounce" is owned by landing damping and the
`vehicle.bounce` ≤ 0.05 m bound, not by lowering restitution. The current
template still has 0 and must be changed with the next model batch.

### 5.5 Ball

- Sphere radius `0.9125`, mass `30`, drag `0.03/s`, max speed `60`.
- Car-to-ball intent impulse: z scale `0.35`, forward scale `0.65`, max delta
  `46 m/s`, at most once every two ticks.
- `va_ball_reset` returns the ball to the authored spawn with zero velocity
  and spin. `va_ball_pass` leads the car by `0.45 s` of velocity and scales
  speed with distance and car speed.
- Spin is physical rolling: `omega = v / r`, capped near 66 rad/s (RocketSim's
  `6` is recorded as a source conflict; a rolling 30 m/s ball needs ~33).
- Rest height follows the authored collision radius on our floor
  (`0.9025 m` for the 0.9125 m Soccar ball); RocketSim's `0.9315` includes a
  mesh margin this floor does not have. The difference is recorded, not
  silently rounded.

---

## 6. Budgets and diagnostics

- Two force evaluations per vehicle per 60 Hz tick; four cached ray queries
  against one broadphase gather; no per-frame collision work.
- No allocation in the force path (the contact map is looked up by id once per
  tick; it may be pre-sized if profiling shows cost).
- New events are bounded and rate-limited: `vehicle.surface.transition`,
  `vehicle.bounce`, `vehicle.reconcile`, `vehicle.supersonic`,
  `arena.ball.contact` (car angular before/after),
  `vehicle.wall_drive.server`.
- Build/run evidence is separate from source evidence; a build proves compile
  and link only.

---

## 7. Failure modes (observed or expected)

| Failure | Evidence | Mitigation in this spec |
|---|---|---|
| Spawn ejection | z 0.35 → 1.36, gen 898 | correct rest length (−0.12) |
| Suspension pogo | z 0.17 ↔ 0.31, gen 901 | 120 Hz substep + damping clamp |
| Scripted input lost | server car drove straight, y=0, gen 904/905 | driver input before decode |
| Test car snapped to kickoff | `vehicle.pose.accepted` 8.5-9.8 m once per second, gen 910/911 | server refuses client pose while a scripted driver owns the car |
| Steering absent | yaw block inside disabled attitude lock | steer-angle curve + COM friction |
| Profile split | client `rl_soccar`, server `rl_soccar_freeplay` | both enable the model; one owner is a TODO |
| Ball bounce off car | restitution max(a,b) = 0.6 | car-ball pair 0.0 |
| Pogo on a client mirror | mirror does not simulate | evidence must name the process |

---

## 8. Open decisions

Resolved by the 2026-11-29 decisions (see the Decision log): ball spin uses
physical rolling with a ~66 rad/s cap; car-world restitution is 0.3 with a
≤5 cm rebound bound; wheel colliders are enabled; the roof-first boost climb
must emerge with no rule; the proof is a 60 s continuous boost loop.

Still open:

1. **Car angular clamp:** RocketSim `5.5 rad/s`; our 360° dodge uses `24`.
   Decide with a dodge-rotation measurement.
2. **Side rest / no-side-rest:** RocketSim allows a zero-input side rest; the
   user wants none. Present behaviour: no scripted righting; auto-roll needs
   throttle. Keep as a named deviation or add a bounded settle-assist.
3. **Bullet gate:** if the parity harness shows contact divergence, vendoring a
   prebuilt Bullet static library for the car/ball island is the next step.

---

## 9. Acceptance

### 9.1 Server-authoritative wall

`va_wall_drive 7` on `rl_arena`, full rate, server journal:
`vehicle.wall_drive.server`, zmax ≥ 19 m with contact `normal_z ≤ -0.5`,
ceiling samples counted from z + normal (the rounded fillet counts even when
`surface_kind` reads `transition`), wall/ceiling
speed at or near supersonic (22-23 m/s) whenever geometry allows, zero
`vehicle.penetration` and `vehicle.out_of_world`, no `vehicle.pose.accepted`
for the driven car, and `vehicle.pose.rejected` with reason `scripted_test`
while the driver is armed.

### 9.2 Rest and landing

Server car rests at the new ride height with four wheels and `asleep=true` for
≥ 10 s. A 3 m drop with car-world restitution 0.3 must show `vehicle.bounce`
with a rebound apex ≤ 0.05 m and rest within 1.5 s; damping, not the
restitution value, owns that bound.

### 9.3 Ball

`va_ball_reset` returns the ball to the authored spawn; a moving
`va_ball_pass` targets ahead of the car; a car-ball contact shows a non-zero
car angular change and no 0.6 world bounce. Wheel/face/corner strength emerges
from the wheel colliders; no per-part multiplier is added.

### 9.4 Loop (60 s boost-only)

One continuous 60 s run, **boost held, no throttle**, with a ±10° random
heading burst every 300-900 ticks after wall/ceiling contact:

1. cross the field and climb any wall;
2. drive onto the arena ceiling **on the wheels**;
3. fall off naturally (no scripted release);
4. land on the **car's roof**;
5. keep boosting roof-down, reach the opposite wall, climb it **roof-first**
   (boost alone, no wheel drive, no dedicated rule);
6. reach the ceiling again and repeat.

Pass requires **≥ 2 full loops in 60 s** with loop period ≤ 20 s, supersonic
speed on straights, peak 23 m/s, no zero speed longer than 0.2 s, no
`vehicle.penetration`, no `vehicle.out_of_world`, no `vehicle.jitter`, no
`vehicle.rest.tilted`, no unexplained `vehicle.contact.dump`, and every client
correction named. "Indefinitely" is 60 s of full loops, not infinite proof.

---

## 10. Review against existing specs

- `docs/specs/vehicles/vehicles.md` §8/§14 requires attitude lock and no
  righting; this spec **supersedes that for `rocketsimModel` only**. The
  generic vehicle path is unchanged.
- `docs/specs/gamemodes/vehicle-arena.md` §11 says wall adhesion is
  data-driven and ceilings do not adhere; RocketSim adheres on any wheel
  contact and the model overrides that for RL profiles.
- `docs/architecture/collision/collision.md` now records the 120 Hz substep as
  an approved exception; the world remains 60 Hz.
- `docs/specs/gamemodes/vehicle-arena.md` §17.7 describes RocketSim settling;
  the actual model is the one in this document (raycast wheels, COM-height
  friction), not the legacy auto-roll-only description.

Open review questions are tracked in §8; no implementation beyond the current
branch should be treated as agreed until they are resolved.

---

## 10a. Terms

- **Substep:** two force evaluations of one car inside one 60 Hz world tick.
- **COM-height friction:** lateral friction applied at the contact point
  projected to the centre-of-mass height, so it creates no rolling torque.
- **Effective mass:** `1 / (1/m + (r x n) . I^-1 (r x n))` at a contact.
- **Drive scale:** `DRIVE_SPEED_TORQUE_CURVE(|forward speed|)`, quartered below
  three wheel contacts.
- **Mirror:** a server-driven client copy (`serverMirror && !clientPredicted`)
  that does not simulate and must not be used as physics evidence.
- **Sticky:** the adhesion force into the contacted surface, present while any
  wheel has world contact.

## 10b. History

| Generation | What happened | Lesson |
|---|---|---|
| 884 | parked car pogo: 2-4 m/s spring kicks | sleeping bodies must skip force layers |
| 898 | new model ejected the car on spawn | RocketSim subtracts suspension travel from rest |
| 901 | 0.17 <-> 0.31 pogo | explicit spring needs a substep and a damping clamp |
| 904 | server wall drive stayed on the floor | legacy yaw block was inside the disabled attitude lock |
| 905 | server car drove straight, y=0 | scripted input was set after decode and lost |
| 902 | rest 0.19, wall climb 20.46, drop no bounce | the model works when ordered correctly |
| 913/914 | `vehicle.pose.accepted` was teleporting the driven car 8.5-9.8 m back to the client's kickoff pose about once per second; the server now refuses client pose adoption while a scripted driver owns the car | the "reset" was ownership, not physics |
| 915 | steering fixed (steer -1 yaws +Y; the driver's controller had the wrong sign); a perpendicular 23 m/s wall hit lost 19 m/s in one tick | a head-on hit is a wall splat in RL too; the test needs a shallow approach |
| 917/918 | long shallow approach (47 m run-up, ~29 deg incidence) produced three wall -> ceiling -> fall -> roof -> opposite-wall cycles in 60 s: 80 `surface_kind=ceiling` samples, 11 ceiling-on-wheels, 52 wall-on-wheels, max speed 23.0 m/s | the loop is emergent; the driver, not the model, was the blocker |
| 918 | first failing step is now contact depth: `vehicle.penetration` 0.15-0.24 m on impacts and up to 0.45 m while the car wedges in the arena's rounded top corner at z~16, then stalls there with boost held | the chassis contact step is still 60 Hz; the car substep covers forces only |
| 938 | **boost-only loop runs continuously**: 49 surface transitions, 4 wall climbs, 2 ceiling contacts, zmax 20.30, 10 samples at z>=19, longest run under 1.2 m/s = 7 ticks (0.12 s), zero penetration/out_of_world/jitter/tilted rest | the stall was the driver's recovery, not the model: reverse does not exist here, so the unstick is a jump plus boost toward the centre |
| 939 | spec evidence events now emitted: 31 `vehicle.surface.transition`, 421 `vehicle.loop.phase` rows, one 1.08 s ceiling segment, wall->ceiling transitions counted from events instead of hand-derived state samples | the loop is now assertable from the journal; 3 containment corrections at the +Y wall and one 0.335 m impact sample remain |

## 10c. Review checklist

- `docs/specs/vehicles/vehicles.md` (generic vehicle owner; superseded sections)
- `docs/specs/gamemodes/vehicle-arena.md` (mode rules, wall/ceiling, ball)
- `docs/architecture/collision/collision.md` (60 Hz world, 120 Hz exception)
- `docs/specs/networking/network-event-contract.md` (event envelope)
- `docs/specs/dev-loop/agent-proof-and-verification.md` (proof rules)
- `external/rocketsim/PARITY-PLAN.md` (inventory and constants)
- `src/vehicles/vehicle-system.cpp`, `rl-constants.h`, `vehicle-profile.*`
- `src/physics/physical-entity.cpp` (pair matrix)
- `src/network/server-packet-chat.cpp` (server test commands)

## 10d. Migration phases

1. **Phase 0 — visibility:** arena material/UV fallback; `map.surface.materials`.
2. **Phase 1a — safe rules:** boost implies throttle, supersonic, FOV, dodge
   latch, km/h.
3. **Phase 1b — model:** exact Octane, raycast wheels, COM friction, steering,
   drive, sticky, 120 Hz substep; no attitude/assist/settle for RL.
4. **Phase 1c — contact:** car-ball pair, car angular evidence, ball reset/pass.
5. **Phase 2 — loop:** server-authoritative wall → ceiling → fall → roof →
   opposite wall; bounded 5 cycles.
6. **Phase 3 — gate:** parity harness; if contact divergence remains, prebuilt
   Bullet island.

## 11. Decision log (promoted from chat)

The user's requirements and design decisions from the 2026-11-29 sessions are
promoted here so they are not left only in conversation. The verbatim messages
are in the shared brain; the issue reference owns the discussion.

| Date | Decision | Rationale | Reference |
|---|---|---|---|
| 2026-11-29 | Work from RocketSim as the 1:1 behavioural reference; the repo is cloned as a read-only reference outside the build | RL itself is Bullet + custom forces; RocketSim is the closest public model | `issue-e5a086b0a441`; `external/rocketsim/README.mimita.md` |
| 2026-11-29 | Adopt the RocketSim car model on the existing solver first; a prebuilt Bullet island is the fallback only if parity fails | Keeps one world/broadphase and is reversible; Bullet is the documented Gate B | §8.6, `external/rocketsim/PARITY-PLAN.md` |
| 2026-11-29 | 120 Hz vehicle substep approved; the world stays 60 Hz | RL and RocketSim run 120 Hz; 60 Hz pogoed the suspension | `docs/architecture/collision/collision.md` |
| 2026-11-29 | Boost alone (no throttle, no wheels) must reach supersonic/max speed | RocketSim sets `realThrottle = 1` while boosting | §5.3 |
| 2026-11-29 | No bounce when landing on the wheels; the car must come to rest | Repeated user report; the parked-car pogo and landing spring were measured | §7, gen 884/902 evidence |
| 2026-11-29 | A car may tilt on two wheels while moving, but cannot rest on two wheels; the result must be natural physics | User: "it must be moving and this is a result of the natural physics" | §5.1, §8.4 |
| 2026-11-29 | No side rest; a resting car is on wheels or roof | User: never rests on the side in RL | §8.4 |
| 2026-11-29 | Dodge cancel is one-way: once cancelled, the car cannot go back in the dodged direction | User requirement; RocketSim resumes on release | §5.3 |
| 2026-11-29 | FOV 110 always in Rocket League mode | User; the combat aim-FOV was overwriting the vehicle camera | gen 897 |
| 2026-11-29 | Wall → ceiling → fall → roof rest → opposite wall roof-down → ceiling → wheels, repeated, 100% smooth | User's loop goal; no jitter, bounce, penetration or snag | §9.4 |
| 2026-11-29 | Ball has weight: the car needs angular momentum to keep orientation, and hits back | User requirement; car-ball contact must transfer torque | §5.4, §9.3 |
| 2026-11-29 | Wheel hit = weakest ball hit; corner = strongest | User; RL box geometry | open (no wheel colliders yet) |
| 2026-11-29 | Show a ghost ball when the client predicts a hit the server rejects | User requirement | open, §8 |
| 2026-11-29 | `va_ball_reset` returns the ball to its initial position | User requirement | §5.5, implemented |
| 2026-11-29 | `va_ball_pass` on left d-pad, 1-tick cooldown, predicts the car's future position; faster/farther = harder | User requirement | §5.5, implemented |
| 2026-11-29 | Turquoise flip-reset sphere + new sound when all four wheels touch the ball; engine pitch rises with speed; km/h HUD in this mode | User requirements | open presentation batch |
| 2026-11-29 | Arena must be visibly textured; materials editable in-game without Blender; GLB editing should behave like block editing | User requirement | Pass 0 (fallback material/UVs); deeper GLB authoring is a separate owner |
| 2026-11-29 | Reduce special rules; behaviour must come from the model | User: "we have too much special rules" | §1, §10 |
| 2026-11-29 | RocketSim is the base; every deviation is listed in a Fun Tweaks table | User: "RocketSim is the base and then use that to make tweaks" | §2c |
| 2026-11-29 | Car-world restitution 0.3, rebound apex ≤ 0.05 m, damping owns the bound | User selected RocketSim 0.3 with a 5 cm rebound; supersedes the earlier zero-restitution choice | §5.4, §9.2 |
| 2026-11-29 | Ball spin is physical rolling, cap ~66 rad/s | User: physical rolling; RocketSim's 6 is a source conflict | §5.5 |
| 2026-11-29 | Wheel colliders enabled; hit strength emerges from geometry, no per-part multipliers | User: emergent from geometry | §2c, §5.4 |
| 2026-11-29 | Roof-first boost climb must emerge with no dedicated rule | User: boost alone must climb; "no rule, must emerge" | §2c, §9.4 |
| 2026-11-29 | Steering uses the RocketSim curve; tune only response/deadzone/return | User: RocketSim curve, tune response | §5.2 |
| 2026-11-29 | Loop proof is 60 s continuous boost-only, ≥2 full loops, period ≤20 s | User: "60 sec straight", ≥2 loops | §9.4 |
| 2026-11-29 | Random turn is ±10° every 300-900 ticks after wall/ceiling contact | User | §9.4 |
| 2026-11-30 | The 120 Hz exception extends to the **car's kinematic/contact step** (superseded same hour: `advanceKinematics` already runs the entity island at a fixed 120 Hz, so no substep change is needed). Next mechanism is a swept chassis check plus corner-overlap resolution | Gen 918 measured 0.15-0.24 m on 23 m/s impacts (= 0.19 m per 120 Hz step, the discrete bound) and 0.44 m in the top corner **at 0.3 m/s**, which is a resolution failure | §3a, §10d |

These decisions are the durable record. If a later change contradicts one,
update this table with the new date and rationale instead of relying on chat.
