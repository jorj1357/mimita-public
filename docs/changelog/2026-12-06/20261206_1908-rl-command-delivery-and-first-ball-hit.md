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
  contact point z=0.535 m, position error 0.328 m.
- Contract tests: `python -m unittest
  devscripts.quality.test_dev_loop_scenario_contract -v` -> 9/9 pass.
- Codegen: `python devscripts/packet_registry_codegen.py --check` exits 0
  (packets=82).
- `changelog.py --validate` recorded after creation.

## Limits and next step

This proves the test path and measures one hit; it does not prove physics
parity. The outgoing ball speed (10.234 m/s) is above the inelastic 1-D
prediction (8.32 m/s) and the impulse is tilted up, so the next physics work is:

1. compare the contact normal/impulse with RocketSim on the same geometry;
2. add per-contact point/normal/impulse/lever-arm and
   `sleep_ticks`/`lastContactPenetration` to the box harness settle event;
3. fix the shared contact/sleep owner (`src/physics/physical-entity.cpp` is
   still owned by `payload-pose-fix`).

Do not treat the PASS as a parity verdict; it only proves the car reached the
ball and the contact events fired.
