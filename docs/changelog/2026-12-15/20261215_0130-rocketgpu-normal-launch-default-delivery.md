# RocketGPU normal dev-loop launch default delivery and hot-swap restore

# Task

- Task ID: issue-30da01e20757
- Session ID: work-713923c6e21d-delivery
- Owner: Newton (with Atlas: delivery regression test and server hot-swap restore)
- Focus: Make normal dev-loop Rocket League launch select RocketGPU by default on client and server; add and pass the normal-launch delivery regression.
- Summary: Fixed default backend selection for RL profiles without environment overrides, added complete client/server backend identity and visible failure events, restored retained-server vehicle runtime/authored car/arena ball after game-generation hot swap, extended `check-dashboard-launch.py` with the delivery regression contract, documented the rule/spec, and proved the normal dashboard launch on published generation 1268.
- Status: Runtime-proven on generation 1268 with normal dashboard `build-or-launch` path and no backend env override; human visual/feel acceptance remains separate.
- Date, time, timezone: 2026-12-15T01:30:00+00:00
- Branch: codex/creative-studio
- Base commit: 93fe722d176e3d02625029604d01187dc6e363c5
- Final commit: uncommitted shared-checkout changes

# Pre-existing changes

- Shared checkout contains unrelated uncommitted changes from prior/other agents
  (`devscripts/rocketgpu_fullstate_worker.cpp`, `docs/specs/tas/rocketgpu-physics-lab.md`,
  `src/rl_physics/*`, prior Gate 2 fixes in `src/network/multiplayer-physical-entities.cpp`
  and `src/vehicles/rocketsim-backend.h`, Chronos/Atlas reports/changelogs). They
  were preserved and not claimed as new work here.
- Prior Newton Gate 2 changelog `20261215_0015-rocketgpu-gate2-verification-and-reference-package.md`
  remains the record for the accepted-baseline pin and verification package.

# Requested behavior

Normal dev-loop launch → Rocket League mode → RocketGPU physics by default,
with no environment override or special test configuration. Preserve MiMITA and
RocketSim as explicit debugging backends; fail visibly and never silently fall
back to old physics on RocketGPU initialization failure. Add a regression test
through the same normal dev-loop path the human uses proving the published
generation, default client/server RocketGPU selection, matching client/server
backend identity and accepted solver/arena hashes, no fallback, and all three
Gate 2 gameplay fixes. Do not change physics constants or accepted baseline.

# Decision record

## Change: default Rocket League backend selection and delivery regression

- Problem and observed evidence: Human normal launch run `20261215_005000`
  loaded published `game-g1263.dll` but selected `backend=mimita` on client and
  server with no `MIMITA_RL_PHYSICS_BACKEND`; agent runs had used the env
  override. Normal rerun `20261215_011108` on gen1266 selected client
  `rocketgpu/default` but had no vehicle/prediction/ball evidence because the
  retained server PID 20224 had zero vehicle events and no `arena.ball.spawned`
  since its 19:23 startup: every generation swap reset new-DLL
  `VehicleSystem::mServerProcess=false` and `PhysicalEntitySystem` state, so
  `serverTickVehicles` returned at line 1423 before config load/fixed-tick
  registration/authored vehicle spawn/arena ball restore/backend selection.
- Options considered:
  1. Require `MIMITA_RL_PHYSICS_BACKEND=rocketgpu` for normal launches or have
     the regression test set it - rejected because requiring an override would
     still leave the human on old physics and would not exercise the human path.
  2. Silently fall back to MiMITA when RocketGPU fails or rely on the client
     local solver - rejected because fallback hides initialization failures and
     recreates the two-writer/duplicate-prediction defect.
  3. Tune RocketGPU solver or arena constants to mask downstream issues -
     rejected because tuning violates the human-accepted baseline and bit-exact
     contract.
  4. Default RL profiles to RocketGPU when the env override is unset, log full
     client/server identity and visible `fallback=false` failures, restore
     server vehicle runtime/ball on generation swap, and extend the normal
     dashboard launch check - chosen.
- Why this option: It fixes the actual delivery path (including the retained
  hot-swapped server) while preserving the accepted solver/arena/config
  baseline and retaining explicit debug overrides.
- Falsifiable check: Normal dashboard `build-or-launch` with
  `MIMITA_RL_PHYSICS_BACKEND` unset (check fails immediately if set) on
  published generation 1268 passes with client/server `backend=rocketgpu`,
  `selection_source=default`, `explicit_override=false`, matching accepted
  hashes, zero fallback/failure events, client mirror prediction disabled,
  client ball `serverDriven=true`, zero `arena.ball.soft_correct`, server
  authored cars/ball restored, and `rl_regression_probe` all true.
- Rollback: revert `src/vehicles/rl-physics-owner.h`,
  `src/vehicles/rocketsim-backend.cpp`, `src/vehicles/vehicle-system.cpp`,
  `src/network/vehicle-networking.cpp`, and the
  `devscripts/check-dashboard-launch.py` + quality-test additions; delete the
  new spec/evidence/issue/changelog docs. No solver library, arena manifest, or
  physics config was modified.

# Specification alignment

- Current specification paths: `docs/specs/vehicles/rocketgpu-backend.md`
  (`R-RL-BACKEND-DEFAULT-01`, evidence contract), and
  `docs/specs/vehicles/rocketgpu-accepted-baseline.md`.
- Exact requirements: RL profiles default to RocketGPU without env; explicit
  env remains debug-only; unknown/init/ownership failures visible with
  `fallback=false`; client/server identities match accepted baseline; retained
  server hot swap restores vehicle runtime and authored entities.
- Why the change follows the specification: Default selection, identity
  logging, failure visibility, server hot-swap rehydration, and the delivery
  regression are the implementation and falsifiable event contract of
  `R-RL-BACKEND-DEFAULT-01`.
- Conflicts or decisions: No accepted solver/arena/config hash changed; normal
  launch reuse of a retained server remains supported and is now rehydrated.

# Exact implementation changes

- `src/vehicles/rl-physics-owner.h` / `src/vehicles/rocketsim-backend.cpp`:
  added `requestedRlPhysicsBackend(bool)` and `rocketGpuBackendRequested()`;
  default `rocketgpu` for `rl_soccar_freeplay`/`rl_soccar` (and pre-profile
  `rl_arena` map context when profile is empty); explicit non-empty
  `MIMITA_RL_PHYSICS_BACKEND` still overrides for debugging.
- `src/vehicles/vehicle-system.cpp`: selected default via requested backend,
  logged `selection_source`/`explicit_override` and full identity on both
  server and client mirror, emitted visible `init_failed`/`failed`/
  `ownership_conflict` with `fallback=false`, deduplicated failure logs, and
  kept client mirror selection/early seat handling.
- `src/network/vehicle-networking.cpp` (Atlas; see Atlas changelog
  `20261215_0128-normal-launch-rocketgpu-regression-and-hotswap-restore.md`): on a new generation where
  `VehicleSystem::isServerProcess()` reset false, restore server process role,
  load vehicle config/profile registries, register the fixed-tick callback, and
  restore authored arena ball via `ArenaBall::spawnFromMap` so authored cars,
  ball, and backend selection run on a retained server after hot swap.
- `devscripts/check-dashboard-launch.py` and
  `devscripts/quality/test_check_dashboard_launch.py` (Atlas; see
  `docs/changelog/2026-12-15/20261215_0128-normal-launch-rocketgpu-regression-and-hotswap-restore.md`): extended the normal
  dashboard launch check to require published/generation identity, default
  client/server RocketGPU selection, accepted identity/hash match, no failure
  events, client mirror/ball/soft-correct evidence, and gameplay probe fields;
  refuses to run when `MIMITA_RL_PHYSICS_BACKEND` is set; added 15 unit tests
  (29 total passing).
- `docs/specs/vehicles/rocketgpu-backend.md`: added
  `R-RL-BACKEND-DEFAULT-01`, evidence-contract rows, and decision log entry.
- `docs/evidence/20261215-rocketgpu-normal-launch-delivery.md`: persisted raw
  launch-check output and journal evidence.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/vehicles/rl-physics-owner.h` | only ownership query | backend default request declarations | single backend-selection owner | revert |
| `src/vehicles/rocketsim-backend.cpp` | env-only/explicit selection | default `rocketgpu` for RL profiles plus map pre-profile fallback; explicit override preserved | deliver human default path | revert |
| `src/vehicles/vehicle-system.cpp` | default MiMITA; incomplete identity; silent fallback paths | default selection, full identity logs, visible fail-closed events | prove/diagnose backend and never fallback silently | revert |
| `src/network/vehicle-networking.cpp` | new generation early-returned with no vehicles/ball | restores server vehicle runtime and authored ball after hot swap | retained server must run published generation | revert |
| `devscripts/check-dashboard-launch.py` | launch-only check | normal-launch RocketGPU delivery regression | prevent delivery regressions | revert |
| `devscripts/quality/test_check_dashboard_launch.py` | launch-only contract tests | 29 tests including delivery checks | test regression contract | revert |
| `docs/specs/vehicles/rocketgpu-backend.md` | no default-delivery rule | `R-RL-BACKEND-DEFAULT-01` rule, contract, decision | durable behavior contract | revert |
| `docs/evidence/20261215-rocketgpu-normal-launch-delivery.md` | absent | raw delivery evidence | durable proof | delete |
| `docs/issues/bug/20261215-normal-dev-loop-launch-delivered-old-mimita-phys-issue-30da01e20757.md` | absent | issue record | preserve human report | delete |

# Contract / ABI changes

- Contract: new spec rule `R-RL-BACKEND-DEFAULT-01`; selection events add
  `selection_source`, `explicit_override`, and full backend identity fields;
  normal launch check now requires the delivery contract.
- Version bump: none.
- Compatibility: explicit `mimita`/`rocketsim`/`rocketgpu` env overrides remain;
  no packet ABI or solver ABI change.
- Reverse: revert source/docs; existing event consumers tolerate additive JSON
  fields.

# State / schema changes

- Domain: none; runtime selection/failure events are additive JSON fields only.
- Old schema: n/a. New schema: n/a. Migration: none. Reverse: n/a.

# Deleted paths

- None.

# Diagnostics

- Owner/category: Physics (`vehicle.physics.backend.selected`,
  `vehicle.physics.backend.failed`, `init_failed`, `ownership_conflict`),
  Network (`vehicle.server.runtime_restored`, `vehicle.prediction.disabled`,
  `arena.ball.spawned`).
- Output: full identity hashes, selection source, explicit override flag,
  `fallback=false` on failures, server runtime restore/config flag.
- Rate limiting: failure events deduplicated by failure key; no new per-tick
  logs beyond existing bounded paths.
- Failure reason: unknown backend, RocketGPU initialize/identity validation, or
  ownership failure leaves entities frozen and visible in journal.

# Validation

- Build: generation 1268 published from request `build-request-fe1a295098f0`
  (attempt `game-dll-20261215T012221696772Z-f54146`), `build/game/current.json`
  DLL `build\game\generation-1268\game-g1268.dll`, SHA-256
  `8a89d526822456da846a1df377a2a2ab6d1494f16aeebeb7f5277c341c215409`;
  generation 1266 published prior backend-selection change from request
  `build-request-35b931d7abfd`. Notes: 1268 carries note `87dcac21d21f`;
  1266 postmortem has `why_missing=true` because note `6f1c021cc71b` was
  consumed by concurrent Chronos generation 1265 (already tracked by
  `issue-531c4ea6bf3b`).
- Unit tests: `python -m unittest devscripts.quality.test_check_dashboard_launch -v`
  29/29 pass; `python -m unittest devscripts.quality.test_rocketgpu_regressions`
  prior baseline 3/3 pass (see prior changelog).
- Runtime: normal dashboard `build-or-launch` via
  `python devscripts/check-dashboard-launch.py --force --json` with
  `MIMITA_RL_PHYSICS_BACKEND` unset passed, request
  `dashboard-check-1d0bcbb666`, launch `2026-12-15T01:24:30.635Z`, run
  `20261215_012430`: published/client/server generation 1268, client and server
  `backend=rocketgpu` `selection_source=default`, `explicit_override=false`,
  accepted solver/arena hashes match, `ball_server_driven=true`,
  `soft_correct_count=0`, `gameplay_probe_ok=true`, `passed=true`.
- Server journal evidence: generation 1268 `new_init`, runtime restored,
  blue/orange cars spawned, arena ball spawned, server backend selected
  `rocketgpu/default`, auto-seat of player 4, hotness generation 1268,
  zero backend failure events. Client journal evidence: mirror selected with
  full identity, prediction disabled at 01:24:37.836Z, 501 `arena.ball.state`
  samples `serverDriven=true`, 0 `arena.ball.soft_correct`, regression probe
  28/28 input + 2/2 boost pass.
- Output files: `docs/evidence/20261215-rocketgpu-normal-launch-delivery.md`;
  journals `logs/2026-12-15/20261215_012430/client-01/events.jsonl` and
  `logs/2026-12-14/20261214_192338/server-01/events.jsonl`.

# Measured evidence

- Before: normal launch run `20261215_005000` client selected `mimita`
  (generation 1263, no env override); run `20261215_011108` on retained server
  had zero vehicle/arena-ball events and no client vehicle/prediction/ball
  state.
- After: run `20261215_012430`, generation 1268, client/server
  `backend=rocketgpu`, `selection_source=default`, full accepted identity match,
  client 501 ball states `serverDriven=true`, 0 soft corrections, 28/28 input
  and 2/2 boost probe cases, server cars and ball restored/spawned.
- Timestamps: server hot-swap/restore 01:23:03Z; normal launch client start
  01:24:30.635Z; client selection 01:24:38.013Z; probe pass 01:24:43.335Z.
- Network/physics measurements: client snapshots 4 at check completion;
  retained server PID 20224 alive; no failure events after generation 1268.

# Regression review

- Regression entry appended: no new confirmed regression record needed for the
  fix; the original delivery defect and hot-swap recurrence are tracked in
  `issue-30da01e20757` and `issue-baec8078b934`. Existing
  `issue-fca5eb0988fd` received an unrelated occurrence from launch attempt
  `20261215_012352` (stray runtime client reconciliation).
- Why this is or is not a confirmed regression: Old-physics human launch was a
  confirmed defect already recorded in issue-30da; this change fixes and guards
  it. No new regression introduced in the verified run.

# Human acceptance

- Visual review: not performed by agent; visible client window launched
  (`window_title=mimita.exe`, `window_visible=true`).
- Gameplay review: automated normal-launch probe and runtime journal proof only;
  human feel acceptance remains unperformed.
- Multiplayer review: client/server identity and authoritative mirror proof
  captured; no human multiplayer session review.
- Still unverified: human visual/feel confirmation of the new normal launch and
  full manual driving session.

# Agent handoff context

- Owner: Newton (task completed); Atlas owned delivery regression test and
  vehicle-networking hot-swap patch.
- Files to check: spec and evidence above, `check-dashboard-launch.py`,
  `src/vehicles/vehicle-system.cpp`, `src/network/vehicle-networking.cpp`.
- What another agent should not redo: do not re-add env-dependent normal
  launch; do not tune accepted solver/arena constants; preserve retained-server
  lazy restore.
- Next exact step: human reviews the live normal launch; future changes to
  backend selection must keep `python -m unittest
  devscripts.quality.test_check_dashboard_launch` and the dashboard delivery
  check passing with `MIMITA_RL_PHYSICS_BACKEND` unset.

# Automatic evidence

- Branch/base/final: codex/creative-studio / 93fe722d176e3d02625029604d01187dc6e363c5 / uncommitted shared checkout
- Git status: captured in shared checkout; many unrelated pre-existing changes preserved
- Diff stat: see repository status; task changes listed above
- Build identity: generation 1268, `build\game\generation-1268\game-g1268.dll`, SHA-256 `8a89d526822456da846a1df377a2a2ab6d1494f16aeebeb7f5277c341c215409`
- Generation: 1268
- Artifact: `build\game\generation-1268\game-g1268.dll`
- Journal path: `logs/2026-12-15/20261215_012430/client-01/events.jsonl`; `logs/2026-12-14/20261214_192338/server-01/events.jsonl`
- Session ID: work-713923c6e21d-delivery

# How to reverse

- Uncommitted source file: `git checkout -- src/vehicles/rl-physics-owner.h src/vehicles/rocketsim-backend.cpp src/vehicles/vehicle-system.cpp src/network/vehicle-networking.cpp devscripts/check-dashboard-launch.py devscripts/quality/test_check_dashboard_launch.py docs/specs/vehicles/rocketgpu-backend.md`
- Deleted file: restore from base if any (none).
- Committed change: `git revert <commit>` if later committed.
- Generated file: none.
- ABI/state/schema change: none.

# Related feature record

- `docs/specs/vehicles/rocketgpu-backend.md`
- `docs/specs/vehicles/rocketgpu-accepted-baseline.md`
- `config/reference/rocketgpu-accepted-baseline.json`
