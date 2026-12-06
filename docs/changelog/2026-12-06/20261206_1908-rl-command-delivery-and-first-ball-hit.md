# RL command delivery proven and first held-input ball hit

## Task and session

- Agent: `rl-physics-evidence`
- Session: `ses_db3528a36ffemgGmU9YaZBR2aU` (continuation of the RL physics evidence slice)
- Date/time: 2026-12-06T19:08Z
- Branch: `codex/creative-studio`
- Base commit: `00d731575221effe0cfd1f3b83ca7d8367f6f69f`
- Final commit: not committed by this activation
- Issue: `issue-9a83c12db29a`, `issue-209f91471708`

## Request and changes

The slice's contract was to prove the isolated RL command path before trusting any
physics result, then reach a real car-to-ball contact on `rl_arena`.

- `src/engine/whole-game-entry.cpp`: the `R-RL-SCENARIO-01` game-owned-frame
  command reader was published in generation 1071 (verified by the
  `dev-loop.command.delivered` event, not by `changed_sources`).
- `src/audio/music-manager.cpp`: repaired another agent's compile error
  (`mConfigPath.string()` on a `std::string`) to restore a buildable shared
  tree. The owner was notified and asked to adopt the current content.
- `config/hot-reload/packet-ledger.json`: regenerated after a stale-ledger
  codegen preflight aborted a queued build after 2.2 s.
- `devscripts/scenarios/rocket_ball_hit_v1.json`: the throttle step now
  re-issues `vehicle_input` every 1.5 s (`drive_1`..`drive_5`) instead of one
  7 s command.
- `docs/handoffs/2026-12-06-rl-physics-evidence-driven-handoff.md`: execution
  state, command-delivery proof, ball-hit numbers, and remaining ownership.
- `issue-209f91471708`: new build-friction issue for the stale generated
  ledger abort.

No physics behavior was changed.

## Decision record

- **Problem/evidence:** In run `20261206_185745` the command reader delivered
  all three commands (`dev-loop.command.delivered`), but `arena.ball.contact`
  was zero. The server journal showed the car accelerating only to 9.47 m/s
  and stopping at x=-26.2, about 26 m short of the ball at x=0. The throttle
  returned to 0 after roughly 1 s. `VehicleSystem::setInput`
  (`src/vehicles/vehicle-system.cpp:1300-1308`) sets
  `inputOverrideTicks=120`, so one injected input is a ~2 s poke before the
  local driver input (zero) resumes.
- **Options considered:**
  1. Extend `inputOverrideTicks` or make injected input persistent; rejected
     because that changes gameplay input behavior for everyone to serve a test.
  2. Add a new game command that holds input; rejected because it adds a second
     command surface when the existing one is proven.
  3. Re-issue the existing `vehicle_input` command from the scenario every
     1.5 s while the drive is intended; chosen because it exercises the proven
     production command path and changes only the test scenario.
- **Chosen option:** held input is expressed as repeated scenario commands, not
  as a game-side override change.
- **Why:** It keeps the physics and the input owner unchanged, makes the test
  honest about the 2 s poke semantics, and lets the same pattern be applied to
  the other command-driven scenarios.
- **Falsifiable check:** before the change the car stopped 26 m short with
  throttle 0 and no contact; after the change run `20261206_190537` passes
  `rocket_ball_hit_v1` with `arena.ball.contact` and
  `arena.ball.extra_impulse`, and the car reaches the ball.

## Validation

- Build evidence: generation 1071 published; `game-g1071.dll` contains the
  command-reader string and `MIMITA_GAME_AGENT_COMMAND_FILE`.
- Runtime evidence: `logs/2026-12-06/20261206_185745/client-01/events.jsonl`
  has three `dev-loop.command.delivered` rows from
  `executeAgentCommandFile`, `source=game_command_file`.
- First held-input hit: `logs/2026-12-06/20261206_190537` passes 4/4
  (`rocket_ball_hit_v1`, `rl_arena`, generation 1071). Durable extract:
  `logs/2026-12-06/20261206_190537/ball-hit-summary.json`. First contact:
  car 9.710 m/s, ball 0 -> 10.234 m/s, normal `[0.893, 0.000, 0.451]`,
  contact point z=0.535 m, position error 0.328 m. The event source is
  `client_request` (request tick 1137, server tick 1672, delta 535), so this
  outgoing velocity is the client's predicted contact response, not an
  independent server impulse; a clean parity comparison must use the
  `physical_entity` contacts at ticks 2237/2328/2346 or a server-driven body.
- Contract tests: `python -m unittest
  devscripts.quality.test_dev_loop_scenario_contract -v` -> 9/9 pass.
- Codegen: `python devscripts/packet_registry_codegen.py --check` exits 0
  (packets=82).
- `changelog.py --validate` recorded after creation.

## Limits and next step

This proves the test path and measures one hit; it does not prove physics
parity. The outgoing ball speed (10.234 m/s) is above the inelastic 1-D
prediction (8.32 m/s), but the extra impulse is an intended RocketSim mechanic
(Ball.cpp:262-287, RLConst.h:135-139), so that is not by itself a divergence.
The impulse is tilted up and the client/server ownership differs, so the next
physics work is:

1. compare the contact normal/impulse with RocketSim on the same geometry;
2. add per-contact point/normal/impulse/lever-arm and
   `sleep_ticks`/`lastContactPenetration` to the box harness settle event;
3. fix the shared contact/sleep owner (`src/physics/physical-entity.cpp` is
   still owned by `payload-pose-fix`).

Do not treat the PASS as a parity verdict; it only proves the car reached the
ball and the contact events fired.

## Follow-up 2026-12-06 20:45Z — box settling solved with two general solver rules

### Changes

- `src/physics/physical-entity.cpp`, `appendBoxTriangleManifold`: when the SAT
  axis is the triangle normal, each clipped point is tested against the
  triangle plane; points above the plane are dropped and each kept point uses
  its own penetration instead of the SAT minimum.
- `src/physics/physical-entity.cpp`, entity-vs-world correction:
  `correctionSlop = 0` for all dynamic entities (was `0.01` for non-spheres).
- `src/physics/physical-entity.cpp`: `physics.rigidbody.settle` rows now carry
  `sleep_ticks`, `sleep_required_ticks`, `last_contact_penetration_m`,
  linear/angular speed; `physics.rigidbody.settle.contact` emits the solver's
  per-cluster point/lever arm/normal/impulse/`r×J` for `rigid-settle-*` bodies.
- `devscripts/scenarios/rocket_rigidbody_settle_v1.json` and
  `..._perturbed_v1.json`: friction `0.6` -> `0.3` (RocketSim car-world,
  `RLConst.h:37`).
- `src/vehicles/vehicle-system.cpp`: the fuzz probe sets
  `sFuzzAirTicks=0` on a fresh wheel contact.

### Decision record

- **Problem/evidence:** gen 1076 at friction 0.3 kept the 44° box on its edge.
  `physics.rigidbody.settle.contact` showed four floor-normal points at tick
  60, two at z=-0.005 and two at z=+1.247; the upper pair received 14.98/14.30
  N·s though they were 1.25 m above the floor. After filtering them (gen 1077)
  the box landed flat but never slept: the flat control hovered ~5 mm, fell for
  ~14 fixed steps and hit -0.583 m/s, resetting `sleepTicks` (run
  `20261206_202229`).
- **Options considered:**
  1. Add an edge-righting force or velocity kill; rejected because the creator
     explicitly asked for minimal special cases and the body should tip under
     gravity/friction.
  2. Lower friction until the box tips; rejected as the only fix because it
     would hide the fake manifold instead of correcting it.
  3. Fix the manifold per-point plane test and make dynamic contact correction
     exact; chosen because both are general geometry/integration rules.
- **Chosen option:** keep only real contact points, use exact contact, and
  keep Coulomb friction/materials as the only stability source.
- **Why:** the fake upper points created a wide support base no real box has;
  the 10 mm lift created a hover/fall cycle that no sleeping body can pass.
  Neither change is car-specific or edge-specific.
- **Falsifiable check:** `rocket_rigidbody_settle_perturbed_v1` completes with
  `both_sleeping=true` and `both_face_supported=true` at friction 0.3; the
  contact rows at tick 60 are four real floor points (z≈0), not two at
  z=+1.247; `rocket_rigidbody_settle_v1` also passes.

### Validation

- `rocket_rigidbody_settle_perturbed_v1`, gen 1078, run `20261206_202846`:
  PASS, complete at tick 90, both sleeping and face-supported; edge rests at
  z=0.2525, flat at z=0.25.
- `rocket_rigidbody_settle_v1`, gen 1078, run `20261206_202927`: PASS.
- `rocket_settle_fuzz_v1`, gen 1078, run `20261206_203006`: 28 kicks, 0
  side/tilted/nose/tail rests, 0 upright partial rests; 2 timeouts (baseline
  19). The two timeouts are the probe applying air control after a four-wheel
  landing; the probe fix is build `build-request-fc2d5bbf547f`.
- No physics behavior change was made to the vehicle suspension, wheel
  pushback, friction, or input paths.

### Limits

Generation 1081 (run `20261206_205911`) is the probe-boundary retest: 2
timeouts and one non-upright rest. The single rest is a **flat side**
(`settled_up_dot=0.022`, `wheel_mask=0`, `last_contacted_world=true`,
position z=0.434); there are zero edge/corner rests in the `0.2..0.9` up-dot
band. A flat side is physically stable for a car-shaped body; the creator's
reported failure is the edge/corner pose (~0.7 up-dot), not a flat side. The
scenario currently lumps both into `side_rests`/`tilted_rests`, so it still
reports FAIL. Whether a flat-side rest is acceptable is a spec/acceptance
decision, not a solver defect; do not add an auto-righting special case
without that decision.

The ball hit remains a `client_request` measurement. These solver changes
affect all dynamic entities, so the wider RL baseline (goal curve,
wall/ceiling, ball hit) must be re-run before claiming no regression.
