# Rocket League presentation architecture implementation

# Task

- Task ID: work-82933181a8ee
- Owner: presentation
- Summary: Implemented the approved Rocket League presentation architecture: independent live camera rig; dedicated Skyline visual preset with opt-in native car configuration; canonical persisted debug overlay; live ball presentation; and authoritative RocketGPU presentation cues with shared curve recipes.
- Status: Implemented and published in game generations 1273 and 1274; camera/Skyline/debug/engine-audio verified in dev-loop run 20261215_034100/034718; cue reducer compiled and client-mirror path added in 1274 with remaining runtime trigger proof noted below.
- Date, time, timezone: 2026-12-15T03:50:00+00:00
- Branch: codex/creative-studio
- Session ID: work-82933181a8ee

# Requested behavior

Human context `ctx-5694f72aee45` approved all nine presentation decisions:
camera stiffness/rotation/velocity/distance/collision independently live-editable;
dedicated Skyline preset preserving existing model scale/offset/rotation; custom
Skyline physics as a separate experimental preset with supported native fields;
one persisted debug owner with gold hitbox/cyan rays/thickness/sphere/arrowhead;
ball appearance live editable with visual radius separate from physics; existing
audio assets reconnected to authoritative RocketGPU events with flip-availability
vs ball-derived restoration distinction and shared curve recipes; JSON owns
values, C++ owns reusable capabilities, Lua may subscribe later; preserve the
accepted RocketGPU reference physics baseline.

# Decision record

- Problem and observed evidence:
  1. Camera stiffness only lagged the follow target while yaw still blended
     toward velocity at `momentumRate`; the minimum-distance stage replaced the
     configured 2.2 m framing distance with the 3.4 m floor. Committed values
     `collisionPushbackM=0.01` and `collisionMinDistanceM=5.90` were silently
     clamped to 0.05 and 3.0.
  2. The Skyline GLB was attached to `octane_rl` and RocketGPU hardcoded native
     `OctaneConfig`, ignoring template/profile geometry.
  3. `vehicle_wheels` depended on transient static flags and a different master;
     RocketGPU populated only contact booleans, leaving debug ray samples
     zero-length at world origin.
  4. Arena ball `visualRadius` was parsed/logged but renderer used collision
     radius; trail was hardcoded white; no ground indicator existed.
  5. Jump/dodge/boost/landing cues lived in the legacy solver that RocketGPU
     bypasses; engine audio used a double-prefixed full path and 60 Hz pulse math
     on a 120 Hz tick; flip-reset asset was missing; no generic input-to-pitch/
     volume curve mapping existed.
- Options considered:
  1. Tune native RocketGPU constants or change solver geometry defaults -
     rejected because it risks the accepted 1:1 physics baseline.
  2. Rewrite presentation independently of solver state - rejected because it
     would duplicate authoritative timers/contact truth.
  3. Add presentation-only adapters/config/reducers around authoritative state,
     reuse existing assets/geometry/drawing, and make native Skyline geometry
     opt-in and explicitly experimental - chosen.
- Why this option: it preserves native solver step/constants/arena identity while
  making tuning data-only and exposing unsupported native properties honestly.
- Falsifiable check: generation 1273/1274 live journal shows camera applied with
  positional/rotational stiffness 1.0, velocity influence 0.0, surface blend 1.0,
  distance 2.2 and observed distance ~2.48 m (not minimum floor); Skyline template
  loaded for both cars; `vehicle_wheels` persisted its config; engine audio
  started through the normalized asset name.
- Rollback: restore previous camera/debug/ball config files and revert the
  presentation-only adapter/reducer/audio-map changes; no solver constants or
  reference physics presets were changed.

# Exact implementation changes

- Camera: `config/cameras/vehicle-camera.json` adds independent
  `positionalStiffness`, `rotationalStiffness`, `velocityInfluence`,
  `surfaceUpBlend`, uses `transitionSpeed`/`swivelSpeed`, restores clearance
  defaults, and keeps last-good config on invalid edit. `engine-tick-camera.cpp`
  uses interpolated chassis orientation, no velocity blend at influence 0,
  direct alignment at stiffness 1, support/world up blend, reset on vehicle
  change, and min clearance only as a floor.
- Skyline: added `config/vehicles/skyline_rl.json` preserving model scale 1.8,
  offset and rotation; selected it in `config/maps/rl_arena.json`; added
  visual wheel overrides (`visualHub/visualRadius/visualWidth/visualModel`);
  added opt-in native geometry fields and adapter mapping to RocketGPU
  `CarConfig`; reference `octane_rl` and `rl_soccar` unchanged.
- Debug: added `config/debug/rocket-league-debug.json`; `vehicle-render.cpp`
  reads it live, uses diagnostic lines/thick filled beams/origin spheres/cyan
  rays/gold hitbox, persists `vehicle_wheels`/`vehicle_debug`; `vehicle-system`
  fills effective wheel query geometry for RocketGPU for display.
- Ball: `config/effects/ball-trail.json` and map config add visual radius,
  texture/material/model fields (model/material remain limited), trail color/
  opacity and ground indicator; renderer scales sphere by visual radius without
  touching physics radius.
- Audio/effects: added `src/audio/audio-map.h/.cpp` shared curve evaluator and
  live recipe map; added `config/presentation/rocket-league-presentation.json`;
  `vehicle-system.cpp` reduces authoritative RocketGPU transitions (hands-off
  solver) and client-mirror replicated state into cues; normalizes engine sound
  path and 120 Hz pulse cadence.

# Validation and evidence

- Builds: `game-dll-20261215T033201497754Z-13d233` published generation 1273;
  `game-dll-20261215T034420465447Z-0b048e` published generation 1274 (95 s).
- Runtime: normal dev-loop run `20261215_034100` (gen 1273) and
  `20261215_034718` (gen 1274, client PID 18672, server PID 28684).
- Source evidence: `vehicle.camera.applied` line 199 in run 034100 journal has
  positional_stiffness 1.0, rotational_stiffness 1.0, velocity_influence 0.0,
  surface_up_blend 1.0, distance_m 2.2; `vehicle.camera.state` line 200 reports
  distance_m 2.479, no collision override. `vehicle.wheel.spec` line 190 reports
  template `skyline_rl`. `vehicle_wheels on` persisted
  `config/debug/rocket-league-debug.json` enabled true with gold/cyan colors.
- Limitations: native RocketGPU does not expose per-wheel hit distance,
  suspension compression, collision-shape wireframe or collision impulse; debug
  rays show effective origin/direction/reach + authoritative contact boolean,
  and audio ball impact uses speed fallback. Ball GLB model/material shader path,
  true looping voices/fades, per-wheel GLB model rendering and Lua subscription
  API remain unimplemented and are documented in
  `docs/specs/vehicles/rocket-league-presentation.md`.
