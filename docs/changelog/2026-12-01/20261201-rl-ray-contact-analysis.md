# Rocket League ray and contact analysis

## Scope

Clarified the RocketSim parity specification after a code and reference audit of
wheel support rays, mesh seam handling, and Bullet's contact architecture.
This was a documentation-only pass. No physics code, runtime settings, or test
results changed.

## Findings recorded

- Rocket League profile wheel suspension queries select the nearest collision
  triangle and use its normal. Equal-distance ties preserve the first candidate
  visited. The ray result is a support query feeding vehicle spring and tire
  forces, not a persistent rigid-body manifold.
- Arcade capsule sweep response calls the existing smooth seam-normal helper;
  the RL wheel ray path does not. The shared arena can therefore produce
  different support/response normals at a triangle seam. This is a concrete
  architecture mismatch to investigate, not proof of the cause of a particular
  observed snag or landing.
- A generic 0.01 m skin/margin cannot smooth a ray normal. It changes effective
  shape/query boundaries or tolerance and may alter ride height or contact
  offsets. The spec now requires topology/feature-aware handling for internal
  seams while preserving real sharp corners.
- “One physics implementation” is defined as shared authoritative world data,
  contact conventions and rigid-body response ownership, with specialized
  narrowphase for different shape pairs. Wheel suspension remains a vehicle
  force model on the chassis, and should not duplicate chassis contact support.

## References

The RocketSim parity spec now links Bullet's persistent manifolds, internal-edge
utility, shape-margin API, and raycast vehicle implementation alongside the
existing Psyonix, Source SDK, Roblox, and RocketSim references.

## Validation

- Reviewed source at `src/vehicles/vehicle-system.cpp:353` and `:2157`,
  `src/physics/movement/physics-collision-glb-sweep-slide.cpp:235`, and
  `src/physics/movement/physics-collision-mesh.cpp:481`.
- `git diff --check -- docs/specs/vehicles/rocketsim-parity.md` passed.
- No build, automated test, or playtest was run, as requested.
