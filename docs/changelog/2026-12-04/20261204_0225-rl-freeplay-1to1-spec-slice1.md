# RL freeplay 1:1 contract + slice 1

- Date: 2026-12-04
- Agent: `rl-freeplay-1to1`
- Issue: `issue-9a83c12db29a`
- Spec: `docs/specs/vehicles/rl-freeplay-1to1.md`
- Generation: 1016 (published)
- Run: `20261204_022212` (visible, rl_arena, gen 1016)

## Why

The creator asked for an exact-reference contract with RocketSim/Bullet that,
if followed, gives 1:1 single-car freeplay car+ball physics; and reported
sticky ground driving, wheel-landing bounce, invisible ray wheels, and the need
for a visible representation of the actual wheel collider/hitbox.

Evidence from run `20261204_013749`:

- 80 wheel-ticks where the pushback would fire; 64 had a separating contact
  velocity, implying delta-v up to 26.5 m/s.
- tick 38056..38058: velocity z `-0.20 -> 3.64 -> 9.97 m/s`; no landing event
  because the launch arrived after the first contact tick.
- the one-wheel edge landing at tick 34355 (`wheel_mask 7`, `support_plane_ok
  false`, tilt 10.5) popped to +3.6 m/s and spun to 12 rad/s.

## What changed

- **Spec:** `rl-freeplay-1to1.md` pins RocketSim `c2baacb8…` + Bullet 3.24,
  maps every rule to a `file:line` reference and a MiMITA owner, defines the
  120 Hz order, formulas, evidence events, tolerances, and the remaining gaps.
  Linked from `rocketsim-parity.md` with two decision-log rows.
- **Issue:** `issue-9a83c12db29a` records the creator's verbatim goal, scope,
  evidence, risk, and acceptance.
- **Pushback:** approach-only; `deltaV = min(intoSurface, overlap/dt)`.
  Never adds separation velocity and never reverses an approach. New fields
  `into_surface_mps` and `desired_delta_v_mps` in `physics.wheel.pushback`.
- **Wheel friction:** `0.2` (RocketSim `resolveSingleBilateral` contact
  damping) × lateral curve × `mass/3` × `dt` × `tire.mu`, replacing the full
  effective-mass sideways cancel.
- **Wheels:** visual width `0.12 -> 0.22 m`; physics stays ray + radius 0.15.
- **Debug overlay:** `vehicle_wheels [on|off]` draws the suspension ray, hub,
  contact point, radius sphere, and chassis `halfExtents` box.
- **Bounce evidence:** `vehicle.physics.bounce_detected` watches a 10-tick
  window after wheel contact instead of only the transition tick.

## Build

- Request `build-request-fc6e80614e81`, note `d761e842475c`, attempt
  `game-dll-20261204T021347107655Z-c3be06`, generation **1016**, published.
- `changed_sources`: `vehicle-commands.cpp`, `vehicle-render.cpp`,
  `vehicle-system.cpp`; both changed headers invalidated 23 dependents.
- Postmortem: 425.2 s vs 300 s note budget (over), compile 399.2 s dominates,
  max queue wait 379.6 s, peak CPU 100 %, min free RAM 84 MB. Appended to
  `issue-3a31e4d20aec`.
- `vehicle-system.cpp` was written at 02:14:17Z and compiled at 02:19:59Z, so
  the published object includes the final pushback formula.

## Runtime evidence (startup only)

Run `20261204_022212` on gen 1016:

- client `map.load-success` `assets/maps/rl_arena.glb` bounds
  `[-61,-42,-1] .. [61,42,21.75]`
- `vehicle.wheel.spec`: width `0.22`, radius `0.15`, rest length `0.36255`
- `arena.config.loaded`: 2 goals, 34 boost pads, ball present
- server and client online

## Not claimed

- No synthetic driving tests were run; the creator drives.
- Pushback/bounce/friction/overlay runtime acceptance is still pending.
- 120 Hz full car+ball step, persistent contact manifolds/warm start,
  per-point lever arms, angular sleep, ball authority, and goal proof remain
  the next slices in the spec.
