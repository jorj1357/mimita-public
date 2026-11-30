# RockeSim 1:1 parity — handoff (2026-11-29)

## Objective

Make the Rocket League car and ball behave 1:1 with RocketSim (which is RL's
model on Bullet), then run the wall → ceiling → fall → roof → opposite-wall
loop as an acceptance test. Plan and full inventory:

- `external/rocketsim/PARITY-PLAN.md` (tracked)
- `external/rocketsim/README.mimita.md` (pin, license, location)

Reference checkout (outside the shared tree, do not build):
`C:\mimita-reference\rocketsim` @ `c2baacb8f4b441dd8505e63c2aeb5a1679b60b02`.

## State at handoff

**Published generation: 911.** The RocketSim model is live (gen 902), steering
and the car-ball pair are in (gen 905), the scripted driver now sets input
before decode and targets -Y (gen 910/911). Body restitution is 0.3. The spec
and decision log are current.

**Current first failing step:** on the gen 910 server run the driven car
repeated a ~1 s trajectory and returned to the kickoff without a logged reset
event — the client's state for that car is overwriting the server's driven
pose. The gen 911 test run was then killed around t=20 s when another agent's
payload run started, so the commands were never delivered.

**Next action:** reserve a quiet window, start gen 911 on `rl_arena`, run
`va_wall_drive 7` for 60 s, and read the server journal. If the ~1 s reset
persists, fix the server/client ownership of the driven car before anything
else.

```
Get-Content build\game\current.json | ConvertFrom-Json   # generation, changed_sources
```

**Pass 0 (arena visibility) implemented but not yet runtime-verified:**

- `src/map/map-loader-gltf-prims.cpp`: `generateBoxUVs` for GLB primitives with
  no `TEXCOORD_0`; no-material primitives use a visible fallback texture.
- `src/map/map_loader.{h,cpp}`, `map-loader-gltf-{nodes,mesh}.{cpp,h}`,
  `world-gltf-loader.cpp`: thread a `fallbackMaterial`/`fallbackTexture` from
  `loadWorldFromGLB` (`"wallv2"`) down to the primitive; `map.surface.materials`
  event with `untextured_batches`, `default_material_batches`, `materials`.
- Root cause: `rl_arena.glb` has 16 meshes with POSITION+indices only (no
  material, normals, UVs) and `assets/textures/default.png` is pure black.

**Pass 1b implemented (gen 902, run `20261129_205412`):**

- `profile.rocketsimModel` is parsed and enabled in `rl_soccar.json` and
  `rl_soccar_freeplay.json`.
- `rlParityWheels` in `src/vehicles/vehicle-system.cpp`: four raycast wheels,
  BTVehicle suspension, critical/over-damped force, compression-impulse clamp,
  COM-height lateral friction, per-wheel tangent drive, sticky without the
  speed gate. The legacy drive/attitude/settle/assist paths are gated off.
- Exact Octane template in `config/vehicles/octane_rl.json`.
- 120 Hz wheel substep (two evaluations per 60 Hz tick).
- Measured: server rests at z 0.19 asleep (no pogo); wall climb to the ceiling
  z 20.46 with 49 ceiling samples and 0 penetration/out_of_world, no assist;
  2.92 m drop lands with no bounce; roof boost moves the car.
- Still open: server-authoritative wall/loop proof, roof-to-wall leg, ceiling
  fall/land cycle, contact pair matrix, ball parity.
- `va_wall_drive [off] [seed]` added (client forwards to the server handler,
  which starts `setVehicleWallRun` on the seated server car and fills boost).
  Use it with `va_wall_drive 7`, then read the server journal for
  `vehicle.wall_drive.server`, zmax, ceiling samples and climb speed.
- The 120 Hz substep is documented as an approved exception in
  `docs/architecture/collision/collision.md`.
- Build 903 (the command + doc) was blocked behind a shared 657-source,
  1-job rebuild with 633 MB free RAM. If 903 did not publish, re-request after
  the host frees memory.
- Also queued (build 904): `va_ball_reset` (server calls `ArenaBall::reset`),
  predictive `va_ball_pass` (0.45 s lead, speed from distance + car speed), and
  the RocketSim once-per-two-ticks guard on the car-to-ball extra impulse.
- After 904: run `va_ball_reset` and a moving `va_ball_pass` (drive forward,
  press the pass) and check `arena.ball.reset` / `arena.ball.pass` fields.
- Server wall drive gen 904 (`va_wall_drive 7`) reached the server but the car
  stayed on the floor: **steering was the first failing step** because the
  legacy yaw block is inside the disabled attitude lock. Builds 905/906 add
  the RocketSim front-wheel steer-angle curve + COM friction yaw, the car-ball
  pair (2.0 / 0), and car angular before/after in `arena.ball.contact`.
- Re-run `va_wall_drive 7` after 905/906; if it turns and climbs, the next
  expected failure is the roof-to-wall leg.
- Gen 905 contained the steering curve and car-ball pair (confirmed by DLL
  strings), but the server wall drive still drove straight with y=0: the
  scripted driver set `pendingInput` **after** the force layers, and the
  network write erased it before the next decode. The fix moves
  `tickVehicleWallRun` before input decode; it is in the working tree and waits
  for a published build (906 failed on another agent's transient duplicate
  `copyName`; 909 is a full rebuild by another agent).
- Governance gates satisfied: `docs/specs/vehicles/rocketsim-parity.md` now has
  the evidence contract (good/bad events, accuracy indicators), ordering,
  failure modes, budgets, acceptance, history, review checklist, migration
  phases and the user's Decision log. `vehicles.md`, `vehicle-arena.md` and
  `docs/ROUTER.md` point to it.
- Next after a successful build: `va_wall_drive 7`, `va_ball_reset`, a moving
  `va_ball_pass`, then the loop. Ball spin/rest stay open (documented conflict);
  wheel/corner hit strength needs wheel colliders or a near-wheel contact test.
- Gen 910 server loop attempt (`20261129_230828`): steering now works
  (`steer_input=1`, yaw changes), but the driver targeted +Y while the template
  sign turns positive steer toward -Y; the driver target is changed to -Y. The
  server state also repeated a ~1 s trajectory and returned to the kickoff
  without a logged reset event; that is the current first failing step and
  needs a focused journal/instance check. No wall/ceiling/roof samples yet.
- Gen 911 published the driver target fix (-Y). A 911 run (`20261129_231300`)
  had its client/server exit around t=20 s while another agent's run
  (`20261129_231318`, payload) started; the commands were never delivered and
  the car stayed asleep. Concurrent agents' test runs are stopping each other
  on the shared loop. Reserve a quiet window before the next 60 s loop test.
- Specs now reflect the user's final rulings: RocketSim base + Fun Tweaks,
  0.3 restitution with a 5 cm rebound bound, physical ball spin, wheel
  colliders required, roof-first climb must emerge with no rule, 60 s / >=2
  loop proof, ±10 deg / 300-900 tick turn. Body restitution config is 0.3;
  wheel colliders are still disabled and need a hub-vs-wheel-centre placement
  fix before enabling.

**Pass 1 earlier staging notes:**

- `src/vehicles/rl-constants.h` added: exact RocketSim SI constants, Octane
  `CarConfig`, BTVehicle suspension, boost, jump/flip, air torque, sticky,
  auto-roll/flip, pair matrix, curves, provenance tags. Not consumed yet.

**Reference tree lesson:** do not place the RocketSim/Bullet checkout under
`external/`. The build source scanner enumerated every `.cpp` there and a
shared build tried to compile 657 TUs and timed out at 1080 s. The checkout is
now `C:\mimita-reference\rocketsim`; only the two docs are in the repo.

## Next steps (in order)

1. **Quiet-window server run.** Start gen 911 on `rl_arena`, run
   `va_wall_drive 7` for 60 s, then `va_wall_drive off`. Read the **server**
   journal, not the client mirror: `vehicle.wall_drive.server`, zmax, wall and
   ceiling samples, `vehicle.rest`, `vehicle.penetration`,
   `vehicle.out_of_world`, `vehicle.jitter`.
2. **Fix the ~1 s reset if it persists.** Gen 910 showed the driven server car
   returning to the kickoff about once per second with no logged reset. That is
   the first failing step. Check whether the client's state for that car
   overwrites the server pose (test car vs client local car ownership) before
   touching physics.
3. **Prove the loop legs in order:** wall climb → ceiling on wheels → natural
   fall → roof landing → boost roof-down → roof-first wall climb → ceiling.
   Record the first leg that fails. The roof-first climb must **emerge with no
   dedicated rule**; if it cannot, the spec is wrong and must be amended.
4. **Landing with 0.3 restitution.** The template is now 0.3. Add/verify
   `vehicle.bounce` and require rebound apex ≤ 0.05 m; tune damping, not
   restitution.
5. **Wheel colliders.** Required for emergent wheel/face/corner hit strength.
   The current sphere is built at `wheel.hub`; place it at the wheel rest centre
   (`hub + suspensionAxis * restLength`) and test rest, landing and ball hits
   before enabling in the template.
6. **Ball commands.** `va_ball_reset` and the predictive `va_ball_pass` are in
   the tree. Test them on the same quiet run; check `arena.ball.reset` and
   `arena.ball.pass` (lead, speed, target). Ghost ball and flip-reset VFX are
   still open.
7. **Parity harness / Bullet gate.** Compare the canonical scenarios with
   recorded RocketSim values. Agents cannot compile RocketSim outside the root
   dev-loop; use recorded reference values or a human-provided binary. If
   contact divergence remains, the prebuilt Bullet island is the next step.
8. **Presentation:** km/h HUD on in RL modes, engine pitch by speed, supersonic
   VFX, flip-reset turquoise sphere + sound.

## Open conflicts (do not guess)

- Ball spin cap: RocketSim `6 rad/s`; our code `66 rad/s`; a 30 m/s rolling ball
  needs ~33. Verify before choosing.
- Car angular clamp: RocketSim `5.5 rad/s`; our 360° dodge needs ~9.7 rad/s.
- No side rest (user) vs RocketSim allowing it at zero input.
- Dodge cancel latch (user) is a deliberate deviation.
- Roof-first opposite wall: measure emergent before adding a rule.

## Build/friction notes

- Pass 0 build note `93d40f63c18f`; request `build-request-b605adad30f9`
  (superseded/stale plumbing; the batch ran via `--request game-dll`).
- The first Pass 0 attempt compiled the reference tree and failed at 1080 s.
  Do not keep third-party source in `external/`.
- While this session was in progress another agent committed the shared dirty
  tree as `64d53b22`. That commit already contains the Pass 0 map/render edits
  and `src/vehicles/rl-constants.h`; do not revert that commit for these files.
- At handoff the shared build was still `stop_requested`/building and the
  published generation was 894, so generation 896 is unverified.
- Peers active during the build: `payload-contest-tech`,
  `rpg-data-saving-implementation`; asks were sent.
- Live runs at handoff: `20261129_190732`, `20261129_193819` (Goblin Test).
  Not owned by this task; preserve.
