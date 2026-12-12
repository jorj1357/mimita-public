# Octane live JSON render-shell transforms

- UTC: 2026-12-10T22:58:00Z
- Owner: `octane-live-render-transform`
- Issue: `issue-9a83c12db29a`
- Rule: `R-RL-COLLISION-VISUAL-01`
- Status: source changes written; build and runtime proof blocked

## Problem and observed evidence

The Octane vehicle template hot-reloads, and the render shell is already fitted
to the chassis collision bounds. The JSON only selected the GLB path, so there
was no way to tune the visible shell's local offset, orientation, or scale.
`PhysicalEntity` already had a separate `renderOffset` used by interpolation
correction; the new shell fields therefore use distinct `modelRender*` names.

The approved build request is `build-request-603eaff48f12`. It remains approved
with no `build_attempt_id`. The root dev-loop returned `no control endpoint`;
the watcher preserved a live/frozen Rocket League client rather than replacing
its process. The exact blocker and evidence were appended to the linked issue.

## Changes

- Added `renderOffset` (metres, local X-forward/Y-right/Z-up),
  `renderRotationEuler` (degrees, X then Y then Z), and `renderScale` (per-axis
  multipliers on the existing automatic fit) to the vehicle spec and Octane
  JSON.
- Added parser bounds: offset +/-10 m, rotation +/-3600 degrees, scale
  [0.01, 100]. Defaults preserve the existing shell fit.
- Applied the transforms in the render-only GLB matrix. Collider, wheel rays,
  mass, inertia, and simulation pose continue using their existing data.
- Reapplied the template on both automatic JSON reload and `vehicle_reload`,
  including already spawned vehicles. Added the
  `vehicle.render_config.applied` event with the values, revision, and
  `physics_unchanged` marker.
- Documented the data contract and falsifiable runtime proof in
  `docs/specs/vehicles/vehicles.md`.

| Changed source/config path | Purpose |
|---|---|
| `config/vehicles/octane_rl.json` | Set identity defaults for the three tunables. |
| `src/vehicles/vehicle-types.h` | Store the per-template render-only values. |
| `src/vehicles/vehicle-config.cpp` | Parse and bound the JSON vectors. |
| `src/vehicles/vehicle-system.cpp` | Apply reloads to existing instances and emit evidence. |
| `src/physics/physical-entity.h` | Store shell-only model transforms separately. |
| `src/physics/physical-entity.cpp` | Apply transforms in the GLB render matrix. |

Existing Rocket League changes already present in the shared checkout were
preserved; edits in the renderer, vehicle system, physical entity, and Octane
JSON were kept additive.

# Decision record

- Problem: creators need to align and size the visible Octane GLB while the car
  remains spawned, without changing its physics or collision.
- Options considered:
  - Change chassis pose or collision dimensions. Rejected because changing
    gameplay state and violates `R-RL-COLLISION-VISUAL-01`.
  - Replace automatic fitting with raw GLB units. Rejected because replacing
    fit is the working default and gives creators a known baseline.
  - Layer render-only local offset, Euler rotation, and scale over that fit.
    Chosen because it exposes the requested tuning while keeping physics as a
    separate owner.
- Chosen option: JSON transform fields applied after axis remapping and the
  current fit, then reapplied to existing instances after template reload.
- Why this option: it preserves the existing default and collision truth while
  allowing immediate presentation tuning.
- Spec decision: `docs/specs/vehicles/vehicles.md`, Decision log §29;
  user context `ctx-208a97f35090`.
- Falsifiable check: change each field in JSON with an Octane already spawned;
  observe its render shell update and verify matched-tick collider and wheel
  evidence is unchanged.

## Validation and limits

- Static symbol search confirms `modelRenderOffset`,
  `modelRenderRotationEuler`, and `modelRenderScale` are used by the model
  render path, while the pre-existing `PhysicalEntity::renderOffset` remains in
  its interpolation-correction path.
- Build: **not run**. Request `build-request-603eaff48f12` was auto-approved
  (`auto:peers_idle`) but the root dev-loop could not accept it. No new game DLL
  generation or compiler result exists.
- Runtime: **not tested**. No current-generation visible run or
  `vehicle.render_config.applied` journal event was captured. The existing run
  was preserved; no human visual acceptance is claimed.
- Proof task `octane-render-transform-live` remains unverified. Resume by
  restoring the canonical dev-loop control endpoint, starting the same
  approved request, then doing the pinned visible `rl_arena` JSON-reload proof.
