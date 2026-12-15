# RocketGPU Gate 2 verification, accepted-baseline pin, and Chronos reference package

# Task

- Task ID: work-713923c6e21d
- Owner: Newton
- Summary: Pinned the human-accepted RocketGPU commit/solver/arena/config baseline; audited the ball-snap, flipped-control and infinite-boost defects; verified Atlas's downstream fixes without changing native solver physics; added independent numerical control/boost probes, a native-state/truth exporter and truth comparator; delivered d01 segment 49 to Chronos; proved headless-worker and in-game production replay equivalence exactly; continued corpus verification.
- Status: Verification complete for the requested Gate 2 follow-up tasks; full remaining corpus and controls-only scoring remain open.
- Date, time, timezone: 2026-12-15T00:15:00+00:00
- Branch: codex/creative-studio
- Session ID: work-713923c6e21d

# Requested behavior

Preserve the human-accepted RocketGPU physics version (commit
`93fe722d176e3d02625029604d01187dc6e363c5`, RocketGPU revision
`506bb8ab02909beedaab4cf6e510e1b59254e197`) and its bit-exact regression
results. Verify the ball-snapping fix does not alter native ball physics,
audit all inputs and infinite boost numerically, deliver authentic native
recording state, controls and per-tick truth to Chronos, verify headless and
in-game replay equivalence, and continue corpus verification without tuning
the accepted solver.

# Decision record

- Problem and observed evidence:
  1. No durable machine-readable pin existed for the human-accepted version;
     GitHub `origin/codex/creative-studio` still matched local HEAD
     `93fe722d...` at verification time.
  2. Gate 2 run `20261214_230719` client journal contained 47,712
     `arena.ball.soft_correct` events: 102 `position`, 6,865
     `snap_divergence` (pre-goal), 40,745 `snap_reset` (post-goal at ~46 Hz).
     40,744/40,744 post-goal `snap_reset` events were followed by the next
     snapshot still seeing the client-local ball >1 m from the server reset
     pose: `mpProcessPhysicalEntityStatePacket` wrote the PhysicalEntity
     transform/velocity, but `stepAndSyncRocketGpu` overwrote the same entity
     from the client RocketGPU solver next tick. The client solver never
     received corrections and the second client solver also diverged from the
     server after contacts (pre-goal error up to 99.2 m).
  3. Isolated-worker numerical probes against real d01 states showed native
     RocketGPU signs: `+throttle` forward, `-throttle` reverse, `steer +1`
     positive yaw about up (MiMITA left), `pitch +1` negative about local Y
     (nose up), `yaw +1` positive about up (left), `roll +1` negative about
     local X (left), jump +up, boost +forward. MiMITA canonical semantics
     require steer/pitch/yaw/roll negation at the MiMITA->native boundary; the
     pre-fix bridge passed them unchanged.
  4. `va_infboost` only affected the MiMITA solver block while RocketGPU native
     boost still drained at 33.3/s and snapshots overwrote `boostCharge`; the
     client journal showed boost dropping 41->28->12->5 after `va_infboost 1`.
     Native RocketGPU mutator `boost_used_per_second=0` held the meter exactly
     while boost acceleration remained active.
- Options considered:
  1. Tune native ball/boost/steering solver constants to hide the visible
     defects - rejected because solver-constant-tuning breaks the accepted 1:1 physics and
     bit-exact baseline and cannot fix a two-writer transform ownership bug.
  2. Keep client prediction and only patch entity poses/velocities - rejected
     because the RocketGPU solver's authoritative entity overwrite recreates
     the divergence every tick; corrections must reach or replace the
     owning state.
  3. Fix downstream integration only (server-authoritative client mirror,
     canonical control sign conversion at one boundary, additive
     `Simulation::setInfiniteBoost` holding native `car_states.boost` at
     `boost_max`), prove with isolated probes, runtime scenario and exact
     replay equivalence - chosen because it preserves native solver physics
     and gives observability. The rejected alternative of solver tuning was
     rejected because it violates accepted physics and baseline preservation.
- Why this option: it respects the accepted solver/arena/config identities,
  fixes the actual data path/ownership boundaries, and turns each Gate 2
  report into a reproducible numerical/runtime regression check.
- Falsifiable check: accepted baseline targeted segments remain bit-exact and
  old/new worker stdout is byte-identical; numerical control/boost probes and
  the generation-1262 regression scenario pass with zero ball corrections,
  zero pose errors and zero ownership conflicts; production `loadFullState`
  replay of d01 segment 49 matches headless truth exactly.
- Rollback: revert the new verification/export scripts and terminal replay
  debug command; the `.dev` reference package and reports are disposable.
  Solver library, arena manifest and physics config were not changed.

# Exact implementation changes

## Accepted baseline

- Added `config/reference/rocketgpu-accepted-baseline.json` and
  `docs/specs/vehicles/rocketgpu-accepted-baseline.md` pinning commit
  `93fe722d...`, RocketGPU `506bb8ab...`/library `d924d66f...`, arena
  `5741b495...`, config hashes and existing bit-exact report checksums.
- Recorded acceptance and Gate 2 decisions in
  `docs/specs/vehicles/rocketgpu-backend.md`.

## Isolated worker export/truth support

- `devscripts/rocketgpu_fullstate_worker.cpp`: added optional CLI options
  `--emit-native-state` (raw `Arena::Serialize`), `--emit-production-fullstate`
  (GMIM container matching production `captureNativeState`) and `--emit-truth`
  (per-tick MiMITA-unit bodies/contacts/dodge/boost JSONL). Normal stdout is
  unchanged; old and new worker stdout for d01 s49 have identical SHA-256
  `1d574acaf5574d751191adf549ca40c1738473013031324a6707654d170c270a`.

## Chronos reference package and comparison

- Added `devscripts/rocketgpu-chronos-export.py`: builds the segment workload,
  runs the worker export options and writes manifest, native state, production
  full-state, truth and controls files.
- Added `devscripts/rocketgpu-controls-verify.py`: independent numerical
  direction and boost probes with native sign table and MiMITA expected
  semantics.
- Added `devscripts/rocketgpu-truth-compare.py`: compares actual production
  states with truth and emits `mimita.rl.divergence.v1` raw-bit events.
- Added additive debug terminal command `rl_lab_replay_equiv` in
  `src/terminal/rl-lab-commands.cpp` to load a native full-state into a
  production lab session, replay recorded controls and write actual per-tick
  MiMITA states for equivalence comparison.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `config/reference/rocketgpu-accepted-baseline.json` | absent | accepted-version pin/hashes | regression protection | delete |
| `docs/specs/vehicles/rocketgpu-accepted-baseline.md` | absent | human-readable baseline record | regression protection | delete |
| `docs/specs/vehicles/rocketgpu-backend.md` | no Gate 2 pin/fix record | baseline and Gate 2 decision log entries | durable reasoning | revert |
| `devscripts/rocketgpu_fullstate_worker.cpp` | body-only stdout worker | optional native/fullstate/truth exports | Chronos package | revert |
| `devscripts/rocketgpu-chronos-export.py` | absent | d01 segment export/package generator | Chronos integration | delete |
| `devscripts/rocketgpu-controls-verify.py` | absent | independent numerical direction/boost probes | input/boost proof | delete |
| `devscripts/rocketgpu-truth-compare.py` | absent | truth-vs-actual divergence comparator | replay equivalence | delete |
| `src/terminal/rl-lab-commands.cpp` | no replay equivalence command | additive debug `rl_lab_replay_equiv` | in-game replay proof | revert |

Uncommitted Gate 2 production fixes in `src/network/multiplayer-physical-entities.cpp`,
`src/network/server-packet-chat.cpp`, `src/rl_physics/rl_rocketgpu_simulation.cpp`,
`src/rl_physics/rl_simulation.h`, `src/vehicles/*` and `src/rl_lab/rl_lab_runtime_ui.cpp`
were authored by Atlas/Chronos in the shared tree; Newton verified them
read-only and did not modify them.

# Validation

- Source/identity: worker build request `build-request-940aa097e2d1` published
  worker key `b831c1c2419b...` (source SHA `ef09b1b949e9...`); debug command
  build request `build-request-c6f8afd4a2fb` published generation 1263
  (`build\game\generation-1263\game-g1263.dll`, SHA
  `547e1cc70c2d5c69e66b6aa89bba06e98e6570c1586d343a3612f572645eae42`).
- Bit-exact baseline: old worker `29e40d6f...` and new worker `b831c1c2...`
  both report `exact_segment=true` 6480/6480 fields for d01 s49 and s7;
  identical stdout hash for s49 `1d574a...`; accepted solver library/arena
  identities unchanged. Additional broad v3 sample segment 120:
  70 scored / 63 exact segments (90.0%), 689,318/693,756 exact fields
  (99.36%), tick-0 6426/6426 exact, 0 fields >10 mm
  (`.dev/rl-physics-gate1/rocketgpu-suite-v3-broad-sample-seg120.json`).
- Ball-snap audit evidence: `.dev/rl-physics-gate1/ball-snap-audit-20261214_230719.json`.
  Generation-1262 regression scenario run `20261215_000113`: PASS with
  client `client_role=authoritative_snapshot_mirror`, ball `serverDriven=true`,
  0 `arena.ball.soft_correct`, 0 `vehicle.pose.server_error`, 0 ownership
  conflicts; all input-direction and infinite-boost probe assertions true
  (boost held 100.0, post-disable consumption 16.650, boost values 100->83.35).
- Numerical control/boost probes: `.dev/rl-physics-gate1/rocketgpu-controls-verify.json`
  native_ok=true (throttle/reverse/steer/jump/boost/handbrake/pitch/yaw/roll
  all measured with expected signs/magnitudes; default boost drain 35.865 ->
  30.592; zero-drain boost holds 17.895 -> 17.895 while still adding +3.269
  forward velocity; restore default drains 17.895 -> 12.345). Required
  canonical mapping negation matches Atlas's `toSimulationControls` fix.
- Chronos package: `.dev/rl-physics-gate1/chronos-d01-s49/`:
  `segment49-production-fullstate.bin` SHA `103b07d2...`, raw
  `segment49-native-arena-serialize.bin` SHA `e32310e9...`,
  `segment49-truth.jsonl` 121 rows SHA `3ee8e0f9...`,
  `segment49-controls.jsonl` SHA `1a87ebba...`, manifest SHA `fea9fab4...`.
  Truth tick-1 conversion matches recording truth to <1e-6 m.
- Headless vs in-game replay equivalence: production run `20261215_000927`
  (generation 1263, `rl_lab_replay_equiv`, tick0 hash
  `e03d940f96c1f820`, final hash `c28676367a7bab0e`) loaded the GMIM full-state
  through production `loadFullState` and stepped 120 controls rows; comparison
  `devscripts/rocketgpu-truth-compare.py` reports 121 ticks, 4719/4719 fields
  exact, 0 divergences
  (`.dev/rl-physics-gate1/chronos-d01-s49/segment49-replay-equivalence-summary.json`).
- Unit contract: `python -m unittest devscripts.quality.test_rocketgpu_regressions`
  3/3 pass.

# Human acceptance

- Human Gate 2 acceptance of the pre-fix RocketGPU handling is preserved as the
  pinned baseline; post-fix runtime/visual feel acceptance has not been
  performed by Newton. The owner/human may observe the generation-1262/1263
  fixes for final UI feel confirmation.
