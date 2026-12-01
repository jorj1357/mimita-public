# Vehicle physics engine reference audit

## 2026-12-01

Added a source-backed reading guide and a shared-collision architecture
contract to `docs/specs/vehicles/rocketsim-parity.md` §1b, and linked it from
`docs/specs/gamemodes/vehicle-arena.md` §5. The guide distinguishes Psyonix's
public GDC material, RocketSim's community reimplementation, Bullet's open
physics architecture, Source SDK's game-side VPhysics API, and Roblox's public
assemblies/collision/network documentation.

The architecture section clarifies that a shared physics implementation needs
one world/geometry convention and common body-contact response, while using
shape-pair-specific narrow phase (box/triangle, sphere/triangle,
capsule/triangle, and so on). Shared sleep must account for angular motion and
stable support so it cannot freeze a box at a visibly unsettled angle. It also
records raycast suspension versus physical wheel shapes as separate models,
with raycast suspension as the RocketSim comparison baseline.

Source inspection found separate MiMITA paths for Arcade character capsule
sweeps, dynamic `PhysicalEntity` contacts, analytic sphere-world contacts, and
vehicle suspension rays. The vehicle uses a box chassis; the Octane profile's
wheel collision radii are zero, so its wheels are not physical sphere bodies.
This is a code audit, not a runtime diagnosis of the reported snag or crate
resting angle.

No source code, build, live runtime, or test was changed or exercised.
