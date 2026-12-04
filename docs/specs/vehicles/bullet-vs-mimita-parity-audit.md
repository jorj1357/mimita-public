# Bullet vs MiMITA RL physics audit

Status: DRAFT audit. Does not authorize a solver replacement by itself.
Behavior authority: `rocketsim-parity.md` §1a and its human acceptance table.
Issue: `issue-e5a086b0a441`.

## Purpose

Answer one question from live play: **what does Bullet/RocketSim do that our
physics does not, and which difference explains the observed wheel bounce,
edge velocity loss, wall/floor snag, and dodge-cancel behavior?**

This is a comparison and test plan. It is not a claim that MiMITA must embed
Bullet. If the shared custom contact path cannot match the behavior after the
listed checks, a Bullet island for car/ball/world is the documented fallback.

## What Bullet/RocketSim owns

- A rigid chassis (`btRigidBody`) with a box/convex collision shape.
- A broadphase, dispatcher, shape-pair narrowphase, and persistent contact
  manifolds.
- A sequential-impulse solver with contact/friction rows, restitution, warm
  starting, and positional correction.
- Internal-edge handling for mesh triangles.
- A raycast vehicle layer (`btVehicleRL`) that applies suspension forces at the
  wheel contact points into the same chassis body.
- One contact response owner for car/world, car/ball, and car/car.

## What MiMITA currently owns

- `PhysicalEntitySystem` gathers candidates and runs a custom contact pass.
- `VehicleSystem::rlParityWheels` raycasts four wheels and applies spring,
  damper, drive, and lateral-friction impulses directly to the chassis.
- `updateArcadeControls` owns jump, dodge, air control, boost, sticky force, and
  the rest/sleep latch.
- `physical-entity.cpp` owns the shared box/triangle and sphere/pair contact
  response, including the car/ball pair and `arena.ball.contact`.
- Contact normals on nearby wheel triangles are low-passed in the wheel path;
  there is no persistent manifold/warm-start history visible in that path.

## Likely divergence points to measure

1. **Contact persistence.** A per-tick contact gather can change the normal or
   effective mass between ticks on a curved wall/floor fillet. Bullet keeps a
   manifold and warm-starts the same contact.
2. **Internal edges.** A wheel ray hit on adjacent triangles can return
   different normals; our smoothing is local, not adjacency/feature-aware.
   This is a candidate for the wall/floor fillet spin and invisible snag.
3. **Suspension force direction.** We apply the spring along the car's
   suspension axis and use the wheel normal for friction/drive. Bullet's
   raycast vehicle applies suspension along the contact normal. On a fillet,
   the two produce different torque.
4. **Positional correction.** Our solver adds slop and a correction step; a
   large correction can look like a velocity kill on an edge or a bounce.
5. **Restitution.** Car-world restitution is now configured to 0.0 for RL.
   Verify the wheel path never adds an upward impulse from chassis contact and
   that the ball path still uses its own restitution.
6. **Sleep/support.** Our custom rest latch requires four-wheel common-plane
   support or roof. Verify this does not mask a still-moving chassis or keep a
   car awake on a fillet.
7. **Wheel geometry.** Wheel radius/rest length and chassis collision center
   must produce a contact point outside the chassis. A chassis-first contact
   on a landing is a geometry/order defect, not a tuning problem.

## First parity test set

| Case | Measure | Expected |
|---|---|---|
| Flat drop, wheels first | `vehicle.landing`, `vehicle.physics.bounce_detected`, per-wheel contact | 4 wheels, zero rebound, zero penetration |
| Chassis/side drop | `vehicle.landing.edge`, `vehicle.rest.edge`, wheel mask | edge event, no rest, no velocity zeroing |
| Wall/floor fillet turn | per-wheel normals, support normal, angular velocity, speed | stable turn, no 3.5-5.5 rad/s spin, no snag |
| Wall drive at moderate speed | contact mask, sticky scale, speed | stays on wall under throttle, falls when support ends |
| Dodge cancel | `vehicle.flip.cancel` spin before/after, linear velocity | spin slows, no reverse, momentum retained |
| Ball hit | server `arena.ball.contact`, car id, tick, impulse | one authoritative contact, no client-only hit |
| Two cars | server contact, client reconciliation | same contact tick/outcome, no ghost hit |

## Decision rule

- If the failure traces to a **contact normal/manifold** difference, fix the
  shared contact path first.
- If the failure traces to **suspension force direction**, align the wheel force
  with the contact normal before adding any new force.
- If the failure traces to **warm starting/iteration count**, add the missing
  solver behavior to the shared path.
- Only if the custom path still cannot match after those checks should a Bullet
  island own car/ball/world contact.

## Open questions

- Is the custom contact path already warm-starting or persistent in a form not
  obvious from `vehicle-system.cpp`?
- Does the wall/floor fillet use welded adjacency data or one normal per
  triangle?
- Should the suspension spring use the wheel normal instead of the car down
  axis for RL profiles?
- Does the chassis collision center keep the box bottom above the wheel contact
  plane at maximum compression?

## Acceptance

- Each case above has a pinned visible run and journal.
- The first incorrect state names the owner (contact, suspension, geometry,
  solver, or input).
- No new vehicle-only adhesion or righting force is added to hide the defect.
- The creator drives the same route and accepts the feel separately from the
  journal result.
