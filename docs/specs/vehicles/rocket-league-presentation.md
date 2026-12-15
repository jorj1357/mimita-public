# Rocket League presentation configuration

This document owns live presentation parameters for camera, Skyline visuals,
debug visualization, arena-ball visuals and audio cue recipes. It does not own
native RocketGPU physics, which remains under
`rocketgpu-accepted-baseline.md` and `rl-freeplay-1to1.md`.

## Ownership

- JSON owns editable parameter values.
- C++ owns reusable evaluation, rendering and solver-adaptation capabilities.
- Lua may subscribe to presentation events and select cue names later; it does
  not recompute authoritative flip timers or collision strength.
- Malformed JSON keeps the last known-good configuration.

## Camera — `config/cameras/vehicle-camera.json`

Live reloaded on the next camera update.

| Field | Meaning |
|---|---|
| `positionalStiffness` | Follow-target positional lag. `1.0` removes lag. |
| `rotationalStiffness` | Independent yaw/pitch alignment. `1.0` aligns without ease lag. |
| `velocityInfluence` | `0` follows the car nose; `1` restores velocity-blended travel look. |
| `surfaceUpBlend` | `0` keeps camera up world-up; `1` follows the contacted support normal. |
| `distanceM`, `heightM`, `pitchDeg`, `fovDeg` | Base body framing. |
| `transitionSpeed`, `swivelSpeed` | Multipliers on ball-cam transition and right-stick swivel. |
| `momentumRate`, `ballCamSnap`, `ballCamMinRate`, `ballCamMaxRate` | Angular follow rates used when rotational stiffness is below `1`. |
| `minCarDistanceM` | Clearance floor only; does not replace framing distance. |
| `collisionPushbackM`, `collisionMinDistanceM`, `collisionResponseInPerSec`, `collisionResponseOutPerSec`, `distanceResponsePerSec` | Collision and distance response. |
| `surfaceUpResponsePerSec`, `surfaceUpMaxStepDegPerSec`, `airPitchFollow`, `airPitchMaxDeg` | Support-up and airborne framing. |
| `maxRelativeSpeedMps`, `maxAngularSpeedDegPerSec` | Presentation motion budgets. |
| `swivel*`, `lookBehindYawDeg` | Right-stick and look-behind limits. |
| `ballCam.*` | Independent ball-cam distance/height/pitch/FOV/stiffness, near-ball pitch and response. |

The camera uses interpolated chassis/ball pose for targets and descriptors.
It never feeds values back to controls or physics.

## Skyline preset — `config/vehicles/skyline_rl.json`

Dedicated visual preset selected by `config/maps/rl_arena.json` vehicle spawns.
It preserves the existing manually tuned Skyline GLB scale, offset and rotation.
The reference `config/vehicles/octane_rl.json` and
`config/vehicle-profiles/rl_soccar*.json` remain immutable.

Supported presentation fields: `renderShell`, `renderOffset`,
`renderRotationEuler`, `renderScale`, `wheelTexture`, `wheelSegments`, and per
wheel `visualHub`, `visualRadius`, `visualWidth`, `visualModel` (reserved).

Physical template fields: `collisionLength/Width/Height`, `collisionCenter`,
wheel `hub`, `radius`, `width`, `restLength`, `travel`, suspension and steering.
Physical changes are ignored by native RocketGPU unless
`nativePhysicsOverride` is `true`; that is the explicitly experimental path and
recreates the simulation. Supported native mapping: hitbox size/offset, front
and rear wheel offsets, radii, suspension rest lengths, `steerAngleCurveDeg`,
`powerslideSteerCurveDeg`, `dodgeDeadzone`, `nativeBodyId`, `nativeSpawnZM`,
and `threeWheels`. Native mass, centre of mass, independent left/right hubs and
arbitrary spring/damper geometry are unsupported.

## Debug — `config/debug/rocket-league-debug.json`

Single persisted owner for the Rocket League overlay. Live reloaded.

| Field | Meaning |
|---|---|
| `enabled` | Overlay enabled state; `vehicle_wheels` persists this field. |
| `hitboxColor` | RGBA gold/yellow default `[1, 0.82, 0.05, 0.98]`. |
| `rayColor` | RGBA cyan default `[0, 1, 1, 1]`. |
| `rayThicknessM` | World-space ray beam thickness. |
| `originSphereM` | Radius of sphere at each wheel-ray origin. |
| `arrowSizeM` | Endpoint arrowhead size. |

Hitbox edges come from the active template collision triangles (the effective
Octane-compatible box); wheel ray origin/direction/reach come from the effective
wheel geometry and the solver contact boolean. Exact native per-wheel hit
distance, suspension compression and collision-shape wireframe are not exposed
by the current RocketGPU adapter and are reported as limitations rather than
faked.

## Ball — `config/effects/ball-trail.json`

Live reloaded; physical radius remains `config/maps/rl_arena.json`
`arena.ball.radius`.

| Field | Meaning |
|---|---|
| `enabled`, `ticks`, `alphaStart`, `alphaEnd`, `radiusM` | Trail history and fade. |
| `color`, `opacity` | Trail RGBA-independent color and opacity multiplier. |
| `visualRadiusM` | Render-only sphere scale; defaults to existing appearance. |
| `model`, `texture`, `material` | Live fields; texture is applied now. Sphere model/material shader support remains limited to the existing sphere/default material. |
| `groundIndicator.enabled/color/opacity/maxRadiusM/minRadiusM/heightFalloffM/thicknessM` | Projected ring below the ball; radius shrinks with height. |

Map `arena.ball.visualTexture`, `visualMaterial`, `visualOpacity` and
`groundIndicator` are parsed presentation fields too.

## Audio — `config/presentation/rocket-league-presentation.json`

Shared evaluator: `PresentationCurve` and `evaluatePresentationCurve()` in
`src/audio/audio-map.h`. Each named cue has `asset`, input range, piecewise
linear `volume.curve` and `pitch.curve`, multipliers, spatial flag,
`maxDistance`, `cooldownSeconds` and optional `loopSeconds`.

Authoritative RocketGPU transitions emit cues through
`reduceRocketLeaguePresentationEvents`: jump, double jump, dodge, flip
available, flip expiry, ground/world restoration, airborne ball-derived
restoration, boost start/loop/stop/empty, powerslide, landing, ball/car
contact and supersonic. Ball impact strength currently uses speed fallback
because native collision impulse/normal impact speed is not yet exposed by
the adapter. Lua/editor subscription is not yet exposed; existing audio assets
are reused and missing distinct flip assets currently reuse `airjump`.
