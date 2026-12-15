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

## Decision log

- **2026-12-15 — Camera occlusion is per-fragment sightline removal, not
  camera pushback or whole-mesh proximity fade.** Observed: driving up a wall,
  near-floor views and wall-side ball views were blocked while
  `occlusionFade` only bypassed collision push and distance-based proximity
  fade could not target the blocking patch. Options rejected: moving the
  camera inward (breaks approved framing); fading a whole batch (merged arena
  disappears globally); changing collision (behavioral risk). Chosen: keep the
  final camera pose fixed and enable a screen-door fragment removal in the
  opaque world pass around camera-to-car and camera-to-ball tubes plus a
  near-camera radius, with live JSON controls. Falsifiable check: the five
  scenario screenshots show visible car/ball through wall/floor openings while
  `vehicle.camera.state` pose is unchanged and physics events are unaffected.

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

### Camera world occlusion — `config/cameras/camera-world-occlusion.json`

Live reloaded. Presentation-only; it never moves the camera, alters collision,
or changes authoritative state. After the camera pose is final, the car and
ball are sightline targets. The opaque world shader locally removes (or
screen-door fades) fragments close to those sightline tubes, and surfaces very
near the camera position. This applies per fragment, so merged arena meshes do
not fade as one object and floor, walls, ceiling and corners are handled by the
same rule. Cars, the ball, players and effects are excluded because the
occlusion uniforms are enabled only for the opaque world pass.

`enabled`, `proximityFadeDistanceMeters`, `obstructionFadeDistanceMeters`,
`minimumOpacity` (0 permits a fully open hole), `maximumOpacity`,
`fadeInSeconds`, `fadeOutSeconds`, `affectedGeometryCategories`
(`floor`, `walls`, `ceiling`, `other`), and
`cameraDistanceReductionFallback.enabled` are live fields. The fallback is off
by default so the accepted camera framing is preserved. The older
`proximityFade` distance shader remains separate and continues to own
near-camera character/object fading.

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

Authoritative flip availability is published by the simulation owner as
`vehicle.flip.availability`: solver `dodgeAvailable`, source (`ground`,
`leaving_surface`, `jump`, `ball`, `none`), and `remaining_seconds` where the
solver exposes a finite window (grounded availability is untimed and reports
null). Presentation may choose how long a visual fades, in live JSON, but that
visual duration never changes flip eligibility. Presentation still owns color,
shape and cue recipes.

Authoritative RocketGPU transitions emit cues through
`reduceRocketLeaguePresentationEvents`: jump, double jump, dodge, flip
available, flip expiry, ground/world restoration, airborne ball-derived
restoration, boost start/loop/stop/empty, powerslide, landing, ball/car
contact and supersonic. Each cue is keyed by the simulation tick and the
vehicle entity ID. Contact point/normal come from the solver snapshot when
present; collision strength is explicitly marked unavailable when the backend
does not expose an impulse, never synthesized as authority. Car/car contact is
reported only when the solver reports it.

Implemented authoritative mechanics in the current freeplay mode: jump, double
jump, dodge, boost transitions, wheel/chassis world contact, car/ball contact,
landing, powerslide, supersonic, flip availability/expiry/consumption/restore,
respawn/reset, boost-pad collection, and goal scoring. Demolition and being
demolished are not implemented gameplay in this mode and therefore emit no
fake gameplay event; presentation may show that family as unsupported. Car/car
contact exists in the solver but is not exercised by single-car freeplay proof.

Lua/editor subscription is not yet exposed; existing audio assets are reused and
missing distinct flip assets currently reuse `airjump`.

## Vehicle schema v2 — native geometry and visual wheels

`config/vehicles/skyline_rl.json` and
`config/vehicles/octane_native_equivalent.json` use `schemaVersion: 2`.
Legacy vehicle JSON files keep their existing parser. The previous Skyline
file is preserved byte-for-byte at
`config/vehicles/archive/skyline_rl.v1.json`.

Schema v2 separates two owners:

- `physics.mode: "native"` with `physics.native`: exact RocketGPU `CarConfig`
  inputs in metres, car-local X forward / Y right / Z up. `hitboxSizeM`,
  `hitboxOffsetM`, pair-symmetric `frontAxleOffsetM` / `rearAxleOffsetM`,
  `frontWheelRadiusM`, `rearWheelRadiusM`, `frontSuspensionRestM`,
  `rearSuspensionRestM`, steering curves, deadzone, body id, spawn height and
  three-wheel flag map to native without swapping axes. Native geometry is
  pair-symmetric; independent left/right physical geometry is unsupported.
- `visual`: render-only shell transform, body/wheel textures, segment count
  and independent named wheels `FL`, `FR`, `RL`, `RR` with `visualHubM`,
  `visualRadiusM`, `visualWidthM` and optional per-wheel `texture`. Empty
  texture means an explicit untextured flat wheel; an invalid path keeps that
  wheel's last valid image and logs the failure.

The effective gold hitbox is drawn from the solver-applied native
`CarConfig` (not template triangles or wheel collision spheres) and updates
for every affected car when the live config revision changes. Public native
per-wheel compression is not exposed; presentation derives wheel placement
from effective native ray geometry plus a world ray query and labels it
derived/unavailable rather than native-queried.

Engine audio recipe fields live under `engine` in
`config/presentation/rocket-league-presentation.json`: `asset`, `speedInput`,
`startSeconds`, `endSeconds`, `pitch`, `volume`, `retriggerEnabled`,
`retriggerIntervalSeconds`, `loopEnabled`, `loopCrossfadeSeconds` and
`maxConcurrentVoices`. Each numeric parameter is a piecewise-linear curve over
normalized speed. `vehicle.audio.engine.effective` reports scheduled and
actual active-voice sample indices, sample rate, pitch, volume, interval and
voice count.

## Decision log — native override repair (2026-12-15)

- Problem: native override swapped local X/Y when copying `CarConfig`, used
  widened visual track hubs as native axles, interpreted the published
  suspension value as a ray length, copied internal/native wheel contact order
  directly to canonical wheel names, and drew the debug box from MiMITA
  triangles. The old mixed schema let physical per-wheel edits look live while
  only front/rear pairs reached the solver.
- Options rejected: patching values inside the old mixed schema (leaves ghost
  fields and ambiguous units); changing accepted RocketGPU solver constants
  (breaks reference physics); showing template values as native truth.
- Chosen: explicit schema v2 with pair-based native geometry and named visual
  wheels, direct forward/right/up CarConfig mapping, canonical wheel remap at
  the adapter boundary, native-applied config readback for debug, per-wheel
  texture resolution, and archived legacy config. The Octane-equivalent native
  preset is the parity baseline before custom Skyline dimensions.
- Falsifiable check: `octane_native_equivalent` matches the accepted native
  baseline with override both enabled and disabled; live JSON hitbox edits
  change effective native values and collision/contact behavior for every car
  using the preset; all four wheels render grounded, airborne and on walls;
  per-wheel textures change rendered pixels; engine telemetry shows the
  configured cropped sample segments and live speed response.

### Presentation recipes and runtime contracts

`config/presentation/rocket-league-presentation.json` owns:
`flipIndicator` (shape, normal/ball colors, radii, opacity, position offset,
decay curve, visual decay reference, visual pulse duration ticks, fade
duration, refresh ticks, expiration/consumption/ball-reset effect names and
sound cue names); `effects` (complete 27-family inventory with explicit
`gameplaySupport` and recipe); `engine` (speed-curve sample segment, pitch,
volume, retrigger, loop/crossfade and voice cap); and `cues` (audio recipes).
Unsupported demolition mechanics stay disabled and emit no gameplay event.
Entries marked `implemented_source_pending_wiring` are not claimed as proven
until an authoritative transition and framebuffer capture exist.
`visualAnimationDurationTicks` (90 by default) only controls indicator pulse
presentation; it never changes authoritative flip eligibility.

`config/contracts/` is the explicit JSON field contract registry consumed by
`devscripts/check-json-contracts.py`. Static checks are lightweight and may run
in CI on changed files; runtime mutation checks are a separate entry point
(`devscripts/rl-json-runtime-proof.py`) through the root dev-loop and are never
run during ordinary builds. Every JSON file receives an explicit coverage
status, with third-party/generated/assets/saves/journals/fixtures/manifests
classified as exclusions; active uncodified configs remain explicit coverage
backlog rather than being misreported as unused fields.
