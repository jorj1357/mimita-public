# Crouch hitbox anchors — first runtime proof

# Task

- Task ID: work-168c689af674
- Session ID: session-1d90c847641d
- Owner: crouch-hitbox-continuation
- Issue: `issue-ca8250fd4846`
- Rule: `R-MOVE-CROUCH-ANCHOR-01` (`docs/specs/movement/movement.md`)
- Branch: `codex/creative-studio`
- Base commit: `3ebf8a17`
- Final commit: not committed
- Date, time, timezone: 2026-12-13T21:30:00Z (UTC)

# Task summary

Unblocked the whole-game DLL after three unrelated build defects, published a
generation containing the crouch anchor implementation, and produced the first
runtime evidence for crouch modes 1/2/3, client/server geometry parity, and
unchanged jump strength. The higher-ledge trial remains unproven.

# Decision record

- Problem and observed evidence: two shared build attempts failed before reaching
  crouch code (RocketSim `VERSION` shadowing the C++ standard `<version>`), then
  the first real compile of `src/vehicles/vehicle-system.cpp` failed because
  RocketSim headers require C++20 (`MathTypes.h` constexpr constructor body) and
  GNU `M_PI`/`M_PI_4`, while MiMITA compiles every TU as C++17. Two further source
  defects (Bullet 3.24 `btTriangleMesh` has no `(bool,bool)` constructor; and
  `vehicle-types.h` used `glm::quat` without including `<glm/gtc/quaternion.hpp>`,
  hidden by the PCH) blocked the next attempts.
- Options considered:
  1. Change the whole game to `-std=gnu++20` — rejected because
     changing-the-global-dialect invalidates all 739 objects, and a cold 739-TU
     rebuild already exceeded the 3600 s attempt ceiling (458/739) on this host.
  2. Remove the RocketSim includes from `vehicle-system.cpp` — rejected because
     removing-them would break `RocketSim::CarState` and the generated
     `MIMITA_ROCKETSIM_*` macros that file uses.
  3. Per-TU dialect for exactly the TUs that include RocketSim headers, with the
     dialect folded into the object key, plus a self-contained `glm::quat` include
     — chosen.
- Why this option: it compiles the two affected TUs under the dialect their headers
  require, keeps the other 737 objects valid, and makes the cache unable to serve a
  C++17 object for a C++20 request. It also fixes the header hygiene defect instead
  of reintroducing the PCH (the PCH removal is what exposed it).
- Durable decision: `docs/specs/movement/movement.md`, rule
  `R-MOVE-CROUCH-ANCHOR-01` (no behavior change was made by this session; the
  build-infrastructure reasoning is recorded here and in `issue-e5a086b0a441`).
- Falsifiable check: a generation publishes with both RocketSim TUs reported as
  `compiled` in `translation_unit.completed`; `crouch.capsule` reports
  `anchor_error_m <= 0.001` for modes 1/2/3 on client and server; mode 1 and mode
  3 report the same `jump_launch_velocity_z_mps`. All three were observed.

# Implementation

- `devscripts/game_build_worker.py`: `ROCKETSIM_CXX20_SOURCES` (the two RocketSim
  TUs), per-TU `-std=gnu++20`, PCH exclusion for them, and a `:gnu++20-v1` salt in
  `object_key` so the cache cannot reuse a C++17 object.
- `src/vehicles/vehicle-types.h`: include `<glm/gtc/quaternion.hpp>` so
  `glm::quat orientation` is self-contained (fan-out 26 sources).
- `src/vehicles/rocketsim-backend.cpp`: `std::make_unique<btTriangleMesh>()` at
  both call sites (Bullet 3.24 declares only the default constructor).
- `src/gamemode/disaster-primitives.cpp`: `ActorContactView` gained defaulted
  `heightScale`/`crouchAnchorMode`, players fill them from
  `NET_STATE_CROUCHING`, and the `actorPairCapsuleFor` call forwards them
  (`R-MOVE-CROUCH-ANCHOR-01` parity for the disaster physical-contact query).
- `config/hot-reload/packet-ledger.json`: regenerated twice because the recorded
  handler line numbers drifted; the generated header was unchanged both times.
- Proof harness: `devscripts/scenarios/crouch_anchor_proof_v1.json` and
  `devscripts/dev-profiles/crouch-proof.json`.

# Files changed

| Path | Change |
|---|---|
| `devscripts/game_build_worker.py` | per-TU RocketSim dialect, PCH exclusion, object-key salt |
| `src/vehicles/vehicle-types.h` | self-contained `glm::quat` include |
| `src/vehicles/rocketsim-backend.cpp` | Bullet 3.24 triangle-mesh constructor |
| `src/gamemode/disaster-primitives.cpp` | crouch anchor forwarded to the physical-contact capsule |
| `config/animations/settings.json` | mode switched 1/2/3 for the three proof runs, restored to 3 |
| `config/hot-reload/packet-ledger.json` | regenerated generated ledger (twice) |
| `devscripts/scenarios/crouch_anchor_proof_v1.json` | proof scenario |
| `devscripts/dev-profiles/crouch-proof.json` | proof launch profile |
| `docs/changelog/2026-12-13-crouch-anchor-runtime-proof.md` | this record |

# Build and validation evidence

- Build defects and their terminal errors are recorded in `issue-e5a086b0a441`;
  the codegen-gate friction (four attempts lost in ~45 minutes) in
  `issue-17965b2d87bb`.
- Published: generation 1214, `build/game/generation-1214/game-g1214.dll`,
  sha256 `176dcf094d4377b250158f3f5cef8d24fd7228c74e2c842275e6f0c607310793`,
  EXE artifact `2026-12-13T20:54:26.373706Z`.
- Mode 3 run `20261213_211858`: client crouched height 1.79990 m, bottom
  2343.1218, top 2344.9216, anchor_error 0.000244; server (`server_projectile`)
  bottom 2343.1221, top 2344.9219, anchor_error 0.000244 — parity delta
  0.000244 m.
- Mode 1 run `20261213_212032`: crouched bottom 2341.3220 equals the standing
  bottom 2341.3215 (delta 0.0005 m) and the top drops 1.8 m.
- Mode 2 run `20261213_212127`: crouched center 2343.1218, bottom 2342.2219, top
  2344.0217, anchor_error 0.0; server delta 0.0003 m.
- `jump_launch_velocity_z_mps` = 23.100000381469727 in all three modes.
- Scenario verdicts: all three runs `PASS` (assertions `crouch.capsule` present,
  `server.tick.stall` absent).

# Remaining work

- `task-proof-7894725a6634` (higher ledge) is still open: it needs a measured
  ledge whose lower-body obstruction blocks the mode-1 control. No such ledge has
  been recorded yet.
- Observed but not classified: entering mode-3 crouch produces a transient ~1.8 m
  lift before the actor settles at the same resting height as standing, because
  the raised lower boundary briefly intersects the floor. Worth a human look for
  feel; it is not in the rule's good/bad event list yet.
- Human acceptance of the crouch feel is still required.
