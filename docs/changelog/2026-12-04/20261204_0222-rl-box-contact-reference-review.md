# RL freeplay 1:1 reference review (read-only)

Agent `rl-box-contact`, wake `wake-4abff8455df5`, context `ctx-8a92f96de798`,
issue `issue-9a83c12db29a`.

Verified the exact RocketSim/Bullet references in
`docs/specs/vehicles/rl-freeplay-1to1.md` against the pinned vendored snapshot
`.dev/build-snapshot-trash/game-dll-20261129T190431118010Z-9a3f3e-ffacbb5475/source/external/rocketsim`
(RocketSim `c2baacb8`, Bullet 3.24). All cited `btVehicleRL.cpp`, `Car.cpp`,
`btContactConstraint.cpp`, `btSequentialImpulseConstraintSolver.cpp` and
`btDiscreteDynamicsWorld.cpp` line numbers are correct.

Appended three corrections to the issue (owner `rl-freeplay-1to1`, slice 2):

1. RocketSim `resolveSingleCollision` (`btContactConstraint.cpp:60-105`) is not
   approach-only; it can add separation speed. The working-tree approach-only
   pushback is a deliberate creator no-bounce deviation, not RocketSim parity.
2. `resolveSingleBilateral` uses `contactDamping=0.2` only
   (`btContactConstraint.cpp:141,147`); it has no `tire.mu`. The extra
   `tire.mu` factor at `vehicle-system.cpp:2770` is a MiMITA addition (no-op at
   `octane_rl.json` `mu=1.0`) and should be documented or gated.
3. Long-friction/non-sticky gap: `Car.cpp:457,465` keeps `longFriction=1`
   unless powersliding and `Car.cpp:474-476` scales both lat and long by
   non-sticky at zero throttle. `vehicle-system.cpp:2744-2750` scales only
   lateral and `:2794` still adds drive/coast velocity directly, skipping the
   friction-limited long path.

Confirmed the wheel answer: the physics collider is a ray plus radius sphere
(0.15 m), width 0.22 m is visual only, matching RL/RocketSim raycast wheels;
the new debug overlay draws ray, hub, contact, radius circles and chassis box.

No source edit, no build requested, no runtime started/stopped. Continued review
and implementation remain with the issue owner because the vehicle and spec
files were under `rl-freeplay-1to1` leases.
