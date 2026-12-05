# RL freeplay 1:1 — continuation handoff (2026-12-04)

**Issue:** `issue-9a83c12db29a`
**Spec:** `docs/specs/vehicles/rl-freeplay-1to1.md`
**Previous agent:** `rl-freeplay-1to1`
**Current build:** generation **1020** (`game-dll-20261204T034449313537Z-d8d111`,
request `build-request-dd6a3ddc247f`, note `66c60fbe2136`)
**Current visible run:** `20261204_035134` (`rl_arena`, gen 1020)

Read the issue and the spec first. This document records what is already in the
working tree, what was measured, and the next batch. Do not repeat completed
work.

---

## 1. Current state

Generation 1020 is published and loaded by run `20261204_035134`. Working tree
has uncommitted changes from that batch: one 120 Hz car pass, dodge changes,
ball mirror skip/reconciliation, edge/wall/powerslide changes. Keep them.

Important dev-loop state seen at handoff: `game-build status=failed
generation=1020 detail=codegen check failed: packet_registry_codegen.py`.
That is a newer build attempt, not the 1020 publish. A new agent must run
`dev-loop.py --status` before requesting a build and must not start a second
build while one is approved/queued/building.

The visible run `20261204_030120` is not owned by this task; leave it alone.
`20261204_035134` was started by this task and may be stopped/replaced.

## 2. Already implemented and should be preserved

- Pushback is approach-only and never adds separation velocity.
- Wheel lateral friction uses the RocketSim `mass/3`, `dt`, `tire.mu` scaling.
- Wheel width 0.22 m; `vehicle_wheels` debug overlay (ray/hub/contact/radius/
  chassis box).
- Persistent warm-started contact cache, per-point lever arms, linear+angular
  sleep (`physical-entity.cpp`).
- Camera five-ray probe and collision-limited minimum distance.
- One `rlParityWheels` pass at 1/120 (the old double call at 240 Hz is gone).
- Client-predicted ball skips the `serverDriven` car mirror.
- Edge recovery targets the contact normal; wall adhesion has a 4-tick grace;
  powerslide blends the RocketSim steer curve.
- `vehicle.sticky`, `vehicle.dodge`, `vehicle.wheels`, `vehicle.flip` actual
  rotation evidence.

## 3. Live evidence from run 20261204_035134 (gen 1020)

- **Profiles are wrong:** both `rl_soccar*.json` have
  `airControl.maxAngularVelocity = 9.5`. It must be **5.5**. Only the dodge cap
  was intended to be 9.5. This is the likely cause of “rotation much faster”
  and “holding square starts rotating to flat.”
- **Actual dodge rotation:** 49 measured flips, median **349.5°**, max
  **354.0°**, none above 360°, 16 below 340°. The reported
  `rotation_deg_total` is wrong (e.g. 436° reported vs 353.6° actual). The
  perceived over-rotation is likely post-flip air control/roll, not the flip
  torque.
- **Cancel:** 22 cancels; spin stays **9.48 rad/s** while `cancel_scale`
  reaches 0.16. The proportional torque scale exists, but no residual-spin
  damping. It does not cancel 90–95%.
- **Restitution:** `config/vehicles/octane_rl.json` has
  `bodyRestitution: 0.0`; RocketSim is 0.3. Chassis/roof/corner impacts do not
  bounce enough.
- **Goal snap:** two `vehicle.out_of_world` events:
  - `was x=57.80, y=8.517, z=0.757 -> now x=50.83`
  - `was x=-59.58, y=-0.658, z=1.626 -> now x=-50.83`
  `containArenaVehicle` treats the goal recess as valid only while
  `y <= goalHalf - kCarHalf`; near the goal post it falls out of
  `inGoalMouth` and clamps x to `boundX` (50.83). This is the goal snap, not a
  collision solver failure.
- **Edge/settling:** 34 landings, **11 edge landings**, only 3
  `vehicle.side.recovery`; 6 rests. Recovery works when it fires
  (`up 0.65 -> 0.98`), but it only starts below 0.5 m/s after 15 still ticks.
  Air control is skipped whenever `supported` is true, so a car on its roof
  cannot air-roll to its wheels; that is the “air roll is slow to get back on
  wheels” report.
- **Wall adhesion:** 76 `vehicle.stick` samples; contacts go 4 -> 1 -> 0 with
  `grace 1`. Our wall force is already 2.5 g (RocketSim 1.5 g), so **force is
  not the problem**; the wheel rays are losing the surface.
- **Ball:** client contacts dropped to 5 (server 1), so the mirror collision
  fix worked. But `arena.ball.soft_correct` 304 events, median error **3.69 m**,
  max 7.94 m; `arena.ball.hard_resync` 28, median 8.2 m, max 58.7 m.
  Velocity-only correction is not converging; client/server car contact poses
  still differ.
- `simulationTick` is already 120 Hz. Rendering at 130–140 FPS does not change
  the fixed physics cadence. Do not build a new 120 Hz architecture.

## 4. Next batch (recommended order)

### A. Rotation, cancel, bounce, goal containment (small, high value)

1. **Air cap:** set `airControl.maxAngularVelocity` back to **5.5** in both
   `rl_soccar.json` and `rl_soccar_freeplay.json`. Keep `flip.maxAngularVelocity`
   9.5 until measured; then tune live. This alone should remove the “much
   faster” air rotation.
2. **Reported vs actual rotation:** only `actual_rotation_deg_total` is truth.
   Add actual rotation at landing (or a post-flip sample) so we can tell whether
   the car over-rotates after the flip. Do not use `|ω|·dt` as acceptance.
3. **Cancel strength:** while the opposing stick scales the dodge torque, add a
   tick-rate-independent spin damping:
   `damping = exp(-cancelStrength * dt); spin = dot(ω, flipAxis);
   ω += flipAxis * spin * (damping - 1)`.
   Default 25–30/s; live `vehicle_cancel <strength>`; keep proportional torque
   so it stays smooth. Acceptance: 90–95% of the dodge spin removed within
   ~150–200 ms, no instant stop, linear momentum preserved.
4. **Chassis restitution:** set `bodyRestitution` to **0.3** (RocketSim) and add
   live `vehicle_restitution <value>`. Wheel suspension stays non-bouncy; this
   is for roof/chassis/corner impacts.
5. **Goal containment:** make the goal recess a valid car volume (x up to 60,
   y up to the goal half-width, z up to the ceiling) or skip the field clamp
   while the car is in contact with goal geometry. Never clamp 7–9 m across the
   goal. Log every correction with before/after and the triangle/contact that
   caused it.
6. **Air roll/righting on support:** allow air control/righting when the car is
   on its roof/chassis (no wheels on the ground), not only when airborne, or
   add a dedicated righting torque. Expose `airControl.rollAccel` live; the
   current 38.34 may be too low for recovery (RocketSim air torque is much
   higher).

### B. Edge and wall contact

7. **Edge recovery:** allow it while the car is still rocking (not only
   <0.5 m/s) and apply a bounded torque toward the nearest stable face
   (wheels/roof) with a cooldown. No pose snap. Keep the contact-normal target.
8. **`vehicle.stick` diagnostics:** log per-wheel ray origin/direction/distance,
   hit triangle, normal, suspension length/force, chassis contact. Extend the
   grace to 6–8 ticks.
9. **Wheel/ray experiment:** add diagnostic multipliers for wheel radius and
   ray reach (1x, 1.5x, 2x) without committing a geometry change. Use
   `vehicle_wheels` to see whether the wall landing is chassis-first or a ray
   miss. Do not blindly enlarge wheels.

### C. Contact solver / goal edges

10. Verify `ΔL = (p − COM) × J` for chassis contacts. The solver now
    recomputes `r` after clustering, but log the actual `r`, impulse, and cross
    product at edge/goal contacts (`vehicle.physics.chassis_contacts` is trace
    gated; add a bounded `vehicle.contact.torque` event).
11. If the goal snap is fixed by containment, do not change internal-edge
    handling yet. If a seam still snags, compare
    `btInternalEdgeUtility` (`btGenerateInternalEdgeInfo`,
    `btAdjustInternalEdgeContacts`) and add triangle adjacency.

### D. Ball

12. At each `arena.ball.contact`, record server tick, client tick, contact
    point, car pose delta, and ball velocity before/after. The 3.69 m median
    soft-correct error is not normal latency; the two simulations are resolving
    different car poses/contacts.
13. Implement replay reconciliation from the server snapshot with stored input
    history, or an authoritative ball pose with smooth interpolation. Velocity
    correction alone is not enough; a 0.15 position mix was jittery, so do not
    simply restore it.

### E. 60 vs 120 audit

14. Compare 60 and 120 at equal simulation time for dodge rotation, fixed
    per-tick impulses, damping, and timers. The current loop is 120; the
    air-control cap is the proven speed cause. Do not re-architect 120 unless
    the audit shows a real duplicate update.

## 5. Acceptance

- Air rotation cap 5.5; dodge actual rotation ~360° at landing (not 436
  reported), cancel removes 90–95% of spin smoothly.
- Chassis/roof/corner impacts bounce; wheel landings remain non-bouncy.
- No `vehicle.out_of_world` goal clamp; no 7–9 m snap inside the goal.
- No `vehicle.rest.edge`; edge recovery ends on wheels/roof.
- Wall/ceiling driving keeps wheel contact; `vehicle.stick` shows rays and
  grace, not zero contact.
- Single-client freeplay: client/server ball delta <1 cm / 0.05 m/s during
  normal play; no >0.25 m correction without a reset/goal; one server contact
  per hit.
- Creator drives and accepts the feel.

## 6. Files and ownership

Files modified in the working tree (uncommitted, preserve):

- `config/vehicle-profiles/rl_soccar.json`
- `config/vehicle-profiles/rl_soccar_freeplay.json`
- `src/vehicles/vehicle-system.cpp`
- `src/vehicles/vehicle-system.h`
- `src/vehicles/vehicle-types.h`
- `src/vehicles/vehicle-commands.cpp`
- `src/vehicles/rl-constants.h`
- `src/physics/physical-entity.cpp`
- `src/network/multiplayer-physical-entities.cpp`
- docs: `docs/specs/vehicles/rl-freeplay-1to1.md`,
  `docs/specs/vehicles/rocketsim-parity.md`,
  `docs/changelog/2026-12-04/20261204_0225-rl-freeplay-1to1-spec-slice1.md`

Key locations:
- dodge: `VehicleSystem::updateArcadeControls`, flip block (~`vehicle-system.cpp:3715-3830`)
- air control gate: `if (!supported)` in the same function (~`:3778`)
- goal containment: `containArenaVehicle` (~`:5070-5160`)
- edge recovery: `vehicle.side.recovery` block (~`:4660-4730`)
- stick/grace: `updateArcadeControls` sticky block (~`:3340-3440`)
- ball pair skip: `physical-entity.cpp` car-ball pair (~`:2230-2260`)
- ball reconciliation: `multiplayer-physical-entities.cpp` `arena-ball` block
- profiles: `config/vehicle-profiles/rl_soccar*.json`

Note: the spec §3 says the `rlParityWheels` first/second passes are split; the
current implementation is one call with the existing order. Either implement
the split or amend the spec status. The one-pass 120 call is already in.

## 7. Coordination/build rules

- Run `agent-coord.py begin --agent <name> --task ...`, `sync`, and take edit
  leases for each file before writing.
- Builds go through the root dev-loop only: build note, approved request,
  `dev-loop.py --request agent-build --build-request <id>`.
- Delegate the build wait to a read-only observer; never wait in the main
  agent.
- Stop only runs this task owns; preserve `20261204_030120` unless the creator
  says otherwise.
- Record the next changelog and update the issue with measured evidence.

## 8. Open decisions

- Final dodge cap/accel: 9.5/224/260 is a full flip but may still feel fast;
  tune live after the air cap is 5.5.
- Cancel strength default 25–30/s; tune against “90–95% in ~150–200 ms.”
- Chassis restitution 0.3 vs 0.0: creator asked for more bounce; 0.3 is the
  RocketSim reference.
- Edge recovery: contact normal vs nearest stable face; no pose snap.
- Wheel radius/ray reach: test 1x/1.5x/2x before changing geometry.
- Ball: replay reconciliation vs authoritative pose + interpolation.
