# Arena boost pad spheres, world timers, visible car, one chassis contact response

- Timestamp: `2026-11-28T21:35:00Z`
- Agent: `rocket-pads-timer-collision`
- Issues: `issue-e5a086b0a441`
- Result: arena pads render as spheres (no text), deplete grey with a
  world-anchored countdown, pickup follows the visible sphere, the seated car
  camera is always third person, and the chassis has one contact position
  owner.

## User request

- `arena_boost_pad` must be replaced with no text, just an existing sphere that
  is yellow; driving over it turns it grey and shows a seconds world-space timer
  until it regenerates.
- Small pads are small yellow spheres (0.5 m radius); full pads are bigger
  (1.0 m radius agreed, 2 m across).
- The car must be visible; find why it is invisible and stop it.
- Do not duplicate collision code: one working collision implementation that
  everything else uses.

## Changes

### Pads and timer

- `src/vehicles/vehicle-boost-pads.h` (new): one owner for the visible radius
  (`boostPadVisualRadius`: small 0.5 m, big 1.0 m) and the client countdown
  (`arenaBoostPadRemainingSeconds`).
- `src/vehicles/vehicle-render.cpp`: deleted the `EffectPartSystem::spawnCustom`
  pad effect (the source of the `arena_boost_pad` billboard text and the 180 ms
  respawn flicker). Each pad is now one `DebugVis::drawFilledSphere`, yellow
  when collectible and grey when depleted, resting on the floor.
- `src/vehicles/vehicle-hud.cpp`: the countdown is projected above the sphere
  (`2 * visualRadius + 0.6`) and reads the shared local countdown.
- `src/network/schema/packet-vehicle.h`: `BoostPadStatePacket` grew from 24 to
  64 entries. arena2 authors 34 pads, so ten pads previously never reported a
  depleted state.
- `src/network/vehicle-networking.cpp`: pickup distance is the visible radius
  plus 0.6 m instead of the authored `radius + 1.5`; the client subtracts local
  elapsed time from the last 10 Hz packet value so the display is monotonic; a
  bounded `arena.boostpad.state` transition sample proves the depleted state.
- `src/vehicles/vehicle-system.cpp`: removed the `billboardText` label from the
  boost trail and vehicle feedback bursts (they were also text).

### Car visibility

- `src/engine/engine-tick-camera.cpp`: a seated vehicle camera is always third
  person. A first-person seat camera sits inside the chassis box, where
  backface culling hides the whole car.
- `src/vehicles/vehicle-render.cpp`: bounded 1 Hz `vehicle.render.local`
  sample (entity found, `renderEnabled`, presentation, half extents, triangle
  count, `thirdPerson`, render/camera position and distance).

### One chassis contact response

- `src/vehicles/vehicle-system.cpp`: deleted the per-vehicle
  `lastContactPenetration` transform push.
- `src/physics/physical-entity.cpp`: the shared entity contact loop now applies
  the residual penetration lift for a vehicle chassis (server persistence id or
  client-predicted), along the real contact normal, after
  `solveBatchedCorrection`/`solveEntityWorldContacts`. There is one correction
  implementation, in the shared owner.

### Build repairs (other agent's inactive change)

- `src/duel/duel-queue.h`: `endPolling()` made public for
  `shutdownWholeGameEntry()`.
- `src/entities/player-avatar-animations.cpp` and
  `src/combat/weapon-json-config.cpp`: moved the watcher shutdown definitions
  outside their anonymous namespaces so the whole-game link sees them.

## Evidence

- Generation 834, isolated run `20261128_212813`, mode
  `vehicle_freeplay`, map `arena2`, DLL `build/game/generation-834/game-g834.dll`.
- Server `arena.boostpad.collected`: `pad_small_0`, kind `small`, at 21:28:30.
- Client `arena.boostpad.state`: pad index 6, `remaining_seconds 4.00`; this is
  the state that draws the grey sphere and starts the countdown.
- Client `vehicle.entered 1`, `vehicle.prediction.enabled 1`, and 25
  `vehicle.render.local` samples: `entity_found true`,
  `render_enabled true`, `local_triangles 12`, `third_person true`,
  camera distance 2.49 m.
- Server `vehicle.penetration 0`, `vehicle.out_of_world 0`.
- Generation 833, run `20261128_211911` (same slice before the final
  `clientPredicted` gate): two small pad pickups, client depleted state for
  indices 6 and 14, `vehicle.penetration 0`, two landings with `wheel_mask 15`,
  `up_dot 1.0`, `max_penetration 0`, and `third_person true` at 2.47 m.
- Intermediate generation 831 run `20261128_210744` logged 87
  `vehicle.penetration` samples (8-19 cm) after the per-vehicle push was
  removed. That is the regression the shared lift fixes; prior runs logged 0.
- Builds: gen 833 (`build-request-f1183e15de17`, 129.8 s, jobs 2, min free RAM
  19 MB), gen 834 (`build-request-0b75c3a2869b`, 114.7 s, jobs 1). Gen 830
  failed at link on the two watcher symbols; gen 831/832 published after the
  repair. Postmortem read each time; largest cause was host resource pressure
  and compile time.

## Not proven in this slice

- A big-pad pickup was not driven (the 34-pad state path and the radius helper
  are shared; only the small pickup was measured).
- A human visual glance at the yellow/grey spheres and the countdown.
- Continuous wall/ceiling smoothness and the 2 m bounce regression scenario.
- The countdown was not sampled at two wall-clock instants; local decay is
  source-level (packet value minus elapsed) plus the one transition sample.
